#include <Arduino.h>
#include <FastLED.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_arduino_version.h>
#include <Preferences.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

#if __has_include("costume_config.h")
#include "costume_config.h"
#endif

#if __has_include("float_config.h")
#include "float_config.h"
#endif

#if __has_include("wifi_config.h")
#include "wifi_config.h"
#endif

#if __has_include("fleet_palettes.h")
#include "fleet_palettes.h"
#endif
#include "shared_effects.h"

// In dedicated multi-float fleet builds, disable single-costume custom palette override
// so that each float cleanly compiles with its own authentic 100-LED array from fleet_palettes.h
#if defined(FLEET_BUILD) && FLEET_BUILD
#undef HAS_CUSTOM_PALETTE
#define HAS_CUSTOM_PALETTE 0
#endif

#ifndef COSTUME_SPEED_BPM
#define COSTUME_SPEED_BPM 120
#endif

#ifndef COSTUME_SPARKLE_RATE
#define COSTUME_SPARKLE_RATE 1.0
#endif

// ============================================================================
// HARDWARE & PIN DEFINITIONS
// ============================================================================
#define DATA_PIN            16      // 8th pin down on the right
#define LED_TYPE            WS2812B
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562) || (defined(COSTUME_MATRIX_16X16_MODE) && COSTUME_MATRIX_16X16_MODE) || (defined(COMPILED_FLOAT_ID) && (COMPILED_FLOAT_ID == 2 || COMPILED_FLOAT_ID == 6 || COMPILED_FLOAT_ID == 7))
#undef COLOR_ORDER
#define COLOR_ORDER         GRB     // BTF-LIGHTING 16x16 WS2812B matrix and fairy lights use GRB byte order
#define COMPILED_COLOR_ORDER_IS_GRB 1
#elif !defined(COLOR_ORDER)
#define COLOR_ORDER         RGB     // Calibrated hardware color order for 5V WS2812B seed/pebble strings
#define COMPILED_COLOR_ORDER_IS_GRB 0
#else
#define COMPILED_COLOR_ORDER_IS_GRB 0
#endif
#define STATUS_LED_PIN      2       // Onboard Blue LED

#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
#undef FRONT_LEDS
#define FRONT_LEDS          256     // 16x16 front matrix panel
#undef BACK_LEDS
#define BACK_LEDS           256     // 16x16 back matrix panel
#undef NUM_LEDS
#define NUM_LEDS            562     // 562 total LEDs (256 front + 25 right fairy + 256 back + 25 left fairy)
#define FAIRY_STRAND_LEDS   25      // 25 fairy LEDs on wearer's right + 25 on wearer's left
#else
#ifndef FRONT_LEDS
#define FRONT_LEDS          100     // 100 LEDs on front of costume shirt
#endif

#ifndef BACK_LEDS
#define BACK_LEDS           100     // 100 LEDs on back of costume shirt
#endif

#ifndef NUM_LEDS
#define NUM_LEDS            200     // 200 total LEDs (100 front + 100 back)
#endif
#endif
#define MAX_LEDS_CAPACITY   600     // Buffer capacity supporting up to 562 LEDs in full closed-loop costume architecture
#ifndef MAX_BRIGHTNESS
#define MAX_BRIGHTNESS      60      // Bench/wearable safe brightness
#endif
#define MAX_MILLIAMPS       2000    // 2.0A limit for 200 LEDs on wearable power bank

CRGB leds[MAX_LEDS_CAPACITY];

Preferences preferences;

// 7-Runner Fleet Metadata & Signature Colors
struct FloatMeta {
    const char* name;
    const char* tag;
    CRGB color;
};

const FloatMeta FLEET_ROSTER_INFO[8] = {
    { "Drum / Train",   "LEADER",       CRGB(255, 210, 0)   }, // Float 1 (Title Drum Front / Casey Jr. Back - Leader)
    { "Lightning Bug",  "FOLLOWER",     CRGB(170, 255, 0)   }, // Float 2 (Lightning Bug - Follower)
    { "The Turtle",     "FOLLOWER",     CRGB(40, 200, 180)  }, // Float 3 (Teal - Follower)
    { "The Snail",      "FOLLOWER",     CRGB(255, 20, 140)  }, // Float 4 (Pink - Follower)
    { "Pirate Ship",    "FOLLOWER",     CRGB(230, 25, 25)   }, // Float 5 (Pirate Red & Gold - Follower)
    { "Pete's Dragon",  "FOLLOWER",     CRGB(0, 255, 100)   }, // Float 6 (Green - Follower)
    { "Flag & Eagle",   "LEADER",       CRGB(60, 120, 255)  }, // Float 7 (To Honor America - Co-Leader)
    { "Mickey Photo",   "PHOTOGRAPHER", CRGB(255, 213, 0)   }  // Shirt 8 (Sideline Photographer — Syncs w/ Float 4 Snail)
};

// ============================================================================
// WI-FI & UDP LIVE STREAMING STATE
// ============================================================================
WiFiUDP udp;
bool isLiveStreaming = false;
uint32_t lastStreamPacketTime = 0;

#ifndef UDP_STREAM_PORT
#define UDP_STREAM_PORT 4210
#endif

// ============================================================================
// KNOWN MAC ADDRESSES FOR THE FLEET (Milestone 2)
// ============================================================================
const char* MAC_LEADER_FLOAT1   = "B0:CB:D8:C8:49:84"; // Board 1: The Train (Leader)
const char* MAC_FOLLOWER_FLOAT2 = "A4:F0:0F:64:33:A0"; // Board 2: Title Drum (Follower)

struct __attribute__((packed)) ParadeSyncPacket {
    uint8_t  magic;          // 0xEE verification byte
    uint8_t  mode;           // 0: Marquee, 1: Sparkle, 2: Twinkle, 3: Traveling Wave
    uint32_t masterMillis;   // Synchronized timebase (ms)
    uint8_t  activeFloat;    // For traveling wave (1 to 7)
    uint8_t  waveHead;       // 0-49 pixel position of traveling wave
};

ParadeSyncPacket currentPacket;
bool isLeader = false;
uint8_t myFloatNumber = 2;

// Check if current active float uses a BTF-LIGHTING 16x16 (256-pixel) Matrix Panel
inline bool isCurrentFloatMatrix16x16() {
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
    return true;
#elif defined(COSTUME_MATRIX_16X16_MODE) && COSTUME_MATRIX_16X16_MODE
    return true;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    return pgm_read_byte(&FLOAT_IS_MATRIX_16X16[floatIdx]) != 0;
#else
    return false;
#endif
}

// Duplicate front LEDs to back LEDs (or scatter active LEDs across 16x16 matrix indices 0..255 + 256..511)
enum StandaloneShowMode {
    SHOW_MODE_AUTONOMOUS_SEQUENCE = 0,
    SHOW_MODE_FLEET_SYNC          = 1,
    SHOW_MODE_FLEET_30S_ROUTINE   = 2,
    SHOW_MODE_RAPID_ROLL_CALL     = 3,
    SHOW_MODE_CORRAL_STANDBY      = 4,
    SHOW_MODE_PHOTO_STATIC        = 5,  // 📸 Castle Photo Mode: solid steady hero illumination
    SHOW_MODE_WARM_WHITE_SPARKLE  = 6   // ✨ 3% Incandescent Warm White with starlight sparkles
};

extern StandaloneShowMode currentStandaloneMode;

// ============================================================================
// 🌊 THEATRICAL WAVE PROGRESSION SUITE (562-LED FULL COSTUME)
// ============================================================================
enum WaveProgressionMode : uint8_t {
    WAVE_PROG_WATERFALL       = 0, // Default: Down Front -> Out & Up Front Ribs -> Down Back Ribs -> Up Back Badge
    WAVE_PROG_ORBIT          = 1, // 360° Closed-Loop Continuous Torso Spiral
    WAVE_PROG_RADIAL_BURST   = 2, // Heartbeat Radial Shockwave (Center-Out)
    WAVE_PROG_HORIZON_LIFT   = 3, // Ground-to-Sky Horizon (Upward Altitude)
    WAVE_PROG_DRAGON_WINGS   = 4, // Dragon Wings (Shoulders-Down Cascading Dive)
    WAVE_PROG_LATERAL_ROLL   = 5, // Lateral Barrel Roll (Left-to-Right Scan)
    WAVE_PROG_DUAL_COLLISION = 6  // Dual-Collision Shockwave (Shoulder Clash & Rebound)
};

// Symmetrical theatrical wave progression for 562-LED costume:
// 1. Down Front Panel (0..255): 28% (0..279)
// 2. Out & Up along Front Fairy Lights mirrored (Left & Right): 22% (280..499)
// 3. Down & Over Back Fairy Lights mirrored (Left & Right): 22% (500..719)
// 4. Up Back Panel (281..536): 28% (720..999)
// Accurately models the physical Z-fold accordion bulb sequence of the 50 fairy lights:
// Strand 1 (Wearer's Right, chain 256..280, bulbs 1..25):
//   Front Ribs (13 steps, pos: 280 -> 500): Bulbs [8, 1, 9, 7, 2, 10, 6, 3, 11, 5, 4, 12, 13]
//   Back Ribs  (12 steps, pos: 500 -> 720): Bulbs [14, 15, 22, 21, 16, 23, 20, 17, 24, 19, 18, 25]
// Strand 2 (Wearer's Left, chain 537..561, bulbs 1..25):
//   Front Ribs (12 steps, pos: 280 -> 500): Bulbs [25, 18, 19, 24, 17, 20, 23, 16, 21, 22, 15, 14]
//   Back Ribs  (13 steps, pos: 500 -> 720): Bulbs [13, 12, 4, 5, 11, 3, 6, 10, 2, 7, 9, 1, 8]
// 🌟 Multi-color baseline palettes for Floats 1..7 (Casey: Red/Gold, Drum: Red/Gold, Turtle: Yellow/Blue/Green, Snail: Red/Blue/Green, Pirate: Red/Gold, Dragon: Green/Yellow, America: Red/White/Blue)
static const uint8_t FLOAT_PALETTE_COUNTS[7] PROGMEM = { 2, 2, 3, 3, 2, 2, 3 };

static const CRGB FLOAT_PALETTES[7][3] PROGMEM = {
    { CRGB(255, 0, 0),   CRGB(255, 68, 8),    CRGB(0, 0, 0) },   // Float 1 (Casey Jr.): Bold Red, Calibrated Parade Gold
    { CRGB(255, 0, 0),   CRGB(255, 68, 8),    CRGB(0, 0, 0) },   // Float 2 (Title Drum): Bold Red, Calibrated Parade Gold
    { CRGB(255, 149, 0), CRGB(0, 7, 255),     CRGB(0, 103, 4) }, // Float 3 (The Turtle): Calibrated Yellow, Royal Blue, Emerald Green
    { CRGB(255, 0, 0),   CRGB(0, 7, 255),     CRGB(0, 103, 4) }, // Float 4 (The Snail): Bold Red, Royal Blue, Emerald Green
    { CRGB(255, 0, 0),   CRGB(255, 68, 8),    CRGB(0, 0, 0) },   // Float 5 (The Pirate Ship): Bold Red, Calibrated Parade Gold
    { CRGB(0, 115, 25),  CRGB(255, 149, 0),   CRGB(0, 0, 0) },   // Float 6 (Pete's Dragon): Calibrated Elliott Green, Yellow
    { CRGB(255, 0, 0),   CRGB(220, 223, 128), CRGB(0, 0, 255) }  // Float 7 (To Honor America): Bold Patriotic Red, Calibrated Pure Star White, Deep Royal Blue
};

inline CRGB getFloatPaletteColor(uint8_t floatNum, uint8_t colorIdx = 0) {
    uint8_t fIdx = (floatNum >= 1 && floatNum <= 7) ? (floatNum - 1) : 0;
    uint8_t count = pgm_read_byte(&FLOAT_PALETTE_COUNTS[fIdx]);
    uint8_t cIdx = colorIdx % count;
    return CRGB(
        pgm_read_byte(&FLOAT_PALETTES[fIdx][cIdx].r),
        pgm_read_byte(&FLOAT_PALETTES[fIdx][cIdx].g),
        pgm_read_byte(&FLOAT_PALETTES[fIdx][cIdx].b)
    );
}

// 🌟 Physical Z-fold Accordion Spatial Step Mapping for 25-bulb Fairy Strands
// Maps sequential wire bulb offset (0..24) to physical spatial rank (0..24) along the runner's ribs
// Guarantees exact 3 Red, 3 White, 3 Blue repeating triplets along the body!
static const uint8_t FAIRY_STRAND1_SPATIAL_STEP[25] PROGMEM = {
    1, 4, 7, 10, 9, 6, 3, 0, 2, 5, 8, 11, 12, // Bulbs 1..13 (Front Ribs 0..12)
    13, 14, 17, 20, 23, 22, 19, 16, 15, 18, 21, 24 // Bulbs 14..25 (Back Ribs 13..24)
};

static const uint8_t FAIRY_STRAND2_SPATIAL_STEP[25] PROGMEM = {
    23, 20, 17, 14, 15, 18, 21, 24, 22, 19, 16, 13, 12, // Bulbs 1..13 (Back Ribs 12..24)
    11, 10, 7, 4, 1, 2, 5, 8, 9, 6, 3, 0 // Bulbs 14..25 (Front Ribs 0..11)
};

// Normalized [0..255] true 3D anatomical (X, Y) coordinates for all 50 fairy bulbs
// (Anatomical X: 0=Wearer's Left [Strand 2 front+back] .. 61..194=16x16 Panel .. 255=Wearer's Right [Strand 1 front+back];
//  Y: 0=Shoulders .. 37..212=16x16 Panel .. 255=Lower Fairy Curve)
static const uint8_t FAIRY_STRAND1_PHYS_X[25] PROGMEM = {
    169, 252, 248, 238, 247, 240, 231, 135, 197, 247, 255, 251, 251,
    252, 246, 255, 242, 158, 198, 239, 248, 240, 247, 232, 128
};
static const uint8_t FAIRY_STRAND1_PHYS_Y[25] PROGMEM = {
    253, 211, 140, 70, 94, 164, 240, 237, 254, 187, 117, 0, 0,
    70, 91, 155, 223, 252, 255, 198, 134, 113, 177, 246, 237
};
static const uint8_t FAIRY_STRAND2_PHYS_X[25] PROGMEM = {
    90, 6, 7, 16, 8, 15, 30, 120, 64, 9, 0, 10, 4,
    4, 3, 7, 18, 86, 43, 9, 15, 9, 0, 24, 135
};
static const uint8_t FAIRY_STRAND2_PHYS_Y[25] PROGMEM = {
    252, 223, 155, 91, 113, 177, 246, 237, 255, 198, 134, 70, 0,
    0, 70, 140, 211, 253, 254, 187, 117, 94, 164, 240, 237
};

// Helper to get fairy bulb color in repeating triplets (groups of 3 bulbs) mapped to physical body order
inline CRGB getFloatFairyBulbColor(uint8_t floatNum, uint8_t strandId, uint8_t wireBulbIndex) {
    if (wireBulbIndex >= 25) wireBulbIndex = 24;
    uint8_t step = (strandId == 1) ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[wireBulbIndex])
                                   : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[wireBulbIndex]);
    uint8_t group = (step / 3) % 3;
    return getFloatPaletteColor(floatNum, group);
}

inline CRGB getFloatDefaultFairyColor(uint8_t floatNum = 1) {
    return getFloatPaletteColor(floatNum, 0);
}

// Compensate for FastLED's TypicalLEDStrip (255, 176, 240) applied before GRB->RGB swap on bare RGB fairy bulbs:
// leds[f].g drives Fairy Red (attenuated to 176/255), leds[f].r drives Fairy Green (255/255),
// and leds[f].b drives Fairy Blue (240/255). Scaling Green by 176/255 and Blue by 187/255 restores true 1:1 RGB balance!
inline CRGB toFairyWireColor(CRGB fc) {
    uint8_t adjG = (uint8_t)(((uint16_t)fc.g * 176U) / 255U);
    uint8_t adjB = (uint8_t)(((uint16_t)fc.b * 187U) / 255U);
    return CRGB(adjG, fc.r, adjB);
}

static const uint16_t FAIRY_STRAND1_LOOP_POS[25] PROGMEM = {
    298, 353, 408, 463, 445, 390, 335, 280, 317, 372, 427, 482, 500, // Bulbs 1..13 (indices 256..268)
    500, 520, 580, 640, 700, 680, 620, 560, 540, 600, 660, 720        // Bulbs 14..25 (indices 269..280)
};

static const uint16_t FAIRY_STRAND2_LOOP_POS[25] PROGMEM = {
    702, 647, 592, 537, 555, 610, 665, 720, 683, 628, 573, 518, 500, // Bulbs 1..13 (indices 537..549)
    500, 480, 420, 360, 300, 320, 380, 440, 460, 400, 340, 280        // Bulbs 14..25 (indices 550..561)
};

inline uint16_t getCostumePacedLoopPosition(uint16_t index, uint8_t prog = WAVE_PROG_WATERFALL) {
    if (index < 256) {
        // Stage 1: Down the Front Panel (0..255) -> 0..279 (top to bottom)
        uint8_t row = index / 16;
        return (uint16_t)(((uint32_t)row * 280) / 16 + 8);
    } else if (index >= 256 && index <= 280) {
        // Strand 1 Fairy Lights (Wearer's Right, Z-folded 25 bulbs):
        return pgm_read_word(&FAIRY_STRAND1_LOOP_POS[index - 256]);
    } else if (index >= 281 && index <= 536) {
        // Stage 4: Up the Back Panel (281..536) -> 720..999 (bottom to top)
        uint16_t mIdx = index - 281;
        uint8_t row = mIdx / 16;
        uint8_t upRow = 15 - row;
        return (uint16_t)(720 + (((uint32_t)upRow * 280) / 16 + 8));
    } else if (index >= 537 && index <= 561) {
        // Strand 2 Fairy Lights (Wearer's Left, Z-folded 25 bulbs):
        return pgm_read_word(&FAIRY_STRAND2_LOOP_POS[index - 537]);
    }
    return (uint16_t)(((uint32_t)(index % 562) * 1000) / 562);
}

inline int getMatrixActiveLedCount() {
    int activeCount = FRONT_LEDS;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT) && defined(MATRIX_BACKLIGHT_LED_COUNT) && ((MATRIX_WINDOW_LED_COUNT + MATRIX_BACKLIGHT_LED_COUNT) > 0)
    activeCount = min((int)FRONT_LEDS, (int)(MATRIX_WINDOW_LED_COUNT + MATRIX_BACKLIGHT_LED_COUNT));
#elif !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_ACTIVE_LED_COUNT)
    activeCount = min((int)FRONT_LEDS, (int)MATRIX_ACTIVE_LED_COUNT);
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    activeCount = min((int)FRONT_LEDS, (int)pgm_read_byte(&FLOAT_ACTIVE_LED_COUNT[floatIdx]));
#endif
    if (activeCount > 256) activeCount = 256;
    return activeCount;
}

static CRGB customBackActive[256];
static bool useCustomBackActive = false;

inline uint8_t getMatrixPhysicalIndex(int i) {
    uint8_t physIdx = (uint8_t)i;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(COSTUME_MATRIX_16X16_MODE) && COSTUME_MATRIX_16X16_MODE
    physIdx = pgm_read_byte(&MATRIX_ACTIVE_INDICES[i]);
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
    uint8_t fIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    if (i < 256) {
        physIdx = pgm_read_byte(&FLOAT_MATRIX_INDICES[fIdx][i]);
    }
#endif
    return physIdx;
}

static uint8_t matrixBacklightScaleOverride = 0; // 0 = default 64 (25% duty cycle), non-zero = per-frame effect boost (e.g. 168 = 66% for Pirate backlit waves)
static bool allowDarkFairyThisFrame = false; // Set true by effects that intentionally black out unlit fairy LEDs (e.g. bug_march footprints)

inline void duplicateFrontToBack(bool preserveRenderedFairy = false) {
    uint8_t activeBacklightScale = (matrixBacklightScaleOverride > 0) ? matrixBacklightScaleOverride : 64;
    matrixBacklightScaleOverride = 0;
    bool keepDarkFairy = allowDarkFairyThisFrame;
    allowDarkFairyThisFrame = false;
    if (isCurrentFloatMatrix16x16()) {
        CRGB tempActive[256];
        int activeCount = getMatrixActiveLedCount();
        for (int i = 0; i < activeCount; i++) {
            tempActive[i] = leds[i];
        }
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
        CRGB tempFairyRight[25];
        CRGB tempFairyLeft[25];
        if (preserveRenderedFairy) {
            for (int f = 0; f < 25; f++) {
                tempFairyRight[f] = leds[256 + f];
                tempFairyLeft[f]  = leds[537 + f];
            }
        }
#endif
        // Clear all 512 panel pixels so non-windowed / non-backlit dark cells stay strictly off
        fill_solid(leds, MAX_LEDS_CAPACITY, CRGB::Black);
        uint8_t winCount = 51;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
        winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
        {
            uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
            winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
        }
#endif
        for (int i = 0; i < activeCount; i++) {
            uint8_t physIdx = getMatrixPhysicalIndex(i);
            CRGB c = tempActive[i];
            uint8_t scaleVal = (myFloatNumber == 1) ? 72 : 128; // Float 1: softer windowed holes so wheels & flag balance with backlit areas
            if (currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
                bool isSparkle = (c.r > 240 && c.g > 240 && c.b > 240);
                scaleVal = isSparkle ? 192 : 64;
            } else if (i >= winCount) {
                scaleVal = activeBacklightScale; // Default 25% duty cycle (64), or effect-boosted backlight (e.g. 168 for Pirate backlit waves)
                if (myFloatNumber == 1) {
                    if (scaleVal < 76) scaleVal = 76;
                    if (activeBacklightScale == 64 && currentStandaloneMode != SHOW_MODE_CORRAL_STANDBY) {
                        uint8_t mRow = physIdx / 16;
                        uint8_t mCol = (mRow % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
                        float dr = (float)mRow - 8.5f;
                        float dc = (float)mCol - 8.0f;
                        if ((dr * dr + dc * dc) <= 18.5f) {
                            scaleVal = 255; // Really bright drum text backlighting in baseline sparkle & photo modes
                        }
                    }
                }
                // Float 2 (Lightning Bug): drive dense blue PLA wing backlit cells at 100% full power (windowed blue LEDs untouched!)
                if (myFloatNumber == 2) {
                    uint8_t mRow = physIdx / 16;
                    uint8_t mCol = (mRow % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
                    if (mRow <= 9 && mCol <= 5 && c.b >= 12 && c.b > (uint16_t)c.r + 6 && c.b > (uint16_t)c.g + 6) {
                        scaleVal = 255;
                        c.b = qadd8(c.b, 40);
                        c.g = qadd8(c.g, 16);
                    }
                }
                // Float 3 (The Spinning Turtle): drive blue backlight LEDs at 100% full power (windowed LEDs untouched!)
                if (myFloatNumber == 3 && currentStandaloneMode != SHOW_MODE_CORRAL_STANDBY) {
                    if (c.b >= 12 && c.b > (uint16_t)c.r + 6 && c.b > (uint16_t)c.g + 6) {
                        scaleVal = 255;
                    }
                }
            }
            c.nscale8_video(scaleVal);
#if !COMPILED_COLOR_ORDER_IS_GRB
            // If compiled with RGB for general pebble strings, swap R & G dynamically for GRB 16x16 matrix
            uint8_t tmpR = c.r;
            c.r = c.g;
            c.g = tmpR;
#endif
            leds[physIdx] = c;
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
            // 562-LED closed-loop costume: Front Matrix (0..255), Right Fairy (256..280), Back Matrix (281..536), Left Fairy (537..561)
#if defined(HAS_FLOAT1_BACK_MATRIX) && HAS_FLOAT1_BACK_MATRIX
            if (myFloatNumber != 1)
#endif
            if ((281 + (int)physIdx) < MAX_LEDS_CAPACITY) {
                if (useCustomBackActive && preserveRenderedFairy) {
                    CRGB cb = customBackActive[i];
                    cb.nscale8_video(scaleVal);
#if !COMPILED_COLOR_ORDER_IS_GRB
                    uint8_t tmpBR = cb.r;
                    cb.r = cb.g;
                    cb.g = tmpBR;
#endif
                    leds[281 + (int)physIdx] = cb;
                } else {
                    leds[281 + (int)physIdx] = c;
                }
            }
#elif !defined(DUPLICATE_FRONT_TO_BACK) || DUPLICATE_FRONT_TO_BACK
            if ((256 + (int)physIdx) < MAX_LEDS_CAPACITY) {
                leds[256 + (int)physIdx] = c;
            }
#endif
        }

#if ((defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)) && defined(HAS_FLOAT1_BACK_MATRIX) && HAS_FLOAT1_BACK_MATRIX
        // Float 1 Dual-Panel Support: Title Drum on Front (0..255), Casey Jr. Locomotive on Back (281..536)
        if (myFloatNumber == 1) {
            uint8_t activeBackEff = 0;
            uint16_t activeBackBpm = 120;
            uint32_t nowBack = millis();
#if defined(HAS_FLOAT1_BACK_SOLO_CUES) && HAS_FLOAT1_BACK_SOLO_CUES
            uint32_t bCueStartMs = 0;
            extern uint32_t autonomousShowStartTime;
            if (currentStandaloneMode == SHOW_MODE_AUTONOMOUS_SEQUENCE) {
                uint32_t bOrigin = (autonomousShowStartTime > 0) ? autonomousShowStartTime : nowBack;
                uint32_t bSeqTime = (nowBack - bOrigin) % (uint32_t)FLOAT1_BACK_SOLO_LOOP_MS;
                int bCues = min(16, (int)FLOAT1_BACK_SOLO_CUE_COUNT);
                for (int c = 0; c < bCues; c++) {
                    uint32_t sMs = pgm_read_dword(&FLOAT1_BACK_SOLO_CUES[c].startMs);
                    uint32_t eMs = pgm_read_dword(&FLOAT1_BACK_SOLO_CUES[c].endMs);
                    if (bSeqTime >= sMs && bSeqTime < eMs) {
                        activeBackEff = pgm_read_byte(&FLOAT1_BACK_SOLO_CUES[c].effect);
                        activeBackBpm = pgm_read_word(&FLOAT1_BACK_SOLO_CUES[c].speedBpm);
                        bCueStartMs = sMs;
                        break;
                    }
                }
            }
            uint32_t bElapsed = (currentStandaloneMode == SHOW_MODE_AUTONOMOUS_SEQUENCE)
                ? (((nowBack - ((autonomousShowStartTime > 0) ? autonomousShowStartTime : nowBack)) % (uint32_t)FLOAT1_BACK_SOLO_LOOP_MS) - bCueStartMs)
                : nowBack;
#else
            uint32_t bElapsed = nowBack;
#endif
            bool isArtworkBackMode = (currentStandaloneMode == SHOW_MODE_PHOTO_STATIC || currentStandaloneMode == SHOW_MODE_AUTONOMOUS_SEQUENCE || currentStandaloneMode == SHOW_MODE_CORRAL_STANDBY);
            uint32_t bBeatMs = 60000UL / max((uint16_t)20, activeBackBpm);
            uint32_t bCycleMs = (activeBackEff == 45)
                ? 20000UL
                : max((uint32_t)3600, (uint32_t)(bBeatMs * 8UL));
            uint16_t bMs = (uint16_t)(bElapsed % bCycleMs);
            uint16_t bP1000 = (uint16_t)(((uint32_t)bMs * 1000UL) / bCycleMs);
            for (int j = 0; j < FLOAT1_BACK_MATRIX_ACTIVE_COUNT; j++) {
                uint8_t bPhys = pgm_read_byte(&FLOAT1_BACK_MATRIX_INDICES[j]);
                if ((281 + (int)bPhys) >= MAX_LEDS_CAPACITY) continue;
                uint8_t bRow = bPhys / 16;
                uint8_t bCol = (bRow % 2 == 0) ? (15 - (bPhys % 16)) : (bPhys % 16);
                bool isWin = (j < FLOAT1_BACK_MATRIX_WINDOW_COUNT);
                bool isSmokeWin = (isWin && bRow <= 1 && bCol >= 6);
                CRGB cb;
                uint8_t bScale = isWin ? 128 : 64; // Independent of front panel's matrixBacklightScaleOverride!
                if (activeBackEff == 45 && currentStandaloneMode == SHOW_MODE_AUTONOMOUS_SEQUENCE) {
                    // Casey Jr. 20s 3-Act + 3-Puff Encore Train Smoke:
                    // Act 1 Attempt 1 (100..3000ms): 3 slow center-out red chugs -> halfway puff
                    // Act 1 Attempt 2 (3100..6000ms): 3 slow center-out red chugs -> halfway puff
                    // Act 2 (6100..8200ms): 3 brighter escalating center-out chugs
                    // Act 3 (8000..11400ms): Full smokestack + top cloud -> Casey Jr. face/train sparkle
                    // Encore (11500..19900ms): 3x (2 bright boiler glows -> 1 full puff)
                    cb.r = pgm_read_byte(&FLOAT1_BACK_PALETTE[j].r);
                    cb.g = pgm_read_byte(&FLOAT1_BACK_PALETTE[j].g);
                    cb.b = pgm_read_byte(&FLOAT1_BACK_PALETTE[j].b);
                    bool inBoiler = (
                        (bRow == 8  && bCol >= 7 && bCol <= 10) ||
                        (bRow >= 9  && bRow <= 11 && bCol >= 6 && bCol <= 10) ||
                        (bRow == 12 && bCol >= 7 && bCol <= 10) ||
                        (bRow == 13 && bCol >= 7 && bCol <= 9)
                    );
                    bool inFace = (bRow >= 8 && bRow <= 13 && bCol <= 5);
                    if (inBoiler) {
                        int16_t dRow10 = (int16_t)bRow * 10 - 105;
                        int16_t dCol10 = (int16_t)bCol * 10 - 80;
                        int32_t dist2 = (int32_t)dRow10 * dRow10 + (int32_t)dCol10 * dCol10;
                        uint8_t rNorm = (uint8_t)min((int32_t)255, (int32_t)((dist2 * 255L) / 900L));
                        uint8_t eIdx = (bMs >= 11500) ? (uint8_t)min(2, (int)((bMs - 11500) / 2800)) : 0;
                        uint16_t eSub = (bMs >= 11500) ? ((eIdx < 2) ? ((bMs - 11500) % 2800) : (bMs - 17100)) : 0;
                        bool inEncoreBoiler = (bMs >= 11500 && eSub < 1400);
                        bool inAct1A = (bMs >= 100 && bMs < 2200);
                        bool inAct1B = (bMs >= 3100 && bMs < 5200);
                        if (inAct1A || inAct1B) {
                            // Act 1 (2 failed attempts): 3 slow center-out pure red chugs each (700ms each)
                            uint16_t sub = (inAct1A ? (bMs - 100) : (bMs - 3100)) % 700;
                            uint8_t pSub = sin8((uint8_t)((sub * 128UL) / 700UL));
                            uint8_t radialGate = (pSub > (uint8_t)(rNorm / 2)) ? (uint8_t)min(255, (int)((pSub - (rNorm / 2)) * 2)) : 0;
                            cb = CRGB(255, 0, 0);
                            cb.nscale8_video((uint8_t)(38 + ((uint16_t)radialGate * 120) / 255));
                            bScale = isWin ? 80 : 135;
                        } else if ((bMs >= 6100 && bMs < 8200) || inEncoreBoiler) {
                            // Act 2 (3 escalating chugs) or Encore (2 bright glows per puff)
                            uint8_t pSub = 0;
                            if (inEncoreBoiler) {
                                uint16_t sub = eSub % 700;
                                pSub = sin8((uint8_t)((sub * 128UL) / 700UL));
                            } else {
                                uint8_t pIdx = (uint8_t)((bMs - 6100) / 700);
                                uint16_t sub = (bMs - 6100) % 700;
                                pSub = scale8(sin8((uint8_t)((sub * 128UL) / 700UL)), (uint8_t)(195 + pIdx * 30));
                            }
                            uint8_t radialGate = (pSub > (uint8_t)(rNorm / 2)) ? (uint8_t)min(255, (int)((pSub - (rNorm / 2)) * 2)) : 0;
                            if (isWin) {
                                // Keep windowed boiler LEDs pure rich red at moderate brightness (never pink!)
                                cb = CRGB(255, 0, 0);
                                cb.nscale8_video((uint8_t)(48 + ((uint16_t)radialGate * 175) / 255));
                                bScale = 108;
                            } else {
                                // Crank up backlit boiler LEDs dramatically!
                                uint8_t hotG = (radialGate > 175) ? (uint8_t)(((uint16_t)(radialGate - 175) * 24) / 80) : 0;
                                cb = CRGB(255, hotG, 0);
                                cb.nscale8_video((uint8_t)(56 + ((uint16_t)radialGate * 199) / 255));
                                bScale = 255;
                            }
                        } else {
                            cb.nscale8_video(72);
                        }
                    } else if (isSmokeWin) {
                        uint8_t smokeAmt = 0;
                        uint8_t eIdx = (bMs >= 11500) ? (uint8_t)min(2, (int)((bMs - 11500) / 2800)) : 0;
                        uint16_t eSub = (bMs >= 11500) ? ((eIdx < 2) ? ((bMs - 11500) % 2800) : (bMs - 17100)) : 0;
                        uint16_t eCloudEnd = (eIdx == 2) ? 2900 : 2750;
                        bool inEncoreCloud = (bMs >= 11500 && eSub >= 1400 && eSub <= eCloudEnd);
                        bool inAct1CloudB = (bMs >= 5150 && bMs <= 6000);
                        if (inAct1CloudB) {
                            // Act 1 Attempt 2: Halfway smoke attempt (row 1 only, moderate)
                            uint16_t cp1 = (uint16_t)(((uint32_t)(bMs - 5150) * 1000UL) / 850UL);
                            if (bRow == 1) {
                                uint8_t puffEnv = sin8((uint8_t)((cp1 * 128UL) / 1000UL));
                                int16_t dc = (int16_t)bCol * 10 - 105;
                                uint8_t colEnv = ((int32_t)dc * dc < 900L) ? (uint8_t)(255 - ((int32_t)dc * dc * 255L) / 900L) : 0;
                                smokeAmt = scale8(scale8(puffEnv, colEnv), 150);
                            }
                        } else if ((bMs >= 8350 && bMs <= 10700) || inEncoreCloud) {
                            // Act 3 or Encore Puff: Full deterministic rise from row 1 up into full row 0 cloud
                            uint16_t cp1000 = inEncoreCloud
                                ? (uint16_t)(((uint32_t)(eSub - 1400) * 1000UL) / (eCloudEnd - 1400))
                                : (uint16_t)(((uint32_t)(bMs - 8350) * 1000UL) / 2350UL);
                            uint16_t rise1000 = (uint16_t)min((uint32_t)1000, (uint32_t)(cp1000 * 1000UL / 480UL));
                            int16_t waveR10 = 14 - (int16_t)((16L * rise1000) / 1000);
                            int16_t dr = ((int16_t)bRow * 10 >= waveR10) ? ((int16_t)bRow * 10 - waveR10) : (waveR10 - (int16_t)bRow * 10);
                            int32_t band10 = 12 + (int32_t)rise1000 * 14 / 1000;
                            int32_t band2 = band10 * band10 * 2;
                            uint8_t rowEnv = ((int32_t)dr * dr < band2) ? (uint8_t)max((int32_t)0, (int32_t)(255 - ((int32_t)dr * dr * 255L) / band2)) : 0;
                            int16_t swayC10 = 105 + (int16_t)((3L * rise1000) / 1000);
                            int16_t dc = (int16_t)bCol * 10 - swayC10;
                            int32_t colBand = 24 + (int32_t)rise1000 * 44 / 1000;
                            int32_t colBand2 = colBand * colBand * 2;
                            uint8_t colEnv = ((int32_t)dc * dc < colBand2) ? (uint8_t)max((int32_t)0, (int32_t)(255 - ((int32_t)dc * dc * 255L) / colBand2)) : 0;
                            uint8_t fadeIn = (cp1000 < 120) ? (uint8_t)((cp1000 * 255UL) / 120) : 255;
                            uint16_t fadeStart = (inEncoreCloud && eIdx == 2) ? 520 : 680;
                            uint8_t fadeOut = (cp1000 > fadeStart) ? (uint8_t)(255 - (((uint32_t)(cp1000 - fadeStart) * 255UL) / (1000UL - fadeStart))) : 255;
                            uint8_t env = scale8(scale8(fadeIn, fadeOut), max(scale8(rowEnv, colEnv), (bRow == 0 && cp1000 >= 240) ? scale8(colEnv, 220) : (uint8_t)0));
                            smokeAmt = qadd8(env, env / 4);
                            if (smokeAmt < 12) smokeAmt = 0;
                        }
                        uint8_t coolMix = (uint8_t)(255 - smokeAmt);
                        cb = CRGB((uint8_t)(255 - scale8(coolMix, 30)), (uint8_t)(255 - scale8(coolMix, 12)), 255);
                        cb.nscale8_video(smokeAmt);
                        bScale = 180;
                    } else if (bRow >= 1 && bRow <= 7 && bCol >= 9 && bCol <= 12) {
                        uint8_t sAmt = 0;
                        uint8_t eIdx = (bMs >= 11500) ? (uint8_t)min(2, (int)((bMs - 11500) / 2800)) : 0;
                        uint16_t eSub = (bMs >= 11500) ? ((eIdx < 2) ? ((bMs - 11500) % 2800) : (bMs - 17100)) : 0;
                        bool inEncoreStack = (bMs >= 11500 && eSub >= 1200 && eSub <= 2000);
                        bool inAct1StackA = (bMs >= 1950 && bMs <= 2850);
                        bool inAct1StackB = (bMs >= 4950 && bMs <= 5850);
                        if (inAct1StackA) {
                            // Act 1 Attempt 1: Steam only reaches narrow neck of smokestack (row 7 -> 4), never exits!
                            uint16_t st1 = bMs - 1950;
                            uint16_t bolt1 = (uint16_t)min((uint32_t)1000, (uint32_t)(((uint32_t)st1 * 1000UL) / 680UL));
                            int16_t dR = (int16_t)bRow * 10 - (74 - (int16_t)((32L * bolt1) / 1000));
                            if (dR >= -8 && dR <= 18 && bRow >= 4) {
                                int32_t denom = (dR < 0) ? 64L : 324L;
                                sAmt = ((int32_t)dR * dR < denom) ? (uint8_t)(255 - ((int32_t)dR * dR * 255L) / denom) : 0;
                            }
                            sAmt = scale8(sAmt, 130);
                            if (st1 > 620) sAmt = scale8(sAmt, (uint8_t)(((uint32_t)(900 - st1) * 255UL) / 280UL));
                        } else if (inAct1StackB) {
                            // Act 1 Attempt 2: Steam reaches top of smokestack to feed row 1 smoke layer
                            uint16_t st1 = bMs - 4950;
                            uint16_t bolt1 = (uint16_t)min((uint32_t)1000, (uint32_t)(((uint32_t)st1 * 1000UL) / 680UL));
                            int16_t dR = (int16_t)bRow * 10 - (74 - (int16_t)((54L * bolt1) / 1000));
                            if (dR >= -10 && dR <= 20) {
                                int32_t denom = (dR < 0) ? 100L : 400L;
                                sAmt = ((int32_t)dR * dR < denom) ? (uint8_t)(255 - ((int32_t)dR * dR * 255L) / denom) : 0;
                            }
                            sAmt = scale8(sAmt, 175);
                            if (st1 > 620) sAmt = scale8(sAmt, (uint8_t)(((uint32_t)(900 - st1) * 255UL) / 280UL));
                        } else if ((bMs >= 8000 && bMs <= 9300) || inEncoreStack) {
                            // Act 3 or Encore Puff: Full smokestack blast!
                            uint16_t stMs = inEncoreStack ? (eSub - 1200) : (bMs - 8000);
                            uint16_t stDur = inEncoreStack ? 800 : 1300;
                            uint16_t bolt1000 = (uint16_t)min((uint32_t)1000, (uint32_t)(((uint32_t)stMs * 1000UL) / ((stDur * 3UL) / 4UL)));
                            int16_t dR = (int16_t)bRow * 10 - (74 - (int16_t)((68L * bolt1000) / 1000));
                            if (dR >= -11 && dR <= 24) {
                                int32_t denom = (dR < 0) ? 121L : 576L;
                                sAmt = ((int32_t)dR * dR < denom) ? (uint8_t)(255 - ((int32_t)dR * dR * 255L) / denom) : 0;
                            }
                            if (stMs > (stDur * 3UL) / 4UL) {
                                sAmt = scale8(sAmt, (uint8_t)(((uint32_t)(stDur - stMs) * 255UL) / (stDur / 4UL)));
                            }
                        }
                        if (sAmt > 20) cb = blend(cb, CRGB(255, 255, 255), sAmt);
                        else cb.nscale8_video(72);
                    } else {
                        cb.nscale8_video(72);
                        if (bMs >= 10100 && bMs <= 11400) {
                            uint16_t sparkChance = inFace ? 95 : 30;
                            if (random16(1000) < sparkChance) {
                                cb = CRGB(255, 248, 225);
                                bScale = 200;
                            }
                        }
                    }
                } else if (isArtworkBackMode) {
                    if (isSmokeWin) {
                        // Smoke windows stay strictly OFF (including Corral Standby!) outside of train_smoke
                        cb = CRGB::Black;
                    } else {
                        cb.r = pgm_read_byte(&FLOAT1_BACK_PALETTE[j].r);
                        cb.g = pgm_read_byte(&FLOAT1_BACK_PALETTE[j].g);
                        cb.b = pgm_read_byte(&FLOAT1_BACK_PALETTE[j].b);
                        if (currentStandaloneMode == SHOW_MODE_CORRAL_STANDBY) {
                            cb.nscale8_video(35);
                        } else {
                            if (isWin) {
                                bScale = 84;
                                if (cb.r > 220 && cb.g > 170 && cb.b < 80) {
                                    // Match the whistle area's warm golden-yellow (160, 115, 45) instead of bright (255, 204, 21)
                                    cb = CRGB(160, 115, 45);
                                }
                            }
                            if (currentStandaloneMode == SHOW_MODE_AUTONOMOUS_SEQUENCE && random16(10000) < 35) {
                                cb = CRGB(255, 250, 235);
                            }
                        }
                    }
                } else {
                    int mappedFront = (activeCount > 0) ? ((j * activeCount) / FLOAT1_BACK_MATRIX_ACTIVE_COUNT) : 0;
                    cb = tempActive[mappedFront];
                }
                if (currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
                    bool isSparkle = (cb.r > 240 && cb.g > 240 && cb.b > 240);
                    bScale = isSparkle ? 192 : 64;
                }
                cb.nscale8_video(bScale);
#if !COMPILED_COLOR_ORDER_IS_GRB
                uint8_t tmpBR = cb.r;
                cb.r = cb.g;
                cb.g = tmpBR;
#endif
                leds[281 + (int)bPhys] = cb;
            }
            // Independent Back Fairy Lights for Float 1 (Strand 1 offsets 13..24, Strand 2 offsets 0..12)
            if (currentStandaloneMode == SHOW_MODE_AUTONOMOUS_SEQUENCE) {
                if (activeBackEff == 45) {
                    // Sync back fairy lights with 20s 3-Act (2 failed attempts) + 3-Puff Encore (2 glows per puff):
                    bool inAct1A = (bMs >= 100 && bMs < 2200);
                    bool inAct1B = (bMs >= 3100 && bMs < 5200);
                    uint8_t bp1 = (inAct1A || inAct1B)
                        ? sin8((uint8_t)((((inAct1A ? (bMs - 100) : (bMs - 3100)) % 700) * 128UL) / 700UL))
                        : 0;
                    uint8_t bp2 = 0;
                    if (bMs >= 6100 && bMs < 8200) {
                        uint8_t pIdx = (uint8_t)((bMs - 6100) / 700);
                        uint16_t sub = (bMs - 6100) % 700;
                        bp2 = scale8(sin8((uint8_t)((sub * 128UL) / 700UL)), (uint8_t)(195 + pIdx * 30));
                    }
                    uint8_t eIdx = (bMs >= 11500) ? (uint8_t)min(2, (int)((bMs - 11500) / 2800)) : 0;
                    uint16_t eSub = (bMs >= 11500) ? ((eIdx < 2) ? ((bMs - 11500) % 2800) : (bMs - 17100)) : 0;
                    uint16_t eCloudEnd = (eIdx == 2) ? 2900 : 2750;
                    bool inEncoreBoiler = (bMs >= 11500 && eSub < 1400);
                    bool inEncoreWave = (bMs >= 11500 && eSub >= 1400 && eSub <= eCloudEnd);
                    uint8_t bpEncore = inEncoreBoiler ? sin8((uint8_t)(((eSub % 700) * 128UL) / 700UL)) : 0;
                    bool inAct1WaveA = (bMs >= 2150 && bMs <= 3000);
                    bool inAct1WaveB = (bMs >= 5150 && bMs <= 6000);
                    int16_t waveY1A = 260 - (int16_t)(((int32_t)max((int32_t)0, (int32_t)(bMs - 2150)) * 75L) / 850L);
                    int16_t waveY1B = 260 - (int16_t)(((int32_t)max((int32_t)0, (int32_t)(bMs - 5150)) * 135L) / 850L);
                    int16_t waveY3 = 260 - (int16_t)(((int32_t)max((int32_t)0, (int32_t)bMs - (int32_t)8350) * 300L) / 2350L);
                    int16_t waveYE = 260 - (int16_t)(((int32_t)max((int32_t)0, (int32_t)eSub - (int32_t)1400) * 300L) / (int32_t)(eCloudEnd - 1400));
                    for (int offset = 0; offset < 25; offset++) {
                        for (int s = 0; s < 2; s++) {
                            if (s == 0 && offset < 13) continue;
                            if (s == 1 && offset > 12) continue;
                            uint8_t yy = (s == 0) ? pgm_read_byte(&FAIRY_STRAND1_PHYS_Y[offset])
                                                  : pgm_read_byte(&FAIRY_STRAND2_PHYS_Y[offset]);
                            CRGB fc = CRGB(44, 12, 0); // Calibrated Parade Gold (G/R ~ 0.27) so fairy lights never look greenish-yellow
                            if (inAct1A || inAct1B) {
                                fc = CRGB(255, 0, 0);
                                fc.nscale8_video((uint8_t)(36 + ((uint16_t)bp1 * 110) / 255));
                            } else if (inAct1WaveA) {
                                int16_t dy = abs((int16_t)yy - waveY1A);
                                if (dy < 50 && yy >= 175) {
                                    uint8_t sAmt = scale8((uint8_t)(255 - ((int32_t)dy * 255L) / 50L), 120);
                                    fc = blend(fc, CRGB(235, 248, 255), sAmt);
                                }
                            } else if (inAct1WaveB) {
                                int16_t dy = abs((int16_t)yy - waveY1B);
                                if (dy < 65 && yy >= 115) {
                                    uint8_t sAmt = scale8((uint8_t)(255 - ((int32_t)dy * 255L) / 65L), 165);
                                    fc = blend(fc, CRGB(235, 248, 255), sAmt);
                                }
                            } else if (bMs >= 6100 && bMs < 8200) {
                                uint8_t hotG = (bp2 > 165) ? (uint8_t)(((uint16_t)(bp2 - 165) * 28) / 90) : 0;
                                fc = CRGB(255, hotG, 0);
                                fc.nscale8_video((uint8_t)(52 + ((uint16_t)bp2 * 203) / 255));
                            } else if (bMs >= 8350 && bMs <= 10700) {
                                int16_t dy = abs((int16_t)yy - waveY3);
                                if (dy < 75) {
                                    uint8_t sAmt = (uint8_t)(255 - ((int32_t)dy * 255L) / 75L);
                                    fc = blend(fc, CRGB(235, 248, 255), sAmt);
                                }
                            } else if (inEncoreBoiler) {
                                uint8_t hotG = (bpEncore > 165) ? (uint8_t)(((uint16_t)(bpEncore - 165) * 28) / 90) : 0;
                                fc = CRGB(255, hotG, 0);
                                fc.nscale8_video((uint8_t)(52 + ((uint16_t)bpEncore * 203) / 255));
                            } else if (inEncoreWave) {
                                int16_t dy = abs((int16_t)yy - waveYE);
                                if (dy < 75) {
                                    uint8_t sAmt = (uint8_t)(255 - ((int32_t)dy * 255L) / 75L);
                                    fc = blend(fc, CRGB(235, 248, 255), sAmt);
                                }
                            }
                            if (bMs >= 10100 && bMs <= 11400 && random16(1000) < 55) {
                                fc = CRGB(255, 248, 225);
                            }
                            if (s == 0) tempFairyRight[offset] = fc;
                            else        tempFairyLeft[offset]  = fc;
                        }
                    }
                } else {
                    // Back in Sparkle/Baseline mode: keep back fairy ribs independent of front effects!
                    for (int offset = 13; offset < 25; offset++) {
                        tempFairyRight[offset] = getFloatFairyBulbColor(myFloatNumber, 1, offset);
                    }
                    for (int offset = 0; offset <= 12; offset++) {
                        tempFairyLeft[offset] = getFloatFairyBulbColor(myFloatNumber, 2, offset);
                    }
                }
                preserveRenderedFairy = true;
            }
        }
#endif

#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
        // Ensure fairy strands (256..280 on Right, 537..561 on Left) are illuminated across all modes.
        // WS2812B 16x16 panels are native GRB; fairy seed bulbs on this costume are RGB chips.
        // toFairyWireColor() swaps R/G and compensates for TypicalLEDStrip so Gold, Red, White, and Blue match 100%!
        if (currentStandaloneMode == SHOW_MODE_PHOTO_STATIC) {
            for (int f = 256; f <= 280; f++) {
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, 1, f - 256);
                leds[f] = toFairyWireColor(fc);
            }
            for (int f = 537; f <= 561; f++) {
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, 2, f - 537);
                leds[f] = toFairyWireColor(fc);
            }
        } else if (currentStandaloneMode == SHOW_MODE_CORRAL_STANDBY) {
            for (int f = 256; f <= 280; f++) {
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, 1, f - 256);
                CRGB dimF = toFairyWireColor(fc);
                dimF.nscale8_video(35);
                leds[f] = dimF;
            }
            for (int f = 537; f <= 561; f++) {
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, 2, f - 537);
                CRGB dimF = toFairyWireColor(fc);
                dimF.nscale8_video(35);
                leds[f] = dimF;
            }
        } else if (currentStandaloneMode == SHOW_MODE_RAPID_ROLL_CALL) {
            CRGB rcCol = tempActive[0];
            CRGB rcWireCol = toFairyWireColor(rcCol);
            for (int f = 256; f <= 280; f++) leds[f] = rcWireCol;
            for (int f = 537; f <= 561; f++) leds[f] = rcWireCol;
        } else {
            // Solo / Autonomous parade mode & Ambient fallback: preserve custom fairy animations or populate default triplets!
            for (int f = 0; f < 25; f++) {
                CRGB rc = (preserveRenderedFairy && (keepDarkFairy || !(tempFairyRight[f] == CRGB(0,0,0))))
                          ? tempFairyRight[f]
                          : getFloatFairyBulbColor(myFloatNumber, 1, f);
                leds[256 + f] = toFairyWireColor(rc);
                CRGB lc = (preserveRenderedFairy && (keepDarkFairy || !(tempFairyLeft[f] == CRGB(0,0,0))))
                          ? tempFairyLeft[f]
                          : getFloatFairyBulbColor(myFloatNumber, 2, f);
                leds[537 + f] = toFairyWireColor(lc);
            }
        }
#endif
        return;
    }

    for (int i = 0; i < FRONT_LEDS && (FRONT_LEDS + i) < NUM_LEDS && (FRONT_LEDS + i) < MAX_LEDS_CAPACITY; i++) {
        CRGB c = leds[i];
        if (currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
            bool isSparkle = (c.r > 240 && c.g > 240 && c.b > 240);
            if (isSparkle) {
                c.nscale8_video(192);
            } else {
                c.nscale8_video(64);
            }
            leds[i] = c;
        }
        leds[FRONT_LEDS + i] = c;
    }
    for (int i = NUM_LEDS; i < MAX_LEDS_CAPACITY; i++) {
        leds[i] = CRGB::Black;
    }
}

// Helper to flash a uniform confirmation color across active LEDs (respecting 16x16 matrix layout)
inline void fillActiveCostumeSolid(CRGB color) {
    fill_solid(leds, FRONT_LEDS, color);
    duplicateFrontToBack();
}

volatile bool packetReceived = false;
uint32_t lastPacketTime = 0;
uint32_t localSyncTime = 0;
uint32_t lastLocalTick = 0;

uint8_t broadcastMac[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// HARDWARE BUTTON DEFINITIONS
#define BUTTON_1_PIN        4       // Primary Show Director button (External tact switch to GND)
#define BUTTON_2_PIN        33      // Auxiliary Photo / Sleep button (External tact switch to GND)
#define BUTTON_BOOT_PIN     0       // BOOT button on standard ESP32 DevKit (Fallback in parallel with Button 1)
#define SHOW_LOOP_MS        90000   // 90-second autonomous theatrical sequence
#define FLEET_ROUTINE_TOTAL_MS 30000 // Auto-updated for 30s Grand Electrical Parade Show (30.0s)
#define RAPID_ROLL_CALL_TOTAL_MS 4000 // 4.0-second Rapid Attendance Roll Call (500ms x 7 floats + 500ms unison finale)



inline bool isButton1Down() {
    return (digitalRead(BUTTON_1_PIN) == LOW) || (digitalRead(BUTTON_BOOT_PIN) == LOW);
}

inline bool isButton2Down() {
    return (digitalRead(BUTTON_2_PIN) == LOW);
}

StandaloneShowMode currentStandaloneMode = SHOW_MODE_CORRAL_STANDBY;
StandaloneShowMode previousStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
uint32_t fleetRoutineStartTime = 0;
uint8_t fleetRoutineCycle = 0;
uint32_t rapidRollCallStartTime = 0;
uint32_t autonomousShowStartTime = 0;

#define ESPNOW_WIFI_CHANNEL 1   // Dedicated fixed 2.4GHz walkie-talkie channel for ESP-NOW fleet sync

// Rapid multi-packet burst transmitter to guarantee delivery over unacknowledged broadcast ESP-NOW
inline void sendEspNowBurst(ParadeSyncPacket &packet, uint8_t count = 5, bool advanceMasterMillis = false) {
    uint32_t baseMasterMillis = packet.masterMillis;
    uint32_t tStart = millis();
    for (uint8_t i = 0; i < count; i++) {
        if (advanceMasterMillis) {
            packet.masterMillis = baseMasterMillis + (millis() - tStart);
        }
        esp_now_send(broadcastMac, (uint8_t*)&packet, sizeof(packet));
        if (i + 1 < count) {
            delay(6);
        }
    }
}

void broadcastFleetRoutinePacket(uint8_t mode, uint32_t masterMillis, bool burst = true) {
    ParadeSyncPacket packet;
    packet.magic = 0xEE;
    packet.mode = mode; // 0x30 = Start/Sync 30s Routine, 0x00 = Stop early, 0x50 = Standby, 0x51 = Wake
    packet.masterMillis = masterMillis;
    packet.activeFloat = myFloatNumber;
    packet.waveHead = fleetRoutineCycle;
    sendEspNowBurst(packet, burst ? 5 : 1, (mode == 0x30));
}

void broadcastStandbyPacket(uint8_t mode) {
    ParadeSyncPacket packet;
    packet.magic = 0xEE;
    packet.mode = mode; // 0x50 = Standby, 0x51 = Wake
    packet.masterMillis = millis();
    packet.activeFloat = myFloatNumber;
    packet.waveHead = 0;
    sendEspNowBurst(packet, 5, false);
}

void broadcastPhotoModePacket(uint8_t mode) {
    ParadeSyncPacket packet;
    packet.magic = 0xEE;
    packet.mode = mode; // 0x46 = Photo Mode ON, 0x47 = Photo Mode OFF
    packet.masterMillis = millis();
    packet.activeFloat = myFloatNumber;
    packet.waveHead = 0;
    sendEspNowBurst(packet, 5, false);
}

// Pirate Ship (Float 5) ocean/water window mask (strictly OFF in Baseline & Photo Mode; only lit in pirate_waves / cannon reflections)
inline bool isPirateShipOceanWindow(uint8_t row, uint8_t col) {
    return (row == 15) ||
           (row == 14) ||
           (row == 13 && (col <= 2 || col == 5 || col == 7 || col == 9 || col == 11 || col >= 14)) ||
           (row == 12 && (col == 0 || col == 15)) ||
           (row == 11 && col <= 1);
}

// Compensate WS2812B low-PWM red-shift on dimmed golden-yellow rigging windows (lift G to ~92% of R before dimming)
inline void applyPirateShipDimmedWindow(CRGB &c, uint8_t scale8Val) {
    if (c.r > 180 && c.g > 100 && c.b < 40) {
        c.g = (uint8_t)min((uint16_t)255, (uint16_t)(((uint32_t)c.r * 236UL) / 255UL));
    }
    c.nscale8_video(scale8Val);
}

inline void applyPirateShipPhotoBalance(int activeCount) {
    if (myFloatNumber == 5 && isCurrentFloatMatrix16x16()) {
        matrixBacklightScaleOverride = 242; // 95% HW backlit ship silhouette matching baseline
        uint8_t winCount = 65;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
        winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
        uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
        winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
        int limit = min(activeCount, (int)winCount);
        for (int i = 0; i < limit && i < MAX_LEDS_CAPACITY; i++) {
            uint8_t physIdx = getMatrixPhysicalIndex(i);
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            if (isPirateShipOceanWindow(row, col) && !(row == 13 && col >= 3 && col <= 13)) {
                leds[i] = CRGB::Black; // Keep ocean water strictly dark in Photo Mode (bottom hull row 13 col 3..13 stays green!)
            } else if (!(leds[i] == CRGB(0, 0, 0))) {
                applyPirateShipDimmedWindow(leds[i], 50); // ~10% HW gold-compensated ship windows matching baseline
            }
        }
    }
}

void renderCastlePhotoMode() {
    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    int activeCount = isCurrentFloatMatrix16x16() ? getMatrixActiveLedCount() : FRONT_LEDS;

#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
    #if defined(COMPILED_FLOAT_ID)
    if (myFloatNumber == COMPILED_FLOAT_ID) {
        for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
            leds[i] = (i < activeCount) ? ARTWORK_PALETTE[i] : CRGB::Black;
        }
        applyPirateShipPhotoBalance(activeCount);
        duplicateFrontToBack();
        return;
    }
    #else
    for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
        leds[i] = (i < activeCount) ? ARTWORK_PALETTE[i] : CRGB::Black;
    }
    applyPirateShipPhotoBalance(activeCount);
    duplicateFrontToBack();
    return;
    #endif
#endif

#if defined(HAS_DEFAULT_FLOAT_PALETTES) && HAS_DEFAULT_FLOAT_PALETTES
    for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
        leds[i] = (i < activeCount && i < 256) ? DEFAULT_FLOAT_PALETTES[floatIdx][i] : ((i < activeCount) ? FLEET_ROSTER_INFO[floatIdx].color : CRGB::Black);
    }
#else
    CRGB heroColor = FLEET_ROSTER_INFO[floatIdx].color;
    fill_solid(leds, FRONT_LEDS, heroColor);
#endif

    applyPirateShipPhotoBalance(activeCount);
    duplicateFrontToBack();
}

void broadcastWarmWhitePacket(uint8_t mode) {
    ParadeSyncPacket packet;
    packet.magic = 0xEE;
    packet.mode = mode; // 0x48 = Warm White ON, 0x49 = Warm White OFF
    packet.masterMillis = millis();
    packet.activeFloat = myFloatNumber;
    packet.waveHead = 0;
    sendEspNowBurst(packet, 5, false);
}

void renderWarmWhiteSparkle(uint32_t now) {
    // Balanced Warm Incandescent / ~2500K Vintage Filament Glow
    // Perfectly centered between 2200K candle (too yellow) and 2850K tungsten (too cool)
    // Full unscaled RGB palette - physical 3% duty cycle is governed by 64-scaling in duplicateFrontToBack()
    CRGB baseCol = CRGB(255, 185, 110);

    // Starlight sparkle color: bright pure starlight white
    CRGB sparkleCol = CRGB(255, 255, 255);

    for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
        leds[i] = baseCol;
        if (COSTUME_SPARKLE_RATE > 0 && random16(10000) < (uint16_t)(COSTUME_SPARKLE_RATE * 100)) {
            leds[i] = sparkleCol;
        }
    }
    duplicateFrontToBack();
}

void renderCorralStandby(uint32_t t) {
    // 16x16 Matrix Mode: Ultra-low-power standby on active artwork LEDs only (<120mA USB-safe)
    if (isCurrentFloatMatrix16x16()) {
        int activeCount = getMatrixActiveLedCount();
        uint8_t winCount = 51;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
        winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
        {
            uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
            winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
        }
#endif
        for (int i = 0; i < activeCount && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
            CRGB c = ARTWORK_PALETTE[i];
#elif defined(HAS_DEFAULT_FLOAT_PALETTES) && HAS_DEFAULT_FLOAT_PALETTES
            uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
            CRGB c = (i < 256) ? DEFAULT_FLOAT_PALETTES[floatIdx][i] : FLEET_ROSTER_INFO[floatIdx].color;
#else
            uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
            CRGB c = FLEET_ROSTER_INFO[floatIdx].color;
#endif
            // Prevent WS2812B green/red shift on dim yellow cells:
            // Bare windowed holes need warm golden-yellow (R>G), while backlit PLA cells need extra green (G>R).
            if (myFloatNumber == 8) {
                c.nscale8_video(12); // Ultra-low-power ~5% midnight glow on Mickey's white/yellow/red cells
            } else if (c.r > 200 && c.g > 150 && c.b < 60) {
                if (i < winCount) {
                    c = CRGB(255, 165, 0);
                    c.nscale8_video(42); // Very dim true golden-yellow on bare windowed LEDs
                } else {
                    c = CRGB(155, 255, 0);
                    c.nscale8_video(62); // Balanced true really-dim yellow through PLA (<120mA total draw)
                }
            } else {
                c.nscale8_video(35); // Soft midnight artwork glow (<100mA total draw)
            }
            leds[i] = c;
        }
        for (int i = activeCount; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
            leds[i] = CRGB::Black;
        }
        duplicateFrontToBack();
        return;
    }

    // Ultra-low power starlight shimmer (<120mA draw) with visible midnight float-glow
    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
    
    // Clearly visible deep midnight base glow (25% float color)
    CRGB dimBase = CRGB(
        max((int)(baseColor.r * 0.25), 10),
        max((int)(baseColor.g * 0.25), 10),
        max((int)(baseColor.b * 0.25), 10)
    );
    fill_solid(leds, FRONT_LEDS, dimBase);

    // Calm, very slow (~5s period), sparse starlight twinkle on ~5% of LEDs
    CRGB subtleWarm = CRGB(
        min(255, dimBase.r + 45),
        min(255, dimBase.g + 38),
        min(255, dimBase.b + 8)
    );

    for (int i = 0; i < FRONT_LEDS; i++) {
        uint8_t wave = sin8((t / 20) + (i * 47)); // very slow (~5.1s cycle), scattered pixels
        if (wave > 242) { // only top ~5% peak
            uint8_t blendAmt = (wave - 242) * 19; // 0..247 smooth ramp
            leds[i] = blend(dimBase, subtleWarm, blendAmt);
        }
    }
}

// ============================================================================
// PRE-RACE CORRAL ROLL CALL & RADAR IDENTIFY FLASH
// ============================================================================
void triggerIdentifyFlash() {
    uint8_t fIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    CRGB color = FLEET_ROSTER_INFO[fIdx].color;
    Serial.printf("[RADAR] ✨ Identify Flash triggered for Float %d: %s (%s)!\n", 
                  myFloatNumber, FLEET_ROSTER_INFO[fIdx].name, FLEET_ROSTER_INFO[fIdx].tag);
    for (int f = 0; f < 3; f++) {
        fillActiveCostumeSolid(color);
        FastLED.show();
        digitalWrite(STATUS_LED_PIN, HIGH);
        delay(120);
        fillActiveCostumeSolid(CRGB::Black);
        FastLED.show();
        digitalWrite(STATUS_LED_PIN, LOW);
        delay(100);
    }
}

void broadcastIdentifyPacket(uint8_t targetFloat) {
    ParadeSyncPacket packet;
    packet.magic = 0xEE;
    packet.mode = 0x42; // Identify Flash Command
    packet.masterMillis = millis();
    packet.activeFloat = targetFloat;
    packet.waveHead = 0;
    sendEspNowBurst(packet, 3, false);
}

void broadcastRapidRollCallPacket(uint32_t elapsedMs = 0, bool burst = true) {
    ParadeSyncPacket packet;
    packet.magic = 0xEE;
    packet.mode = 0x44; // 0x44 = 4s Rapid Attendance Roll Call
    packet.masterMillis = elapsedMs;
    packet.activeFloat = myFloatNumber;
    packet.waveHead = 0;
    sendEspNowBurst(packet, burst ? 5 : 1, true);
}

void startRapidRollCall(uint32_t now) {
    bool isNewRollCall = (currentStandaloneMode != SHOW_MODE_RAPID_ROLL_CALL);
    if (isNewRollCall) {
        previousStandaloneMode = currentStandaloneMode;
    }
    currentStandaloneMode = SHOW_MODE_RAPID_ROLL_CALL;
    rapidRollCallStartTime = now;
    if (isNewRollCall) {
        Serial.printf("[ROLL CALL] ⚡ 4-Second Rapid Attendance Roll Call started! (Initiator: Float %d)\n", myFloatNumber);
    }
}

void renderRapidRollCall(uint32_t elapsedMs) {
    if (elapsedMs < 3500) {
        // Individual float slots: 0 to 6 (500ms each)
        uint8_t activeSlot = elapsedMs / 500; // 0..6
        uint8_t activeFloat = activeSlot + 1; // 1..7

        // Float 8 (Mickey Photographer) reports alongside Float 4 (The Spinning Snail) in corral roll call!
        uint8_t myRollCallFloat = (myFloatNumber == 8) ? 4 : myFloatNumber;
        if (myRollCallFloat == activeFloat) {
            // It's our turn! Illuminate brightly in our float's signature color
            CRGB color = (myFloatNumber == 8) ? FLEET_ROSTER_INFO[7].color : FLEET_ROSTER_INFO[activeSlot].color;
            fill_solid(leds, FRONT_LEDS, color);
        } else {
            // Other floats stay completely dark so active runner is spotlighted!
            fill_solid(leds, FRONT_LEDS, CRGB::Black);
        }
    } else if (elapsedMs < 4000) {
        // Unison finale: Double Emerald Green flash across all 7 floats!
        uint32_t finaleMs = elapsedMs - 3500;
        if ((finaleMs < 200) || (finaleMs >= 300 && finaleMs < 500)) {
            fill_solid(leds, FRONT_LEDS, CRGB(0, 255, 80)); // Electric Emerald Green
        } else {
            fill_solid(leds, FRONT_LEDS, CRGB::Black);
        }
    } else {
        fill_solid(leds, FRONT_LEDS, CRGB::Black);
    }

    duplicateFrontToBack();
    FastLED.show();
}

// ============================================================================
// ESP-NOW RECEIVE CALLBACK (Follower & Fleet Peer)
// Compatible with both ESP32 Arduino Core 2.x (const uint8_t*) and Core 3.x+ (esp_now_recv_info_t*)
// ============================================================================
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
void onDataReceive(const esp_now_recv_info_t *esp_now_info, const uint8_t *incomingData, int len) {
#else
void onDataReceive(const uint8_t *mac_addr, const uint8_t *incomingData, int len) {
#endif
    if (len == sizeof(ParadeSyncPacket)) {
        ParadeSyncPacket packet;
        memcpy(&packet, incomingData, sizeof(packet));
        if (packet.magic == 0xEE) {
            if (packet.mode == 0x30) {
                // Synchronized Fleet 30s routine trigger & ongoing sync beacon
                bool wasAlreadyActive = (currentStandaloneMode == SHOW_MODE_FLEET_30S_ROUTINE);
                if (currentStandaloneMode == SHOW_MODE_CORRAL_STANDBY) {
                    previousStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
                } else if (!wasAlreadyActive) {
                    previousStandaloneMode = currentStandaloneMode;
                }
                currentStandaloneMode = SHOW_MODE_FLEET_30S_ROUTINE;
                fleetRoutineCycle = packet.waveHead;
                fleetRoutineStartTime = millis() - packet.masterMillis;
                if (!wasAlreadyActive) {
                    Serial.printf("[ESP-NOW] Fleet 30s Show triggered by Float %d (cycle #%u, sync offset: %u ms)\n",
                                  packet.activeFloat, fleetRoutineCycle, packet.masterMillis);
                }
            } else if (packet.mode == 0x00 && (currentStandaloneMode == SHOW_MODE_FLEET_30S_ROUTINE || currentStandaloneMode == SHOW_MODE_RAPID_ROLL_CALL)) {
                // Early stop commanded by peer
                currentStandaloneMode = previousStandaloneMode;
                Serial.printf("[ESP-NOW] Fleet Show stopped early by Float %d -> reverting to baseline\n",
                              packet.activeFloat);
            } else if (packet.mode == 0x42) {
                // Pre-race Corral Roll Call: Identify Flash command (debounced across burst packets)
                static uint32_t lastIdentifyRxTime = 0;
                if ((packet.activeFloat == 0 || packet.activeFloat == myFloatNumber) && (millis() - lastIdentifyRxTime > 800)) {
                    lastIdentifyRxTime = millis();
                    triggerIdentifyFlash();
                }
            } else if (packet.mode == 0x44) {
                // 4-Second Rapid Attendance Roll Call commanded by peer
                bool wasAlreadyActive = (currentStandaloneMode == SHOW_MODE_RAPID_ROLL_CALL);
                startRapidRollCall(millis() - packet.masterMillis);
                if (!wasAlreadyActive) {
                    Serial.printf("[ESP-NOW] ⚡ Rapid Attendance Roll Call triggered by Float %d\n", packet.activeFloat);
                }
            } else if (packet.mode == 0x46) {
                // Castle Photo Mode ON commanded by Leader/Peer
                if (currentStandaloneMode != SHOW_MODE_PHOTO_STATIC) {
                    previousStandaloneMode = currentStandaloneMode;
                    currentStandaloneMode = SHOW_MODE_PHOTO_STATIC;
                    Serial.printf("[ESP-NOW] 📸 Photo Mode engaged across fleet by Float %d\n", packet.activeFloat);
                }
            } else if (packet.mode == 0x47) {
                // Castle Photo Mode OFF commanded by Leader/Peer
                if (currentStandaloneMode == SHOW_MODE_PHOTO_STATIC) {
                    currentStandaloneMode = previousStandaloneMode;
                    Serial.printf("[ESP-NOW] 📸 Photo Mode disengaged by Float %d -> returned to parade mode\n", packet.activeFloat);
                }
            } else if (packet.mode == 0x48) {
                // 3% Warm White Starlight Mode ON commanded by Leader/Peer
                if (currentStandaloneMode != SHOW_MODE_WARM_WHITE_SPARKLE) {
                    previousStandaloneMode = currentStandaloneMode;
                    // Synchronized fleet confirmation: 2 distinct warm white pulses (150ms ON, 100ms OFF)
                    for (int f = 0; f < 2; f++) {
                        fillActiveCostumeSolid(CRGB(255, 185, 110));
                        FastLED.show();
                        delay(150);
                        fillActiveCostumeSolid(CRGB::Black);
                        FastLED.show();
                        delay(100);
                    }
                    currentStandaloneMode = SHOW_MODE_WARM_WHITE_SPARKLE;
                    Serial.printf("[ESP-NOW] ✨ Warm White Starlight Mode engaged across fleet by Float %d\n", packet.activeFloat);
                }
            } else if (packet.mode == 0x49) {
                // 3% Warm White Starlight Mode OFF commanded by Leader/Peer
                if (currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
                    currentStandaloneMode = previousStandaloneMode;
                    Serial.printf("[ESP-NOW] ☀️ Exited Warm White Mode into Solo Show by Float %d\n", packet.activeFloat);
                }
            } else if (packet.mode == 0x50) {
                // Corral Standby Mode commanded by Leader/Peer
                if (currentStandaloneMode != SHOW_MODE_CORRAL_STANDBY) {
                    currentStandaloneMode = SHOW_MODE_CORRAL_STANDBY;
                    Serial.printf("[ESP-NOW] 🌙 Switched to Corral Standby Mode by Float %d\n", packet.activeFloat);
                }
            } else if (packet.mode == 0x51) {
                // Wake from Corral Standby, Photo Mode, or Warm White Mode commanded by Leader/Peer into Solo Show Mode
                if (currentStandaloneMode == SHOW_MODE_CORRAL_STANDBY || currentStandaloneMode == SHOW_MODE_PHOTO_STATIC || currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
                    currentStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
                    previousStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
                    autonomousShowStartTime = millis();
                    Serial.printf("[ESP-NOW] ☀️ Woke into Solo Show Mode by Float %d\n", packet.activeFloat);
                }
            } else {
                currentPacket = packet;
                packetReceived = true;
                lastPacketTime = millis();
                localSyncTime = packet.masterMillis;
                lastLocalTick = millis();
            }
        }
    }
}

// ============================================================================
// PARADE LIGHTING ANIMATIONS (Default Mode)
// ============================================================================
void renderMarqueeChase(uint32_t t) {
    uint8_t offset = (t / 110) % 3;
    for (int i = 0; i < FRONT_LEDS; i++) {
        if ((i + offset) % 3 == 0) {
            leds[i] = CRGB(255, 147, 41); // Incandescent amber/gold
        } else {
            leds[i] = CRGB::Black;
        }
    }
}

void renderParadeSparkle(uint32_t t) {
    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    CRGB baseCol = FLEET_ROSTER_INFO[floatIdx].color;
    CRGB palette[3] = {
        baseCol,
        CRGB(255, 230, 180), // Warm incandescent starlight accent
        CRGB(baseCol.r / 2, baseCol.g / 2, baseCol.b / 2) // Deep jewel shadow
    };

    uint8_t step = (t / 180) % 3;
    for (int i = 0; i < FRONT_LEDS; i++) {
        leds[i] = palette[(i + step) % 3];
    }
}

void renderTwinkle(uint32_t t) {
    fill_solid(leds, FRONT_LEDS, CRGB(20, 10, 2));
    uint16_t seed = (t / 35) + (myFloatNumber * 100);
    if ((seed % 7) == 0) {
        int pos = (seed * 13) % FRONT_LEDS;
        leds[pos] = CRGB(255, 220, 160);
    }
}

void renderTravelingWave(uint8_t activeFloat, uint8_t waveHead) {
    fill_solid(leds, FRONT_LEDS, CRGB(15, 8, 2));
    if (myFloatNumber == activeFloat) {
        int head = waveHead;
        if (head >= 0 && head < FRONT_LEDS) {
            leds[head] = CRGB(255, 255, 255);
            if (head > 0) leds[head - 1] = CRGB(255, 180, 40);
            if (head > 1) leds[head - 2] = CRGB(200, 80, 10);
            if (head < FRONT_LEDS - 1) leds[head + 1] = CRGB(255, 180, 40);
            if (head < FRONT_LEDS - 2) leds[head + 2] = CRGB(200, 80, 10);
        }
    }
}

void renderFireworks(uint32_t t) {
    uint32_t cycleMs = 1800;
    uint32_t tau = t % cycleMs;
    uint8_t rays = 5;
    uint8_t ledsPerRay = 4;
    uint8_t fwLeds = rays * ledsPerRay; // 20 LEDs
    uint8_t fwStart = (FRONT_LEDS > fwLeds) ? (FRONT_LEDS - fwLeds) : 0;

    // Ambient glow on background LEDs
    for (int i = 0; i < fwStart; i++) {
        leds[i] = CRGB(20, 10, 5);
        if (random16(10000) < 150) {
            leds[i] = CRGB(255, 230, 180);
        }
    }

    // Firework LEDs in Serpentine order
    for (int idx = 0; idx < fwLeds && (fwStart + idx) < FRONT_LEDS; idx++) {
        uint8_t ray = idx / ledsPerRay;
        uint8_t posInRay = idx % ledsPerRay;
        // Serpentine: odd rays reversed
        uint8_t step = (ray % 2 == 1) ? (ledsPerRay - 1 - posInRay) : posInRay;

        // All rays of a firework group share the exact same uniform color
        CRGB rayColor = CRGB(255, 195, 45); // Golden Amber (#ffb703) signature uniform

        if (tau < 200) {
            // Phase 1: Center ignition flash
            if (step == 0) {
                leds[fwStart + idx] = CRGB(255, 255, 220);
            } else {
                leds[fwStart + idx] = CRGB::Black; // Completely off until ignited
            }
        } else if (tau < 1250) {
            // Phase 2: Outward trail growth
            int progress = map(tau - 200, 0, 1050, 0, (ledsPerRay - 1) * 100);
            int headStep = progress / 100;
            int delta = headStep - step;
            if (delta == 0) {
                // Leading spark head
                leds[fwStart + idx] = CRGB(255, 255, 255);
            } else if (delta > 0) {
                // Leave centermost LEDs on to create trailing line from center!
                if (step == 0) {
                    leds[fwStart + idx] = CRGB(255, 185, 60);
                } else {
                    CRGB ember = rayColor;
                    ember.nscale8_video(max((uint8_t)50, (uint8_t)(255 - delta * 50)));
                    leds[fwStart + idx] = ember;
                }
            } else {
                leds[fwStart + idx] = CRGB::Black; // Ahead of expanding wavefront: completely off
            }
        } else if (tau < 1600) {
            // Phase 3: Tip sparkle crackle
            if (step >= ledsPerRay - 2) {
                if (random16(100) < 40) {
                    leds[fwStart + idx] = CRGB(255, 255, 240);
                } else {
                    leds[fwStart + idx] = CRGB::Black;
                }
            } else if (step == 0) {
                // Persistent trailing anchor while tips crackle
                leds[fwStart + idx] = CRGB(180, 110, 30);
            } else {
                leds[fwStart + idx] = CRGB::Black; // Burned out inner trail: completely off
            }
        } else {
            // Phase 4: Rest / Burst ended - baseline completely unlit / off
            leds[fwStart + idx] = CRGB::Black;
        }
    }
}

// ============================================================================
// PARADE FLEET LOOP (Autonomous / ESP-NOW)
// ============================================================================
void runFleetSync(uint32_t now) {
    if (isLeader) {
        static uint32_t lastBroadcast = 0;
        uint32_t cycleTime = now % 48000;
        uint8_t mode = cycleTime / 12000;

        uint8_t waveActiveFloat = 1;
        uint8_t waveHeadPos = 0;
        if (mode == 3) {
            // 7-second master wave across all 7 floats (1000ms per runner)
            uint32_t waveTimer = now % 7000;
            waveActiveFloat = (waveTimer / 1000) + 1; // 1 to 7
            uint32_t floatTime = waveTimer % 1000;
            waveHeadPos = map(floatTime, 0, 1000, 0, FRONT_LEDS - 1);
        }

        // Broadcast ESP-NOW packet at 25 Hz
        if (now - lastBroadcast >= 40) {
            lastBroadcast = now;
            ParadeSyncPacket packet;
            packet.magic = 0xEE;
            packet.mode = mode;
            packet.masterMillis = now;
            packet.activeFloat = waveActiveFloat;
            packet.waveHead = waveHeadPos;
            esp_now_send(broadcastMac, (uint8_t *)&packet, sizeof(packet));
        }

        switch (mode) {
            case 0: renderMarqueeChase(now); break;
            case 1: renderParadeSparkle(now); break;
            case 2: renderTwinkle(now); break;
            case 3: renderTravelingWave(waveActiveFloat, waveHeadPos); break;
        }

        // Heartbeat LED (1 Hz)
        digitalWrite(STATUS_LED_PIN, (now / 500) % 2);

    } else {
        // Follower Node
        bool isConnected = (now - lastPacketTime < 2500);
        localSyncTime += (now - lastLocalTick);
        lastLocalTick = now;

        uint8_t mode = isConnected ? currentPacket.mode : ((now / 10000) % 4);
        uint32_t activeTime = isConnected ? localSyncTime : now;

        switch (mode) {
            case 0: renderMarqueeChase(activeTime); break;
            case 1: renderParadeSparkle(activeTime); break;
            case 2: renderTwinkle(activeTime); break;
            case 3: 
                if (isConnected) {
                    renderTravelingWave(currentPacket.activeFloat, currentPacket.waveHead);
                } else {
                    renderMarqueeChase(now);
                }
                break;
        }

        if (isConnected) {
            digitalWrite(STATUS_LED_PIN, HIGH);
        } else {
            digitalWrite(STATUS_LED_PIN, (now / 150) % 2);
        }
    }

    // Duplicate front LEDs to back LEDs (or scatter active LEDs across 16x16 matrix)
    duplicateFrontToBack();

    FastLED.show();
    delay(15);
}

void configureEspNowRole() {
    isLeader = (myFloatNumber == 1 || myFloatNumber == 7);
    
    // Register broadcast peer so this node can transmit to all fleet costumes
    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, broadcastMac, 6);
    peerInfo.channel = 0; // 0 = use current locked radio channel (Channel 1)
    peerInfo.ifidx = WIFI_IF_STA;
    peerInfo.encrypt = false;
    if (esp_now_is_peer_exist(broadcastMac)) {
        esp_now_del_peer(broadcastMac);
    }
    esp_now_add_peer(&peerInfo);
    
    // Register receive callback so this node can receive sync packets from any costume
    esp_now_register_recv_cb(onDataReceive);

    if (myFloatNumber == 1) {
        Serial.printf("[ROLE] *** PRIMARY LEADER (Float 1 - %s) *** (ESP-NOW Tx/Rx ready)\n", FLEET_ROSTER_INFO[0].name);
    } else if (myFloatNumber == 7) {
        Serial.printf("[ROLE] *** CO-LEADER / REAR MARSHAL (Float 7 - %s) *** (ESP-NOW Tx/Rx ready)\n", FLEET_ROSTER_INFO[6].name);
    } else if (myFloatNumber == 8) {
        Serial.printf("[ROLE] >>> PHOTOGRAPHER (Shirt 8 - %s · Syncs w/ Float 4 Snail) <<< (ESP-NOW Rx ready)\n",
                      FLEET_ROSTER_INFO[7].name);
    } else {
        uint8_t safeIdx = (myFloatNumber >= 1 && myFloatNumber <= 8) ? (myFloatNumber - 1) : 0;
        Serial.printf("[ROLE] >>> FOLLOWER (Float %d - %s) <<< (ESP-NOW Tx/Rx ready)\n",
                      myFloatNumber, FLEET_ROSTER_INFO[safeIdx].name);
    }
}

// ============================================================================
// HARDWARE BUTTON & STANDALONE SHOW SEQUENCE (Autonomous Float Mode)
// ============================================================================

// Interactive Float ID Configuration via Button 1 (Held for 5 seconds)
void handleFloatConfigMode() {
    Serial.println("\n========================================================");
    Serial.println("  >>> ENTERED FLOAT ID CONFIGURATION MODE <<<");
    Serial.println("  Tap Button 1 (or BOOT) to cycle Float 1 -> 7");
    Serial.println("  Leave untouched for 4 seconds to save & exit");
    Serial.println("========================================================");

    // Entry alert: Flash white 3 times
    for (int f = 0; f < 3; f++) {
        fillActiveCostumeSolid(CRGB(240, 240, 240));
        FastLED.show();
        digitalWrite(STATUS_LED_PIN, HIGH);
        delay(140);
        fillActiveCostumeSolid(CRGB::Black);
        FastLED.show();
        digitalWrite(STATUS_LED_PIN, LOW);
        delay(100);
    }

    // Wait until Button 1 is released
    while (isButton1Down()) {
        delay(10);
    }
    delay(200);

    uint32_t lastActionTime = millis();
    bool configActive = true;
    bool buttonPressed = false;
    uint32_t btnPressTime = 0;

    while (configActive) {
        uint32_t loopNow = millis();

        // 1. Render current float indicator on LED strip
        fill_solid(leds, MAX_LEDS_CAPACITY, CRGB::Black);
        CRGB floatCol = FLEET_ROSTER_INFO[myFloatNumber - 1].color;
        for (int i = 0; i < myFloatNumber && i < FRONT_LEDS; i++) {
            leds[i] = floatCol;
        }
        duplicateFrontToBack();
        FastLED.show();

        // 2. Blink onboard blue status LED to match float count (N blinks, then pause)
        uint32_t blinkCycle = loopNow % (myFloatNumber * 300 + 800);
        if (blinkCycle < (uint32_t)(myFloatNumber * 300)) {
            uint32_t subCycle = blinkCycle % 300;
            digitalWrite(STATUS_LED_PIN, (subCycle < 150) ? HIGH : LOW);
        } else {
            digitalWrite(STATUS_LED_PIN, LOW);
        }

        // 3. Handle button tap to cycle float ID (Button 1 or BOOT)
        bool isDown = isButton1Down();
        if (isDown && !buttonPressed) {
            buttonPressed = true;
            btnPressTime = loopNow;
        } else if (!isDown && buttonPressed) {
            buttonPressed = false;
            if (loopNow - btnPressTime > 40) { // Debounced
                myFloatNumber = (myFloatNumber % 7) + 1;
                lastActionTime = loopNow;
                Serial.printf("[CONFIG] Tapped -> Float %d: %s (%s)\n",
                              myFloatNumber,
                              FLEET_ROSTER_INFO[myFloatNumber - 1].name,
                              FLEET_ROSTER_INFO[myFloatNumber - 1].tag);
            }
        }

        // 4. Auto-save & Exit after 4 seconds of inactivity
        if (loopNow - lastActionTime >= 4000) {
            configActive = false;
        }

        delay(10);
    }

    // Save permanently to Preferences (NVS flash)
    preferences.putUChar("float_id", myFloatNumber);
    Serial.printf("[CONFIG] Saved Float %d (%s) permanently to NVS flash!\n",
                  myFloatNumber, FLEET_ROSTER_INFO[myFloatNumber - 1].name);

    // Reconfigure ESP-NOW role
    configureEspNowRole();

    // Exit alert: Flash signature float color 4 times
    uint8_t cfgFloatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    CRGB exitColor = FLEET_ROSTER_INFO[cfgFloatIdx].color;
    for (int s = 0; s < 4; s++) {
        fillActiveCostumeSolid(exitColor);
        FastLED.show();
        digitalWrite(STATUS_LED_PIN, HIGH);
        delay(80);
        fillActiveCostumeSolid(CRGB::Black);
        FastLED.show();
        digitalWrite(STATUS_LED_PIN, LOW);
        delay(80);
    }
    Serial.println("[CONFIG] Configuration saved! Returned to normal operation.\n");
}

// ============================================================================
// AMBIENT FALLBACK RENDERER (used between timeline cues and on empty timelines)
// Respects AMBIENT_FALLBACK_PATTERN compiled from the simulator ambient tab selection
// ============================================================================
static inline CRGB getSparkleColor() {
#if defined(COSTUME_SPARKLE_STYLE) && (COSTUME_SPARKLE_STYLE == 1)
    return CRGB(255, 255, 255); // Diamond cool white
#elif defined(COSTUME_SPARKLE_STYLE) && (COSTUME_SPARKLE_STYLE == 2)
    return CRGB(255, 215, 40);  // Pixie dust golden amber
#else
    return CRGB(255, 240, 200); // 2700K incandescent filament warm white
#endif
}

// ============================================================================
// CATALOG EFFECTS 20..32 (Shared by Ambient Fallback & Show Cue Director)
// ============================================================================
static inline uint8_t catalogHash8(uint32_t n) {
    n = (n ^ 61) ^ (n >> 16);
    n += (n << 3);
    n ^= (n >> 4);
    n *= 0x27d4eb2d;
    n ^= (n >> 15);
    return (uint8_t)(n & 0xFF);
}

inline void renderSpotlightSwapFairyStrand(int startIdx, uint8_t strandId, bool inPhaseA, uint16_t subPermille, bool nearSwap, int8_t dir) {
    uint16_t sweepPermille = (subPermille * 2) % 1000;
    uint16_t forwardHead = (dir >= 0) ? sweepPermille : (uint16_t)(1000 - sweepPermille);
    uint16_t head = (strandId == 1) ? forwardHead : (uint16_t)(1000 - forwardHead);
    for (int offset = 0; offset < 25; offset++) {
        CRGB baseF = getFloatFairyBulbColor(myFloatNumber, strandId, offset);
        if (inPhaseA) {
            uint8_t step = (strandId == 1) ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                                           : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
            uint16_t fPos = (uint16_t)((step * 1000UL) / 24);
            int16_t diff = abs((int16_t)fPos - (int16_t)head);
            uint16_t d = (diff > 500) ? (uint16_t)(1000 - diff) : (uint16_t)diff;
            uint16_t pulse255 = (d < 220) ? (uint16_t)(((220 - d) * (220 - d) * 255UL) / (220UL * 220UL)) : 0;
            uint8_t boost = (pulse255 > 184 || nearSwap) ? 90 : 0;
            CRGB fc(qadd8(baseF.r, boost), qadd8(baseF.g, boost), qadd8(baseF.b, boost));
            uint8_t scale = (uint8_t)(46 + ((pulse255 * 209UL) / 255));
            fc.nscale8_video(scale);
            if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1); // Non-zero sentinel so duplicateFrontToBack preserves it
            leds[startIdx + offset] = fc;
        } else {
            uint8_t snapBoost = nearSwap ? 50 : 0;
            CRGB fc(qadd8(baseF.r, snapBoost), qadd8(baseF.g, snapBoost), qadd8(baseF.b, snapBoost));
            fc.nscale8_video(230); // ~90% steady showcase frame around artwork
            if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
            leds[startIdx + offset] = fc;
        }
    }
}

inline CRGB evalTriColorWipePixel(uint16_t pos1000, uint8_t stage, uint16_t wipePermille, bool isFairy = false) {
    const CRGB TRI_COLORS[3] = {
        isFairy ? CRGB(0, 7, 255) : CRGB(0, 0, 255),          // Blue
        CRGB(255, 0, 0),                                      // Red
        isFairy ? CRGB(220, 223, 128) : CRGB(255, 255, 255)   // Calibrated Pure Star White on bare fairy bulbs
    };
    CRGB prevCol = TRI_COLORS[(stage + 2) % 3];
    CRGB nextCol = TRI_COLORS[stage % 3];
    CRGB c = (pos1000 <= wipePermille) ? nextCol : prevCol;
    if (wipePermille < 1000 && abs((int16_t)pos1000 - (int16_t)wipePermille) < 45) {
        c.r = qadd8(c.r, 90);
        c.g = qadd8(c.g, 90);
        c.b = qadd8(c.b, 90);
    }
    return c;
}

inline void renderFlagSparklerFairyStrand(int startIdx, uint8_t strandId, uint32_t elapsed, uint16_t bpm) {
    uint32_t beatTick = (elapsed * max((uint16_t)20, bpm)) / 8500UL;
    for (int offset = 0; offset < 25; offset++) {
        CRGB fc = getFloatFairyBulbColor(myFloatNumber, strandId, offset);
        uint8_t step = (strandId == 1) ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                                       : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
        uint16_t h = (uint16_t)((beatTick * 131U + (uint16_t)step * 73U + (uint16_t)startIdx * 17U) & 0xFF);
        if (h > 236) {
            fc = CRGB(255, 230, 140); // Calibrated crisp July 4th sparkler pop on bare fairy bulbs
        } else {
            fc.nscale8_video(200);    // ~78% steady patriotic triplet glow
            if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
        }
        leds[startIdx + offset] = fc;
    }
}

// True physical-coordinate directional wipe helpers (Effects 39..44: panel + fairy strands in exact spatial sync)
inline uint16_t evalSyncedWipeCoord1000(uint8_t effId, uint8_t px, uint8_t py, int8_t dir) {
    uint16_t u = 0;
    if (effId == 39) {        // wipe_bottom_up
        u = (uint16_t)(((uint32_t)(255 - py) * 1000UL) / 255UL);
    } else if (effId == 40) { // wipe_top_down
        u = (uint16_t)(((uint32_t)py * 1000UL) / 255UL);
    } else if (effId == 41) { // wipe_left_right
        u = (uint16_t)(((uint32_t)px * 1000UL) / 255UL);
    } else if (effId == 42) { // wipe_right_left
        u = (uint16_t)(((uint32_t)(255 - px) * 1000UL) / 255UL);
    } else if (effId == 43) { // wipe_diag_bl_tr
        u = (uint16_t)(((uint32_t)((uint16_t)px + (uint16_t)(255 - py)) * 1000UL) / 510UL);
    } else {                  // wipe_center_out (44)
        int32_t dx = ((int32_t)px - 128) * 115 / 100;
        int32_t dy = (int32_t)py - 124;
        uint32_t d = (uint32_t)sqrtf((float)(dx * dx + dy * dy));
        u = (uint16_t)min((uint32_t)1000, (uint32_t)((d * 1000UL) / 184UL));
    }
    if (dir < 0) u = (uint16_t)(1000 - u);
    return u;
}

inline CRGB evalSyncedWipePixel(CRGB baseColor, uint16_t u1000, uint16_t p1000, bool isFairy = false) {
    bool lit = false;
    bool edge = false;
    if (p1000 < 420) {
        uint16_t head = (uint16_t)(((uint32_t)p1000 * 1000UL) / 420UL);
        lit = (u1000 <= head);
        edge = (abs((int16_t)u1000 - (int16_t)head) < 45);
    } else if (p1000 < 580) {
        lit = true;
    } else if (p1000 < 920) {
        uint16_t tail = (uint16_t)(((uint32_t)(p1000 - 580) * 1000UL) / 340UL);
        lit = (u1000 > tail);
        edge = (abs((int16_t)u1000 - (int16_t)tail) < 45);
    } else {
        lit = false;
    }
    CRGB c = baseColor;
    if (edge) {
        c.r = qadd8(c.r, 95);
        c.g = qadd8(c.g, 95);
        c.b = qadd8(c.b, 95);
    }
    if (!lit) {
        c.nscale8_video(edge ? 140 : 14);
        if (isFairy && c == CRGB(0, 0, 0)) c = CRGB(1, 1, 1); // Non-zero sentinel so duplicateFrontToBack preserves it
    }
    return c;
}

// Pirate Ship Rolling Ocean Wave helpers (Effect 46: slow, majestic 2D undulating wave silhouette across Rows 11..15)
inline int16_t evalPirateWaveSurface100(uint32_t elapsed, uint16_t bpm, int8_t dir, uint8_t col16) {
    uint16_t effBpm = max((uint16_t)20, bpm);
    // Slow ~0.22 cycles/beat (256 units per cycle)
    uint8_t p1 = (uint8_t)(((elapsed * effBpm * 56UL) / 60000UL) & 0xFF);
    uint8_t p2 = (uint8_t)(((elapsed * effBpm * 35UL) / 60000UL) & 0xFF);
    uint8_t a1 = (dir >= 0) ? (uint8_t)(p1 + col16 * 20) : (uint8_t)((255 - p1) + col16 * 20);
    uint8_t a2 = (dir >= 0) ? (uint8_t)(p2 - col16 * 11 + 45) : (uint8_t)((255 - p2) - col16 * 11 + 45);
    int16_t w1 = (int16_t)sin8(a1) - 128; // -128..+127
    int16_t w2 = (int16_t)sin8(a2) - 128;
    int16_t bowLift = (col16 <= 1) ? 155 : ((col16 == 2) ? 65 : 0);
    int16_t sternLift = (col16 >= 15) ? 115 : ((col16 == 14) ? 65 : 0);
    // Returns surfaceRow * 100 (smaller = higher up on panel)
    return (int16_t)(1378 - ((w1 * 95 + w2 * 35) / 128) - bowLift - sternLift);
}

inline CRGB evalPirateOceanWavePixel(uint32_t elapsed, uint16_t bpm, int8_t dir, uint8_t row, uint8_t col16, bool isFairy = false) {
    int16_t surf100 = evalPirateWaveSurface100(elapsed, bpm, dir, col16);
    if (isFairy) {
        int32_t swell = ((1510 - (int32_t)surf100) * 255L) / 220L;
        if (swell < 0) swell = 0;
        if (swell > 255) swell = 255;
        uint8_t s = (uint8_t)swell;
        uint8_t r = (s > 184) ? (uint8_t)(((uint16_t)(s - 184) * 90) / 71) : 0;
        uint8_t g = (uint8_t)(35 + ((uint16_t)s * 155) / 255);
        uint8_t b = (uint8_t)(165 + ((uint16_t)s * 90) / 255);
        CRGB c(r, g, b);
        c.nscale8_video((uint8_t)(97 + ((uint16_t)s * 158) / 255));
        if (c == CRGB(0, 0, 0)) c = CRGB(1, 1, 1);
        return c;
    }

    int16_t depth100 = (int16_t)row * 100 - surf100;
    if (depth100 < -55) {
        return CRGB::Black; // Dark valley above wave crest -> sculpted 2D wave silhouette
    }
    if (depth100 < 55) {
        uint8_t crestFill = (uint8_t)min((int32_t)255, (int32_t)(((int32_t)(depth100 + 55) * 255L) / 110L));
        int16_t distPeak = abs(depth100);
        uint8_t crestPeak = (distPeak < 58) ? (uint8_t)(((int32_t)(58 - distPeak) * 255L) / 58L) : 0;
        int32_t highC = ((1380 - (int32_t)surf100) * 255L) / 140L;
        if (highC < 0) highC = 0;
        if (highC > 255) highC = 255;
        uint8_t foam = scale8(crestPeak, (uint8_t)(102 + ((uint16_t)highC * 153) / 255));
        CRGB c(
            (uint8_t)(15 + ((uint16_t)foam * 205) / 255),
            (uint8_t)min(255, 145 + ((uint16_t)crestPeak * 85) / 255 + ((uint16_t)foam * 25) / 255),
            255
        );
        c.nscale8_video((uint8_t)(97 + ((uint16_t)crestFill * 158) / 255));
        return c;
    }
    uint8_t deepT = (uint8_t)min((int32_t)255, (int32_t)(((int32_t)(depth100 - 55) * 255L) / 240L));
    CRGB c(0, (uint8_t)(125 - ((uint16_t)deepT * 95) / 255), (uint8_t)(250 - ((uint16_t)deepT * 95) / 255));
    c.nscale8_video((uint8_t)(224 - ((uint16_t)deepT * 96) / 255));
    return c;
}

bool renderCatalogEffect20to32(uint8_t effId, uint16_t bpm, uint32_t now, uint32_t originMs, int8_t dir) {
    if (effId < 20 || effId > 70) return false;

    uint32_t elapsed = now - originMs;
    uint32_t beatMs = 60000 / max((uint16_t)20, bpm);
    uint32_t swCycleMs = max((uint32_t)1200, beatMs * 4);
    uint16_t swP1000 = (uint16_t)(((elapsed % swCycleMs) * 1000UL) / swCycleMs);
    int activeCount = isCurrentFloatMatrix16x16() ? getMatrixActiveLedCount() : FRONT_LEDS;
    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    CRGB themeColor = FLEET_ROSTER_INFO[floatIdx].color;

    uint32_t triCycleMs = max((uint32_t)1800, beatMs * 6);
    uint32_t triStageMs = max((uint32_t)600, triCycleMs / 3);
    uint32_t triElapsed = elapsed % (triStageMs * 3);
    uint8_t triStage = (uint8_t)(triElapsed / triStageMs);
    uint32_t triStagePosMs = triElapsed % triStageMs;
    uint32_t triWipeMs = max((uint32_t)1, (uint32_t)((triStageMs * 78UL) / 100UL));
    uint16_t triWipePermille = (uint16_t)min((uint32_t)1000, (uint32_t)((triStagePosMs * 1000UL) / triWipeMs));

    uint32_t spotCycleMs = max((uint32_t)1200, beatMs * 8);
    uint32_t spotPhasePermille = ((elapsed % spotCycleMs) * 1000UL) / spotCycleMs;
    bool spotInPhaseA = (spotPhasePermille < 500);
    uint16_t spotSubPermille = spotInPhaseA ? (uint16_t)(spotPhasePermille * 2) : (uint16_t)((spotPhasePermille - 500) * 2);
    bool spotNearSwap = (spotPhasePermille < 25) || (spotPhasePermille >= 475 && spotPhasePermille < 525);
    uint8_t spotBreathScale = spotNearSwap ? 166 : (uint8_t)(71 + ((uint16_t)(255 - cos8((uint8_t)((spotSubPermille * 256UL) / 1000))) * 56) / 255);
    uint16_t spotWavePos255 = (uint16_t)((spotSubPermille * 255UL) / 1000);

    for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
        if (i >= activeCount) {
            leds[i] = CRGB::Black;
            continue;
        }
#if defined(COSTUME_AMBIENT_COLOR_MODE) && (COSTUME_AMBIENT_COLOR_MODE == 1)
        CRGB baseColor = themeColor;
#elif defined(COSTUME_AMBIENT_COLOR_MODE) && (COSTUME_AMBIENT_COLOR_MODE == 2)
        CRGB baseColor = CRGB(255, 210, 120);
#elif defined(COSTUME_AMBIENT_COLOR_MODE) && (COSTUME_AMBIENT_COLOR_MODE == 3) && defined(AMBIENT_CUSTOM_COLOR_RGB)
        CRGB baseColor = AMBIENT_CUSTOM_COLOR_RGB;
#elif defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
        CRGB baseColor = ARTWORK_PALETTE[i];
#elif defined(HAS_DEFAULT_FLOAT_PALETTES) && HAS_DEFAULT_FLOAT_PALETTES
        CRGB baseColor = (i < 256) ? DEFAULT_FLOAT_PALETTES[floatIdx][i] : themeColor;
#else
        CRGB baseColor = themeColor;
#endif
        int effIdx = (dir < 0) ? (activeCount - 1 - i) : i;
        uint16_t norm255 = (activeCount > 1) ? (uint16_t)((effIdx * 255) / (activeCount - 1)) : 128;

        if (effId == 20) { // dragon_sparkle
            CRGB c = blend(baseColor, CRGB(20, 255, 90), 128);
            if (catalogHash8((uint32_t)i * 13 + (elapsed / 90) * 29) < 13) c = CRGB(255, 255, 220);
            leds[i] = c;
        } else if (effId == 21) { // dim_glow
            baseColor.nscale8_video(56);
            leds[i] = baseColor;
        } else if (effId == 22) { // dual_chase
            uint32_t periodMs = max((uint32_t)800, beatMs * 2);
            uint8_t head1 = (uint8_t)(((uint64_t)(elapsed % periodMs) * 255) / periodMs);
            if (dir < 0) head1 = 255 - head1;
            uint8_t head2 = 255 - head1;
            uint8_t d1 = min((uint8_t)abs((int)norm255 - (int)head1), (uint8_t)(255 - abs((int)norm255 - (int)head1)));
            uint8_t d2 = min((uint8_t)abs((int)norm255 - (int)head2), (uint8_t)(255 - abs((int)norm255 - (int)head2)));
            uint8_t i1 = (d1 < 36) ? (uint8_t)(255 - d1 * 7) : 0;
            uint8_t i2 = (d2 < 36) ? (uint8_t)(255 - d2 * 7) : 0;
            uint16_t comb = min((uint16_t)255, (uint16_t)(i1 + i2));
            CRGB c = baseColor;
            c.nscale8_video((uint8_t)(25 + (comb * 230) / 255));
            if (i1 > 128 && i2 > 128) c += CRGB(140, 140, 140);
            leds[i] = c;
        } else if (effId == 23) { // barber_pole
            uint32_t periodMs = max((uint32_t)400, beatMs * 2);
            uint8_t shift = (uint8_t)(((uint64_t)(elapsed % periodMs) * 255) / periodMs);
            uint8_t band = (uint8_t)((norm255 * 4) - (dir >= 0 ? shift : -shift));
            leds[i] = (band < 128) ? baseColor : CRGB(255, 235, 190);
        } else if (effId == 24) { // curtain_wipe
            uint32_t cycleMs = beatMs * 4;
            uint32_t pMs = elapsed % cycleMs;
            uint8_t reveal = (pMs < cycleMs / 2)
                ? (uint8_t)((pMs * 255) / (cycleMs / 2))
                : (uint8_t)(((cycleMs - pMs) * 255) / (cycleMs / 2));
            uint8_t distCenter = (uint8_t)(abs((int)norm255 - 128) * 2);
            bool lit = (dir >= 0) ? (distCenter <= reveal) : (distCenter >= (255 - reveal));
            if (lit) {
                leds[i] = baseColor;
            } else {
                baseColor.nscale8_video(18);
                leds[i] = baseColor;
            }
        } else if (effId == 25) { // random_dissolve
            uint32_t cycleMs = beatMs * 4;
            uint32_t pMs = elapsed % cycleMs;
            uint8_t thresh = catalogHash8((uint32_t)i + 1);
            uint8_t gate = (pMs < cycleMs / 2)
                ? (uint8_t)((pMs * 255) / (cycleMs / 2))
                : (uint8_t)(((cycleMs - pMs) * 255) / (cycleMs / 2));
            if (thresh <= gate) {
                leds[i] = baseColor;
            } else {
                baseColor.nscale8_video(16);
                leds[i] = baseColor;
            }
        } else if (effId == 26) { // lightning_bug
            uint32_t cycleMs = max((uint32_t)1200, beatMs * 3);
            uint8_t offset = catalogHash8((uint32_t)i + 17);
            uint32_t phaseMs = (elapsed + ((uint32_t)offset * cycleMs) / 255) % cycleMs;
            uint8_t tau = (uint8_t)((phaseMs * 255) / cycleMs);
            uint8_t glow = 16;
            if (tau < 26) glow = 16 + (uint8_t)((tau * 239) / 26);
            else if (tau < 153) glow = 16 + (uint8_t)(239 - ((tau - 26) * 239) / 127);
            CRGB c = blend(baseColor, CRGB(190, 255, 45), 153);
            c.nscale8_video(glow);
            leds[i] = c;
        } else if (effId == 27) { // paparazzi
            uint32_t sliceMs = max((uint32_t)60, beatMs / 4);
            uint32_t slice = elapsed / sliceMs;
            if (catalogHash8((uint32_t)i * 31 + slice * 17) < 17) {
                leds[i] = CRGB(255, 250, 230);
            } else {
                baseColor.nscale8_video(30);
                leds[i] = baseColor;
            }
        } else if (effId == 28) { // double_blink
            uint32_t cycleMs = beatMs * 2;
            uint8_t p = (uint8_t)(((elapsed % cycleMs) * 255) / cycleMs);
            bool on = (p < 36) || (p >= 61 && p < 97);
            if (!on) baseColor.nscale8_video(20);
            leds[i] = baseColor;
        } else if (effId == 29) { // heartbeat
            uint8_t p = (uint8_t)(((elapsed % beatMs) * 255) / beatMs);
            uint8_t pulse = 30;
            if (p >= 15 && p < 55) pulse = 255 - abs((int)p - 35) * 11;
            else if (p >= 65 && p < 100) pulse = 200 - abs((int)p - 82) * 9;
            baseColor.nscale8_video(pulse);
            leds[i] = baseColor;
        } else if (effId == 30) { // two_tone_fade
            uint8_t blendAmt = beatsin8(max((uint8_t)10, (uint8_t)(bpm / 2)), 0, 255);
            leds[i] = blend(baseColor, themeColor, blendAmt);
        } else if (effId == 31) { // confetti
            uint32_t sliceMs = max((uint32_t)120, (beatMs * 3) / 5);
            uint32_t slice = elapsed / sliceMs;
            if (catalogHash8((uint32_t)i * 19 + slice * 37) < 56) {
                uint8_t hue = catalogHash8((uint32_t)i * 7 + slice * 53);
                leds[i] = CHSV(hue, 240, 255);
            } else {
                baseColor.nscale8_video(36);
                leds[i] = baseColor;
            }
        } else if (effId == 32) { // cinderella_twinkle
            uint8_t phase = catalogHash8((uint32_t)i + 99);
            uint8_t tw = sin8((uint8_t)((elapsed * bpm) / 300) + phase);
            tw = scale8(tw, tw);
            CRGB accent = (i % 3 == 0) ? CRGB(120, 220, 255) : ((i % 3 == 1) ? CRGB(240, 248, 255) : CRGB(255, 215, 110));
            CRGB c = blend(baseColor, accent, tw);
            c.nscale8_video(64 + scale8(tw, 191));
            leds[i] = c;
        } else if (effId == 33) { // triplet_chase (3-bulb float color blocks chasing continuously)
            int32_t shift = (int32_t)((elapsed * 3) / max((uint32_t)200, beatMs)) * (dir >= 0 ? 1 : -1);
            int pos = ((i - shift) % 9 + 9) % 9;
            uint8_t group = (uint8_t)(pos / 3);
            leds[i] = getFloatPaletteColor(myFloatNumber, group);
        } else if (effId == 34) { // spotlight_swap (4-beat fairy counter-motion / 4-beat panel showcase)
            CRGB c = baseColor;
            if (spotInPhaseA) {
                c.nscale8_video(spotBreathScale);
            } else {
                int16_t diff = abs((int16_t)norm255 - (int16_t)spotWavePos255);
                uint16_t d = (diff > 128) ? (uint16_t)(256 - diff) : (uint16_t)diff;
                uint16_t spot = (d < 72) ? (uint16_t)(((72 - d) * (72 - d) * 255UL) / (72UL * 72UL)) : 0;
                if (spot > 173 || spotNearSwap) {
                    c.r = qadd8(c.r, 70);
                    c.g = qadd8(c.g, 70);
                    c.b = qadd8(c.b, 70);
                }
                uint8_t scale = (uint8_t)(194 + ((spot * 61UL) / 255));
                c.nscale8_video(scale);
            }
            leds[i] = c;
        } else if (effId == 35) { // tri_color_wipe (Blue -> Red -> White progressive cascade)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint16_t posFront = getCostumePacedLoopPosition(physIdx);
            uint16_t posBack  = getCostumePacedLoopPosition(281 + physIdx);
            if (dir < 0) {
                posFront = (uint16_t)(999 - posFront);
                posBack  = (uint16_t)(999 - posBack);
            }
            leds[i] = evalTriColorWipePixel(posFront, triStage, triWipePermille);
            if (isCurrentFloatMatrix16x16() && i < 256) {
                customBackActive[i] = evalTriColorWipePixel(posBack, triStage, triWipePermille);
                useCustomBackActive = true;
            }
        } else if (effId == 36) { // flag_ripple (To Honor America: diagonal wave from eagle top-right down the flag)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint8_t phase = (uint8_t)(((elapsed * max((uint16_t)40, bpm)) / 1200UL) & 0xFF);
            uint8_t spatial = (uint8_t)((15 - col) * 12 + row * 10);
            uint8_t waveAngle = (dir >= 0) ? (uint8_t)(phase - spatial) : (uint8_t)(phase + spatial);
            uint8_t s8 = sin8(waveAngle);
            uint8_t intensity = (uint8_t)(112 + ((uint16_t)s8 * 143) / 255);
            CRGB c = baseColor;
            c.nscale8_video(intensity);
            if (s8 > 220) {
                uint8_t sheen = (uint8_t)(((uint16_t)(s8 - 220) * 65) / 35);
                c.r = qadd8(c.r, sheen);
                c.g = qadd8(c.g, sheen);
                c.b = qadd8(c.b, sheen);
            }
            leds[i] = c;
        } else if (effId == 37) { // dragon_smoke (5.0s cycle: 0..42% rumbly yellow belly burn -> 42..94% nostril smoke plume -> 94..100% rest)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t cycleMs = 5000;
            uint32_t loopEl = elapsed % 90000UL;
            uint16_t p1000 = (uint16_t)(((loopEl % cycleMs) * 1000UL) / cycleMs);
            bool smokeActive = (p1000 >= 380 && p1000 <= 880);
            uint16_t smokeP1000 = smokeActive ? (uint16_t)(((uint32_t)(p1000 - 380) * 1000UL) / 500UL) : 0;

            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t winCount = 51;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
                winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
                isWindowed = (i < winCount);
            }

            if (isWindowed && row <= 4 && col >= 10) {
                uint8_t smokeAmt = 0;
                if (smokeActive) {
                    uint16_t rise1000 = (uint16_t)min<uint32_t>(1000, (uint32_t)smokeP1000 * 1000UL / 380UL);

                    int16_t waveR10 = 42 - (int16_t)((47L * rise1000) / 1000);
                    int16_t r10 = (int16_t)row * 10;
                    int16_t dr = (r10 >= waveR10) ? (r10 - waveR10) : (waveR10 - r10);
                    int32_t band10 = 16 + (int32_t)rise1000 * 21 / 1000;
                    int32_t dr2 = (int32_t)dr * dr;
                    int32_t band2 = band10 * band10 * 2;
                    uint8_t rowEnv = (dr2 < band2)
                        ? (uint8_t)max((int32_t)0, (int32_t)(255 - (dr2 * 255L) / band2))
                        : 0;

                    int16_t swayC10 = 126 + ((int16_t)sin8((uint8_t)(rise1000 / 8)) - 128) / 36;
                    int16_t dc = (int16_t)col * 10 - swayC10;
                    int32_t colBand = 36 + (int32_t)rise1000 * 26 / 1000;
                    int32_t dc2 = (int32_t)dc * dc;
                    int32_t colBand2 = colBand * colBand * 2;
                    uint8_t colEnv = (dc2 < colBand2)
                        ? (uint8_t)max((int32_t)0, (int32_t)(255 - (dc2 * 255L) / colBand2))
                        : 0;

                    uint8_t topFactor = (row <= 3) ? (uint8_t)(((3 - row) * 255) / 3) : 0;
                    uint8_t gentleWave = sin8((uint8_t)(row * 36 + col * 28 - (loopEl / 45)));
                    uint8_t topDim = scale8(topFactor, (uint8_t)(255 - gentleWave)) * 22 / 100;
                    uint8_t wisp = (uint8_t)(255 - topDim);

                    uint8_t fadeIn = (smokeP1000 < 80) ? (uint8_t)((smokeP1000 * 255UL) / 80) : 255;
                    uint8_t fadeOut = 255;
                    if (smokeP1000 > 650) {
                        uint16_t fU = (uint16_t)(((uint32_t)(1000 - smokeP1000) * 255UL) / 350UL);
                        fadeOut = (uint8_t)fU;
                    }
                    uint8_t env = scale8(scale8(fadeIn, fadeOut), scale8(rowEnv, colEnv));
                    smokeAmt = qadd8(env, scale8(env, wisp) / 2);
                    if (smokeAmt < 12) smokeAmt = 0;
                }
                uint8_t coolMix = (uint8_t)(255 - smokeAmt);
                CRGB s = CRGB((uint8_t)(255 - scale8(coolMix, 30)), (uint8_t)(255 - scale8(coolMix, 12)), 255);
                s.nscale8_video(smokeAmt);
                leds[i] = s;
            } else if (baseColor.r > 180 && baseColor.g > 150 && baseColor.b < 80 && row >= 5 && row <= 14 && col >= 7 && col <= 12) {
                // Yellow belly: "rumbly in his tumbly" burn & brighten before smoke erupts
                uint16_t heat1000 = 0;
                if (p1000 < 380) {
                    heat1000 = (uint16_t)min<uint32_t>(1000, (uint32_t)p1000 * 1000UL / 320UL);
                } else if (p1000 < 680) {
                    heat1000 = (uint16_t)(1000UL - ((uint32_t)(p1000 - 380) * 1000UL) / 300UL);
                }
                if (heat1000 > 20) {
                    uint8_t rWave = sin8((uint8_t)(row * 38 - (elapsed / 4) + col * 28));
                    uint8_t eHash = catalogHash8((uint32_t)row * 29UL + (uint32_t)col * 43UL + (elapsed / 65UL) * 17UL);
                    uint16_t rumble255 = (uint16_t)((184 + (rWave * 71) / 255) * (209 + (eHash * 46) / 255)) / 255;
                    uint8_t burnAmt = (uint8_t)min<uint32_t>(255, (uint32_t)heat1000 * rumble255 / 1000UL);
                    uint8_t coreHot = (burnAmt > 191) ? (uint8_t)(((uint16_t)(burnAmt - 191) * 255U) / 64U) : 0;
                    uint8_t bg = (uint8_t)min(255, max(0, 254 - (burnAmt * 95) / 255 + (coreHot * 70) / 255));
                    uint8_t bb = (uint8_t)((coreHot * 85) / 255);
                    CRGB bc(255, bg, bb);
                    uint8_t bScale = (uint8_t)(120 + (burnAmt * 135) / 255);
                    bc.nscale8_video(bScale);
                    leds[i] = bc;
                } else {
                    CRGB c = baseColor;
                    c.nscale8_video(120);
                    leds[i] = c;
                }
            } else {
                CRGB c = baseColor;
                c.nscale8_video(120); // ~47% dimmed dragon body so green/magenta silhouette stays clear
                leds[i] = c;
            }
        } else if (effId == 38) { // drum_spin (Title Drum: clockwise drum circle marquee chase ONLY + very bright drum text backlight)
            matrixBacklightScaleOverride = 255; // Drive drum text golden-yellow backlighting at 100% full power!
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t revMs = max((uint32_t)800, beatMs * 3);
            uint16_t rawP = (uint16_t)(((elapsed % revMs) * 1000UL) / revMs);
            uint16_t rotP = (dir >= 0) ? rawP : (uint16_t)(999 - rawP);

            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t winCount = 38;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
                winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
                isWindowed = (i < winCount);
            }

            if (isCurrentFloatMatrix16x16() && !isWindowed) {
                float dr = (float)row - 8.5f;
                float dc = (float)col - 8.0f;
                bool inDrum = ((dr * dr + dc * dc) <= 18.5f);
                if (inDrum) {
                    // Really bright golden-yellow backlighting behind the Main Street Electrical Parade drum text
                    leds[i] = CRGB(255, 200, 12);
                } else {
                    // Rest of car backlighting stays balanced (~30% of full)
                    CRGB bg = CRGB(255, 195, 16);
                    bg.nscale8_video(76);
                    leds[i] = bg;
                }
            } else {
                static const uint8_t DRUM_R[12] = {5, 5, 6, 7, 9, 11, 12, 12, 11, 9, 7, 6};
                static const uint8_t DRUM_C[12] = {7, 9, 11, 12, 12, 11, 9, 7, 5, 4, 4, 5};

                int8_t drumIdx = -1;
                for (uint8_t k = 0; k < 12; k++) {
                    if (DRUM_R[k] == row && DRUM_C[k] == col) { drumIdx = (int8_t)k; break; }
                }

                if (drumIdx >= 0) {
                    // Single clockwise-rotating bright arc spanning ~1/3 of the 12-window drum circle (~4 windows lit)
                    uint16_t head12 = (uint16_t)(((uint32_t)rotP * 1200UL) / 1000UL); // 0..1199
                    uint16_t pos12 = (uint16_t)drumIdx * 100;
                    uint16_t d = (head12 >= pos12) ? (head12 - pos12) : (1200 + head12 - pos12);
                    uint8_t chaseAmt = 0;
                    if (d > 1170) {
                        chaseAmt = (uint8_t)(((uint32_t)(d - 1170) * 255UL) / 30UL);
                    } else if (d < 280) {
                        chaseAmt = 255;
                    } else if (d < 420) {
                        uint8_t lin = (uint8_t)(((uint32_t)(420 - d) * 255UL) / 140UL);
                        chaseAmt = scale8(lin, lin);
                    }
                    uint8_t bri = (uint8_t)(16 + scale8(chaseAmt, 239));
                    uint8_t hot = (chaseAmt > 140) ? (uint8_t)(((uint16_t)(chaseAmt - 140) * 255) / 115) : 0;
                    CRGB c = CRGB(255, (uint8_t)(192 + scale8(hot, 18)), (uint8_t)(10 + scale8(hot, 18)));
                    c.nscale8_video(bri);
                    leds[i] = c;
                } else {
                    CRGB c = baseColor;
                    c.nscale8_video(96); // Steady dimmed car/tire accents while drum marquee chases
                    leds[i] = c;
                }
            }
        } else if (effId >= 39 && effId <= 44) { // Synced full-costume directional wipes (True 3D Anatomical: Wearer's Left -> Wearer's Right)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint8_t anatColFront = (uint8_t)(15 - col); // Front panel: col=15 is Wearer's Left (0), col=0 is Wearer's Right (15)
            uint8_t pxFront = (uint8_t)(61 + ((uint16_t)anatColFront * 133 + 7) / 15);
            uint8_t py = (uint8_t)(37 + ((uint16_t)row * 175 + 7) / 15);
            uint16_t uFront = evalSyncedWipeCoord1000(effId, pxFront, py, dir);
            leds[i] = evalSyncedWipePixel(baseColor, uFront, swP1000, false);
            if ((effId == 41 || effId == 42 || effId == 43) && isCurrentFloatMatrix16x16() && i < 256) {
                // Back panel: col=0 is Wearer's Left, col=15 is Wearer's Right (exact 3D torso alignment with Front & Back strands)
                uint8_t pxBack = (uint8_t)(61 + ((uint16_t)col * 133 + 7) / 15);
                uint16_t uBack = evalSyncedWipeCoord1000(effId, pxBack, py, dir);
                customBackActive[i] = evalSyncedWipePixel(baseColor, uBack, swP1000, false);
                useCustomBackActive = true;
            }
        } else if (effId == 45) { // train_smoke (3-Act Casey Jr.: 3 red boiler pulsations -> white steam shooting up smokestack -> 14-window cloud)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t cycleMs = max((uint32_t)3200, beatMs * 8);
            uint16_t p1000 = (uint16_t)(((elapsed % cycleMs) * 1000UL) / cycleMs);

            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t winCount = 50;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
                winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
                isWindowed = (i < winCount);
            }

            // ACT 1: Sculpted Rounded Red Boiler (excludes cab corner (8,6), cowcatcher (13,10..11), & gold/yellow corners)
            bool inBoiler = (
                (row == 8  && col >= 7 && col <= 10) ||
                (row >= 9  && row <= 11 && col >= 6 && col <= 10) ||
                (row == 12 && col >= 7 && col <= 10) ||
                (row == 13 && col >= 7 && col <= 9)
            );
            if (inBoiler) {
                if (p1000 < 440) {
                    uint8_t boilerPulse = 0;
                    if (p1000 < 420) {
                        uint8_t pulseIdx = (uint8_t)(p1000 / 140);
                        uint16_t sub140 = p1000 - pulseIdx * 140;
                        uint8_t bell = sin8((uint8_t)((sub140 * 128UL) / 140UL));
                        uint8_t str = (uint8_t)(184 + pulseIdx * 35); // 184 -> 219 -> 254
                        boilerPulse = scale8(bell, str);
                    }
                    uint8_t hotG = (boilerPulse > 192) ? (uint8_t)(((uint16_t)(boilerPulse - 192) * 45) / 63) : 0;
                    CRGB bc(255, hotG, 0);
                    bc.nscale8_video((uint8_t)(56 + ((uint16_t)boilerPulse * 199) / 255));
                    leds[i] = bc;
                } else {
                    CRGB c = baseColor;
                    c.nscale8_video(112);
                    leds[i] = c;
                }
            } else if (isWindowed && row <= 1 && col >= 6) {
                // ACT 3: Upper 14 Smoke Windows (Row 0 col 6..15 + Row 1 col 8,9,12,13)
                uint8_t smokeAmt = 0;
                if (p1000 >= 500 && p1000 <= 970) {
                    uint16_t cp1000 = (uint16_t)(((uint32_t)(p1000 - 500) * 1000UL) / 470UL);
                    uint32_t puffIdx = elapsed / cycleMs;
                    uint8_t puffHash = (uint8_t)((puffIdx * 79UL + 23UL) & 0xFF);
                    uint8_t speedScale = (uint8_t)(240 + (puffHash & 0x1F));
                    uint16_t rise1000 = (uint16_t)min((uint32_t)1000, (uint32_t)((((uint32_t)cp1000 * speedScale) >> 8) * 1000UL / 420));

                    int16_t waveR10 = 15 - (int16_t)((19L * rise1000) / 1000);
                    int16_t r10 = (int16_t)row * 10;
                    int16_t dr = (r10 >= waveR10) ? (r10 - waveR10) : (waveR10 - r10);
                    int32_t band10 = 9 + (int32_t)rise1000 * 12 / 1000;
                    int32_t dr2 = (int32_t)dr * dr;
                    int32_t band2 = band10 * band10 * 2;
                    uint8_t rowEnv = (dr2 < band2)
                        ? (uint8_t)max((int32_t)0, (int32_t)(255 - (dr2 * 255L) / band2))
                        : 0;

                    int16_t swayC10 = 106 + (int16_t)((4L * rise1000) / 1000)
                        + (((int16_t)(puffHash & 0x0F) - 8) * (int16_t)rise1000) / 1000
                        + ((int16_t)sin8((uint8_t)(rise1000 / 8 + puffIdx * 41)) - 128) / 36;
                    int16_t dc = (int16_t)col * 10 - swayC10;
                    int32_t colBand = 20 + (int32_t)rise1000 * 48 / 1000;
                    int32_t dc2 = (int32_t)dc * dc;
                    int32_t colBand2 = colBand * colBand * 2;
                    uint8_t colEnv = (dc2 < colBand2)
                        ? (uint8_t)max((int32_t)0, (int32_t)(255 - (dc2 * 255L) / colBand2))
                        : 0;

                    uint8_t trailEnv = 0;
                    if (row == 0 && cp1000 >= 120 && cp1000 <= 880) {
                        int16_t tdc = (int16_t)col * 10 - (107 + (int16_t)((3L * rise1000) / 1000));
                        int32_t tBand = 32 + (int32_t)rise1000 * 44 / 1000;
                        int32_t tdc2 = (int32_t)tdc * tdc;
                        int32_t tBand2 = tBand * tBand * 2;
                        if (tdc2 < tBand2) {
                            trailEnv = (uint8_t)(((255 - (tdc2 * 255L) / tBand2) * 235L) / 255L);
                        }
                    }

                    uint8_t gentleWave = sin8((uint8_t)(row * 40 + col * 28 - (elapsed / 40) + puffIdx * 53));
                    uint8_t cellVar = (uint8_t)(218 + (((row * 23 + col * 41 + puffIdx * 59) * 109) & 0x24));
                    uint8_t topDim = (row == 0) ? (uint8_t)(((uint16_t)(255 - gentleWave) * 24) / 100) : 0;
                    uint8_t wisp = scale8((uint8_t)(255 - topDim), cellVar);

                    uint8_t fadeIn = (cp1000 < 80) ? (uint8_t)((cp1000 * 255UL) / 80) : 255;
                    uint8_t lifeSq = (uint8_t)((uint32_t)cp1000 * cp1000 / 3921);
                    uint8_t fadeOut = (uint8_t)(255 - lifeSq);
                    uint8_t spatial = max(scale8(rowEnv, colEnv), trailEnv);
                    uint8_t env = scale8(scale8(fadeIn, fadeOut), spatial);
                    smokeAmt = qadd8(scale8(env, wisp), scale8(env, wisp) / 3);
                    if (smokeAmt < 12) smokeAmt = 0;
                }
                uint8_t coolMix = (uint8_t)(255 - smokeAmt);
                CRGB s = CRGB((uint8_t)(255 - scale8(coolMix, 30)), (uint8_t)(255 - scale8(coolMix, 12)), 255);
                s.nscale8_video(smokeAmt);
                leds[i] = s;
            } else if (row >= 1 && row <= 7 && col >= 9 && col <= 12) {
                // ACT 2: Rising White Steam Bolt shooting UP the smokestack neck & crown (windowed + backlit)
                uint8_t sAmt = 0;
                if (p1000 >= 400 && p1000 <= 640) {
                    uint16_t bolt1000 = (uint16_t)min((uint32_t)1000, (uint32_t)(((uint32_t)(p1000 - 400) * 1000UL) / 180UL));
                    int16_t boltR10 = 74 - (int16_t)((68L * bolt1000) / 1000);
                    int16_t dR = (int16_t)row * 10 - boltR10;
                    if (dR >= -11 && dR <= 24) {
                        int32_t denom = (dR < 0) ? 121L : 576L;
                        int32_t d2 = (int32_t)dR * dR;
                        sAmt = (d2 < denom) ? (uint8_t)(255 - (d2 * 255L) / denom) : 0;
                    }
                    if (p1000 > 560) {
                        uint8_t bf = (uint8_t)(((uint32_t)(640 - p1000) * 255UL) / 80UL);
                        sAmt = scale8(sAmt, bf);
                    }
                }
                if (sAmt > 20) {
                    leds[i] = blend(baseColor, CRGB(255, 255, 255), sAmt);
                } else {
                    CRGB c = baseColor;
                    c.nscale8_video(112);
                    leds[i] = c;
                }
            } else {
                CRGB c = baseColor;
                c.nscale8_video(112);
                leds[i] = c;
            }
        } else if (effId == 46) { // pirate_waves (Pirate Ship Rolling Ocean Waves: steady ship over 2-row rolling blue ocean)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);

            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t winCount = 80;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
                winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
                isWindowed = (i < winCount);
            }

            bool isOceanCell = isWindowed && isPirateShipOceanWindow(row, col);
            CRGB wavePixel = isOceanCell ? evalPirateOceanWavePixel(elapsed, bpm, dir, row, col, false) : CRGB::Black;
            uint32_t loopEl46 = elapsed % 90000UL;
            float oceanFade46 = 1.0f;
            if (loopEl46 >= 15000UL && loopEl46 < 16500UL) {
                float u = (float)(loopEl46 - 15000UL) / 1500.0f;
                oceanFade46 = 0.5f - 0.5f * cosf(3.14159265f * u);
            } else if (loopEl46 >= 78000UL && loopEl46 < 79500UL) {
                float u = (float)(loopEl46 - 78000UL) / 1500.0f;
                oceanFade46 = 0.5f - 0.5f * cosf(3.14159265f * u);
            } else if (loopEl46 >= 88500UL) {
                float u = (float)(loopEl46 - 88500UL) / 1500.0f;
                oceanFade46 = 0.5f + 0.5f * cosf(3.14159265f * u);
            }
            bool hullExposedAboveWave = (row == 13 && col >= 3 && col <= 13 && (wavePixel == CRGB(0, 0, 0)));
            if (hullExposedAboveWave) {
                // Keep bottom hull line brightly lit in Emerald Green until a blue wave crashes over it!
                CRGB hullG = CRGB(0, 215, 45);
                hullG.nscale8_video(220);
                leds[i] = hullG;
            } else if (isOceanCell) {
                if (row == 13 && col >= 3 && col <= 13 && oceanFade46 < 0.999f) {
                    CRGB hullG = CRGB(0, 215, 45);
                    hullG.nscale8_video(220);
                    leds[i] = blend(hullG, wavePixel, (uint8_t)(oceanFade46 * 255.0f));
                } else {
                    wavePixel.nscale8_video((uint8_t)(oceanFade46 * 255.0f));
                    leds[i] = wavePixel;
                }
            } else if (!isWindowed) {
                // Boosted backlit ship silhouette (95% HW duty cycle via matrixBacklightScaleOverride) so the ship reads clearly in backlit mode
                matrixBacklightScaleOverride = 242;
                uint8_t bobAngle = (uint8_t)(((elapsed * max((uint16_t)20, bpm) * 4UL) / 600000UL + col * 6) & 0xFF);
                uint8_t shipBri = (uint8_t)(240 + ((uint16_t)sin8(bobAngle) * 15) / 255);
                CRGB c = baseColor;
                c.nscale8_video(shipBri);
                leds[i] = c;
            } else {
                // Non-ocean ship windowed LEDs: very dim lantern pinpoints (~6.5% HW after 128-scale) with gold low-PWM compensation
                uint8_t bobAngle = (uint8_t)(((elapsed * max((uint16_t)20, bpm) * 4UL) / 600000UL + col * 6) & 0xFF);
                uint8_t shipWinBri = (uint8_t)(30 + ((uint16_t)sin8(bobAngle) * 6) / 255);
                CRGB c = baseColor;
                applyPirateShipDimmedWindow(c, shipWinBri);
                leds[i] = c;
            }
        } else if (effId == 47) { // turtle_flash (Vintage 1972 MSEP incandescent toggle: ALL Blue <-> ALL Green shell LEDs)
            uint32_t cycleMs = max((uint32_t)1200, beatMs * 4);
            uint32_t halfMs = cycleMs / 2;
            uint32_t tInCycle = elapsed % cycleMs;
            uint32_t rampMs = min((uint32_t)160, halfMs / 4);
            bool bluePhaseActive = (dir >= 0) ? (tInCycle < halfMs) : (tInCycle >= halfMs);
            uint32_t localHalfMs = (tInCycle < halfMs) ? tInCycle : (tInCycle - halfMs);

            uint8_t activeEnv = 255;
            if (rampMs > 0) {
                if (localHalfMs < rampMs) {
                    uint8_t u = (uint8_t)((localHalfMs * 128UL) / rampMs);
                    activeEnv = (uint8_t)(255 - cos8(u));
                } else if (localHalfMs > (halfMs - rampMs)) {
                    uint8_t u = (uint8_t)(((halfMs - localHalfMs) * 128UL) / rampMs);
                    activeEnv = (uint8_t)(255 - cos8(u));
                }
            }
            uint8_t activeBri = (uint8_t)(33 + scale8(activeEnv, 222)); // 13% ember floor -> 100% peak
            uint8_t blueBri = bluePhaseActive ? activeBri : 33;
            uint8_t greenBri = bluePhaseActive ? 33 : activeBri;

            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            CRGB c = baseColor;
            if (isBlueLed) {
                c.nscale8_video(blueBri);
            } else if (isGreenLed) {
                c.nscale8_video(greenBri);
            } else {
                uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
                uint8_t row = physIdx / 16;
                uint8_t col = isCurrentFloatMatrix16x16()
                    ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                    : 8;
                bool isRedAccent = (baseColor.r > 150 && baseColor.g < 100 && baseColor.b < 100);
                uint32_t winkPhase = elapsed % 6000UL;
                if (isRedAccent && row <= 7 && col <= 4 && winkPhase > 250 && winkPhase < 430) {
                    c.nscale8_video(46);
                } else {
                    float swim = 0.88f + 0.12f * sinf((float)elapsed * 0.004f + (float)col * 0.45f + (float)row * 0.25f);
                    c.nscale8_video((uint8_t)(255.0f * swim));
                }
            }
            leds[i] = c;
        } else if (effId == 48) { // turtle_spin (Optical Shell Conveyor Wave + Counter-Rotating 3-Bulb Fairy Whirlpool Bars)
            uint32_t spinMs = max((uint32_t)900, (uint32_t)((beatMs * 24UL) / 10UL));
            float rawP = (float)(elapsed % spinMs) / (float)spinMs;
            float spinP = (dir >= 0) ? rawP : (1.0f - rawP);

            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            if (!isBlueLed && !isGreenLed) {
                CRGB c = baseColor;
                c.nscale8_video(245);
                leds[i] = c;
            } else {
                uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
                uint8_t row = physIdx / 16;
                uint8_t col = isCurrentFloatMatrix16x16()
                    ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                    : (uint8_t)(((uint16_t)i * 15) / max(1, activeCount - 1));
                float colNorm = fmodf(((float)col - 6.0f) / 10.0f + 10.0f, 1.0f);
                float waveCos = 0.5f + 0.5f * cosf(6.2831853f * (colNorm - spinP));
                float crest = powf(waveCos, 1.8f);
                float spec = (crest > 0.70f) ? ((crest - 0.70f) / 0.30f) : 0.0f;
                float inten = 0.24f + 0.76f * crest;
                uint8_t rr = (uint8_t)min(255.0f, (baseColor.r + (210.0f - baseColor.r) * spec * 0.45f) * inten);
                uint8_t gg = (uint8_t)min(255.0f, (baseColor.g + (255.0f - baseColor.g) * spec * 0.35f) * inten);
                uint8_t bb = (uint8_t)min(255.0f, (baseColor.b + (245.0f - baseColor.b) * spec * 0.40f) * inten);
                leds[i] = CRGB(rr, gg, bb);
            }
        } else if (effId == 49) { // snail_flash (Vintage 1972 MSEP Blue <-> Green toggle + twinkling yellow antennae)
            uint32_t cycleMs = max((uint32_t)1200, (uint32_t)(beatMs * 4UL));
            uint32_t halfMs = cycleMs / 2;
            uint32_t tInCycle = elapsed % cycleMs;
            uint32_t rampMs = min((uint32_t)160, (uint32_t)(halfMs / 4));
            bool bluePhaseActive = (dir >= 0) ? (tInCycle < halfMs) : (tInCycle >= halfMs);
            uint32_t localHalfMs = (tInCycle < halfMs) ? tInCycle : (tInCycle - halfMs);
            uint8_t activeEnv = 255;
            if (rampMs > 0) {
                if (localHalfMs < rampMs) {
                    activeEnv = (uint8_t)(255 - cos8((uint8_t)((localHalfMs * 128UL) / rampMs)));
                } else if (localHalfMs > (halfMs - rampMs)) {
                    activeEnv = (uint8_t)(255 - cos8((uint8_t)(((halfMs - localHalfMs) * 128UL) / rampMs)));
                }
            }
            uint8_t activeBri = (uint8_t)(33 + scale8(activeEnv, 222));
            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            bool isYellowLed = (baseColor.r > 180 && baseColor.g > 150 && baseColor.b < 110);
            CRGB c = baseColor;
            if (isBlueLed) {
                c.nscale8_video(bluePhaseActive ? activeBri : 33);
            } else if (isGreenLed) {
                c.nscale8_video(bluePhaseActive ? 33 : activeBri);
            } else if (isYellowLed && isCurrentFloatMatrix16x16()) {
                uint8_t physIdx = getMatrixPhysicalIndex(i);
                uint8_t row = physIdx / 16;
                uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
                if (row <= 3 && col <= 4) {
                    uint32_t antMs = max((uint32_t)300, (uint32_t)((beatMs * 12UL) / 10UL));
                    uint8_t antAng = (uint8_t)(((elapsed % antMs) * 255UL) / antMs + (col <= 2 ? 0 : 128));
                    uint8_t antBri = (uint8_t)(122 + scale8(sin8(antAng), 133));
                    c.nscale8_video(antBri);
                } else {
                    c.nscale8_video((uint8_t)(240 + scale8(sin8((uint8_t)((elapsed / 120) + i * 19)), 15)));
                }
            } else {
                c.nscale8_video((uint8_t)(240 + scale8(sin8((uint8_t)((elapsed / 120) + i * 19)), 15)));
            }
            leds[i] = c;
        } else if (effId == 50) { // snail_spiral (Version A: True 2D Archimedean Spiral in Artwork Colors)
            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            if (!isBlueLed && !isGreenLed) {
                CRGB c = baseColor;
                c.nscale8_video(240);
                leds[i] = c;
            } else {
                uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
                uint8_t row = physIdx / 16;
                uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
                float dr = (float)row - 7.0f;
                float dc = (float)col - 10.2f;
                float rad = sqrtf(dr * dr + dc * dc);
                float theta = atan2f(dr, dc);
                uint32_t spinMs = max((uint32_t)750, (uint32_t)((beatMs * 22UL) / 10UL));
                float rawP = (float)(elapsed % spinMs) / (float)spinMs;
                float spinP = (dir >= 0) ? rawP : (1.0f - rawP);
                float sp = theta - rad * 0.72f - spinP * 6.2831853f;
                float w = 0.5f + 0.5f * cosf(sp);
                float crest = w * w;
                float spec = (crest > 0.72f) ? ((crest - 0.72f) / 0.28f) : 0.0f;
                float inten = 0.18f + 0.82f * crest;
                uint8_t rr = (uint8_t)min(255.0f, (baseColor.r + (225.0f - baseColor.r) * spec * 0.45f) * inten);
                uint8_t gg = (uint8_t)min(255.0f, (baseColor.g + (255.0f - baseColor.g) * spec * 0.35f) * inten);
                uint8_t bb = (uint8_t)min(255.0f, (baseColor.b + (245.0f - baseColor.b) * spec * 0.40f) * inten);
                leds[i] = CRGB(rr, gg, bb);
            }
        } else if (effId == 51) { // snail_pinwheel (Version B: Rotating 4-Color MSEP Jewel Pinwheel)
            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            if (!isBlueLed && !isGreenLed) {
                CRGB c = baseColor;
                c.nscale8_video(240);
                leds[i] = c;
            } else {
                uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
                uint8_t row = physIdx / 16;
                uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
                float dr = (float)row - 7.0f;
                float dc = (float)col - 10.2f;
                float rad = sqrtf(dr * dr + dc * dc);
                float ang = fmodf(atan2f(dr, dc) / 6.2831853f + 2.0f, 1.0f);
                uint32_t spinMs = max((uint32_t)900, (uint32_t)((beatMs * 28UL) / 10UL));
                float rawP = (float)(elapsed % spinMs) / (float)spinMs;
                float spinP = (dir >= 0) ? rawP : (1.0f - rawP);
                float wheelPos = fmodf(ang - rad * 0.045f - spinP + 4.0f, 1.0f);
                float scaled = wheelPos * 4.0f;
                int cIdx = ((int)scaled) % 4;
                float frac = scaled - floorf(scaled);
                static const CRGB JEWELS[4] = {
                    CRGB(30, 125, 255),
                    CRGB(24, 242, 72),
                    CRGB(255, 32, 165),
                    CRGB(255, 208, 12)
                };
                CRGB c0 = JEWELS[cIdx];
                CRGB c1 = JEWELS[(cIdx + 1) % 4];
                float blend = (frac > 0.72f) ? ((frac - 0.72f) / 0.28f) : 0.0f;
                float peak = 0.74f + 0.26f * sinf(frac * 3.14159265f);
                uint8_t rr = (uint8_t)min(255.0f, (c0.r + (c1.r - c0.r) * blend) * peak);
                uint8_t gg = (uint8_t)min(255.0f, (c0.g + (c1.g - c0.g) * blend) * peak);
                uint8_t bb = (uint8_t)min(255.0f, (c0.b + (c1.b - c0.b) * blend) * peak);
                leds[i] = CRGB(rr, gg, bb);
            }
        } else if (effId == 52) { // snail_glide (Scooting Magenta Foot + Winking Antennae + Expanding Shell Ripples)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            bool isMagentaLed = (baseColor.r > 150 && baseColor.b > 110 && baseColor.g < 130);
            bool isYellowLed = (baseColor.r > 180 && baseColor.g > 150 && baseColor.b < 110);
            if (isCurrentFloatMatrix16x16() && isYellowLed && row <= 3 && col <= 4) {
                uint32_t winkMs = max((uint32_t)600, (uint32_t)((beatMs * 22UL) / 10UL));
                float wPhase = ((float)(elapsed % winkMs) / (float)winkMs) * 6.2831853f + (col <= 2 ? 0.0f : 3.14159265f);
                float wAmt = powf(0.5f + 0.5f * sinf(wPhase), 1.4f);
                float inten = 0.22f + 0.78f * wAmt;
                uint8_t rr = (uint8_t)min(255.0f, (baseColor.r + (255.0f - baseColor.r) * wAmt * 0.35f) * inten);
                uint8_t gg = (uint8_t)min(255.0f, (baseColor.g + (255.0f - baseColor.g) * wAmt * 0.25f) * inten);
                uint8_t bb = (uint8_t)min(255.0f, (baseColor.b + 90.0f * wAmt) * inten);
                leds[i] = CRGB(rr, gg, bb);
            } else if (isMagentaLed) {
                CRGB c = baseColor;
                if (!isCurrentFloatMatrix16x16() || row >= 9) {
                    uint32_t glideMs = max((uint32_t)900, (uint32_t)((beatMs * 26UL) / 10UL));
                    float gP = (float)(elapsed % glideMs) / (float)glideMs;
                    float wave = 0.5f + 0.5f * cosf(6.2831853f * (((float)col / 9.0f) - gP * (dir >= 0 ? 1.0f : -1.0f)));
                    float inten = 0.28f + 0.72f * powf(wave, 1.6f);
                    c.nscale8_video((uint8_t)(inten * 255.0f));
                } else {
                    c.nscale8_video(242);
                }
                leds[i] = c;
            } else if (isBlueLed || isGreenLed) {
                uint32_t tick = elapsed / 180UL;
                uint8_t h = catalogHash8((uint32_t)i * 73U + tick * 137U);
                CRGB c = baseColor;
                if (h > 246) {
                    c.r = qadd8(c.r, 130);
                    c.g = qadd8(c.g, 130);
                    c.b = qadd8(c.b, 130);
                    c.nscale8_video(250);
                } else {
                    c.nscale8_video(173); // Calm ~68% shell glow so gliding foot & winking antennae shine
                }
                leds[i] = c;
            } else {
                CRGB c = baseColor;
                c.nscale8_video(230);
                leds[i] = c;
            }
        } else if (effId == 53) { // snail_spiral_wipe (Center-Out Archimedean Spiral ON -> Hold -> Center-Out Spiral OFF)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            bool isYellowLed = (baseColor.r > 180 && baseColor.g > 150 && baseColor.b < 110);
            bool isShellLed = isBlueLed || isGreenLed || (isYellowLed && !(isCurrentFloatMatrix16x16() && row <= 3 && col <= 4));
            if (!isShellLed) {
                CRGB c = baseColor;
                c.nscale8_video(240);
                leds[i] = c;
            } else {
                float sNorm = (float)i / (float)max(1, activeCount - 1);
                if (isCurrentFloatMatrix16x16()) {
                    float dr = (float)row - 7.0f;
                    float dc = (float)col - 10.2f;
                    float rad = sqrtf(dr * dr + dc * dc);
                    float ang = fmodf(atan2f(dr, dc) / 6.2831853f + 2.0f, 1.0f);
                    if (dir < 0) ang = fmodf(1.0f - ang + 1.0f, 1.0f);
                    float k = floorf(rad / 2.0f - ang + 0.5f);
                    float s = max(0.0f, k + ang);
                    sNorm = min(1.0f, max(0.0f, s / 4.2f));
                }
                uint32_t cycleMs = max((uint32_t)2400, (uint32_t)(beatMs * 8UL));
                float p = (float)(elapsed % cycleMs) / (float)cycleMs;
                float inten = 0.0f;
                float spark = 0.0f;
                if (p < 0.44f) {
                    float head = p / 0.44f;
                    if (sNorm <= head) {
                        inten = 1.0f;
                        float dist = head - sNorm;
                        if (dist < 0.08f) spark = 1.0f - (dist / 0.08f);
                    } else if (sNorm < head + 0.04f) {
                        inten = 1.0f - (sNorm - head) / 0.04f;
                        spark = inten;
                    }
                } else if (p < 0.52f) {
                    inten = 1.0f;
                } else if (p < 0.96f) {
                    float head = (p - 0.52f) / 0.44f;
                    if (sNorm > head + 0.03f) {
                        inten = 1.0f;
                    } else if (sNorm >= head - 0.05f) {
                        inten = max(0.0f, (sNorm - (head - 0.05f)) / 0.08f);
                        spark = sinf(inten * 3.14159265f) * 0.7f;
                    }
                }
                if (inten <= 0.005f) {
                    leds[i] = CRGB(0, 0, 0);
                } else {
                    uint8_t rr = (uint8_t)min(255.0f, (baseColor.r + (245.0f - baseColor.r) * spark * 0.65f) * inten);
                    uint8_t gg = (uint8_t)min(255.0f, (baseColor.g + (255.0f - baseColor.g) * spark * 0.55f) * inten);
                    uint8_t bb = (uint8_t)min(255.0f, (baseColor.b + (245.0f - baseColor.b) * spark * 0.60f) * inten);
                    leds[i] = CRGB(rr, gg, bb);
                }
            }
        } else if (effId == 54) { // pirate_cannon (Twin Broadside Cannon Blasts + Water Reflections + Rising Billowing Smoke)
            uint32_t cycleMs = max((uint32_t)3600, (uint32_t)(beatMs * 10UL));
            float rawP = (float)(elapsed % cycleMs) / (float)cycleMs;
            float p = (dir >= 0) ? rawP : (1.0f - rawP);

            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);

            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t winCount = 94;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
                winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
                isWindowed = (i < winCount);
            }

            bool isOceanCell = isWindowed && isPirateShipOceanWindow(row, col);

            static const float CN_COLS[2] = { 8.5f, 11.5f };
            static const float CN_FIRE[2] = { 0.04f, 0.28f };
            float maxFlash = 0.0f;
            float maxFlashCore = 0.0f;
            float maxSmoke = 0.0f;
            float smokeWarmth = 0.0f;
            float waterGlow = 0.0f;

            for (int cIdx = 0; cIdx < 2; cIdx++) {
                float cnCol = CN_COLS[cIdx];
                float age = fmodf(p - CN_FIRE[cIdx] + 2.0f, 1.0f);
                if (age < 0.14f) {
                    float fT = age / 0.14f;
                    float burstRad = 1.2f + fT * 2.2f;
                    float dr = (float)row - 11.5f;
                    float dc = (float)col - cnCol;
                    float dist = sqrtf(dr * dr + dc * dc);
                    if (dist < burstRad + 0.8f) {
                        float spatial = max(0.0f, 1.0f - dist / (burstRad + 0.8f));
                        float env = (fT < 0.22f) ? (fT / 0.22f) : powf(1.0f - (fT - 0.22f) / 0.78f, 1.6f);
                        float flick = 0.85f + 0.15f * sinf((float)elapsed * 0.055f + (float)row * 2.1f + (float)col * 1.7f);
                        float amt = min(1.0f, spatial * env * flick * 1.35f);
                        if (amt > maxFlash) {
                            maxFlash = amt;
                            maxFlashCore = max(0.0f, 1.0f - dist / 1.8f) * max(0.0f, 1.0f - fT * 1.6f);
                        }
                    }
                    if (isOceanCell && row >= 13 && fabsf((float)col - cnCol) <= 3.5f) {
                        float wSpatial = max(0.0f, 1.0f - fabsf((float)col - cnCol) / 3.8f) * (row == 13 ? 1.0f : (row == 14 ? 0.65f : 0.35f));
                        float wg = wSpatial * powf(1.0f - fT, 1.4f);
                        if (wg > waterGlow) waterGlow = wg;
                    }
                }
                for (int k = 0; k < 3; k++) {
                    float pAge = age - (0.05f + (float)k * 0.065f);
                    if (pAge >= 0.0f && pAge < 0.44f) {
                        float u = pAge / 0.44f;
                        float puffRow = 11.2f - u * 9.2f;
                        float puffCol = cnCol + sinf(u * 4.5f + (float)k * 1.4f) * 0.8f + u * 0.9f;
                        float puffRad = 1.25f + u * 2.15f;
                        float dr = ((float)row - puffRow) * 0.92f;
                        float dc = (float)col - puffCol;
                        float dist = sqrtf(dr * dr + dc * dc);
                        if (dist < puffRad) {
                            float soft = powf(1.0f - dist / puffRad, 1.35f);
                            float fadeIn = min(1.0f, u / 0.12f);
                            float fadeOut = powf(max(0.0f, 1.0f - u), 1.25f);
                            float sm = soft * fadeIn * fadeOut * 1.25f;
                            if (sm > maxSmoke) {
                                maxSmoke = min(1.0f, sm);
                                smokeWarmth = max(0.0f, 1.0f - u * 2.8f);
                            }
                        }
                    }
                }
            }

            matrixBacklightScaleOverride = 220;
            if (maxFlash > 0.12f && !isOceanCell) {
                float inten = min(1.0f, 0.35f + 0.65f * maxFlash);
                uint8_t rr = (uint8_t)min(255.0f, 255.0f * inten);
                uint8_t gg = (uint8_t)min(255.0f, (28.0f + 135.0f * maxFlash + 95.0f * maxFlashCore) * inten);
                uint8_t bb = (uint8_t)min(255.0f, (140.0f * maxFlashCore) * inten);
                leds[i] = CRGB(rr, gg, bb);
            } else if (maxSmoke > 0.14f && !isOceanCell) {
                if (isWindowed) {
                    float coolMix = 1.0f - maxSmoke;
                    float inten = min(1.0f, 0.22f + 0.78f * maxSmoke);
                    uint8_t sr = (uint8_t)((230.0f - 68.0f * coolMix) * inten);
                    uint8_t sg = (uint8_t)((248.0f - 18.0f * coolMix) * inten);
                    uint8_t sb = (uint8_t)(255.0f * inten);
                    leds[i] = CRGB(sr, sg, sb);
                } else {
                    CRGB c = baseColor;
                    c.nscale8_video((uint8_t)(210.0f * (1.0f - 0.65f * maxSmoke)));
                    leds[i] = c;
                }
            } else if (isOceanCell) {
                float wavePhase = ((float)elapsed * (float)max((uint16_t)20, bpm) / 60000.0f) * 0.24f * (float)dir;
                float w1 = sinf(wavePhase * 6.2831853f + (float)col * 0.62f);
                float w2 = sinf(wavePhase * 4.2411501f - (float)col * 0.37f + 1.4f);
                float surfRow = 13.45f - (0.55f * w1 + 0.28f * w2);
                float depth = (float)row - surfRow;
                float oR = 0.0f, oG = 0.0f, oB = 0.0f, oInten = 0.0f;
                if (depth >= -0.30f && depth < 0.48f) {
                    float crestFill = max(0.0f, min(1.0f, (depth + 0.30f) / 0.78f));
                    float crestPeak = max(0.0f, 1.0f - fabsf(depth - 0.08f) / 0.45f);
                    oR = 12.0f + crestPeak * 48.0f;
                    oG = 115.0f + crestPeak * 95.0f;
                    oB = 255.0f;
                    oInten = 0.34f + 0.52f * crestFill;
                } else if (depth >= 0.48f) {
                    float deepT = max(0.0f, min(1.0f, (depth - 0.48f) / 2.0f));
                    oG = 108.0f - deepT * 52.0f;
                    oB = 240.0f - deepT * 55.0f;
                    oInten = 0.68f - deepT * 0.16f;
                }
                if (waterGlow > 0.02f && (oInten > 0.02f || row >= 13)) {
                    float shimmer = 0.80f + 0.20f * sinf((float)elapsed * 0.032f + (float)col * 1.9f + (float)row * 2.3f);
                    float wg = min(1.0f, waterGlow * shimmer * 1.35f);
                    float sb = (oInten > 0.02f) ? wg : (wg * 0.75f);
                    float inten = min(1.0f, max(oInten, 0.42f + 0.58f * sb));
                    uint8_t rr = (uint8_t)min(255.0f, (oR * (1.0f - sb) + 255.0f * sb) * inten);
                    uint8_t gg = (uint8_t)min(255.0f, (oG * (1.0f - sb) + (70.0f + 85.0f * wg) * sb) * inten);
                    uint8_t bb = (uint8_t)min(255.0f, (oB * (1.0f - sb * 0.90f)) * inten);
                    leds[i] = CRGB(rr, gg, bb);
                } else if (oInten <= 0.005f) {
                    leds[i] = CRGB(0, 0, 0);
                } else {
                    leds[i] = CRGB((uint8_t)(oR * oInten), (uint8_t)(oG * oInten), (uint8_t)(oB * oInten));
                }
            } else if (!isWindowed) {
                CRGB c = baseColor;
                c.nscale8_video(210);
                leds[i] = c;
            } else {
                CRGB c = baseColor;
                applyPirateShipDimmedWindow(c, 52);
                leds[i] = c;
            }
        } else if (effId == 55) { // bug_firefly_glow (Bioluminescent Red & Yellow Firefly Tail Pulse; Dim Body; Zero Green Leg!)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t cycleMs = max((uint32_t)1500, (uint32_t)((beatMs * 45UL) / 10UL));
            float p = (float)(elapsed % cycleMs) / (float)cycleMs;
            float tailPulse = 0.0f;
            if (p < 0.18f) tailPulse = powf(p / 0.18f, 0.75f);
            else if (p < 0.76f) tailPulse = powf(1.0f - (p - 0.18f) / 0.58f, 1.7f);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            bool isBlueLed  = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isTail = isCurrentFloatMatrix16x16()
                ? (!isGreenLed && !isBlueLed && row >= 5 && row <= 14 && (col <= 1 || (col == 2 && row <= 11)))
                : (i < activeCount / 4);
            if (isTail) {
                float hot = (tailPulse > 0.55f) ? ((tailPulse - 0.55f) / 0.45f) : 0.0f;
                float inten = 0.22f + 0.78f * tailPulse;
                uint8_t rr = (uint8_t)min(255.0f, (baseColor.r + (255.0f - baseColor.r) * hot * 0.70f) * inten);
                uint8_t gg = (uint8_t)min(255.0f, (baseColor.g + (245.0f - baseColor.g) * hot * 0.75f) * inten);
                uint8_t bb = (uint8_t)min(255.0f, (baseColor.b + 115.0f * hot) * inten);
                leds[i] = CRGB(rr, gg, bb);
            } else {
                // Keep the rest of the bug 100% STEADY (no flashing) at a dimmer ~45% level so the glowing tail stands out!
                // Compensate yellow body cells (R=180, G=255) so TypicalLEDStrip green attenuation keeps dim yellow true yellow.
                CRGB c = baseColor;
                if (myFloatNumber == 8) {
                c.nscale8_video(12); // Ultra-low-power ~5% midnight glow on Mickey's white/yellow/red cells
            } else if (c.r > 200 && c.g > 150 && c.b < 60) {
                    c.r = 180;
                    c.g = 255;
                }
                c.nscale8_video(115);
                leds[i] = c;
            }
        } else if (effId == 56) { // bug_propeller_flutter (Whirling Propeller + Buzzing Blue Wing)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            if (isCurrentFloatMatrix16x16() && row == 0 && col >= 6 && col <= 11) {
                uint32_t spinMs = max((uint32_t)260, (uint32_t)((beatMs * 75UL) / 100UL));
                float sP = (float)(elapsed % spinMs) / (float)spinMs;
                float bladePos = 6.0f + 5.0f * (0.5f + 0.5f * sinf(sP * 6.2831853f * (dir >= 0 ? 1.0f : -1.0f)));
                float glow = max(0.0f, 1.0f - fabsf((float)col - bladePos) / 1.8f);
                float inten = 0.20f + 0.80f * glow;
                leds[i] = CRGB((uint8_t)(255.0f * inten), (uint8_t)(min(255.0f, 205.0f + 50.0f * glow) * inten), (uint8_t)((15.0f + 175.0f * glow * glow) * inten));
            } else if ((baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120) && (!isCurrentFloatMatrix16x16() || (row <= 9 && col >= 1 && col <= 5))) {
                uint32_t flutterMs = max((uint32_t)320, (uint32_t)((beatMs * 9UL) / 10UL));
                float fP = (float)(elapsed % flutterMs) / (float)flutterMs;
                float ripple = 0.5f + 0.5f * sinf(((float)row * 0.85f - fP * 6.2831853f * (dir >= 0 ? 1.0f : -1.0f)) + (float)col * 0.35f);
                float glint = powf(ripple, 2.2f);
                float inten = 0.35f + 0.65f * ripple;
                uint8_t rr = (uint8_t)min(255.0f, (baseColor.r + (175.0f - baseColor.r) * glint * 0.55f) * inten);
                uint8_t gg = (uint8_t)min(255.0f, (baseColor.g + (245.0f - baseColor.g) * glint * 0.65f) * inten);
                uint8_t bb = (uint8_t)(255.0f * inten);
                leds[i] = CRGB(rr, gg, bb);
            } else {
                CRGB c = baseColor;
                c.nscale8_video(230);
                leds[i] = c;
            }
        } else if (effId == 57) { // bug_march (Alternating 4 Green Legs + Gleaming Red Smile)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t stepMs = max((uint32_t)340, (uint32_t)beatMs);
            uint32_t cycleMs = stepMs * 2UL;
            uint32_t tInCycle = elapsed % cycleMs;
            bool pairA = (dir >= 0) ? (tInCycle < stepMs) : (tInCycle >= stepMs);
            uint32_t localMs = (tInCycle < stepMs) ? tInCycle : (tInCycle - stepMs);
            uint32_t rampMs = min((uint32_t)90, (uint32_t)(stepMs / 4));
            float env = 1.0f;
            if (rampMs > 0) {
                if (localMs < rampMs) env = 0.5f - 0.5f * cosf(3.14159265f * ((float)localMs / (float)rampMs));
                else if (localMs > stepMs - rampMs) env = 0.5f - 0.5f * cosf(3.14159265f * ((float)(stepMs - localMs) / (float)rampMs));
            }
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            bool isRedLed = (baseColor.r > 180 && baseColor.g < 100 && baseColor.b < 100);
            if (isGreenLed && (!isCurrentFloatMatrix16x16() || row >= 11)) {
                bool isPairA = (col <= 3 || (col >= 9 && col <= 12));
                float legAmt = (isPairA == pairA) ? env : 0.0f;
                CRGB c = baseColor;
                c.nscale8_video((uint8_t)((0.20f + 0.80f * legAmt) * 255.0f));
                leds[i] = c;
            } else if (isCurrentFloatMatrix16x16() && isRedLed && row >= 8 && row <= 10 && col >= 11) {
                uint32_t gleamMs = max((uint32_t)1200, (uint32_t)(beatMs * 4UL));
                float gP = (float)(elapsed % gleamMs) / (float)gleamMs;
                float glint = max(0.0f, 1.0f - fabsf((float)col - (10.5f + gP * 6.5f)) / 1.4f);
                float inten = 0.85f + 0.15f * glint;
                leds[i] = CRGB((uint8_t)(255.0f * inten), (uint8_t)(min(255.0f, baseColor.g + 200.0f * glint * glint) * inten), (uint8_t)(min(255.0f, baseColor.b + 160.0f * glint * glint) * inten));
            } else {
                CRGB c = baseColor;
                c.nscale8_video(235);
                leds[i] = c;
            }
        } else if (effId == 58) { // bug_alive (All-In-One Living Lightning Bug)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            if (isCurrentFloatMatrix16x16() && row == 0 && col >= 6 && col <= 11) {
                uint32_t spinMs = max((uint32_t)280, (uint32_t)((beatMs * 85UL) / 100UL));
                float sP = (float)(elapsed % spinMs) / (float)spinMs;
                float bladePos = 6.0f + 5.0f * (0.5f + 0.5f * sinf(sP * 6.2831853f * (dir >= 0 ? 1.0f : -1.0f)));
                float glow = max(0.0f, 1.0f - fabsf((float)col - bladePos) / 1.8f);
                float inten = 0.24f + 0.76f * glow;
                leds[i] = CRGB((uint8_t)(255.0f * inten), (uint8_t)(min(255.0f, 205.0f + 50.0f * glow) * inten), (uint8_t)((15.0f + 165.0f * glow * glow) * inten));
            } else if (isBlueLed && (!isCurrentFloatMatrix16x16() || (row <= 9 && col >= 1 && col <= 5))) {
                uint32_t flutterMs = max((uint32_t)420, (uint32_t)((beatMs * 12UL) / 10UL));
                float fP = (float)(elapsed % flutterMs) / (float)flutterMs;
                float ripple = 0.5f + 0.5f * sinf(((float)row * 0.8f - fP * 6.2831853f * (dir >= 0 ? 1.0f : -1.0f)) + (float)col * 0.3f);
                float glint = powf(ripple, 2.2f);
                float inten = 0.45f + 0.55f * ripple;
                leds[i] = CRGB((uint8_t)(min(255.0f, baseColor.r + (165.0f - baseColor.r) * glint * 0.45f) * inten), (uint8_t)(min(255.0f, baseColor.g + (240.0f - baseColor.g) * glint * 0.55f) * inten), (uint8_t)(255.0f * inten));
            } else if (isCurrentFloatMatrix16x16() && !isGreenLed && !isBlueLed && row >= 5 && row <= 14 && (col <= 1 || (col == 2 && row <= 11))) {
                uint32_t tCycleMs = max((uint32_t)1600, (uint32_t)((beatMs * 45UL) / 10UL));
                float tp = (float)(elapsed % tCycleMs) / (float)tCycleMs;
                float tailPulse = 0.0f;
                if (tp < 0.18f) tailPulse = powf(tp / 0.18f, 0.75f);
                else if (tp < 0.76f) tailPulse = powf(1.0f - (tp - 0.18f) / 0.58f, 1.7f);
                float hot = (tailPulse > 0.55f) ? ((tailPulse - 0.55f) / 0.45f) : 0.0f;
                float inten = 0.28f + 0.72f * tailPulse;
                leds[i] = CRGB((uint8_t)(min(255.0f, baseColor.r + (255.0f - baseColor.r) * hot * 0.65f) * inten), (uint8_t)(min(255.0f, baseColor.g + (245.0f - baseColor.g) * hot * 0.70f) * inten), (uint8_t)(min(255.0f, baseColor.b + 110.0f * hot) * inten));
            } else if (isGreenLed && (!isCurrentFloatMatrix16x16() || row >= 11)) {
                uint32_t stepMs = max((uint32_t)360, (uint32_t)beatMs);
                uint32_t mCycle = stepMs * 2UL;
                uint32_t tInM = elapsed % mCycle;
                bool pairA = (dir >= 0) ? (tInM < stepMs) : (tInM >= stepMs);
                uint32_t localM = (tInM < stepMs) ? tInM : (tInM - stepMs);
                uint32_t rampM = min((uint32_t)90, (uint32_t)(stepMs / 4));
                float env = 1.0f;
                if (rampM > 0) {
                    if (localM < rampM) env = 0.5f - 0.5f * cosf(3.14159265f * ((float)localM / (float)rampM));
                    else if (localM > stepMs - rampM) env = 0.5f - 0.5f * cosf(3.14159265f * ((float)(stepMs - localM) / (float)rampM));
                }
                bool isPairA = (col <= 3 || (col >= 9 && col <= 12));
                float legAmt = (isPairA == pairA) ? env : 0.0f;
                CRGB c = baseColor;
                c.nscale8_video((uint8_t)((0.26f + 0.74f * legAmt) * 255.0f));
                leds[i] = c;
            } else {
                CRGB c = baseColor;
                c.nscale8_video(224);
                leds[i] = c;
            }
        } else if (effId == 59) { // mickey_photo_shoot (5-Act Classic Photo Shoot)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t cycleMs = max((uint32_t)5000, (uint32_t)(beatMs * 10UL));
            float p = (float)(elapsed % cycleMs) / (float)cycleMs;
            bool isMat = isCurrentFloatMatrix16x16();
            bool isFlash = isMat ? (row == 3 && col == 5) : (i == 0);
            bool isLensCenter = isMat && (row == 4 && col == 4);
            bool isLensRing = isMat && (row >= 3 && row <= 5 && col >= 3 && col <= 5 && !isFlash && !isLensCenter);
            bool isCamRim = isMat && (row >= 2 && row <= 5 && col == 2);
            bool isTopGlove = isMat && (row <= 2 && col >= 1 && col <= 6);
            bool isButtons = isMat && (row >= 9 && row <= 10 && col >= 5 && col <= 6 && baseColor.r > 180 && baseColor.g > 140);
            bool isLeftShoe = isMat && (row >= 13 && col <= 6);
            bool isRightShoe = isMat && (row >= 12 && col >= 9);

            if (isFlash) {
                // Keep the bare windowed flashbulb strictly OFF until the dramatic xenon double-flash!
                if (p < 0.52f || p >= 0.64f) {
                    leds[i] = CRGB::Black;
                } else if (p < 0.545f) {
                    leds[i] = CRGB(217, 217, 217);
                } else if (p < 0.56f) {
                    leds[i] = CRGB(31, 29, 26);
                } else {
                    float bp = (p - 0.56f) / 0.08f;
                    float decay = powf(max(0.0f, 1.0f - bp * 0.75f), 1.4f);
                    uint8_t v = (uint8_t)(min(1.0f, 0.35f + 0.65f * decay) * 255.0f);
                    leds[i] = CRGB(v, v, v);
                }
            } else if (p >= 0.52f && p < 0.68f) {
                if (isLensCenter && p < 0.57f) {
                    leds[i] = CRGB(1, 2, 3);
                } else if (p < 0.56f) {
                    CRGB c = baseColor;
                    c.nscale8_video(97);
                    leds[i] = c;
                } else {
                    float waveP = (p - 0.56f) / 0.12f;
                    float dist = hypotf((float)row - 3.0f, (float)col - 5.0f);
                    float waveFront = waveP * 14.0f;
                    float dWf = (dist - waveFront) / 2.6f;
                    float waveGlow = expf(-(dWf * dWf));
                    float blend = min(1.0f, max(0.0f, 1.0f - waveP * 0.85f) * 0.55f + waveGlow * 0.55f);
                    float inten = min(1.0f, 0.75f + 0.25f * blend);
                    leds[i] = CRGB(
                        (uint8_t)(min(255.0f, baseColor.r + (255.0f - baseColor.r) * blend * 0.75f) * inten),
                        (uint8_t)(min(255.0f, baseColor.g + (255.0f - baseColor.g) * blend * 0.75f) * inten),
                        (uint8_t)(min(255.0f, baseColor.b + (255.0f - baseColor.b) * blend * 0.75f) * inten)
                    );
                }
            } else if (p < 0.28f && (isLensRing || isLensCenter)) {
                if (isLensRing) {
                    float ang = atan2f((float)row - 4.0f, (float)col - 4.0f);
                    float normAng = (ang + 3.14159265f) / 6.2831853f;
                    float head = fmodf(((p / 0.28f) * 2.0f * (dir >= 0 ? 1.0f : -1.0f)) + 10.0f, 1.0f);
                    float d = fabsf(normAng - head);
                    if (d > 0.5f) d = 1.0f - d;
                    float spark = max(0.0f, 1.0f - d * 4.5f);
                    float inten = 0.35f + 0.65f * spark;
                    leds[i] = CRGB(
                        (uint8_t)(min(255.0f, baseColor.r + (255.0f - baseColor.r) * spark * 0.6f) * inten),
                        (uint8_t)(min(255.0f, baseColor.g + (230.0f - baseColor.g) * spark * 0.5f) * inten),
                        (uint8_t)(min(255.0f, baseColor.b + 90.0f * spark) * inten)
                    );
                } else {
                    float glint = 0.5f + 0.5f * sinf(p * 31.4159265f);
                    uint8_t v = (uint8_t)((0.65f + 0.35f * glint) * 255.0f);
                    leds[i] = CRGB(v, v, v);
                }
            } else if (p >= 0.28f && p < 0.52f && (isCamRim || isLensRing || isTopGlove)) {
                float cp = (p - 0.28f) / 0.24f;
                if (isCamRim) {
                    float level = 5.5f - cp * 4.0f;
                    CRGB c = baseColor;
                    c.nscale8_video(((float)row >= level) ? 255 : 41);
                    leds[i] = c;
                } else {
                    float beepPhase = cp * cp * 3.2f + cp * 1.3f;
                    float blink = (sinf(beepPhase * 6.2831853f) > 0.25f) ? 1.0f : 0.0f;
                    if (isLensRing) {
                        float inten = 0.40f + 0.60f * blink;
                        leds[i] = CRGB(
                            (uint8_t)(min(255.0f, baseColor.r + (255.0f - baseColor.r) * blink * 0.5f) * inten),
                            (uint8_t)(baseColor.g * (1.0f - 0.35f * blink) * inten),
                            (uint8_t)(baseColor.b * (1.0f - 0.35f * blink) * inten)
                        );
                    } else if (cp > 0.72f) {
                        uint8_t v = (uint8_t)((0.72f + 0.28f * blink) * 255.0f);
                        leds[i] = CRGB(v, v, v);
                    } else {
                        CRGB c = baseColor;
                        c.nscale8_video(217);
                        leds[i] = c;
                    }
                }
            } else if (p >= 0.68f && p < 0.90f && (isLeftShoe || isRightShoe || isButtons)) {
                float hp = (p - 0.68f) / 0.22f;
                if (isLeftShoe || isRightShoe) {
                    float tap = sinf(hp * 12.5663706f);
                    bool active = isLeftShoe ? (tap > 0.0f) : (tap <= 0.0f);
                    CRGB c = baseColor;
                    c.nscale8_video(active ? 255 : 115);
                    leds[i] = c;
                } else {
                    float tw = 0.5f + 0.5f * sinf(hp * 18.849556f);
                    float inten = 0.55f + 0.45f * tw;
                    leds[i] = CRGB((uint8_t)(255.0f * inten), (uint8_t)(min(255.0f, baseColor.g + 40.0f * tw) * inten), (uint8_t)((140.0f * tw) * inten));
                }
            } else {
                CRGB c = baseColor;
                c.nscale8_video(217);
                leds[i] = c;
            }
        } else if (effId == 60) { // mickey_paparazzi (3-Shot Motor-Drive Burst)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t cycleMs = max((uint32_t)2200, (uint32_t)((beatMs * 55UL) / 10UL));
            float p = (float)(elapsed % cycleMs) / (float)cycleMs;
            const float shots[3] = { 0.12f, 0.28f, 0.44f };
            float flashAmt = 0.0f;
            float activeShotElapsed = -1.0f;
            for (int k = 0; k < 3; k++) {
                float dt = p - shots[k];
                if (dt >= 0.0f && dt < 0.11f) {
                    float amt = powf(1.0f - dt / 0.11f, 2.2f);
                    if (amt > flashAmt) {
                        flashAmt = amt;
                        activeShotElapsed = dt / 0.11f;
                    }
                }
            }
            bool isMat = isCurrentFloatMatrix16x16();
            bool isFlash = isMat ? (row == 3 && col == 5) : (i == 0);
            bool isLensCenter = isMat && (row == 4 && col == 4);
            bool isCamRim = isMat && (row >= 2 && row <= 5 && col == 2);

            if (isFlash) {
                if (flashAmt > 0.02f) {
                    uint8_t v = (uint8_t)(min(1.0f, 0.20f + 0.80f * flashAmt) * 255.0f);
                    leds[i] = CRGB(v, v, v);
                } else if (p >= 0.55f && p < 0.72f) {
                    float cool = 1.0f - (p - 0.55f) / 0.17f;
                    float inten = 0.10f + 0.35f * cool;
                    leds[i] = CRGB((uint8_t)(255.0f * inten), (uint8_t)((160.0f + 80.0f * cool) * inten), (uint8_t)((50.0f + 120.0f * cool) * inten));
                } else {
                    leds[i] = CRGB(20, 18, 14);
                }
            } else if (isLensCenter && flashAmt > 0.45f) {
                leds[i] = CRGB(2, 3, 4);
            } else if (isCamRim && p >= 0.62f) {
                float rp = (p - 0.62f) / 0.38f;
                CRGB c = baseColor;
                c.nscale8_video(((float)row >= (5.5f - rp * 4.0f)) ? 255 : 51);
                leds[i] = c;
            } else if (activeShotElapsed >= 0.0f) {
                float dist = hypotf((float)row - 3.0f, (float)col - 5.0f);
                float dw = (dist - activeShotElapsed * 15.0f) / 2.8f;
                float boost = min(1.0f, expf(-(dw * dw)) * 0.75f + flashAmt * 0.35f);
                float inten = 0.65f + 0.35f * boost;
                leds[i] = CRGB(
                    (uint8_t)(min(255.0f, baseColor.r + (255.0f - baseColor.r) * boost * 0.7f) * inten),
                    (uint8_t)(min(255.0f, baseColor.g + (255.0f - baseColor.g) * boost * 0.7f) * inten),
                    (uint8_t)(min(255.0f, baseColor.b + (255.0f - baseColor.b) * boost * 0.7f) * inten)
                );
            } else {
                CRGB c = baseColor;
                c.nscale8_video(209);
                leds[i] = c;
            }
        } else if (effId == 61) { // mickey_ambient_flash (Classic Park Portrait)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t cycleMs = max((uint32_t)4500, (uint32_t)(beatMs * 12UL));
            float p = (float)(elapsed % cycleMs) / (float)cycleMs;
            bool isMat = isCurrentFloatMatrix16x16();
            bool isFlash = isMat ? (row == 3 && col == 5) : (i == 0);
            bool isLensCenter = isMat && (row == 4 && col == 4);
            bool isLensRing = isMat && (row >= 3 && row <= 5 && col >= 3 && col <= 5 && !isFlash && !isLensCenter);
            bool isButtons = isMat && (row >= 9 && row <= 10 && col >= 5 && col <= 6 && baseColor.r > 180 && baseColor.g > 140);

            if (isFlash) {
                if (p >= 0.72f && p < 0.79f) {
                    float fp = (p - 0.72f) / 0.07f;
                    uint8_t v = (uint8_t)(max(0.25f, powf(1.0f - fp * 0.65f, 1.3f)) * 255.0f);
                    leds[i] = CRGB(v, v, v);
                } else if (p >= 0.79f && p < 0.94f) {
                    float cool = 1.0f - (p - 0.79f) / 0.15f;
                    float inten = 0.12f + 0.48f * powf(cool, 1.7f);
                    leds[i] = CRGB((uint8_t)(255.0f * inten), (uint8_t)((150.0f + 95.0f * cool) * inten), (uint8_t)((35.0f + 165.0f * cool * cool) * inten));
                } else {
                    leds[i] = CRGB(31, 28, 21);
                }
            } else if (p >= 0.72f && p < 0.82f) {
                float dist = hypotf((float)row - 3.0f, (float)col - 5.0f);
                float bounce = max(0.0f, 1.0f - dist / 11.0f) * (1.0f - (p - 0.72f) / 0.10f);
                float inten = min(1.0f, 0.85f + 0.15f * bounce);
                leds[i] = CRGB(
                    (uint8_t)(min(255.0f, baseColor.r + (255.0f - baseColor.r) * bounce * 0.5f) * inten),
                    (uint8_t)(min(255.0f, baseColor.g + (255.0f - baseColor.g) * bounce * 0.5f) * inten),
                    (uint8_t)(min(255.0f, baseColor.b + (255.0f - baseColor.b) * bounce * 0.5f) * inten)
                );
            } else if (isLensRing) {
                float ang = atan2f((float)row - 4.0f, (float)col - 4.0f);
                float shimmer = 0.5f + 0.5f * sinf(ang - p * 6.2831853f);
                CRGB c = baseColor;
                c.nscale8_video((uint8_t)((0.65f + 0.35f * shimmer) * 255.0f));
                leds[i] = c;
            } else if (isButtons) {
                float tw = 0.5f + 0.5f * sinf(p * 12.5663706f + (float)col * 1.5f);
                CRGB c = baseColor;
                c.nscale8_video((uint8_t)((0.72f + 0.28f * tw) * 255.0f));
                leds[i] = c;
            } else {
                CRGB c = baseColor;
                c.nscale8_video(219);
                leds[i] = c;
            }
        } else if (effId == 62) { // drum_tires_spin (Title Drum: Spinning Tires ONLY; drum & car stay steady/dimmed)
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t revMs = max((uint32_t)650, (uint32_t)((beatMs * 24UL) / 10UL));
            uint16_t rawP = (uint16_t)(((elapsed % revMs) * 1000UL) / revMs);
            uint16_t rotP = (dir >= 0) ? rawP : (uint16_t)(999 - rawP);
            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                uint8_t winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
                isWindowed = (i < winCount);
            }
            bool inLeftTire  = (row >= 11 && row <= 14 && col <= 2);
            bool inRightTire = (row >= 11 && row <= 14 && col >= 13 && col <= 15);
            if (inLeftTire || inRightTire) {
                static const uint16_t TIRE_ANG[4][3] = {
                    {906,   0,  94},
                    {824,   0, 176},
                    {676, 500, 324},
                    {594, 500, 406}
                };
                uint8_t lr = (uint8_t)(row - 11);
                uint8_t lc = inLeftTire ? col : (uint8_t)(col - 13);
                uint16_t cellP = TIRE_ANG[lr][lc];
                uint16_t dP = (rotP >= cellP) ? (rotP - cellP) : (1000 + rotP - cellP);
                uint8_t tireAmt = 0;
                if (dP > 930) tireAmt = (uint8_t)(((uint32_t)(dP - 930) * 255UL) / 70UL);
                else if (dP < 380) tireAmt = 255;
                else if (dP < 540) {
                    uint8_t lin = (uint8_t)(((uint32_t)(540 - dP) * 255UL) / 160UL);
                    tireAmt = scale8(lin, lin);
                }
                uint8_t bri = (!isWindowed) ? (uint8_t)(16 + scale8(tireAmt, 239)) : (uint8_t)(20 + scale8(tireAmt, 235));
                uint8_t hot = (tireAmt > 128) ? (uint8_t)(((uint16_t)(tireAmt - 128) * 255) / 127) : 0;
                CRGB c = CRGB(255, (uint8_t)(200 + scale8(hot, 22)), (uint8_t)(12 + scale8(hot, 20)));
                c.nscale8_video(bri);
                leds[i] = c;
            } else {
                CRGB c = baseColor;
                c.nscale8_video(138);
                leds[i] = c;
            }
        } else if (effId == 63) { // drum_curtain_reveal (Silky Smooth Center Curtain Reveal on Main Street Electrical Parade Drum)
            matrixBacklightScaleOverride = 255; // Drive revealed drum golden-yellow backlighting at 100% power!
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
            uint32_t cycleMs = max((uint32_t)3600, (uint32_t)(beatMs * 8UL));
            float p = (float)(elapsed % cycleMs) / (float)cycleMs;
            float revealPos = -0.15f;
            float fadeAmt = 1.0f;
            if (p < 0.65f) {
                revealPos = -0.15f + (p / 0.65f) * 1.65f; // Sweeps smoothly from -0.15 to +1.50
            } else if (p < 0.88f) {
                revealPos = 1.50f;
            } else {
                revealPos = 1.50f;
                float fp = (p - 0.88f) / 0.12f;
                fadeAmt = 0.5f + 0.5f * cosf(3.14159265f * fp);
            }
            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                uint8_t winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
                isWindowed = (i < winCount);
            }
            float dr = (float)row - 8.5f;
            float dc = (float)col - 8.0f;
            bool inDrum = isCurrentFloatMatrix16x16() ? ((dr * dr + dc * dc) <= 18.5f) : (fabsf((float)i - (float)activeCount * 0.5f) < (float)activeCount * 0.25f);
            if (inDrum) {
                float distNorm = isCurrentFloatMatrix16x16() ? (fabsf(dc) / 4.2f) : (fabsf((float)i - (float)activeCount * 0.5f) / ((float)activeCount * 0.25f));
                // Wide 0.55 cosine S-curve so each column gradually fades up instead of stepping
                float tFade = (revealPos - distNorm) / 0.55f;
                if (tFade < 0.0f) tFade = 0.0f;
                if (tFade > 1.0f) tFade = 1.0f;
                float rev = (0.5f - 0.5f * cosf(3.14159265f * tFade)) * fadeAmt;
                uint8_t bri = (uint8_t)(38 + (uint8_t)(217.0f * rev));
                CRGB c = CRGB(255, 200, 12);
                c.nscale8_video(bri);
                leds[i] = c;
            } else {
                // Rest of the car: steady dimmer illumination so the bright golden-yellow drum reveal stands out!
                CRGB c = baseColor;
                c.nscale8_video(isWindowed ? 48 : 56);
                leds[i] = c;
            }
        } else if (effId == 64) { // turtle_lagoon (Concentric Aqua-Emerald-Sapphire Shell Ripples at tidal_ripple tempo + Swimming Flippers/Head & Eye Wink)
            uint32_t cycleMs = max((uint32_t)2000, (uint32_t)(beatMs * 4UL));
            float rawP = (float)(elapsed % cycleMs) / (float)cycleMs;
            float waveP = (dir >= 0) ? rawP : (1.0f - rawP);
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = isCurrentFloatMatrix16x16()
                ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                : (uint8_t)(((uint16_t)i * 15) / max(1, activeCount - 1));
            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            bool isRedAccent = (baseColor.r > 150 && baseColor.g < 100 && baseColor.b < 100);
            if (!isBlueLed && !isGreenLed) {
                CRGB c = baseColor;
                uint32_t winkPhase = elapsed % 5500UL;
                if (isRedAccent && row <= 7 && col <= 4 && winkPhase > 200 && winkPhase < 420) {
                    c.nscale8_video(36);
                } else {
                    bool isFlipper = (row >= 13);
                    float swim = isFlipper
                        ? (0.76f + 0.24f * sinf((float)elapsed * 0.0055f + (float)col * 0.7f))
                        : (0.86f + 0.14f * sinf((float)elapsed * 0.0038f + (float)row * 0.4f));
                    c.nscale8_video((uint8_t)(255.0f * swim));
                }
                leds[i] = c;
            } else {
                float dr = (float)row - 7.0f;
                float dc = (float)col - 10.5f;
                float dist = sqrtf(dr * dr + dc * dc);
                float ripple = 0.5f + 0.5f * cosf(6.2831853f * (dist / 4.2f - waveP));
                float crest = powf(ripple, 1.7f);
                float foam = (crest > 0.68f) ? ((crest - 0.68f) / 0.32f) : 0.0f;
                float inten = 0.22f + 0.78f * crest;
                uint8_t rr = (uint8_t)min(255.0f, (baseColor.r + (90.0f - baseColor.r) * foam * 0.55f) * inten);
                uint8_t gg = (uint8_t)min(255.0f, (baseColor.g + (255.0f - baseColor.g) * foam * 0.45f) * inten);
                uint8_t bb = (uint8_t)min(255.0f, (baseColor.b + (255.0f - baseColor.b) * foam * 0.50f) * inten);
                leds[i] = CRGB(rr, gg, bb);
            }
        } else if (effId == 65) { // turtle_turbo_spin (Classic turtle_spin optical conveyor wave: slow-start 23s cubic ramp -> super-fast 2s finale)
            uint32_t loopEl = elapsed % 90000UL; uint32_t localMs = (loopEl >= 65000UL) ? ((loopEl - 65000UL) % 25000UL) : (loopEl % 25000UL);
            float tSec = (float)localMs * 0.001f;
            const float tRamp = 23.0f;
            const float wMin = 0.30f; // Slow 3.33s/sweep start
            const float wMax = 2.20f; // Super-fast ~455ms/sweep finale (last 2s)
            float u = min(1.0f, tSec / tRamp);
            float u4 = u * u * u * u;
            float phaseRev = wMin * tSec + (wMax - wMin) * (tRamp / 4.0f) * u4 + ((tSec > tRamp) ? (wMax - wMin) * (tSec - tRamp) : 0.0f);
            float rawP = fmodf(phaseRev, 1.0f);
            float spinP = (dir >= 0) ? rawP : (1.0f - rawP);
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = isCurrentFloatMatrix16x16()
                ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                : (uint8_t)(((uint16_t)i * 15) / max(1, activeCount - 1));
            bool isBlueLed = (baseColor.b > 150 && baseColor.b > (uint16_t)baseColor.g + 30 && baseColor.r < 120);
            bool isGreenLed = (baseColor.g > 150 && baseColor.g > (uint16_t)baseColor.b + 30 && baseColor.r < 160);
            if (!isBlueLed && !isGreenLed) {
                CRGB c = baseColor;
                bool isFlipper = (row >= 13);
                float cheer = isFlipper
                    ? (0.76f + 0.24f * sinf((float)elapsed * 0.008f + (float)col * 0.9f))
                    : (0.88f + 0.12f * sinf((float)elapsed * 0.005f + (float)row * 0.5f));
                c.nscale8_video((uint8_t)(255.0f * cheer));
                leds[i] = c;
            } else {
                float colNorm = fmodf(((float)col - 6.0f) / 10.0f + 10.0f, 1.0f);
                float waveCos = 0.5f + 0.5f * cosf(6.2831853f * (colNorm - spinP));
                float crest = powf(waveCos, 1.8f);
                float spec = (crest > 0.70f) ? ((crest - 0.70f) / 0.30f) : 0.0f;
                float inten = 0.24f + 0.76f * crest;
                uint8_t rr = (uint8_t)min(255.0f, (baseColor.r + (210.0f - baseColor.r) * spec * 0.45f) * inten);
                uint8_t gg = (uint8_t)min(255.0f, (baseColor.g + (255.0f - baseColor.g) * spec * 0.35f) * inten);
                uint8_t bb = (uint8_t)min(255.0f, (baseColor.b + (245.0f - baseColor.b) * spec * 0.40f) * inten);
                leds[i] = CRGB(rr, gg, bb);
            }
        } else if (effId == 66) { // pirate_tidal_wave (12s cycle: 0.5s blend -> bow rogue wave -> 3.5s all-blue shimmer -> top-down reveal)
            matrixBacklightScaleOverride = 242;
            uint32_t loopEl = elapsed % 90000UL; uint32_t localMs = (loopEl >= 35000UL) ? ((loopEl - 35000UL) % 12000UL) : (loopEl % 12000UL);
            float tSec = (float)localMs * 0.001f;
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = isCurrentFloatMatrix16x16()
                ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                : (uint8_t)(((uint16_t)i * 15) / max(1, activeCount - 1));
            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                uint8_t winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
                isWindowed = (i < winCount);
            }
            CRGB targetCol = CRGB::Black;
            bool waveHit = false;
            if (tSec < 7.0f) {
                float diagPos = ((15.0f - (float)row) + (float)col * 0.65f) / 24.75f;
                float waveCurve = 0.06f * sinf((float)col * 0.45f + tSec * 2.4f);
                float front = 1.25f;
                if (tSec < 3.5f) {
                    float u = tSec / 3.5f;
                    front = -0.15f + (u * u * (3.0f - 2.0f * u)) * 1.40f;
                }
                float depth = (front + waveCurve) - diagPos;
                if (depth >= 0.0f) {
                    float crest = max(0.0f, 1.0f - depth / 0.22f);
                    float shimmer = 0.85f + 0.15f * sinf(tSec * 4.5f + (float)row * 0.7f + (float)col * 0.5f);
                    float inten = min(1.0f, (0.78f + 0.22f * crest) * shimmer);
                    targetCol = CRGB((uint8_t)(crest * crest * 165.0f * inten), (uint8_t)((70.0f + crest * 175.0f) * inten), (uint8_t)(255.0f * inten));
                    waveHit = true;
                } else if (depth > -0.10f) {
                    float spray = 1.0f + depth / 0.10f;
                    targetCol = CRGB((uint8_t)((baseColor.r + (140.0f - baseColor.r) * spray * 0.5f) * 0.92f),
                                     (uint8_t)((baseColor.g + (235.0f - baseColor.g) * spray * 0.5f) * 0.92f),
                                     (uint8_t)((baseColor.b + (255.0f - baseColor.b) * spray * 0.5f) * 0.92f));
                    waveHit = true;
                }
            } else {
                float waveCurve = 0.55f * sinf((float)col * 0.45f + tSec * 2.4f);
                float waterLineRow = 16.5f;
                if (tSec < 10.5f) {
                    float u = (tSec - 7.0f) / 3.5f;
                    waterLineRow = -2.5f + (u * u * (3.0f - 2.0f * u)) * 19.0f;
                }
                float depth = (float)row - (waterLineRow + waveCurve);
                if (depth >= 0.0f) {
                    float crest = max(0.0f, 1.0f - depth / 2.2f);
                    float shimmer = 0.85f + 0.15f * sinf(tSec * 4.5f + (float)row * 0.7f + (float)col * 0.5f);
                    float inten = min(1.0f, (0.78f + 0.22f * crest) * shimmer);
                    targetCol = CRGB((uint8_t)(crest * crest * 165.0f * inten), (uint8_t)((70.0f + crest * 175.0f) * inten), (uint8_t)(255.0f * inten));
                    waveHit = true;
                } else if (depth > -1.1f) {
                    float spray = 1.0f + depth / 1.1f;
                    targetCol = CRGB((uint8_t)((baseColor.r + (140.0f - baseColor.r) * spray * 0.5f) * 0.92f),
                                     (uint8_t)((baseColor.g + (235.0f - baseColor.g) * spray * 0.5f) * 0.92f),
                                     (uint8_t)((baseColor.b + (255.0f - baseColor.b) * spray * 0.5f) * 0.92f));
                    waveHit = true;
                }
            }
            if (!waveHit) {
                if (row >= 14) {
                    targetCol = CRGB::Black;
                } else if (!isWindowed) {
                    targetCol = baseColor;
                    targetCol.nscale8_video(242);
                } else {
                    targetCol = baseColor;
                    applyPirateShipDimmedWindow(targetCol, 50);
                }
            }
            // Smooth 1.2s cosine cross-fade from pirate_waves (dir = -1, including green bottom hull!) into pirate_tidal_wave
            if (tSec < 1.2f) {
                CRGB prevCol = baseColor;
                bool isOceanCell = isWindowed && isPirateShipOceanWindow(row, col);
                CRGB wavePixel = isOceanCell ? evalPirateOceanWavePixel(elapsed, bpm, -1, row, col, false) : CRGB::Black;
                bool hullExposed = (row == 13 && col >= 3 && col <= 13 && (wavePixel == CRGB(0, 0, 0)));
                if (hullExposed) {
                    prevCol = CRGB(0, 215, 45);
                    prevCol.nscale8_video(220);
                } else if (isOceanCell) {
                    prevCol = wavePixel;
                } else if (!isWindowed) {
                    prevCol.nscale8_video(242);
                } else {
                    applyPirateShipDimmedWindow(prevCol, 32);
                }
                float fadeU = tSec / 1.2f;
                uint8_t blendAmt = (uint8_t)((0.5f - 0.5f * cosf(3.14159265f * fadeU)) * 255.0f);
                targetCol = blend(prevCol, targetCol, blendAmt);
            }
            leds[i] = targetCol;
        } else if (effId == 67) { // pirate_battle (16s cycle: porthole red explosions -> L/R/L/R cannon flashes -> 7.5s random bright red bursts all over red ship)
            matrixBacklightScaleOverride = 242;
            uint32_t loopEl = elapsed % 90000UL; uint32_t localMs = (loopEl >= 57000UL) ? ((loopEl - 57000UL) % 16000UL) : (loopEl % 16000UL);
            float tSec = (float)localMs * 0.001f;
            uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
            uint8_t row = physIdx / 16;
            uint8_t col = isCurrentFloatMatrix16x16()
                ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                : (uint8_t)(((uint16_t)i * 15) / max(1, activeCount - 1));
            bool isWindowed = true;
            if (isCurrentFloatMatrix16x16()) {
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                uint8_t winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
                isWindowed = (i < winCount);
            }
            bool isOceanOnly = (row >= 14) || (row == 13 && (col < 3 || col > 13)) || (row == 12 && (col == 0 || col == 15)) || (row == 11 && col <= 1);
            if (isOceanOnly) {
                leds[i] = CRGB::Black;
            } else {
                float d1 = sqrtf(((float)row - 11.5f) * ((float)row - 11.5f) + ((float)col - 8.5f) * ((float)col - 8.5f));
                float d2 = sqrtf(((float)row - 11.5f) * ((float)row - 11.5f) + ((float)col - 11.5f) * ((float)col - 11.5f));
                CRGB steadyRedCol(135, 5, 0);
                steadyRedCol.nscale8_video(isWindowed ? 56 : 92);
                float colSeed = (float)catalogHash8((uint32_t)col * 73U + 17U) * 0.0245f;
                float heightFade = max(0.45f, min(1.0f, ((float)row - 1.0f) / 11.0f));
                float flame = 0.5f + 0.32f * sinf((float)row * 1.15f + tSec * 9.5f + colSeed)
                                   + 0.18f * sinf((float)row * 1.9f + tSec * 14.5f + colSeed * 2.3f);
                float flameInten = ((isWindowed ? 0.15f : 0.24f) + 0.18f * flame) * heightFade;
                CRGB flameCol((uint8_t)((115.0f + 115.0f * flame) * flameInten),
                              (uint8_t)((4.0f + 32.0f * flame * flame) * flameInten),
                              0);
                if (tSec < 3.0f) {
                    if (tSec < 0.5f) {
                        CRGB c = baseColor;
                        if (isWindowed) applyPirateShipDimmedWindow(c, 50);
                        else c.nscale8_video(242);
                        leds[i] = c;
                    } else {
                        float u = (tSec - 0.5f) / 2.5f;
                        float shockRad = u * 16.5f;
                        float hdr = (float)row - 11.5f;
                        float hdc = (float)col - 10.0f;
                        float hitDist = sqrtf(hdr * hdr + hdc * hdc);
                        float ringDist = hitDist - shockRad;
                        if (ringDist > 0.8f) {
                            CRGB c = baseColor;
                            if (isWindowed) applyPirateShipDimmedWindow(c, 50);
                            else c.nscale8_video(242);
                            leds[i] = c;
                        } else if (ringDist > -1.2f) {
                            float ringAmt = max(0.0f, 1.0f - fabsf(ringDist + 0.2f) / 1.0f);
                            float inten = 0.55f + 0.45f * ringAmt;
                            leds[i] = CRGB((uint8_t)(255.0f * inten), (uint8_t)(ringAmt * 95.0f * inten), 0);
                        } else {
                            leds[i] = steadyRedCol;
                        }
                    }
                } else if (tSec < 7.5f) {
                    int shotIdx = (int)((tSec - 3.0f) / 1.125f);
                    float shotLocal = fmodf(tSec - 3.0f, 1.125f);
                    float flashEnv = expf(-shotLocal * 3.8f);
                    float activeDist = (shotIdx % 2 == 0) ? d1 : d2;
                    float blast = max(0.0f, 1.0f - activeDist / 3.4f) * flashEnv;
                    if (blast > 0.05f) {
                        float inten = 0.35f + 0.65f * blast;
                        leds[i] = CRGB((uint8_t)(255.0f * inten), (uint8_t)(blast * 115.0f * inten), (uint8_t)(blast * blast * 25.0f * inten));
                    } else {
                        leds[i] = steadyRedCol;
                    }
                } else if (tSec < 15.0f) {
                    // Phase 3 (7.5s): Upward-rising flickering flames + 0.5x-rate balanced battle reflection flashes on top!
                    int slot = (int)((tSec - 7.5f) / 0.44f);
                    float slotLocal = fmodf(tSec - 7.5f, 0.44f);
                    float maxPop = 0.0f;
                    for (int b = 0; b < 3; b++) {
                        int sIdx = slot - b;
                        if (sIdx < 0) continue;
                        float age = slotLocal + (float)b * 0.44f;
                        if (age > 0.85f) continue;
                        int bRow = 2 + (int)(catalogHash8((uint32_t)(sIdx * 37 + b * 101 + 11)) % 12);
                        int bCol = 1 + (int)(catalogHash8((uint32_t)(sIdx * 73 + b * 59 + 29)) % 14);
                        float dr = (float)row - (float)bRow;
                        float dc = (float)col - (float)bCol;
                        float dist = sqrtf(dr * dr + dc * dc);
                        float env = expf(-age * 3.8f);
                        float pop = max(0.0f, 1.0f - dist / 2.7f) * env;
                        if (pop > maxPop) maxPop = pop;
                    }
                    if (maxPop > 0.08f) {
                        float inten = max(flameInten, 0.36f + 0.46f * maxPop);
                        leds[i] = CRGB((uint8_t)(255.0f * inten),
                                       (uint8_t)(max(4.0f + 32.0f * flame * flame, maxPop * 80.0f) * inten),
                                       0);
                    } else {
                        leds[i] = flameCol;
                    }
                } else {
                    // Phase 4 (15.0s - 16.0s): Smooth 1.0s cosine cross-fade from flickering flames -> normal ship colors
                    float settleU = max(0.0f, min(1.0f, tSec - 15.0f));
                    uint8_t blendAmt = (uint8_t)((0.5f - 0.5f * cosf(3.14159265f * settleU)) * 255.0f);
                    CRGB c = baseColor;
                    if (isWindowed) applyPirateShipDimmedWindow(c, 50);
                    else c.nscale8_video(242);
                    leds[i] = blend(flameCol, c, blendAmt);
                }
            }
        } else if (effId == 68) { // dragon_disappear (6.5s cycle: outside-in vanish -> 2s dark -> inside-out reappear -> hold)
            if (baseColor == CRGB(0, 0, 0)) {
                leds[i] = CRGB::Black;
            } else {
                uint32_t cycleMs = 6500;
                uint32_t loopEl = elapsed % 90000UL;
                uint32_t localMs = (loopEl >= 45000UL && loopEl < 65000UL) ? (loopEl - 45000UL) : loopEl;
                float p = (float)(localMs % cycleMs) / (float)cycleMs;
                uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
                uint8_t row = physIdx / 16;
                uint8_t col = isCurrentFloatMatrix16x16()
                    ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                    : (uint8_t)(((uint16_t)i * 15) / max(1, activeCount - 1));
                float dx = ((float)col - 7.5f) / 8.0f;
                float dy = ((float)row - 8.0f) / 8.0f;
                float rNorm = min(1.0f, sqrtf(dx * dx + dy * dy) / 1.15f);

                float vis = 1.0f;
                float magicEdge = 0.0f;
                const float band = 0.22f;
                if (p < 0.28f) {
                    float u = p / 0.28f;
                    float thresh = 1.22f - u * 1.44f;
                    float diff = thresh - rNorm;
                    if (diff <= 0.0f) vis = 0.0f;
                    else if (diff < band) {
                        vis = diff / band;
                        magicEdge = sinf(vis * 3.14159265f);
                    }
                } else if (p < 0.59f) {
                    vis = 0.0f;
                } else if (p < 0.87f) {
                    float u = (p - 0.59f) / 0.28f;
                    float thresh = -0.22f + u * 1.44f;
                    float diff = thresh - rNorm;
                    if (diff <= 0.0f) vis = 0.0f;
                    else if (diff < band) {
                        vis = diff / band;
                        magicEdge = sinf(vis * 3.14159265f);
                    }
                }

                if (vis <= 0.01f) {
                    leds[i] = CRGB::Black;
                } else {
                    CRGB c = baseColor;
                    if (magicEdge > 0.2f && catalogHash8((uint32_t)i * 19UL + (elapsed / 70UL) * 31UL) < 90) {
                        uint8_t spAmt = (uint8_t)(magicEdge * 190.0f);
                        c = blend(c, CRGB(255, 255, 220), spAmt);
                    }
                    c.nscale8_video((uint8_t)min(255.0f, vis * 235.0f + magicEdge * 40.0f));
                    leds[i] = c;
                }
            }
        } else if (effId == 69) { // flag_unfurl (9.0s cycle: blackout -> star field & eagle -> stripes unfurl down -> fireworks)
            if (baseColor == CRGB(0, 0, 0)) {
                leds[i] = CRGB::Black;
            } else {
                uint32_t loopEl = elapsed % 90000UL;
                uint32_t localMs = (loopEl >= 15000UL && loopEl < 33000UL) ? (loopEl - 15000UL) : loopEl;
                float tSec = (float)(localMs % 9000UL) * 0.001f;
                if (tSec < 1.2f) {
                    leds[i] = CRGB::Black;
                } else {
                    uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
                    uint8_t row = physIdx / 16;
                    uint8_t col = isCurrentFloatMatrix16x16()
                        ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                        : (uint8_t)(((uint16_t)i * 15) / max(1, activeCount - 1));
                    float nx = (float)col / 15.0f;
                    float ny = (float)row / 15.0f;
                    float vis = 0.0f;
                    float leadSheen = 0.0f;

                    if (tSec < 3.0f) {
                        if (row <= 6) {
                            float u = (tSec - 1.2f) / 1.8f;
                            float delayT = ((float)col / 15.0f) * 0.35f + ((float)row / 6.0f) * 0.25f;
                            vis = max(0.0f, min(1.0f, (u - delayT) / 0.40f));
                            if (vis > 0.1f && vis < 0.9f && catalogHash8((uint32_t)i * 13UL + (uint32_t)(tSec * 12.0f)) < 90) {
                                leadSheen = 0.45f;
                            }
                        }
                    } else if (tSec < 5.4f) {
                        if (row <= 6) {
                            vis = 1.0f;
                        } else {
                            float u = (tSec - 3.0f) / 2.4f;
                            float frontRow = 6.2f + u * 8.0f;
                            float diff = frontRow - (float)row;
                            if (diff > 0.0f) {
                                if (diff < 1.8f) {
                                    vis = diff / 1.8f;
                                    leadSheen = sinf(vis * 3.14159265f) * 0.45f;
                                } else {
                                    vis = 1.0f;
                                }
                            }
                        }
                    } else {
                        vis = 1.0f;
                    }

                    if (vis <= 0.01f) {
                        leds[i] = CRGB::Black;
                    } else {
                        float fwAmt = 0.0f;
                        CRGB fwCol = CRGB::White;
                        if (tSec >= 5.4f) {
                            float fwT = tSec - 5.4f;
                            const float t0s[4] = { 0.0f, 0.8f, 1.6f, 2.3f };
                            const float cxs[4] = { 0.28f, 0.72f, 0.45f, 0.65f };
                            const float cys[4] = { 0.28f, 0.25f, 0.48f, 0.62f };
                            const CRGB cols[4] = { CRGB(255,255,255), CRGB(255,45,55), CRGB(60,145,255), CRGB(255,215,70) };
                            for (int bi = 0; bi < 4; bi++) {
                                float age = fwT - t0s[bi];
                                if (age >= 0.0f && age < 1.25f) {
                                    float rad = (age / 1.25f) * 0.46f;
                                    float d = sqrtf((nx - cxs[bi]) * (nx - cxs[bi]) + (ny - cys[bi]) * (ny - cys[bi]));
                                    float ring = expf(-((d - rad) * (d - rad)) / (0.09f * 0.09f));
                                    float fade = powf(1.0f - age / 1.25f, 1.3f);
                                    float sp = 0.75f + 0.25f * ((float)catalogHash8((uint32_t)i * 19UL + (uint32_t)bi * 41UL + (uint32_t)(tSec * 14.0f)) / 255.0f);
                                    float amt = min(1.0f, ring * fade * sp * 1.25f);
                                    if (amt > fwAmt) { fwAmt = amt; fwCol = cols[bi]; }
                                }
                            }
                        }
                        CRGB c = blend(baseColor, fwCol, (uint8_t)(fwAmt * 255.0f));
                        if (leadSheen > 0.01f) c = blend(c, CRGB(255, 255, 230), (uint8_t)min(255.0f, leadSheen * 255.0f));
                        float inten = min(1.0f, vis * (tSec >= 5.4f ? 0.78f : 0.92f) + fwAmt * 0.45f + leadSheen * 0.25f);
                        c.nscale8_video((uint8_t)(inten * 255.0f));
                        leds[i] = c;
                    }
                }
            }
        } else if (effId == 70) { // patriotic_fireworks (3.0s cycle: Red/White/Blue/Gold starbursts over dimmed flag)
            if (baseColor == CRGB(0, 0, 0)) {
                leds[i] = CRGB::Black;
            } else {
                uint8_t physIdx = isCurrentFloatMatrix16x16() ? getMatrixPhysicalIndex(i) : (uint8_t)i;
                uint8_t row = physIdx / 16;
                uint8_t col = isCurrentFloatMatrix16x16()
                    ? ((row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16))
                    : (uint8_t)(((uint16_t)i * 15) / max(1, activeCount - 1));
                float nx = (float)col / 15.0f;
                float ny = (float)row / 15.0f;
                uint32_t cycleMs = 3000;
                float tSec = (float)(elapsed % cycleMs) * 0.001f;
                uint32_t burstIdx = elapsed / cycleMs;
                const CRGB pal[4] = { CRGB(255,45,55), CRGB(255,255,255), CRGB(50,140,255), CRGB(255,215,65) };

                float bestAmt = 0.0f;
                CRGB bestCol = CRGB::White;
                for (int b = 0; b < 3; b++) {
                    float subAge = tSec - (float)b * 0.85f;
                    if (subAge >= 0.0f && subAge < 1.35f) {
                        uint32_t seed = burstIdx * 3UL + (uint32_t)b;
                        float cx = 0.20f + 0.60f * ((float)catalogHash8(seed * 29UL + 7UL) / 255.0f);
                        float cy = 0.18f + 0.50f * ((float)catalogHash8(seed * 47UL + 13UL) / 255.0f);
                        float rad = (subAge / 1.35f) * 0.52f;
                        float d = sqrtf((nx - cx) * (nx - cx) + (ny - cy) * (ny - cy));
                        float ring = expf(-((d - rad) * (d - rad)) / (0.10f * 0.10f));
                        float fade = powf(1.0f - subAge / 1.35f, 1.25f);
                        float glit = 0.72f + 0.28f * ((float)catalogHash8((uint32_t)i * 17UL + seed * 31UL + elapsed / 65UL) / 255.0f);
                        float amt = min(1.0f, ring * fade * glit * 1.35f);
                        if (amt > bestAmt) { bestAmt = amt; bestCol = pal[(seed + (uint32_t)b) & 3]; }
                    }
                }
                CRGB c = blend(baseColor, bestCol, (uint8_t)(bestAmt * 255.0f));
                float inten = min(1.0f, 0.62f + bestAmt * 0.38f);
                c.nscale8_video((uint8_t)(inten * 255.0f));
                leds[i] = c;
            }
        }
    }
#if defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE
    if (effId == 33 && NUM_LEDS >= 562) {
        uint8_t numColors = pgm_read_byte(&FLOAT_PALETTE_COUNTS[floatIdx]);
        int cycleLen = 3 * max((uint8_t)1, numColors);
        int virtualLen = (50 / cycleLen) * cycleLen;
        int32_t shift = (int32_t)((elapsed * 3) / max((uint32_t)200, beatMs)) * (dir >= 0 ? 1 : -1);
        for (int f = 256; f <= 280; f++) {
            uint8_t step = pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[f - 256]);
            int vPos = ((int)step * virtualLen) / 50;
            int pos = ((vPos - shift) % virtualLen + virtualLen) % virtualLen;
            leds[f] = getFloatPaletteColor(myFloatNumber, (uint8_t)(pos / 3));
        }
        for (int f = 537; f <= 561; f++) {
            uint8_t step = 25 + (24 - pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[f - 537]));
            int vPos = ((int)step * virtualLen) / 50;
            int pos = ((vPos - shift) % virtualLen + virtualLen) % virtualLen;
            leds[f] = getFloatPaletteColor(myFloatNumber, (uint8_t)(pos / 3));
        }
    } else if (effId == 34 && NUM_LEDS >= 562) {
        renderSpotlightSwapFairyStrand(256, 1, spotInPhaseA, spotSubPermille, spotNearSwap, dir);
        renderSpotlightSwapFairyStrand(537, 2, spotInPhaseA, spotSubPermille, spotNearSwap, dir);
    } else if (effId == 35 && NUM_LEDS >= 562) {
        for (int offset = 0; offset < 25; offset++) {
            uint16_t p1 = getCostumePacedLoopPosition(256 + offset);
            uint16_t p2 = getCostumePacedLoopPosition(537 + offset);
            if (dir < 0) {
                p1 = (uint16_t)(999 - p1);
                p2 = (uint16_t)(999 - p2);
            }
            leds[256 + offset] = evalTriColorWipePixel(p1, triStage, triWipePermille, true);
            leds[537 + offset] = evalTriColorWipePixel(p2, triStage, triWipePermille, true);
        }
    } else if (effId == 36 && NUM_LEDS >= 562) {
        renderFlagSparklerFairyStrand(256, 1, elapsed, bpm);
        renderFlagSparklerFairyStrand(537, 2, elapsed, bpm);
    } else if (effId == 37 && NUM_LEDS >= 562) {
        uint32_t cycleMs = 5000;
        uint32_t loopEl = elapsed % 90000UL;
        uint16_t p1000 = (uint16_t)(((loopEl % cycleMs) * 1000UL) / cycleMs);
        bool smokeActive = (p1000 >= 380 && p1000 <= 880);
        uint16_t smokeP1000 = smokeActive ? (uint16_t)(((uint32_t)(p1000 - 380) * 1000UL) / 500UL) : 0;
        for (int offset = 0; offset < 25; offset++) {
            uint8_t step1 = pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset]);
            uint8_t step2 = pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
            uint8_t steps[2] = { step1, step2 };
            int indices[2] = { 256 + offset, 537 + offset };
            for (int s = 0; s < 2; s++) {
                uint8_t st = steps[s];
                CRGB fc = getFloatPaletteColor(myFloatNumber, (uint8_t)(offset % 4));
                fc.nscale8_video(64); // ~25% dimmed lower fairy baseline during smoke
                uint8_t tier = 0;
                if (s == 0) {
                    if (st == 10 || st == 15) tier = 3;
                    else if (st == 11 || st == 14) tier = 2;
                    else if (st == 12 || st == 13) tier = 1;
                } else {
                    if (st == 9 || st == 14) tier = 3;
                    else if (st == 10 || st == 13) tier = 2;
                    else if (st == 11 || st == 12) tier = 1;
                }

                if (tier > 0) {
                    if (!smokeActive) {
                        fc = CRGB::Black;
                    } else {
                        uint16_t tStart = (tier == 3) ? 60 : ((tier == 2) ? 180 : 340);
                        uint16_t tPeak  = (tier == 3) ? 280 : ((tier == 2) ? 420 : 600);
                        uint16_t tEnd   = (tier == 3) ? 720 : ((tier == 2) ? 840 : 960);
                        uint8_t fSmoke = 0;
                        if (smokeP1000 >= tStart && smokeP1000 <= tEnd) {
                            if (smokeP1000 <= tPeak) {
                                uint16_t u = (uint16_t)(((uint32_t)(smokeP1000 - tStart) * 128UL) / max((uint16_t)1, (uint16_t)(tPeak - tStart)));
                                fSmoke = sin8((uint8_t)u);
                            } else {
                                uint16_t u = (uint16_t)(((uint32_t)(tEnd - smokeP1000) * 255UL) / max((uint16_t)1, (uint16_t)(tEnd - tPeak)));
                                fSmoke = scale8((uint8_t)u, (uint8_t)u);
                            }
                            if (fSmoke < 12) fSmoke = 0;
                        }
                        if (fSmoke > 0) {
                            uint8_t warmMix = (uint8_t)(255 - fSmoke);
                            fc = CRGB((uint8_t)(220 + scale8(warmMix, 25)), (uint8_t)(223 - scale8(warmMix, 23)), (uint8_t)(128 - scale8(warmMix, 53)));
                            fc.nscale8_video(fSmoke);
                        } else {
                            fc = CRGB::Black;
                        }
                    }
                }
                leds[indices[s]] = fc;
            }
        }
    } else if (effId == 38 && NUM_LEDS >= 562) {
        // Clockwise spinning warm golden-yellow fairy arc synchronized with the Title Drum rim chase
        uint32_t revMs = max((uint32_t)800, beatMs * 3);
        float rawP = (float)(elapsed % revMs) / (float)revMs;
        float rotP = (dir >= 0) ? rawP : (1.0f - rawP);
        float head50 = rotP * 50.0f;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t st = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                float loopPos = (s == 0) ? (float)st : (25.0f + (float)(24 - st));
                float d = fmodf(head50 - loopPos + 50.0f, 50.0f);
                float chaseAmt = 0.0f;
                if (d > 48.5f) chaseAmt = (d - 48.5f) / 1.5f;
                else if (d < 12.0f) chaseAmt = 1.0f;
                else if (d < 18.0f) chaseAmt = powf(1.0f - (d - 12.0f) / 6.0f, 1.4f);
                CRGB fc = CRGB(255, 128, 0);
                fc.nscale8_video((uint8_t)(48 + (uint8_t)(207.0f * chaseAmt)));
                leds[idx] = fc;
            }
        }
    } else if (effId >= 39 && effId <= 44 && NUM_LEDS >= 562) {
        // True physical-coordinate synced directional wipes across both 25-bulb fairy strands
        for (int offset = 0; offset < 25; offset++) {
            uint8_t x1 = pgm_read_byte(&FAIRY_STRAND1_PHYS_X[offset]);
            uint8_t y1 = pgm_read_byte(&FAIRY_STRAND1_PHYS_Y[offset]);
            uint16_t u1 = evalSyncedWipeCoord1000(effId, x1, y1, dir);
            CRGB baseF1 = getFloatFairyBulbColor(myFloatNumber, 1, offset);
            leds[256 + offset] = evalSyncedWipePixel(baseF1, u1, swP1000, true);

            uint8_t x2 = pgm_read_byte(&FAIRY_STRAND2_PHYS_X[offset]);
            uint8_t y2 = pgm_read_byte(&FAIRY_STRAND2_PHYS_Y[offset]);
            uint16_t u2 = evalSyncedWipeCoord1000(effId, x2, y2, dir);
            CRGB baseF2 = getFloatFairyBulbColor(myFloatNumber, 2, offset);
            leds[537 + offset] = evalSyncedWipePixel(baseF2, u2, swP1000, true);
        }
    } else if (effId == 45 && NUM_LEDS >= 562) {
        // 3-Act Casey Jr. Smoke on fairy strands: lower Red/Gold triplets pulse with 3 boiler chugs, upper tiers catch Act 3 steam wisps
        uint32_t cycleMs = max((uint32_t)3200, beatMs * 8);
        uint16_t p1000 = (uint16_t)(((elapsed % cycleMs) * 1000UL) / cycleMs);
        uint8_t boilerPulse = 0;
        if (p1000 < 420) {
            uint8_t pulseIdx = (uint8_t)(p1000 / 140);
            uint16_t sub140 = p1000 - pulseIdx * 140;
            boilerPulse = scale8(sin8((uint8_t)((sub140 * 128UL) / 140UL)), (uint8_t)(184 + pulseIdx * 35));
        }
        uint8_t lowerScale = (uint8_t)(60 + ((uint16_t)boilerPulse * 70) / 255);
        for (int offset = 0; offset < 25; offset++) {
            uint8_t step1 = pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset]);
            uint8_t step2 = pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
            uint8_t steps[2] = { step1, step2 };
            int indices[2] = { 256 + offset, 537 + offset };
            for (int s = 0; s < 2; s++) {
                uint8_t st = steps[s];
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, (uint8_t)(s + 1), offset);
                fc.nscale8_video(lowerScale);
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                uint8_t tier = 0;
                if (s == 0) {
                    if (st == 10 || st == 15) tier = 3;
                    else if (st == 11 || st == 14) tier = 2;
                    else if (st == 12 || st == 13) tier = 1;
                } else {
                    if (st == 9 || st == 14) tier = 3;
                    else if (st == 10 || st == 13) tier = 2;
                    else if (st == 11 || st == 12) tier = 1;
                }
                if (tier > 0) {
                    uint16_t tStart = (tier == 3) ? 560 : ((tier == 2) ? 640 : 720);
                    uint16_t tPeak  = (tier == 3) ? 680 : ((tier == 2) ? 760 : 840);
                    uint16_t tEnd   = (tier == 3) ? 880 : ((tier == 2) ? 940 : 990);
                    uint8_t fSmoke = 0;
                    if (p1000 >= tStart && p1000 <= tEnd) {
                        if (p1000 <= tPeak) {
                            uint16_t u = (uint16_t)(((uint32_t)(p1000 - tStart) * 128UL) / max((uint16_t)1, (uint16_t)(tPeak - tStart)));
                            fSmoke = sin8((uint8_t)u);
                        } else {
                            uint16_t u = (uint16_t)(((uint32_t)(tEnd - p1000) * 255UL) / max((uint16_t)1, (uint16_t)(tEnd - tPeak)));
                            fSmoke = scale8((uint8_t)u, (uint8_t)u);
                        }
                        if (fSmoke < 12) fSmoke = 0;
                    }
                    if (fSmoke > 0) {
                        uint8_t warmMix = (uint8_t)(255 - fSmoke);
                        fc = CRGB((uint8_t)(220 + scale8(warmMix, 25)), (uint8_t)(223 - scale8(warmMix, 23)), (uint8_t)(128 - scale8(warmMix, 53)));
                        fc.nscale8_video(fSmoke);
                    } else {
                        fc = CRGB(1, 1, 1); // Non-zero dark sentinel so duplicateFrontToBack preserves it
                    }
                }
                leds[indices[s]] = fc;
            }
        }
    } else if (effId == 46 && NUM_LEDS >= 562) {
        // Pirate Ship Rolling Ocean Waves on fairy strands: lower curve rolls in ocean blue, upper ribs/shoulders glow Pirate Red & Gold
        uint32_t loopEl46 = elapsed % 90000UL;
        float oceanFade46 = 1.0f;
        if (loopEl46 >= 15000UL && loopEl46 < 16500UL) {
            oceanFade46 = 0.5f - 0.5f * cosf(3.14159265f * (float)(loopEl46 - 15000UL) / 1500.0f);
        } else if (loopEl46 >= 78000UL && loopEl46 < 79500UL) {
            oceanFade46 = 0.5f - 0.5f * cosf(3.14159265f * (float)(loopEl46 - 78000UL) / 1500.0f);
        } else if (loopEl46 >= 88500UL) {
            oceanFade46 = 0.5f + 0.5f * cosf(3.14159265f * (float)(loopEl46 - 88500UL) / 1500.0f);
        }
        for (int offset = 0; offset < 25; offset++) {
            uint8_t st1 = pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset]);
            if (st1 <= 3 || st1 >= 21) {
                uint8_t x1 = pgm_read_byte(&FAIRY_STRAND1_PHYS_X[offset]);
                uint8_t colEq1 = (uint8_t)(((uint16_t)(255 - x1) * 15) / 255);
                CRGB waveC1 = evalPirateOceanWavePixel(elapsed, bpm, dir, 15, colEq1, true);
                CRGB baseF1 = getFloatFairyBulbColor(myFloatNumber, 1, offset);
                baseF1.nscale8_video(34);
                leds[256 + offset] = blend(baseF1, waveC1, (uint8_t)(oceanFade46 * 255.0f));
            } else {
                CRGB f1 = getFloatFairyBulbColor(myFloatNumber, 1, offset);
                uint8_t sw1 = (uint8_t)(30 + ((uint16_t)sin8((uint8_t)((elapsed / 45) + st1 * 16)) * 12) / 255);
                f1.nscale8_video(sw1);
                if (f1 == CRGB(0, 0, 0)) f1 = CRGB(1, 1, 1);
                leds[256 + offset] = f1;
            }

            uint8_t st2 = pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
            if (st2 <= 3 || st2 >= 21) {
                uint8_t x2 = pgm_read_byte(&FAIRY_STRAND2_PHYS_X[offset]);
                uint8_t colEq2 = (uint8_t)(((uint16_t)(255 - x2) * 15) / 255);
                CRGB waveC2 = evalPirateOceanWavePixel(elapsed, bpm, dir, 15, colEq2, true);
                CRGB baseF2 = getFloatFairyBulbColor(myFloatNumber, 2, offset);
                baseF2.nscale8_video(34);
                leds[537 + offset] = blend(baseF2, waveC2, (uint8_t)(oceanFade46 * 255.0f));
            } else {
                CRGB f2 = getFloatFairyBulbColor(myFloatNumber, 2, offset);
                uint8_t sw2 = (uint8_t)(30 + ((uint16_t)sin8((uint8_t)((elapsed / 45) + st2 * 16)) * 12) / 255);
                f2.nscale8_video(sw2);
                if (f2 == CRGB(0, 0, 0)) f2 = CRGB(1, 1, 1);
                leds[537 + offset] = f2;
            }
        }
    } else if (effId == 47 && NUM_LEDS >= 562) {
        // Spinning Turtle Blue <-> Green vintage incandescent flash on fairy triplets
        uint32_t cycleMs = max((uint32_t)1200, beatMs * 4);
        uint32_t halfMs = cycleMs / 2;
        uint32_t tInCycle = elapsed % cycleMs;
        uint32_t rampMs = min((uint32_t)160, halfMs / 4);
        bool bluePhaseActive = (dir >= 0) ? (tInCycle < halfMs) : (tInCycle >= halfMs);
        uint32_t localHalfMs = (tInCycle < halfMs) ? tInCycle : (tInCycle - halfMs);
        uint8_t activeEnv = 255;
        if (rampMs > 0) {
            if (localHalfMs < rampMs) {
                activeEnv = (uint8_t)(255 - cos8((uint8_t)((localHalfMs * 128UL) / rampMs)));
            } else if (localHalfMs > (halfMs - rampMs)) {
                activeEnv = (uint8_t)(255 - cos8((uint8_t)(((halfMs - localHalfMs) * 128UL) / rampMs)));
            }
        }
        uint8_t blueFairyBri = (uint8_t)(46 + scale8(bluePhaseActive ? activeEnv : 0, 204));
        uint8_t greenFairyBri = (uint8_t)(46 + scale8(bluePhaseActive ? 0 : activeEnv, 204));
        for (int offset = 0; offset < 25; offset++) {
            uint8_t st1 = pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset]);
            bool b1 = ((st1 / 3) % 2 == 0);
            CRGB f1 = b1 ? CRGB(46, 128, 242) : CRGB(28, 242, 74);
            f1.nscale8_video(b1 ? blueFairyBri : greenFairyBri);
            if (f1 == CRGB(0, 0, 0)) f1 = CRGB(1, 1, 1);
            leds[256 + offset] = f1;

            uint8_t st2 = pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
            bool b2 = ((st2 / 3) % 2 == 0);
            CRGB f2 = b2 ? CRGB(46, 128, 242) : CRGB(28, 242, 74);
            f2.nscale8_video(b2 ? blueFairyBri : greenFairyBri);
            if (f2 == CRGB(0, 0, 0)) f2 = CRGB(1, 1, 1);
            leds[537 + offset] = f2;
        }
    } else if (effId == 48 && NUM_LEDS >= 562) {
        // Spinning Turtle Counter-Rotating 3-Bulb Fairy Whirlpool Bars ([● ● ● · · ·]) wrapping full curved sides
        uint32_t spinMs = max((uint32_t)900, (uint32_t)((beatMs * 24UL) / 10UL));
        float rawP = (float)(elapsed % spinMs) / (float)spinMs;
        float spinP = (dir >= 0) ? rawP : (1.0f - rawP);
        float phase6 = spinP * 6.0f;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                bool isStrand1 = (s == 0);
                int idx = isStrand1 ? (256 + offset) : (537 + offset);
                uint8_t step = isStrand1
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                bool isFront = (step <= 11);
                float pos = isFront ? (float)step : (float)(24 - step);
                bool sweepsUp = (isFront && isStrand1) || (!isFront && !isStrand1);
                float d = sweepsUp
                    ? fmodf(phase6 - pos + 24.0f, 6.0f)
                    : fmodf(pos + phase6 + 24.0f, 6.0f);
                float barAmt = 0.0f;
                if (d >= 5.4f) {
                    barAmt = (d - 5.4f) / 0.6f;
                } else if (d <= 2.4f) {
                    barAmt = 1.0f;
                } else if (d < 3.2f) {
                    barAmt = (3.2f - d) / 0.8f;
                }
                float leadHot = (d <= 1.2f || d >= 5.4f) ? 1.0f : max(0.0f, 1.0f - (d - 1.2f) / 1.4f);
                float inten = 0.06f + 0.94f * barAmt;
                uint8_t rr = (uint8_t)min(255.0f, (30.0f + 180.0f * leadHot * barAmt) * inten);
                uint8_t gg = (uint8_t)min(255.0f, (235.0f + 20.0f * leadHot * barAmt) * inten);
                uint8_t bb = (uint8_t)min(255.0f, (185.0f + 65.0f * leadHot * barAmt) * inten);
                CRGB fc(rr, gg, bb);
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }

    } else if (effId == 49 && NUM_LEDS >= 562) {
        // Spinning Snail Blue <-> Green vintage incandescent flash + warm Magenta bridge on fairy triplets
        uint32_t cycleMs = max((uint32_t)1200, (uint32_t)(beatMs * 4UL));
        uint32_t halfMs = cycleMs / 2;
        uint32_t tInCycle = elapsed % cycleMs;
        uint32_t rampMs = min((uint32_t)160, (uint32_t)(halfMs / 4));
        bool bluePhaseActive = (dir >= 0) ? (tInCycle < halfMs) : (tInCycle >= halfMs);
        uint32_t localHalfMs = (tInCycle < halfMs) ? tInCycle : (tInCycle - halfMs);
        uint8_t activeEnv = 255;
        if (rampMs > 0) {
            if (localHalfMs < rampMs) {
                activeEnv = (uint8_t)(255 - cos8((uint8_t)((localHalfMs * 128UL) / rampMs)));
            } else if (localHalfMs > (halfMs - rampMs)) {
                activeEnv = (uint8_t)(255 - cos8((uint8_t)(((halfMs - localHalfMs) * 128UL) / rampMs)));
            }
        }
        uint8_t blueFairyBri = (uint8_t)(46 + scale8(bluePhaseActive ? activeEnv : 0, 204));
        uint8_t greenFairyBri = (uint8_t)(46 + scale8(bluePhaseActive ? 0 : activeEnv, 204));
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t st = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                uint8_t trip = (st / 3) % 3;
                CRGB fc;
                if (trip == 0) {
                    fc = CRGB(46, 128, 242);
                    fc.nscale8_video(blueFairyBri);
                } else if (trip == 1) {
                    fc = CRGB(28, 242, 74);
                    fc.nscale8_video(greenFairyBri);
                } else {
                    fc = CRGB(245, 42, 175);
                    uint8_t mBri = (uint8_t)(148 + scale8(sin8((uint8_t)((elapsed / 16) + st * 12)), 61));
                    fc.nscale8_video(mBri);
                }
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }

    } else if ((effId == 50 || effId == 51 || effId == 52 || effId == 53) && NUM_LEDS >= 562) {
        // Spinning Snail Soft Pulsing Halo on fairy strands
        uint32_t haloCycleMs = max((uint32_t)1600, (uint32_t)(beatMs * 4UL));
        uint8_t haloBase = (uint8_t)(((elapsed % haloCycleMs) * 255UL) / haloCycleMs);
        uint8_t stepMult = (effId == 52) ? 7 : 6;
        uint8_t minBri = (effId == 52) ? 89 : 97;
        uint8_t spanBri = (effId == 52) ? 89 : 87;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t st = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                uint8_t hBri = (uint8_t)(minBri + scale8(sin8((uint8_t)(haloBase - st * stepMult)), spanBri));
                fc.nscale8_video(hBri);
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }

    } else if (effId == 54 && NUM_LEDS >= 562) {
        // Pirate Ship Broadside Cannon fairy strands: muzzle shockwave on lower curve, rising smoke wisps on shoulders
        uint32_t cycleMs = max((uint32_t)3600, (uint32_t)(beatMs * 10UL));
        float rawP = (float)(elapsed % cycleMs) / (float)cycleMs;
        float p = (dir >= 0) ? rawP : (1.0f - rawP);
        static const float CN_FIRE[2] = { 0.04f, 0.28f };
        float flashAmt = 0.0f;
        float smokeWisp = 0.0f;
        for (int cIdx = 0; cIdx < 2; cIdx++) {
            float age = fmodf(p - CN_FIRE[cIdx] + 2.0f, 1.0f);
            if (age < 0.09f) {
                float f = powf(1.0f - age / 0.09f, 1.8f);
                if (f > flashAmt) flashAmt = f;
            }
            if (age >= 0.22f && age < 0.58f) {
                float w = sinf(((age - 0.22f) / 0.36f) * 3.14159265f) * 0.65f;
                if (w > smokeWisp) smokeWisp = w;
            }
        }
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t st = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                CRGB fc;
                if ((st <= 4 || st >= 20) && flashAmt > 0.05f) {
                    float inten = min(1.0f, 0.28f + 0.72f * flashAmt);
                    fc = CRGB((uint8_t)(255.0f * inten), (uint8_t)((75.0f + 115.0f * flashAmt) * inten), (uint8_t)(12.0f * flashAmt * inten));
                } else if ((st >= 9 && st <= 15) && smokeWisp > 0.08f) {
                    float coolMix = 1.0f - min(1.0f, smokeWisp / 0.65f);
                    float inten = 0.20f + 0.60f * smokeWisp;
                    fc = CRGB((uint8_t)((220.0f - 55.0f * coolMix) * inten), (uint8_t)((242.0f - 14.0f * coolMix) * inten), (uint8_t)(255.0f * inten));
                } else {
                    fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                    fc.nscale8_video(66);
                }
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }

    } else if ((effId == 55 || effId == 58) && NUM_LEDS >= 562) {
        // Lightning Bug Drifting Firefly Swarm on fairy strands
        // Half-speed dreamy cycle on effId 55: flashes bright white at peak, then fades out into glowing firefly green!
        uint32_t fCycleMs = (effId == 55)
            ? max((uint32_t)2800, (uint32_t)((beatMs * 90UL) / 10UL))
            : max((uint32_t)1400, (uint32_t)((beatMs * 45UL) / 10UL));
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t st = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                float seed = (float)((idx * 37 + st * 19) % 100) / 100.0f;
                float localP = fmodf(((float)elapsed / (float)fCycleMs) + seed, 1.0f);
                float glow = 0.0f;
                if (localP < 0.08f) glow = localP / 0.08f;
                else if (localP < 0.34f) glow = powf(1.0f - (localP - 0.08f) / 0.26f, 1.8f);
                CRGB fc;
                if (glow > 0.04f) {
                    if (effId == 55) {
                        // Peak = bright white; as glow fades out, R & B drop faster so it lingers into vivid firefly green!
                        uint8_t rr = (uint8_t)(255.0f * powf(glow, 2.2f));
                        uint8_t gg = (uint8_t)(255.0f * glow);
                        uint8_t bb = (uint8_t)(225.0f * powf(glow, 2.6f));
                        fc = CRGB(rr, gg, bb);
                    } else {
                        float inten = 0.15f + 0.85f * glow;
                        fc = CRGB((uint8_t)((210.0f + 45.0f * glow) * inten), (uint8_t)((240.0f + 15.0f * glow) * inten), (uint8_t)((45.0f + 90.0f * glow * glow) * inten));
                    }
                } else {
                    fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                    fc.nscale8_video(38);
                }
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }

    } else if (effId == 56 && NUM_LEDS >= 562) {
        // Lightning Bug Lift-Off Breeze on fairy strands
        uint32_t breezeMs = max((uint32_t)700, (uint32_t)(beatMs * 2UL));
        float bP = (float)(elapsed % breezeMs) / (float)breezeMs;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t st = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                float pos = (st <= 11) ? (float)st : (float)(24 - st);
                float wave = 0.5f + 0.5f * cosf(6.2831853f * ((pos / 12.0f) - bP * (dir >= 0 ? 1.0f : -1.0f)));
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                fc.nscale8_video((uint8_t)((0.26f + 0.68f * powf(wave, 1.6f)) * 255.0f));
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }

    } else if (effId == 57 && NUM_LEDS >= 562) {
        // Lightning Bug Marching Green Footprints: groups of 4 green LEDs (matching the 4 legs) slowly marching around the outside, rest dark!
        allowDarkFairyThisFrame = true;
        uint32_t marchStepMs = max((uint32_t)260, (uint32_t)((beatMs * 8UL) / 10UL));
        int head = (int)((elapsed / marchStepMs) % 50UL);
        if (dir < 0) head = (50 - head) % 50;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t st = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                int loopPos = (s == 0) ? (int)st : (25 + (int)st);
                int rel = (loopPos - head + 50) % 12;
                leds[idx] = (rel < 4) ? CRGB(10, 255, 35) : CRGB(0, 0, 0);
            }
        }
    } else if (effId == 62 && NUM_LEDS >= 562) {
        // Spinning Tires rolling golden-yellow wave on fairy strands
        uint32_t revMs = max((uint32_t)650, (uint32_t)((beatMs * 24UL) / 10UL));
        uint16_t head = (uint16_t)(((elapsed % revMs) * 25UL) / revMs);
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t st = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                int d = (dir >= 0) ? ((st - head + 25) % 25) : ((head - st + 25) % 25);
                CRGB fc = CRGB(255, 128, 0);
                fc.nscale8_video((d < 6) ? 255 : 58);
                leds[idx] = fc;
            }
        }
    } else if (effId == 63 && NUM_LEDS >= 562) {
        // Drum Curtain Reveal: dim golden-yellow frame with gentle center-out swell
        uint32_t cycleMs = max((uint32_t)2600, (uint32_t)(beatMs * 7UL));
        float p = (float)(elapsed % cycleMs) / (float)cycleMs;
        float swell = (p < 0.55f) ? (p / 0.55f) : ((p < 0.85f) ? 1.0f : (1.0f - (p - 0.85f) / 0.15f));
        uint8_t bri = (uint8_t)(48 + (uint8_t)(110.0f * swell));
        for (int offset = 0; offset < 25; offset++) {
            CRGB fc = CRGB(255, 128, 0);
            fc.nscale8_video(bri);
            leds[256 + offset] = fc;
            leds[537 + offset] = fc;
        }
    } else if (effId == 64 && NUM_LEDS >= 562) {
        // Spinning Turtle Lagoon Tide: bioluminescent aqua-emerald shimmer drifting along both fairy arcs
        uint32_t cycleMs = max((uint32_t)2000, (uint32_t)(beatMs * 4UL));
        float rawP = (float)(elapsed % cycleMs) / (float)cycleMs;
        float waveP = (dir >= 0) ? rawP : (1.0f - rawP);
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                bool isStrand1 = (s == 0);
                int idx = isStrand1 ? (256 + offset) : (537 + offset);
                uint8_t step = isStrand1
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                float pos = (step <= 11) ? (float)step : (float)(24 - step);
                float tide = 0.5f + 0.5f * sinf(6.2831853f * ((pos / 12.0f) - waveP));
                float crest = powf(tide, 1.6f);
                float inten = 0.16f + 0.84f * crest;
                CRGB fc(
                    (uint8_t)((12.0f + 45.0f * crest) * inten),
                    (uint8_t)((170.0f + 85.0f * crest) * inten),
                    (uint8_t)((215.0f + 40.0f * crest) * inten)
                );
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }

    } else if (effId == 65 && NUM_LEDS >= 562) {
        // Spinning Turtle Turbo Whirlpool Burst: slow-start 23s cubic ramp -> super-fast 2s finale counter-rotating 3-bulb aqua-white bars
        uint32_t loopEl = elapsed % 90000UL; uint32_t localMs = (loopEl >= 65000UL) ? ((loopEl - 65000UL) % 25000UL) : (loopEl % 25000UL);
        float tSec = (float)localMs * 0.001f;
        const float tRamp = 23.0f;
        const float wMin = 0.30f;
        const float wMax = 2.20f;
        float u = min(1.0f, tSec / tRamp);
        float u4 = u * u * u * u;
        float phaseRev = wMin * tSec + (wMax - wMin) * (tRamp / 4.0f) * u4 + ((tSec > tRamp) ? (wMax - wMin) * (tSec - tRamp) : 0.0f);
        float rawP = fmodf(phaseRev, 1.0f);
        float spinP = (dir >= 0) ? rawP : (1.0f - rawP);
        float phase6 = spinP * 6.0f;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                bool isStrand1 = (s == 0);
                int idx = isStrand1 ? (256 + offset) : (537 + offset);
                uint8_t step = isStrand1
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                bool isFront = (step <= 11);
                float pos = isFront ? (float)step : (float)(24 - step);
                bool sweepsUp = (isFront && isStrand1) || (!isFront && !isStrand1);
                float d = sweepsUp
                    ? fmodf(phase6 - pos + 24.0f, 6.0f)
                    : fmodf(pos + phase6 + 24.0f, 6.0f);
                float barAmt = 0.0f;
                if (d >= 5.3f) barAmt = (d - 5.3f) / 0.7f;
                else if (d <= 2.6f) barAmt = 1.0f;
                else if (d < 3.4f) barAmt = (3.4f - d) / 0.8f;
                float leadHot = (d <= 1.4f || d >= 5.3f) ? 1.0f : max(0.0f, 1.0f - (d - 1.4f) / 1.4f);
                float inten = 0.10f + 0.90f * barAmt;
                CRGB fc(
                    (uint8_t)min(255.0f, (45.0f + 210.0f * leadHot * barAmt) * inten),
                    (uint8_t)min(255.0f, (240.0f + 15.0f * leadHot * barAmt) * inten),
                    (uint8_t)min(255.0f, (205.0f + 50.0f * leadHot * barAmt) * inten)
                );
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }

    } else if (effId == 66 && NUM_LEDS >= 562) {
        // Pirate Ship Rogue Wave & Rise from Sea on Fairy Strands (12s cycle)
        uint32_t loopEl = elapsed % 90000UL; uint32_t localMs = (loopEl >= 35000UL) ? ((loopEl - 35000UL) % 12000UL) : (loopEl % 12000UL);
        float tSec = (float)localMs * 0.001f;
        float waterLineRow = 16.5f;
        if (tSec < 3.5f) {
            float u = tSec / 3.5f;
            waterLineRow = 16.5f - (u * u * (3.0f - 2.0f * u)) * 19.0f;
        } else if (tSec < 7.0f) {
            waterLineRow = -2.5f;
        } else if (tSec < 10.5f) {
            float u = (tSec - 7.0f) / 3.5f;
            waterLineRow = -2.5f + (u * u * (3.0f - 2.0f * u)) * 19.0f;
        }
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t step = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                float pos = (step <= 11) ? (float)step : (float)(24 - step); // 0 bottom -> 12 top
                float rowEq = 15.0f - (pos / 12.0f) * 14.0f;
                float depth = rowEq - waterLineRow;
                CRGB fc;
                if (depth >= 0.0f) {
                    float crest = max(0.0f, 1.0f - depth / 2.5f);
                    fc = CRGB((uint8_t)(crest * crest * 165.0f), (uint8_t)(70.0f + crest * 175.0f), 255);
                } else {
                    fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                    fc.nscale8_video(34); // Match pirate_waves dim gold frame so fairy lights never flash before being swallowed!
                }
                if (tSec < 1.2f) {
                    CRGB prevF = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                    prevF.nscale8_video(34);
                    if (step <= 3 || step >= 21) {
                        uint8_t x = (s == 0) ? pgm_read_byte(&FAIRY_STRAND1_PHYS_X[offset]) : pgm_read_byte(&FAIRY_STRAND2_PHYS_X[offset]);
                        uint8_t colEq = (uint8_t)(((uint16_t)(255 - x) * 15) / 255);
                        prevF = evalPirateOceanWavePixel(elapsed, bpm, -1, 15, colEq, true);
                    }
                    uint8_t bAmt = (uint8_t)((0.5f - 0.5f * cosf(3.14159265f * (tSec / 1.2f))) * 255.0f);
                    fc = blend(prevF, fc, bAmt);
                }
                if (fc == CRGB(0, 0, 0)) fc = CRGB(1, 1, 1);
                leds[idx] = fc;
            }
        }
    } else if (effId == 67 && NUM_LEDS >= 562) {
        // Pirate Ship Red Battle on Fairy Strands (16s cycle, ocean curve dark)
        uint32_t loopEl = elapsed % 90000UL; uint32_t localMs = (loopEl >= 57000UL) ? ((loopEl - 57000UL) % 16000UL) : (loopEl % 16000UL);
        float tSec = (float)localMs * 0.001f;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t step = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                if (step <= 3 || step >= 21) {
                    leds[idx] = CRGB::Black;
                } else if (tSec < 3.0f) {
                    float hitU = max(0.0f, (tSec - 0.5f) / 2.5f);
                    CRGB fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                    fc = blend(fc, CRGB(255, 0, 0), (uint8_t)(hitU * 255.0f));
                    fc.nscale8_video((uint8_t)(64 + hitU * 76.0f));
                    leds[idx] = fc;
                } else if (tSec >= 7.5f && tSec < 15.0f) {
                    int slot = (int)((tSec - 7.5f) / 0.44f);
                    float slotT = fmodf(tSec - 7.5f, 0.44f) / 0.44f;
                    uint8_t h = catalogHash8((uint32_t)(slot * 197 + step * 83));
                    float pop = (h > 185) ? expf(-slotT * 3.2f) : 0.0f;
                    float inten = 0.26f + 0.56f * pop;
                    leds[idx] = CRGB((uint8_t)(255.0f * inten), (uint8_t)(pop * 48.0f * inten), 0);
                } else if (tSec < 7.5f) {
                    float burst = expf(-fmodf(tSec - 3.0f, 1.125f) * 3.8f);
                    float inten = 0.18f + 0.70f * burst;
                    leds[idx] = CRGB((uint8_t)(255.0f * inten), (uint8_t)(burst * 45.0f * inten), 0);
                } else {
                    float settleU = max(0.0f, min(1.0f, tSec - 15.0f));
                    uint8_t blendAmt = (uint8_t)((0.5f - 0.5f * cosf(3.14159265f * settleU)) * 255.0f);
                    CRGB baseF = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                    baseF.nscale8_video(64);
                    leds[idx] = blend(CRGB(90, 20, 0), baseF, blendAmt);
                }
            }
        }
    } else if (effId == 68 && NUM_LEDS >= 562) {
        // Elliott Disappear on Fairy Strands (synced 6.5s cycle)
        uint32_t cycleMs = 6500;
        uint32_t loopEl = elapsed % 90000UL;
        uint32_t localMs = (loopEl >= 45000UL && loopEl < 65000UL) ? (loopEl - 45000UL) : loopEl;
        float p = (float)(localMs % cycleMs) / (float)cycleMs;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t step = (s == 0)
                    ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset])
                    : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                float rNorm = min(1.0f, fabsf((float)step - 12.0f) / 12.0f);
                float vis = 1.0f;
                const float band = 0.22f;
                if (p < 0.28f) {
                    float thresh = 1.22f - (p / 0.28f) * 1.44f;
                    float diff = thresh - rNorm;
                    if (diff <= 0.0f) vis = 0.0f;
                    else if (diff < band) vis = diff / band;
                } else if (p < 0.59f) {
                    vis = 0.0f;
                } else if (p < 0.87f) {
                    float thresh = -0.22f + ((p - 0.59f) / 0.28f) * 1.44f;
                    float diff = thresh - rNorm;
                    if (diff <= 0.0f) vis = 0.0f;
                    else if (diff < band) vis = diff / band;
                }
                if (vis <= 0.01f) {
                    leds[idx] = CRGB::Black;
                } else {
                    CRGB fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                    fc.nscale8_video((uint8_t)(vis * 235.0f));
                    leds[idx] = fc;
                }
            }
        }
    } else if (effId == 69 && NUM_LEDS >= 562) {
        uint32_t loopEl = elapsed % 90000UL;
        uint32_t localMs = (loopEl >= 15000UL && loopEl < 33000UL) ? (loopEl - 15000UL) : loopEl;
        float tSec = (float)(localMs % 9000UL) * 0.001f;
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                if (tSec < 1.2f) { leds[idx] = CRGB::Black; continue; }
                uint8_t step = (s == 0) ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset]) : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                float yStep = (float)step / 24.0f;
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                if (tSec < 3.0f) {
                    float vis = (yStep > 0.62f) ? min(1.0f, ((tSec - 1.2f) / 1.8f) * 1.5f) : 0.0f;
                    fc.nscale8_video((uint8_t)(vis * 190.0f));
                    leds[idx] = fc;
                } else if (tSec < 5.4f) {
                    float frontY = 0.65f - ((tSec - 3.0f) / 2.4f) * 0.72f;
                    float vis = (yStep >= frontY) ? min(1.0f, (yStep - frontY) / 0.15f) : 0.0f;
                    fc.nscale8_video((uint8_t)(vis * 204.0f));
                    leds[idx] = fc;
                } else {
                    float fwT = tSec - 5.4f;
                    float nx = (s == 0) ? 0.82f : 0.18f;
                    float ny = 1.0f - yStep;
                    const float t0s[4] = { 0.0f, 0.8f, 1.6f, 2.3f };
                    const float cxs[4] = { 0.28f, 0.72f, 0.45f, 0.65f };
                    const float cys[4] = { 0.28f, 0.25f, 0.48f, 0.62f };
                    const CRGB cols[4] = { CRGB(255,255,255), CRGB(255,45,55), CRGB(60,145,255), CRGB(255,215,70) };
                    float bestAmt = 0.0f;
                    CRGB fwCol = CRGB::White;
                    for (int bi = 0; bi < 4; bi++) {
                        float age = fwT - t0s[bi];
                        if (age >= 0.0f && age < 1.25f) {
                            float rad = (age / 1.25f) * 0.46f;
                            float d = sqrtf((nx - cxs[bi]) * (nx - cxs[bi]) + (ny - cys[bi]) * (ny - cys[bi]));
                            float ring = expf(-((d - rad) * (d - rad)) / (0.09f * 0.09f));
                            float fade = powf(1.0f - age / 1.25f, 1.3f);
                            float amt = min(1.0f, ring * fade * 1.25f);
                            if (amt > bestAmt) { bestAmt = amt; fwCol = cols[bi]; }
                        }
                    }
                    fc = blend(fc, fwCol, (uint8_t)(bestAmt * 255.0f));
                    fc.nscale8_video((uint8_t)(min(1.0f, 0.72f + bestAmt * 0.28f) * 255.0f));
                    leds[idx] = fc;
                }
            }
        }
    } else if (effId == 70 && NUM_LEDS >= 562) {
        uint32_t cycleMs = 3000;
        float tSec = (float)(elapsed % cycleMs) * 0.001f;
        uint32_t burstIdx = elapsed / cycleMs;
        const CRGB pal[4] = { CRGB(255,45,55), CRGB(255,255,255), CRGB(50,140,255), CRGB(255,215,65) };
        for (int offset = 0; offset < 25; offset++) {
            for (int s = 0; s < 2; s++) {
                int idx = (s == 0) ? (256 + offset) : (537 + offset);
                uint8_t step = (s == 0) ? pgm_read_byte(&FAIRY_STRAND1_SPATIAL_STEP[offset]) : pgm_read_byte(&FAIRY_STRAND2_SPATIAL_STEP[offset]);
                float nx = (s == 0) ? 0.88f : 0.12f;
                float ny = 1.0f - ((float)step / 24.0f);
                float bestAmt = 0.0f;
                CRGB bestCol = CRGB::White;
                for (int b = 0; b < 3; b++) {
                    float subAge = tSec - (float)b * 0.85f;
                    if (subAge >= 0.0f && subAge < 1.35f) {
                        uint32_t seed = burstIdx * 3UL + (uint32_t)b;
                        float cx = 0.20f + 0.60f * ((float)catalogHash8(seed * 29UL + 7UL) / 255.0f);
                        float cy = 0.18f + 0.50f * ((float)catalogHash8(seed * 47UL + 13UL) / 255.0f);
                        float rad = (subAge / 1.35f) * 0.52f;
                        float d = sqrtf((nx - cx) * (nx - cx) + (ny - cy) * (ny - cy));
                        float ring = expf(-((d - rad) * (d - rad)) / (0.10f * 0.10f));
                        float fade = powf(1.0f - subAge / 1.35f, 1.25f);
                        float amt = min(1.0f, ring * fade * 1.35f);
                        if (amt > bestAmt) { bestAmt = amt; bestCol = pal[(seed + (uint32_t)b) & 3]; }
                    }
                }
                CRGB fc = getFloatFairyBulbColor(myFloatNumber, (s == 0) ? 1 : 2, offset);
                fc = blend(fc, bestCol, (uint8_t)(bestAmt * 255.0f));
                fc.nscale8_video((uint8_t)(min(1.0f, 0.48f + bestAmt * 0.52f) * 255.0f));
                leds[idx] = fc;
            }
        }
    }
#endif
    return true;
}

void renderAmbientFallback(uint32_t now) {
#if defined(AMBIENT_FALLBACK_PATTERN) && (AMBIENT_FALLBACK_PATTERN >= 20) && (AMBIENT_FALLBACK_PATTERN <= 70)
    if (renderCatalogEffect20to32(AMBIENT_FALLBACK_PATTERN, COSTUME_SPEED_BPM, now, 0, COSTUME_AMBIENT_DIRECTION)) return;
#endif
    uint32_t beatMs = 60000 / max((uint16_t)20, (uint16_t)COSTUME_SPEED_BPM);
    int activeCount = isCurrentFloatMatrix16x16() ? getMatrixActiveLedCount() : FRONT_LEDS;
#if defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_BREATHING_GLOW) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_BREATHING_GLOW)
    uint8_t breath = beatsin8(COSTUME_SPEED_BPM / 2, 40, 255);
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_COMET) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_COMET)
    uint32_t passMs = max((uint32_t)900, (uint32_t)(beatMs * 3 / 2));
    uint8_t cometHead = (uint8_t)(((uint64_t)now * FRONT_LEDS / passMs) % FRONT_LEDS);
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_SCANNER) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_SCANNER)
    uint8_t scanPos = beatsin8(COSTUME_SPEED_BPM / 2, 0, FRONT_LEDS - 1);
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_COLOR_WIPE) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_COLOR_WIPE)
    uint32_t wipeCycle = now % (beatMs * 4);
    float wipeProg = (float)wipeCycle / (float)(beatMs * 4);
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_PISTON_CHUG) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_PISTON_CHUG)
    uint8_t chugStep = ((now / max((uint32_t)20, beatMs / 2)) % 4);
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_FLASHLIGHT) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_FLASHLIGHT)
    uint32_t speedTime = (uint64_t)now * COSTUME_SPEED_BPM / 60;
    uint8_t roamWarp = (uint8_t)(speedTime / 8);
#if defined(COSTUME_AMBIENT_DIRECTION) && (COSTUME_AMBIENT_DIRECTION < 0)
    uint8_t roamX = 128 + ((int8_t)(sin8(roamWarp * 2) - 128) * 85 / 128) - ((int8_t)(sin8(roamWarp * 5) - 128) * 35 / 128);
#else
    uint8_t roamX = 128 + ((int8_t)(sin8(roamWarp * 2) - 128) * 85 / 128) + ((int8_t)(sin8(roamWarp * 5) - 128) * 35 / 128);
#endif
    uint8_t roamY = 128 + ((int8_t)(cos8(roamWarp * 2) - 128) * 80 / 128) + ((int8_t)(sin8(roamWarp * 4) - 128) * 40 / 128);
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_MOUSE_SCAMPER) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_MOUSE_SCAMPER)
    uint32_t scamperPassMs = max((uint32_t)700, (uint32_t)(beatMs * 3 / 2));
    uint8_t tCurr = (uint8_t)(((uint64_t)now * 256 / scamperPassMs) * 2);
#if defined(COSTUME_AMBIENT_DIRECTION) && (COSTUME_AMBIENT_DIRECTION < 0)
    int8_t mouseDir = -1;
#else
    int8_t mouseDir = 1;
#endif
    uint8_t headX = 128 + ((int8_t)(sin8(tCurr * 11 / 10 * mouseDir) - 128) * 85 / 128) + ((int8_t)(sin8(tCurr * 23 / 10) - 128) * 35 / 128);
    uint8_t headY = 128 + ((int8_t)(cos8(tCurr * 8 / 10) - 128) * 80 / 128) + ((int8_t)(sin8(tCurr * 19 / 10 * mouseDir) - 128) * 40 / 128);
#endif

    for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
        if (i >= activeCount) {
            leds[i] = CRGB::Black;
            continue;
        }
#if defined(COSTUME_AMBIENT_COLOR_MODE) && (COSTUME_AMBIENT_COLOR_MODE == 1)
        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
        CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#elif defined(COSTUME_AMBIENT_COLOR_MODE) && (COSTUME_AMBIENT_COLOR_MODE == 2)
        CRGB baseColor = CRGB(255, 210, 120);
#elif defined(COSTUME_AMBIENT_COLOR_MODE) && (COSTUME_AMBIENT_COLOR_MODE == 3) && defined(AMBIENT_CUSTOM_COLOR_RGB)
        CRGB baseColor = AMBIENT_CUSTOM_COLOR_RGB;
#elif defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
        CRGB baseColor = ARTWORK_PALETTE[i];
#elif defined(HAS_DEFAULT_FLOAT_PALETTES) && HAS_DEFAULT_FLOAT_PALETTES
        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
        CRGB baseColor = (i < 256) ? DEFAULT_FLOAT_PALETTES[floatIdx][i] : FLEET_ROSTER_INFO[floatIdx].color;
#else
        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
        CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#endif

#if defined(COSTUME_AMBIENT_DIRECTION) && (COSTUME_AMBIENT_DIRECTION < 0)
        int effIdx = FRONT_LEDS - 1 - i;
#else
        int effIdx = i;
#endif

#if defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_PHOTO_MODE) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_PHOTO_MODE)
        leds[i] = baseColor;
        if (myFloatNumber == 5 && isCurrentFloatMatrix16x16()) {
            matrixBacklightScaleOverride = 242;
            uint8_t winCount = 65;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
            winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
            uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
            winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
            if (i < winCount) {
                uint8_t physIdx = getMatrixPhysicalIndex(i);
                uint8_t pRow = physIdx / 16;
                uint8_t pCol = (pRow % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
                if (isPirateShipOceanWindow(pRow, pCol)) {
                    leds[i] = CRGB::Black;
                } else if (!(baseColor == CRGB(0, 0, 0))) {
                    applyPirateShipDimmedWindow(leds[i], 50);
                }
            }
        }
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_BREATHING_GLOW) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_BREATHING_GLOW)
        baseColor.nscale8_video(breath);
        leds[i] = baseColor;
        if (COSTUME_SPARKLE_RATE > 0 && random16(10000) < (uint16_t)(COSTUME_SPARKLE_RATE * 100)) {
            leds[i] = getSparkleColor();
        }
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_COMET) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_COMET)
        int dist = (cometHead - effIdx + FRONT_LEDS) % FRONT_LEDS;
        if (dist < 18) {
            uint8_t fade = 255 - (dist * 14);
            CRGB c = baseColor;
            c.nscale8_video(fade);
            if (dist == 0) c += CRGB(120, 120, 120);
            leds[i] = c;
        } else {
            CRGB dim = baseColor;
            dim.nscale8_video(20);
            leds[i] = dim;
        }
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_SCANNER) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_SCANNER)
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
        uint8_t ledX = pgm_read_byte(&SPATIAL_X_BYTE[i]);
        uint8_t scanPos = beatsin8(COSTUME_SPEED_BPM / 2, 10, 245);
        int dist = abs((int)ledX - (int)scanPos);
        if (dist < 26) {
            uint8_t fade = 255 - (dist * 9);
            CRGB c = baseColor;
            c.nscale8_video(fade);
            if (dist < 8) c += CRGB(100, 100, 100);
            leds[i] = c;
        } else {
            CRGB dim = baseColor;
            dim.nscale8_video(25);
            leds[i] = dim;
        }
#else
        int dist = abs(effIdx - scanPos);
        if (dist < 6) {
            uint8_t fade = 255 - (dist * 42);
            CRGB c = baseColor;
            c.nscale8_video(fade);
            if (dist == 0) c += CRGB(100, 100, 100);
            leds[i] = c;
        } else {
            CRGB dim = baseColor;
            dim.nscale8_video(25);
            leds[i] = dim;
        }
#endif
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_COLOR_WIPE) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_COLOR_WIPE)
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
        uint8_t effRank = pgm_read_byte(&SPATIAL_RANK_Y[i]);
#if defined(COSTUME_AMBIENT_DIRECTION) && (COSTUME_AMBIENT_DIRECTION < 0)
        effRank = (FRONT_LEDS - 1) - effRank;
#endif
#else
        int effRank = effIdx;
#endif
        if (wipeProg < 0.40f) {
            float litHead = (wipeProg / 0.40f) * FRONT_LEDS;
            leds[i] = (effRank <= (int)litHead) ? baseColor : CRGB::Black;
        } else if (wipeProg < 0.58f) {
            leds[i] = baseColor;
        } else if (wipeProg < 0.88f) {
            float offHead = ((wipeProg - 0.58f) / 0.30f) * FRONT_LEDS;
            leds[i] = (effRank <= (int)offHead) ? CRGB::Black : baseColor;
        } else {
            leds[i] = CRGB::Black;
        }
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_PIXIE_DUST) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_PIXIE_DUST)
        uint8_t wave = beatsin8(COSTUME_SPEED_BPM / 4, 80, 210, 0, i * 4);
        baseColor.nscale8_video(wave);
        uint16_t sparkleThreshold = map(COSTUME_SPEED_BPM, 20, 180, 6, 28);
        if (random16(1000) < sparkleThreshold) {
            leds[i] = getSparkleColor();
        } else {
            leds[i] = baseColor;
        }
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_FILAMENT_GLOW) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_FILAMENT_GLOW)
        uint32_t speedTime = (uint64_t)now * COSTUME_SPEED_BPM / 60;
        uint8_t drift = inoise8(i * 40, speedTime / 16);
        uint8_t bright = map(drift, 0, 255, 170, 255);
        baseColor.nscale8_video(bright);
#if !(defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE)
        baseColor.r = qadd8(baseColor.r, 20);
        baseColor.b = qsub8(baseColor.b, 35);
#endif
        leds[i] = baseColor;
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_CANDLE_FLICKER) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_CANDLE_FLICKER)
        uint32_t speedTime = (uint64_t)now * COSTUME_SPEED_BPM / 60;
        uint8_t flick = inoise8(i * 35, speedTime / 18);
        uint8_t bright = map(flick, 0, 255, 110, 255);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
        CRGB flame = ARTWORK_PALETTE[i];
#else
        CRGB flame = CRGB(255, 150, 30);
#endif
        flame.nscale8_video(bright);
        leds[i] = flame;
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_TIDAL_RIPPLE) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_TIDAL_RIPPLE)
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
        uint8_t rad = pgm_read_byte(&SPATIAL_RADIUS_BYTE[i]);
        uint8_t wave = beatsin8(COSTUME_SPEED_BPM / 2, 40, 255, 0, rad);
        baseColor.nscale8_video(wave);
        leds[i] = baseColor;
#else
        uint8_t wave = beatsin8(COSTUME_SPEED_BPM / 2, 40, 255, 0, abs(i - (FRONT_LEDS / 2)) * 8);
        baseColor.nscale8_video(wave);
        leds[i] = baseColor;
#endif
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_PISTON_CHUG) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_PISTON_CHUG)
        if (chugStep == 0 || chugStep == 2) {
            leds[i] = baseColor + CRGB(70, 70, 70);
        } else {
            baseColor.nscale8_video(60);
            leds[i] = baseColor;
        }
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_RAINBOW_CYCLE) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_RAINBOW_CYCLE)
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
        uint8_t ledX = pgm_read_byte(&SPATIAL_X_BYTE[i]);
        uint8_t ledY = pgm_read_byte(&SPATIAL_Y_BYTE[i]);
        uint8_t spatialPos = (uint8_t)(((uint16_t)ledX * 180 + (uint16_t)ledY * 76) / 256);
#else
        uint8_t spatialPos = (uint8_t)(i * 256 / FRONT_LEDS);
#endif
        uint8_t hueOffset = (uint8_t)(((now) * 256 / beatMs) % 256);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
        uint8_t wave = sin8(hueOffset + spatialPos);
        uint8_t bright = map(wave, 0, 255, 90, 255);
        CRGB c = ARTWORK_PALETTE[i];
        c.nscale8_video(bright);
        if (wave > 220) {
            uint8_t spark = (wave - 220) * 4;
            c += CRGB(spark / 3, spark / 3, spark / 3);
        }
        leds[i] = c;
#else
#if defined(COSTUME_AMBIENT_DIRECTION) && (COSTUME_AMBIENT_DIRECTION < 0)
        leds[i] = CHSV(hueOffset - spatialPos, 240, 255);
#else
        leds[i] = CHSV(hueOffset + spatialPos, 240, 255);
#endif
#endif
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_MARQUEE) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_MARQUEE)
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
        uint8_t effRank = pgm_read_byte(&SPATIAL_RANK_Y[i]);
#else
        uint8_t effRank = i;
#endif
#if defined(COSTUME_AMBIENT_DIRECTION) && (COSTUME_AMBIENT_DIRECTION < 0)
        uint8_t step = 3 - (((now * 3) / beatMs) % 3);
#else
        uint8_t step = ((now * 3) / beatMs) % 3;
#endif
        if ((effRank + step) % 3 == 0) {
            leds[i] = CRGB(255, 200, 40);
        } else {
            leds[i] = CRGB(15, 12, 5);
        }
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_FLASHLIGHT) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_FLASHLIGHT)
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
        uint8_t ledX = pgm_read_byte(&SPATIAL_X_BYTE[i]);
        uint8_t ledY = pgm_read_byte(&SPATIAL_Y_BYTE[i]);
        int16_t dx = (int16_t)ledX - (int16_t)roamX;
        int16_t dy = (int16_t)ledY - (int16_t)roamY;
        uint16_t distSq = (dx * dx + dy * dy);
        if (distSq < 550) {
            uint8_t fade = 255 - (distSq * 255 / 550);
            CRGB c = baseColor;
            c.nscale8_video(fade);
            if (distSq < 110) c += CRGB(100, 100, 100);
            leds[i] = c;
        } else {
            CRGB dim = baseColor;
            dim.nscale8_video(20);
            leds[i] = dim;
        }
#else
        int dist = abs(effIdx - ((now / max((uint32_t)10, beatMs / 8)) % FRONT_LEDS));
        if (dist < 8) {
            uint8_t fade = 255 - (dist * 30);
            CRGB c = baseColor;
            c.nscale8_video(fade);
            if (dist == 0) c += CRGB(100, 100, 100);
            leds[i] = c;
        } else {
            CRGB dim = baseColor;
            dim.nscale8_video(20);
            leds[i] = dim;
        }
#endif
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_MOUSE_SCAMPER) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_MOUSE_SCAMPER)
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
        uint8_t ledX = pgm_read_byte(&SPATIAL_X_BYTE[i]);
        uint8_t ledY = pgm_read_byte(&SPATIAL_Y_BYTE[i]);
        int16_t dx = (int16_t)ledX - (int16_t)headX;
        int16_t dy = (int16_t)ledY - (int16_t)headY;
        uint16_t dHeadSq = (dx * dx + dy * dy);

        // Check historical path behind the head (long graceful tail)
        uint8_t maxTailFade = 0;
        for (uint8_t s = 1; s <= 16; s++) {
            uint8_t tPast = tCurr - (s * 5 * mouseDir);
            uint8_t pastX = 128 + ((int8_t)(sin8(tPast * 11 / 10 * mouseDir) - 128) * 85 / 128) + ((int8_t)(sin8(tPast * 23 / 10) - 128) * 35 / 128);
            uint8_t pastY = 128 + ((int8_t)(cos8(tPast * 8 / 10) - 128) * 80 / 128) + ((int8_t)(sin8(tPast * 19 / 10 * mouseDir) - 128) * 40 / 128);
            int16_t pdx = (int16_t)ledX - (int16_t)pastX;
            int16_t pdy = (int16_t)ledY - (int16_t)pastY;
            uint16_t pDistSq = (pdx * pdx + pdy * pdy);
            if (pDistSq < 130) {
                uint8_t tube = 255 - (pDistSq * 255 / 130);
                uint8_t age = 255 - (s * 12);
                uint8_t cand = ((uint16_t)tube * age) / 255;
                if (cand > maxTailFade) maxTailFade = cand;
            }
        }

        if (dHeadSq < 45) {
            CRGB c = baseColor + CRGB(150, 150, 150);
            leds[i] = c;
        } else if (maxTailFade > 15) {
            CRGB c = baseColor;
            c.nscale8_video(maxTailFade);
            leds[i] = c;
        } else {
            CRGB dim = baseColor;
            dim.nscale8_video(20);
            leds[i] = dim;
        }
#else
        int dist = (tCurr - effIdx + FRONT_LEDS) % FRONT_LEDS;
        if (dist < 12) {
            CRGB c = baseColor;
            c.nscale8_video(255 - dist * 20);
            if (dist == 0) c += CRGB(140, 140, 140);
            leds[i] = c;
        } else {
            CRGB dim = baseColor;
            dim.nscale8_video(20);
            leds[i] = dim;
        }
#endif
#elif defined(AMBIENT_FALLBACK_PATTERN) && defined(COSTUME_PATTERN_OFF) && (AMBIENT_FALLBACK_PATTERN == COSTUME_PATTERN_OFF)
        leds[i] = CRGB::Black;
#else
        // Default: Steady Sparkle – artwork colors with occasional starlight (skip OFF rgb(0,0,0) sky/ocean windows)
        bool isPirateShipMat = (myFloatNumber == 5 && isCurrentFloatMatrix16x16());
        bool isPirateOcean = false;
        if (isPirateShipMat) {
            matrixBacklightScaleOverride = 242; // Boost Pirate Ship backlit LEDs (~95% HW) to balance dense ship windows
            uint8_t winCount = 65;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
            winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
            uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
            winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
            if (i < winCount) {
                uint8_t physIdx = getMatrixPhysicalIndex(i);
                uint8_t pRow = physIdx / 16;
                uint8_t pCol = (pRow % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);
                if (isPirateShipOceanWindow(pRow, pCol) && !(pRow == 13 && pCol >= 3 && pCol <= 13)) {
                    isPirateOcean = true;
                }
            }
        }
        if (isPirateOcean) {
            leds[i] = CRGB::Black; // Keep Pirate Ship ocean water strictly OFF in baseline mode
        } else {
            if (myFloatNumber == 8) {
                uint32_t tick = now / 220;
                uint8_t h = catalogHash8((uint32_t)i * 37U + tick * 101U);
                if (!(baseColor == CRGB(0, 0, 0)) && h > 253) {
                    leds[i] = CRGB(255, 255, 255);
                } else {
                    baseColor.nscale8_video(135); // Calm ~53% baseline so white sparkles pop cleanly on white/red/yellow cells
                    leds[i] = baseColor;
                }
            } else {
                leds[i] = baseColor;
                if (!(baseColor == CRGB(0, 0, 0)) && COSTUME_SPARKLE_RATE > 0 && random16(10000) < (uint16_t)(COSTUME_SPARKLE_RATE * 100)) {
                    leds[i] = getSparkleColor();
                }
            }
            if (isPirateShipMat && !(baseColor == CRGB(0, 0, 0))) {
                uint8_t winCount = 65;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
                winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
                uint8_t fIdxW = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[fIdxW]);
#endif
                if (i < winCount) {
                    applyPirateShipDimmedWindow(leds[i], 50); // Dim Pirate Ship baseline windows (~10% HW) with gold low-PWM compensation
                }
            }
        }
#endif
    }
}

void runAutonomousShowSequence(uint32_t now) {
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(ACTIVE_COSTUME_PATTERN) && (ACTIVE_COSTUME_PATTERN == COSTUME_PATTERN_FIREWORKS)
    renderFireworks(now);
    duplicateFrontToBack();
    FastLED.show();
    delay(15);
    return;
#endif

    if (autonomousShowStartTime == 0) {
        autonomousShowStartTime = now;
    }
#if defined(FLEET_BUILD) && FLEET_BUILD && defined(HAS_FLEET_SOLO_CUES) && HAS_FLEET_SOLO_CUES
    uint8_t soloFloatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    uint32_t activeLoopMs = pgm_read_dword(&FLOAT_SOLO_LOOP_MS[soloFloatIdx]);
    if (activeLoopMs < 5000) activeLoopMs = 90000;
    uint32_t seqTime = (now - autonomousShowStartTime) % activeLoopMs;
#else
    uint32_t seqTime = (now - autonomousShowStartTime) % SHOW_LOOP_MS;
#endif
    useCustomBackActive = false;

#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
    // Clear prior frame's wire-swapped fairy pixels before rendering cues or ambient patterns
    for (int f = 256; f <= 280; f++) leds[f] = CRGB::Black;
    for (int f = 537; f <= 561; f++) leds[f] = CRGB::Black;
#endif

#if (defined(FLEET_BUILD) && FLEET_BUILD && defined(HAS_FLEET_SOLO_CUES) && HAS_FLEET_SOLO_CUES) || (defined(ACTIVE_COSTUME_PATTERN) && (ACTIVE_COSTUME_PATTERN == COSTUME_PATTERN_AUTONOMOUS_90S))
    // ------------------------------------------------------------------------
    // 90-SECOND THEATRICAL SHOW ROUTINE (Compiled Timeline Cues)
    // ------------------------------------------------------------------------
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
    if (MAX_LEDS_CAPACITY >= 562) {
        fill_solid(leds + 256, 25, CRGB::Black);
        fill_solid(leds + 537, 25, CRGB::Black);
    }
#endif
#if (defined(FLEET_BUILD) && FLEET_BUILD && defined(HAS_FLEET_SOLO_CUES) && HAS_FLEET_SOLO_CUES) || (defined(HAS_CUSTOM_SEQUENCE_CUES) && HAS_CUSTOM_SEQUENCE_CUES)
    bool cueHandled = false;
#if defined(FLEET_BUILD) && FLEET_BUILD && defined(HAS_FLEET_SOLO_CUES) && HAS_FLEET_SOLO_CUES
    int totalSoloCues = (int)pgm_read_byte(&FLOAT_SOLO_CUE_COUNT[soloFloatIdx]);
    if (totalSoloCues > FLEET_MAX_SOLO_CUES) totalSoloCues = FLEET_MAX_SOLO_CUES;
    for (int c = 0; c < totalSoloCues; c++) {
        uint32_t sMs = pgm_read_dword(&FLOAT_SOLO_CUES[soloFloatIdx][c].startMs);
        uint32_t eMs = pgm_read_dword(&FLOAT_SOLO_CUES[soloFloatIdx][c].endMs);
        if (seqTime >= sMs && seqTime < eMs) {
            uint8_t eff = pgm_read_byte(&FLOAT_SOLO_CUES[soloFloatIdx][c].effect);
            uint16_t bpm = pgm_read_word(&FLOAT_SOLO_CUES[soloFloatIdx][c].speedBpm);
#else
    for (int c = 0; c < CUSTOM_SEQUENCE_CUE_COUNT; c++) {
        uint32_t sMs = pgm_read_dword(&CUSTOM_SEQUENCE_CUES[c].startMs);
        uint32_t eMs = pgm_read_dword(&CUSTOM_SEQUENCE_CUES[c].endMs);
        if (seqTime >= sMs && seqTime < eMs) {
            uint8_t eff = pgm_read_byte(&CUSTOM_SEQUENCE_CUES[c].effect);
            uint16_t bpm = pgm_read_word(&CUSTOM_SEQUENCE_CUES[c].speedBpm);
#endif
            if (eff == 1) { // breathe / pulse
                uint32_t beatMs = 60000 / max((uint16_t)20, bpm);
                float normTime = (float)(now - autonomousShowStartTime) / (float)beatMs;
                float sine = sinf(normTime * 6.2831853f) * 0.5f + 0.5f;
                // High contrast smooth pulse from 15% dim to 100% radiant full power
                float breathFactor = 0.15f + 0.85f * sine;
                uint8_t breathScale = (uint8_t)(breathFactor * 255.0f);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB baseColor = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    baseColor.nscale8_video(breathScale);
                    leds[i] = baseColor;
                }
            } else if (eff == 2) { // fire_breath
                renderFireworks(now);
            } else if (eff == 3) { // traveling_wave
#if defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE
                uint16_t waveCycleMs = max((uint16_t)1400, (uint16_t)((60000 / max((uint16_t)20, bpm)) * 3));
                uint16_t waveHead = (uint16_t)(((now % waveCycleMs) * 1000) / waveCycleMs);
                for (int i = 0; i < NUM_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    uint16_t pos = getCostumePacedLoopPosition(i);
                    int16_t diff = abs((int16_t)pos - (int16_t)waveHead);
                    int16_t circDist = min(diff, (int16_t)(1000 - diff));
                    if (circDist < 85) { // 8.5% wave width (~4 fairy LEDs, ~45 panel pixels)
                        uint8_t intensity = map(circDist, 0, 85, 255, 60);
                        leds[i] = CRGB(intensity, (uint8_t)(intensity * 0.86), (uint8_t)(intensity * 0.45));
                    } else {
                        leds[i] = CRGB(15, 10, 4);
                    }
                }
#elif defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                uint8_t waveCenter = (uint8_t)(((now / 8) * max((uint16_t)20, bpm) / 120) % 256);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    CRGB c = ARTWORK_PALETTE[i];
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
                    uint8_t pos = pgm_read_byte(&SPATIAL_X_BYTE[i]);
#else
                    uint8_t pos = (uint8_t)(i * 255 / max(1, FRONT_LEDS - 1));
#endif
                    uint8_t dist = abs((int)pos - (int)waveCenter);
                    if (dist < 48) {
                        uint8_t boost = 255 - (dist * 3);
                        c.nscale8_video(boost);
                        if (dist < 10) c += CRGB(65, 65, 65);
                        leds[i] = c;
                    } else {
                        c.nscale8_video(100); // Preserve 40% true artwork color outside wave crest
                        leds[i] = c;
                    }
                }
#else
                uint32_t waveTimer = now % 3000;
                uint8_t waveHeadPos = map(waveTimer, 0, 3000, 0, FRONT_LEDS - 1);
                renderTravelingWave(myFloatNumber, waveHeadPos);
#endif
            } else if (eff == 4) { // chase / marquee
                uint8_t step = (now / 120) % FRONT_LEDS;
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    int dist = (i - step + FRONT_LEDS) % FRONT_LEDS;
                    if (dist < 8) {
                        leds[i] = CRGB(255, 255, 220);
                    } else {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                        CRGB dim = ARTWORK_PALETTE[i];
#else
                        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                        CRGB dim = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                        dim.nscale8_video(60);
                        leds[i] = dim;
                    }
                }
            } else if (eff == 5) { // photo_mode / off — solid artwork, zero sparkle
                int photoCount = isCurrentFloatMatrix16x16() ? getMatrixActiveLedCount() : FRONT_LEDS;
                uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    if (i >= photoCount) {
                        leds[i] = CRGB::Black;
                    } else {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                        leds[i] = ARTWORK_PALETTE[i];
#elif defined(HAS_DEFAULT_FLOAT_PALETTES) && HAS_DEFAULT_FLOAT_PALETTES
                        leds[i] = (i < 256) ? DEFAULT_FLOAT_PALETTES[floatIdx][i] : FLEET_ROSTER_INFO[floatIdx].color;
#else
                        leds[i] = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    }
                    // No sparkle — perfect for photo moments
                }
                applyPirateShipPhotoBalance(photoCount);
            } else if (eff == 6) { // fireworks
                renderFireworks(now);
            } else if (eff == 7) { // flash_slow — slow on/off blink (bpm controls speed)
                uint32_t beatMs = 60000 / max((uint16_t)20, bpm);
                bool lit = (((now - autonomousShowStartTime) / beatMs) % 2 == 0);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB baseColor = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    leds[i] = lit ? baseColor : CRGB::Black;
                }
            } else if (eff == 8) { // comet / chase
                uint32_t beatMs = 60000 / max((uint16_t)20, bpm);
                uint8_t cometHead = ((now / max((uint32_t)10, beatMs / 8)) % FRONT_LEDS);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    int dist = (cometHead - i + FRONT_LEDS) % FRONT_LEDS;
                    if (dist < 10) {
                        uint8_t fade = 255 - (dist * 25);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                        CRGB c = ARTWORK_PALETTE[i];
#else
                        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                        CRGB c = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                        c.nscale8_video(fade);
                        if (dist == 0) c += CRGB(120, 120, 120);
                        leds[i] = c;
                    } else {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                        CRGB dim = ARTWORK_PALETTE[i];
#else
                        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                        CRGB dim = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                        dim.nscale8_video(25);
                        leds[i] = dim;
                    }
                }
            } else if (eff == 9) { // scanner
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
                uint8_t scanPos = beatsin8(bpm / 2, 10, 245);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    uint8_t ledX = pgm_read_byte(&SPATIAL_X_BYTE[i]);
                    int dist = abs((int)ledX - (int)scanPos);
                    if (dist < 26) {
                        uint8_t fade = 255 - (dist * 9);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                        CRGB c = ARTWORK_PALETTE[i];
#else
                        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                        CRGB c = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                        c.nscale8_video(fade);
                        if (dist < 8) c += CRGB(100, 100, 100);
                        leds[i] = c;
                    } else {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                        CRGB dim = ARTWORK_PALETTE[i];
#else
                        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                        CRGB dim = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                        dim.nscale8_video(25);
                        leds[i] = dim;
                    }
                }
#else
                uint8_t scanPos = beatsin8(bpm / 2, 0, FRONT_LEDS - 1);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    int dist = abs(i - scanPos);
                    if (dist < 6) {
                        uint8_t fade = 255 - (dist * 42);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                        CRGB c = ARTWORK_PALETTE[i];
#else
                        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                        CRGB c = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                        c.nscale8_video(fade);
                        if (dist == 0) c += CRGB(100, 100, 100);
                        leds[i] = c;
                    } else {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                        CRGB dim = ARTWORK_PALETTE[i];
#else
                        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                        CRGB dim = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                        dim.nscale8_video(25);
                        leds[i] = dim;
                    }
                }
#endif
            } else if (eff == 10) { // write_on_off / color_wipe
                uint32_t totalCycleMs = (60000 / max((uint16_t)20, bpm)) * 4;
                uint32_t progressMs = (now - autonomousShowStartTime) % totalCycleMs;
                float progress = (float)progressMs / (float)totalCycleMs;
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB baseColor = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#endif
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
                    uint8_t effRank = pgm_read_byte(&SPATIAL_RANK_Y[i]);
#else
                    uint8_t effRank = i;
#endif
                    if (progress < 0.40f) {
                        float litHead = (progress / 0.40f) * FRONT_LEDS;
                        leds[i] = (effRank <= (int)litHead) ? baseColor : CRGB::Black;
                    } else if (progress < 0.58f) {
                        leds[i] = baseColor;
                    } else if (progress < 0.88f) {
                        float offHead = ((progress - 0.58f) / 0.30f) * FRONT_LEDS;
                        leds[i] = (effRank <= (int)offHead) ? CRGB::Black : baseColor;
                    } else {
                        leds[i] = CRGB::Black;
                    }
                }
            } else if (eff == 11) { // pixie_dust
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    uint8_t wave = beatsin8(bpm / 3, 40, 180, 0, i * 4);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB c = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB c = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    c.nscale8_video(wave);
                    if (random16(1000) < 22) {
                        leds[i] = CRGB(255, 255, 240);
                    } else {
                        leds[i] = c;
                    }
                }
            } else if (eff == 12) { // filament_glow
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    uint8_t drift = inoise8(i * 40, now / 20);
                    uint8_t bright = map(drift, 0, 255, 170, 255);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB c = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB c = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    c.nscale8_video(bright);
#if !(defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE)
                    c.r = qadd8(c.r, 20);
                    c.b = qsub8(c.b, 35);
#endif
                    leds[i] = c;
                }
            } else if (eff == 13) { // candle_flicker
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    uint8_t flick = inoise8(i * 60, now / 8);
                    uint8_t bright = map(flick, 0, 255, 60, 255);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB flame = ARTWORK_PALETTE[i];
#else
                    CRGB flame = CRGB(255, 150, 30);
#endif
                    flame.nscale8_video(bright);
                    leds[i] = flame;
                }
            } else if (eff == 14) { // tidal_ripple
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    uint8_t rad = pgm_read_byte(&SPATIAL_RADIUS_BYTE[i]);
                    uint8_t wave = beatsin8(bpm / 2, 40, 255, 0, rad);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB c = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB c = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    c.nscale8_video(wave);
                    leds[i] = c;
                }
#else
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
                    uint8_t wave = beatsin8(bpm / 2, 40, 255, 0, abs(i - (FRONT_LEDS / 2)) * 8);
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB c = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB c = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    c.nscale8_video(wave);
                    leds[i] = c;
                }
#endif
            } else if (eff == 15) { // piston_chug
                uint32_t beatMs = 60000 / max((uint16_t)20, bpm);
                uint8_t chugStep = ((now / max((uint32_t)20, beatMs / 2)) % 4);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB baseColor = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    if (chugStep == 0 || chugStep == 2) {
                        leds[i] = baseColor + CRGB(70, 70, 70);
                    } else {
                        baseColor.nscale8_video(60);
                        leds[i] = baseColor;
                    }
                }
            } else if (eff == 16) { // rainbow_cycle — flowing chromatic wave
                uint8_t hueOffset = (uint8_t)(((now - autonomousShowStartTime) * 256 / (60000 / max((uint16_t)20, bpm))) % 256);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
                    uint8_t ledX = pgm_read_byte(&SPATIAL_X_BYTE[i]);
                    uint8_t ledY = pgm_read_byte(&SPATIAL_Y_BYTE[i]);
                    uint8_t spatialPos = (uint8_t)(((uint16_t)ledX * 180 + (uint16_t)ledY * 76) / 256);
#else
                    uint8_t spatialPos = (uint8_t)(i * 256 / FRONT_LEDS);
#endif
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    uint8_t wave = sin8(hueOffset + spatialPos);
                    uint8_t bright = map(wave, 0, 255, 90, 255);
                    CRGB c = ARTWORK_PALETTE[i];
                    c.nscale8_video(bright);
                    if (wave > 220) {
                        uint8_t spark = (wave - 220) * 4;
                        c += CRGB(spark / 3, spark / 3, spark / 3);
                    }
                    leds[i] = c;
#else
                    leds[i] = CHSV(hueOffset + spatialPos, 240, 255);
#endif
                }
            } else if (eff == 17) { // off / blackout
                fill_solid(leds, FRONT_LEDS, CRGB::Black);
            } else if (eff == 18) { // flashlight / searchlight roam
                uint32_t speedTime = (uint64_t)(now - autonomousShowStartTime) * bpm / 60;
                uint8_t roamWarp = (uint8_t)(speedTime / 8);
                uint8_t roamX = 128 + ((int8_t)(sin8(roamWarp * 2) - 128) * 85 / 128) + ((int8_t)(sin8(roamWarp * 5) - 128) * 35 / 128);
                uint8_t roamY = 128 + ((int8_t)(cos8(roamWarp * 2) - 128) * 80 / 128) + ((int8_t)(sin8(roamWarp * 4) - 128) * 40 / 128);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB baseColor = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#endif
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
                    uint8_t ledX = pgm_read_byte(&SPATIAL_X_BYTE[i]);
                    uint8_t ledY = pgm_read_byte(&SPATIAL_Y_BYTE[i]);
                    int16_t dx = (int16_t)ledX - (int16_t)roamX;
                    int16_t dy = (int16_t)ledY - (int16_t)roamY;
                    uint16_t distSq = (dx * dx + dy * dy);
                    if (distSq < 550) {
                        uint8_t fade = 255 - (distSq * 255 / 550);
                        CRGB c = baseColor;
                        c.nscale8_video(fade);
                        if (distSq < 110) c += CRGB(100, 100, 100);
                        leds[i] = c;
                    } else {
                        CRGB dim = baseColor;
                        dim.nscale8_video(20);
                        leds[i] = dim;
                    }
#else
                    leds[i] = baseColor;
#endif
                }
            } else if (eff == 19) { // mouse_scamper — single dot + directional meteor tail tracking 2D location
                uint32_t scamperPassMs = max((uint32_t)700, (uint32_t)(60000 / max((uint16_t)20, bpm) * 3 / 2));
                uint8_t tCurr = (uint8_t)(((uint64_t)(now - autonomousShowStartTime) * 256 / scamperPassMs) * 2);
                uint8_t headX = 128 + ((int8_t)(sin8(tCurr * 11 / 10) - 128) * 85 / 128) + ((int8_t)(sin8(tCurr * 23 / 10) - 128) * 35 / 128);
                uint8_t headY = 128 + ((int8_t)(cos8(tCurr * 8 / 10) - 128) * 80 / 128) + ((int8_t)(sin8(tCurr * 19 / 10) - 128) * 40 / 128);
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    CRGB baseColor = ARTWORK_PALETTE[i];
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#endif
#if defined(HAS_SPATIAL_METRICS) && HAS_SPATIAL_METRICS
                    uint8_t ledX = pgm_read_byte(&SPATIAL_X_BYTE[i]);
                    uint8_t ledY = pgm_read_byte(&SPATIAL_Y_BYTE[i]);
                    int16_t dx = (int16_t)ledX - (int16_t)headX;
                    int16_t dy = (int16_t)ledY - (int16_t)headY;
                    uint16_t dHeadSq = (dx * dx + dy * dy);

                    uint8_t maxTailFade = 0;
                    for (uint8_t s = 1; s <= 16; s++) {
                        uint8_t tPast = tCurr - (s * 5);
                        uint8_t pastX = 128 + ((int8_t)(sin8(tPast * 11 / 10) - 128) * 85 / 128) + ((int8_t)(sin8(tPast * 23 / 10) - 128) * 35 / 128);
                        uint8_t pastY = 128 + ((int8_t)(cos8(tPast * 8 / 10) - 128) * 80 / 128) + ((int8_t)(sin8(tPast * 19 / 10) - 128) * 40 / 128);
                        int16_t pdx = (int16_t)ledX - (int16_t)pastX;
                        int16_t pdy = (int16_t)ledY - (int16_t)pastY;
                        uint16_t pDistSq = (pdx * pdx + pdy * pdy);
                        if (pDistSq < 130) {
                            uint8_t tube = 255 - (pDistSq * 255 / 130);
                            uint8_t age = 255 - (s * 12);
                            uint8_t cand = ((uint16_t)tube * age) / 255;
                            if (cand > maxTailFade) maxTailFade = cand;
                        }
                    }

                    if (dHeadSq < 45) {
                        CRGB c = baseColor + CRGB(150, 150, 150);
                        leds[i] = c;
                    } else if (maxTailFade > 15) {
                        CRGB c = baseColor;
                        c.nscale8_video(maxTailFade);
                        leds[i] = c;
                    } else {
                        CRGB dim = baseColor;
                        dim.nscale8_video(20);
                        leds[i] = dim;
                    }
#else
                    int dist = (tCurr - i + FRONT_LEDS) % FRONT_LEDS;
                    if (dist < 12) {
                        CRGB c = baseColor;
                        c.nscale8_video(255 - dist * 20);
                        if (dist == 0) c += CRGB(140, 140, 140);
                        leds[i] = c;
                    } else {
                        CRGB dim = baseColor;
                        dim.nscale8_video(20);
                        leds[i] = dim;
                    }
#endif
                }
            } else if (eff >= 20 && eff <= 70) {
                renderCatalogEffect20to32(eff, bpm, now, autonomousShowStartTime, (eff == 46) ? -1 : 1);
            } else { // 0: steady_sparkle / default
                for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
                    leds[i] = ARTWORK_PALETTE[i];
#elif defined(HAS_DEFAULT_FLOAT_PALETTES) && HAS_DEFAULT_FLOAT_PALETTES
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    leds[i] = (i < 256) ? DEFAULT_FLOAT_PALETTES[floatIdx][i] : FLEET_ROSTER_INFO[floatIdx].color;
#else
                    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    leds[i] = FLEET_ROSTER_INFO[floatIdx].color;
#endif
                    if (!(leds[i] == CRGB(0, 0, 0)) && COSTUME_SPARKLE_RATE > 0 && random16(10000) < (uint16_t)(COSTUME_SPARKLE_RATE * 100)) {
                        leds[i] = CRGB(255, 255, 240);
                    }
                }
            }
            cueHandled = true;
            break;
        }
    }
    if (!cueHandled) {
        renderAmbientFallback(now); // Gaps between cues: use configured ambient program
    }
#else
    renderAmbientFallback(now); // Empty timeline: use configured ambient program
#endif
#elif defined(ACTIVE_COSTUME_PATTERN) && (ACTIVE_COSTUME_PATTERN == COSTUME_PATTERN_BREATHING_GLOW)
    // Continuous Breathing Glow
    uint8_t breath = beatsin8(COSTUME_SPEED_BPM / 2, 120, 255);
    for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
        CRGB baseColor = ARTWORK_PALETTE[i];
#else
        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
        CRGB baseColor = FLEET_ROSTER_INFO[floatIdx].color;
#endif
        baseColor.nscale8_video(breath);
        leds[i] = baseColor;
        if (!(leds[i] == CRGB(0, 0, 0)) && COSTUME_SPARKLE_RATE > 0 && ((esp_random() % 10000) < (uint16_t)(COSTUME_SPARKLE_RATE * 100))) {
            leds[i] = CRGB(255, 255, 240);
        }
    }
#elif defined(ACTIVE_COSTUME_PATTERN) && (ACTIVE_COSTUME_PATTERN == COSTUME_PATTERN_PHOTO_MODE)
    // Continuous Photo Mode (Static Artwork)
    for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
        leds[i] = ARTWORK_PALETTE[i];
#else
        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
        leds[i] = FLEET_ROSTER_INFO[floatIdx].color;
#endif
    }
#elif defined(ACTIVE_COSTUME_PATTERN) && (ACTIVE_COSTUME_PATTERN == COSTUME_PATTERN_MARQUEE)
    renderMarqueeChase(now);
#elif defined(ACTIVE_COSTUME_PATTERN) && (ACTIVE_COSTUME_PATTERN == COSTUME_PATTERN_TRAVELING_WAVE)
    uint32_t waveTimer = now % 3000;
    uint8_t waveHeadPos = map(waveTimer, 0, 3000, 0, FRONT_LEDS - 1);
    renderTravelingWave(myFloatNumber, waveHeadPos);
#else
    // ------------------------------------------------------------------------
    // DEFAULT SOLO PATTERN: Continuous Sampled Artwork + Starlight Sparkles (Option A)
    // ------------------------------------------------------------------------
    for (int i = 0; i < FRONT_LEDS && i < MAX_LEDS_CAPACITY; i++) {
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
        leds[i] = ARTWORK_PALETTE[i];
#else
        uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
        leds[i] = FLEET_ROSTER_INFO[floatIdx].color;
#endif
        if (!(leds[i] == CRGB(0, 0, 0)) && COSTUME_SPARKLE_RATE > 0 && ((esp_random() % 10000) < (uint16_t)(COSTUME_SPARKLE_RATE * 100))) {
            leds[i] = CRGB(255, 255, 240);
        }
    }
#endif

    // Duplicate front LEDs to back LEDs (or scatter active LEDs across 16x16 matrix)
    duplicateFrontToBack(true);

    // Status LED gentle breath during autonomous sequence
    uint8_t breathLed = ((seqTime / 1000) % 2 == 0) ? HIGH : LOW;
    digitalWrite(STATUS_LED_PIN, breathLed);

    FastLED.show();
    delay(15);
}

// ============================================================================
// 30-SECOND SYNCHRONIZED FLEET ROUTINE (One-Shot Grand Parade Show)
// ============================================================================
const CRGB STANDARD_FLEET_COLORS[7] = {
    CRGB(255, 195, 20),   // 0: Belle Gold / Incandescent Amber
    CRGB(40, 200, 255),   // 1: Cinderella Cyan
    CRGB(255, 30, 150),   // 2: Cheshire Pink
    CRGB(20, 255, 110),   // 3: Pete's Dragon Green
    CRGB(240, 50, 50),    // 4: Parade Ruby Red
    CRGB(170, 60, 255),   // 5: Magic Violet
    CRGB(255, 130, 20)    // 6: Citrus Orange
};

void renderFleetBuildingBlock(const FleetCommandBlock& blk, uint32_t now, uint32_t rxMs);

// >>>>> BEGIN AUTO-GENERATED FLEET ROUTINE >>>>>
// Auto-Generated FastLED Fleet Choreography Routine
// Show Name: 🎇 EPCOT 10K Grand Processional (30s)
// Total Duration: 30.0s (30000 ms)
// Generated from presets/fleet_shows/epcot_grand_processional_30s.json

void render30sFleetRoutine(uint32_t elapsedMs) {
    uint8_t floatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
    CRGB routineColor = STANDARD_FLEET_COLORS[fleetRoutineCycle % 7];

    if (elapsedMs < 600) {
        // Block 1: Curtain Blackout (Breath Before Magic) (0.0s - 0.6s)
        fill_solid(leds, FRONT_LEDS, CRGB::Black);
    }
    else if (elapsedMs < 5000) {
        // Block 2: Building Block [wipe_diag_bl_tr] (0.6s - 5.0s)
        FleetCommandBlock blk = { 255, 36, 7, 1, CRGB(255,183,3), CRGB(255,30,39), 110, 1, 1, 220, (uint32_t)(elapsedMs - 600), 255, 0x05 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 9000) {
        // Block 3: Building Block [wipe_center_out] (5.0s - 9.0s)
        FleetCommandBlock blk = { 255, 40, 7, 2, CRGB(255,30,39), CRGB(255,183,3), 110, 1, 2, 200, (uint32_t)(elapsedMs - 5000), 255, 0x05 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 12500) {
        // Block 4: Building Block [wipe_left_right] (9.0s - 12.5s)
        FleetCommandBlock blk = { 255, 34, 7, 2, CRGB(0,136,255), CRGB(255,30,39), 115, 1, 1, 180, (uint32_t)(elapsedMs - 9000), 255, 0x05 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 13500) {
        // Block 5: Building Block [steady_sparkle] (12.5s - 13.5s)
        FleetCommandBlock blk = { 85, 3, 7, 1, CRGB(255,183,3), CRGB(0,136,255), 120, 1, 0, 0, (uint32_t)(elapsedMs - 12500), ({ uint32_t _lt = (uint32_t)(elapsedMs - 12500); float _e = 1.0f; if (_lt < 150UL) _e *= (0.5f - 0.5f * cosf(((float)_lt / 150.0f) * 3.1415926f)); if (1000UL - _lt < 150UL) _e *= (0.5f - 0.5f * cosf(((float)(1000UL - _lt) / 150.0f) * 3.1415926f)); (uint8_t)(fmaxf(0.0f, fminf(1.0f, _e)) * 255.0f); }), 0x01 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 14500) {
        // Block 6: Building Block [steady_sparkle] (13.5s - 14.5s)
        FleetCommandBlock blk = { 42, 3, 7, 1, CRGB(0,136,255), CRGB(255,183,3), 120, 1, 0, 0, (uint32_t)(elapsedMs - 13500), ({ uint32_t _lt = (uint32_t)(elapsedMs - 13500); float _e = 1.0f; if (_lt < 150UL) _e *= (0.5f - 0.5f * cosf(((float)_lt / 150.0f) * 3.1415926f)); if (1000UL - _lt < 150UL) _e *= (0.5f - 0.5f * cosf(((float)(1000UL - _lt) / 150.0f) * 3.1415926f)); (uint8_t)(fmaxf(0.0f, fminf(1.0f, _e)) * 255.0f); }), 0x01 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 15500) {
        // Block 7: Building Block [steady_sparkle] (14.5s - 15.5s)
        FleetCommandBlock blk = { 85, 3, 7, 1, CRGB(255,30,39), CRGB(255,183,3), 120, 1, 0, 0, (uint32_t)(elapsedMs - 14500), ({ uint32_t _lt = (uint32_t)(elapsedMs - 14500); float _e = 1.0f; if (_lt < 150UL) _e *= (0.5f - 0.5f * cosf(((float)_lt / 150.0f) * 3.1415926f)); if (1000UL - _lt < 150UL) _e *= (0.5f - 0.5f * cosf(((float)(1000UL - _lt) / 150.0f) * 3.1415926f)); (uint8_t)(fmaxf(0.0f, fminf(1.0f, _e)) * 255.0f); }), 0x01 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 18500) {
        // Block 8: Building Block [traveling_wave] (15.5s - 18.5s)
        FleetCommandBlock blk = { 255, 26, 4, 4, CRGB(255,232,185), CRGB(255,183,3), 110, 1, 1, 160, (uint32_t)(elapsedMs - 15500), ({ uint32_t _lt = (uint32_t)(elapsedMs - 15500); float _e = 1.0f; if (_lt < 400UL) _e *= (0.5f - 0.5f * cosf(((float)_lt / 400.0f) * 3.1415926f)); if (3000UL - _lt < 300UL) _e *= (0.5f - 0.5f * cosf(((float)(3000UL - _lt) / 300.0f) * 3.1415926f)); (uint8_t)(fmaxf(0.0f, fminf(1.0f, _e)) * 255.0f); }), 0x01 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 24500) {
        // Block 9: Building Block [wipe_bottom_up] (18.5s - 24.5s)
        FleetCommandBlock blk = { 255, 32, 7, 0, CRGB(255,183,3), CRGB(0,136,255), 100, 1, 1, 250, (uint32_t)(elapsedMs - 18500), 255, 0x05 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 27500) {
        // Block 10: Building Block [sparkle_storm] (24.5s - 27.5s)
        FleetCommandBlock blk = { 255, 4, 7, 0, CRGB(255,183,3), CRGB(0,136,255), 125, 1, 3, 150, (uint32_t)(elapsedMs - 24500), ({ uint32_t _lt = (uint32_t)(elapsedMs - 24500); float _e = 1.0f; if (_lt < 600UL) _e *= (0.5f - 0.5f * cosf(((float)_lt / 600.0f) * 3.1415926f)); (uint8_t)(fmaxf(0.0f, fminf(1.0f, _e)) * 255.0f); }), 0x01 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else if (elapsedMs < 30000) {
        // Block 11: Building Block [play_own_signature] (27.5s - 30.0s)
        FleetCommandBlock blk = { 255, 100, 7, 0, CRGB(255,183,3), CRGB(0,136,255), 120, 1, 0, 0, (uint32_t)(elapsedMs - 27500), ({ uint32_t _lt = (uint32_t)(elapsedMs - 27500); float _e = 1.0f; if (_lt < 800UL) _e *= (0.5f - 0.5f * cosf(((float)_lt / 800.0f) * 3.1415926f)); (uint8_t)(fmaxf(0.0f, fminf(1.0f, _e)) * 255.0f); }), 0x01 };
        renderFleetBuildingBlock(blk, millis(), millis());
        return;
    }
    else {
        fill_solid(leds, FRONT_LEDS, CRGB::Black);
    }

    duplicateFrontToBack();
    for (int i = NUM_LEDS; i < MAX_LEDS_CAPACITY; i++) {
        leds[i] = CRGB::Black;
    }
    digitalWrite(STATUS_LED_PIN, ((elapsedMs / 200) % 2 == 0) ? HIGH : LOW);
    FastLED.show();
    delay(15);
}
// <<<<< END AUTO-GENERATED FLEET ROUTINE <<<<<

// ============================================================================
// MAIN SETUP
// ============================================================================
void setup() {
    WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // Disable transient brownout detector during startup
    Serial.begin(115200);
    pinMode(STATUS_LED_PIN, OUTPUT);
    pinMode(BUTTON_1_PIN, INPUT_PULLUP);
    pinMode(BUTTON_2_PIN, INPUT_PULLUP);
    pinMode(BUTTON_BOOT_PIN, INPUT_PULLUP);
    delay(300);

    Serial.println("\n--------------------------------------------------------");
    Serial.println("  [HARDWARE DIAGNOSTIC] BUTTON PIN STARTUP READINGS:");
    Serial.printf("  - BUTTON 1 (GPIO %d):  %s\n", BUTTON_1_PIN, (digitalRead(BUTTON_1_PIN) == LOW) ? "LOW [PRESSED / SHORTED TO GND] ⚠️" : "HIGH [OPEN / NORMAL]");
    Serial.printf("  - BUTTON 2 (GPIO %d): %s\n", BUTTON_2_PIN, (digitalRead(BUTTON_2_PIN) == LOW) ? "LOW [PRESSED / SHORTED TO GND] ⚠️" : "HIGH [OPEN / NORMAL]");
    Serial.printf("  - BOOT PIN (GPIO %d):  %s\n", BUTTON_BOOT_PIN, (digitalRead(BUTTON_BOOT_PIN) == LOW) ? "LOW [PRESSED / SHORTED TO GND] ⚠️" : "HIGH [OPEN / NORMAL]");
    Serial.println("--------------------------------------------------------\n");

    Serial.println("\n========================================================");
    Serial.println("  MAIN STREET ELECTRICAL PARADE - UNIFIED FIRMWARE");
    Serial.println("  (Auto: ESP-NOW Fleet Sync + Real-Time Wi-Fi Streaming)");
    Serial.println("========================================================");

    // 1. Initialize Wi-Fi in Station Mode & Lock ESP-NOW Channel
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true, true); // Erase any cached NVS STA credentials & stop background scanning
    delay(50);

    // Optional: Connect to Home Wi-Fi ONLY if credentials are explicitly configured (8s DHCP timeout)
#if defined(WIFI_SSID)
    String ssid = WIFI_SSID;
    if (ssid.length() > 0 && ssid != "YourWiFiNetwork") {
        Serial.printf("[WIFI] Connecting to Wi-Fi '%s'...\n", WIFI_SSID);
        WiFi.setSleep(false);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) {
            delay(50);
            digitalWrite(STATUS_LED_PIN, !digitalRead(STATUS_LED_PIN));
        }
        if (WiFi.status() != WL_CONNECTED) {
            // CRITICAL: Cancel STA connection attempt immediately so ESP32 never hops channels in background!
            WiFi.disconnect(true, true);
        }
    }
#endif

    if (WiFi.status() == WL_CONNECTED) {
        esp_wifi_set_ps(WIFI_PS_NONE);
        digitalWrite(STATUS_LED_PIN, HIGH); // Solid blue LED = Connected to Home Wi-Fi!
        Serial.print("[WIFI] Connected! IP Address: ");
        Serial.println(WiFi.localIP());
    } else {
        digitalWrite(STATUS_LED_PIN, LOW); // LED OFF = Direct Offline / Battery Mode
#if defined(ENABLE_WIFI_LIVE_STREAM) && defined(AP_SSID)
        // Enable SoftAP only when flashed specifically as a Wi-Fi Live Stream Receiver
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAP(AP_SSID, AP_PASSWORD, ESPNOW_WIFI_CHANNEL);
        Serial.printf("[WIFI] Standalone Hotspot Active: '%s' on Ch %d (IP: %s)\n",
                      AP_SSID, ESPNOW_WIFI_CHANNEL, WiFi.softAPIP().toString().c_str());
#else
        WiFi.mode(WIFI_STA);
#endif
        // Lock 2.4GHz radio strictly to ESP-NOW Channel 1 with zero modem sleep latency
        esp_wifi_set_promiscuous(true);
        esp_wifi_set_channel(ESPNOW_WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
        esp_wifi_set_promiscuous(false);
        esp_wifi_set_ps(WIFI_PS_NONE);
        Serial.printf("[WIFI] Offline Walkie-Talkie Mode: Locked to Channel %d (WIFI_PS_NONE, zero background scanning).\n",
                      ESPNOW_WIFI_CHANNEL);
    }

    // 2. Start UDP Stream Listener (Port 4210)
    udp.begin(UDP_STREAM_PORT);
    Serial.printf("[UDP] Listening for simulator streaming packets on port %d\n", UDP_STREAM_PORT);

    // 3. Initialize ESP-NOW Peer-to-Peer & Load Float ID from NVS Flash
    preferences.begin("msep", false);

#if defined(COMPILED_FLOAT_ID) && (COMPILED_FLOAT_ID >= 1 && COMPILED_FLOAT_ID <= 8)
    // Dedicated Float Build: Automatically configure and save this Float ID to NVS flash
    myFloatNumber = COMPILED_FLOAT_ID;
    preferences.putUChar("float_id", myFloatNumber);
    Serial.printf("[DEDICATED BUILD] Auto-configured and saved Float ID: %d (%s - %s)\n",
                  myFloatNumber, FLEET_ROSTER_INFO[myFloatNumber - 1].name, FLEET_ROSTER_INFO[myFloatNumber - 1].tag);
#else
    uint8_t savedFloatId = preferences.getUChar("float_id", 0);

    String myMac = WiFi.macAddress();
    Serial.printf("[INFO] My MAC Address: %s\n", myMac.c_str());

    if (savedFloatId >= 1 && savedFloatId <= 8) {
        myFloatNumber = savedFloatId;
        Serial.printf("[NVS] Loaded saved Float ID: %d (%s - %s)\n", 
                      myFloatNumber, FLEET_ROSTER_INFO[myFloatNumber - 1].name, FLEET_ROSTER_INFO[myFloatNumber - 1].tag);
    } else {
        // Fallback to MAC-based default if never configured via button
        if (myMac.equalsIgnoreCase(MAC_LEADER_FLOAT1)) {
            myFloatNumber = 1;
            Serial.println("[MAC] Matched Board 1 -> Float 1 (Leader - The Train)");
        } else if (myMac.equalsIgnoreCase(MAC_FOLLOWER_FLOAT2)) {
            myFloatNumber = 2;
            Serial.println("[MAC] Matched Board 2 -> Float 2 (Title Drum)");
        } else {
            myFloatNumber = 2;
            Serial.println("[MAC] Unregistered MAC -> Defaulting to Float 2 (Title Drum)");
            Serial.println("[TIP] Hold BOOT button for 3s anytime to set your Float Number (1 to 7)!");
        }
        preferences.putUChar("float_id", myFloatNumber);
    }
#endif

    if (esp_now_init() != ESP_OK) {
        Serial.println("[ERROR] ESP-NOW initialization failed!");
    } else {
        Serial.println("[INFO] ESP-NOW Initialized successfully.");
        configureEspNowRole();
    }

    // 4. Initialize FastLED
    FastLED.addLeds<LED_TYPE, DATA_PIN, COLOR_ORDER>(leds, MAX_LEDS_CAPACITY)
           .setCorrection(TypicalLEDStrip);
    uint8_t effectiveBrightness = MAX_BRIGHTNESS;
#if defined(COSTUME_BRIGHTNESS)
    effectiveBrightness = COSTUME_BRIGHTNESS;
#endif
    if (isCurrentFloatMatrix16x16() && effectiveBrightness > 35) {
        effectiveBrightness = max((uint8_t)15, (uint8_t)(effectiveBrightness / 2));
    }
    FastLED.setBrightness(effectiveBrightness);
    // Start at 350mA for the first 5 seconds after boot so laptop 500mA USB ports never brown out on plug-in
    FastLED.setMaxPowerInVoltsAndMilliamps(5, 350);

    Serial.println("[INFO] Setup complete! Starting default parade loop...\n");
}

// ============================================================================
// MAIN LOOP: AUTO-SWITCHES BETWEEN SIMULATOR STREAM & ESP-NOW PARADE FLEET
// ============================================================================
// Live Wi-Fi Command-Based Streaming State (Opcode 0x10 & 0x11 — 28 bytes/packet, 60 FPS local render)
static bool liveCommandActive = false;
static uint32_t liveCommandLastRxMs = 0;
static FleetCommandBlock liveCmdBlock = {
    0xFF, EFF_STEADY_SPARKLE, LAYER_ALL, PALETTE_FLOAT_THEME,
    CRGB(255, 214, 110), CRGB(40, 200, 255), 120, 1,
    STAGGER_NONE, 0, 0, 255, 0x01
};

void renderFleetBuildingBlock(const FleetCommandBlock& blk, uint32_t now, uint32_t rxMs) {
    // Special directive: Hold / Freeze Frame
    if (blk.effectId == EFF_HOLD_FRAME) {
        delay(15);
        return;
    }

    // Shirt targeting bitmask (bits 0..7 = Floats 1..8)
    uint8_t myBit = (myFloatNumber >= 1 && myFloatNumber <= 8) ? (1U << (myFloatNumber - 1)) : 0xFF;
    bool targeted = (blk.shirtMask == 0xFF) || ((blk.shirtMask & myBit) != 0);
    if (!targeted) {
        if (blk.flags & 0x02) {
            runAutonomousShowSequence(now);
            return;
        }
        fill_solid(leds, MAX_LEDS_CAPACITY, CRGB::Black);
        FastLED.show();
        delay(15);
        return;
    }

    // Float index for stagger & theme (Mickey #8 mirrors Snail slot 3)
    uint8_t floatIdx = (myFloatNumber == 8) ? 3 : ((myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0);
    uint32_t clockMs = blk.sharedClockMs + (now - rxMs);
    int32_t staggerOffset = computeShirtStaggerOffsetMs(floatIdx, blk.staggerMode, blk.staggerMs, clockMs, blk.bpm);
    bool waiting = (staggerOffset > 0) && ((int32_t)clockMs < staggerOffset);
    bool isClassicFleet = (blk.effectId >= EFF_FLEET_WAVE_FORWARD && blk.effectId <= EFF_FLEET_SPARKLE_CASCADE);
    uint16_t classicDurMs = (blk.staggerMs > 0) ? blk.staggerMs : 3000;
    uint32_t effTimeMs = isClassicFleet
        ? clockMs
        : (((int32_t)clockMs > staggerOffset) ? (uint32_t)((int32_t)clockMs - staggerOffset) : 0);
    uint8_t wipeMode = (blk.flags >> 2) & 0x03;

    // Special directives (100..101): Play Own Signature / Run Solo Show (obey On/Off stagger gate!)
    if (blk.effectId == EFF_PLAY_OWN_SIGNATURE || blk.effectId == EFF_RUN_SOLO_SHOW) {
        if ((wipeMode == 1 && waiting) || (wipeMode == 2 && !waiting && effTimeMs >= 300)) {
            fill_solid(leds, MAX_LEDS_CAPACITY, CRGB::Black);
            FastLED.show();
            delay(15);
            return;
        }
        if (blk.effectId == EFF_RUN_SOLO_SHOW && blk.sharedClockMs < 1500) {
            autonomousShowStartTime = (now > blk.sharedClockMs) ? (now - blk.sharedClockMs) : now;
        }
        runAutonomousShowSequence(now);
        return;
    }

    // Resolve Palette Mode (0..4)
    CRGB themeCol = STANDARD_FLEET_COLORS[floatIdx % 7];
    CRGB colA = themeCol;
    CRGB colB = blk.colorB;
    if (blk.paletteMode == PALETTE_COLOR_A) {
        colA = blk.colorA;
        colB = blk.colorA;
    } else if (blk.paletteMode == PALETTE_DUAL_AB) {
        colA = blk.colorA;
        colB = blk.colorB;
    } else if (blk.paletteMode == PALETTE_RAINBOW_SHIRT) {
        colA = CHSV((uint8_t)(floatIdx * 36), 255, 255);
        colB = CHSV((uint8_t)(floatIdx * 36 + 128), 255, 255);
    } else if (blk.paletteMode == PALETTE_STARLIGHT_WHT) {
        colA = CRGB(255, 232, 185);
        colB = CRGB(255, 200, 120);
    }

    float beatMs = 60000.0f / (float)max((uint16_t)20, blk.bpm);
    bool isWipeEff = (blk.effectId >= EFF_COLOR_WIPE && blk.effectId <= EFF_RANDOM_DISSOLVE);
    bool isFadeEff = (blk.effectId == EFF_PULSE || blk.effectId == EFF_HEARTBEAT || blk.effectId == EFF_DIM_GLOW || blk.effectId == EFF_TWO_TONE_FADE);
    bool isSnapEff = (blk.effectId == EFF_PHOTO_MODE);

    auto evalBlkPixel = [&](uint16_t idx, uint16_t tot, float nx, float ny, bool isFairy, const CRGB& pixColA) -> CRGB {
        if (isClassicFleet) {
            return evalClassicFleetMovePixel(blk.effectId, floatIdx, idx, tot, nx, effTimeMs, classicDurMs, blk.bpm, pixColA, colB);
        }
        bool dualOver = (blk.paletteMode == PALETTE_DUAL_AB && wipeMode > 0);
        if (dualOver && !isWipeEff) {
            if (isSnapEff) {
                return (wipeMode == 1) ? (waiting ? colB : pixColA) : (waiting ? pixColA : colB);
            }
            if (isFadeEff) {
                const CRGB& fromC = (wipeMode == 1) ? colB : pixColA;
                const CRGB& toC   = (wipeMode == 1) ? pixColA : colB;
                if (waiting) return fromC;
                float fadeDurMs = fmaxf(500.0f, beatMs * 1.5f);
                float p = fminf(1.0f, (float)effTimeMs / fadeDurMs);
                float ease = 0.5f - 0.5f * cosf(p * 3.1415926f);
                return msepBlendRgb(fromC, toC, ease);
            }
        }
        CRGB solidCol = (blk.paletteMode == PALETTE_DUAL_AB && (idx & 1)) ? colB : pixColA;
        if (wipeMode == 1 && !isWipeEff) {
            if (waiting) return CRGB::Black;
            if (isSnapEff) return solidCol;
            if (isFadeEff) {
                float fadeDurMs = fmaxf(500.0f, beatMs * 1.5f);
                float p = fminf(1.0f, (float)effTimeMs / fadeDurMs);
                float ease = 0.5f - 0.5f * cosf(p * 3.1415926f);
                CRGB c = solidCol;
                c.nscale8_video((uint8_t)(ease * 255.0f));
                return c;
            }
            CRGB c = evalSharedEffectPixel(blk.effectId, idx, tot, nx, ny, effTimeMs, blk.bpm, blk.direction, pixColA, colB, isFairy, 0, false);
            if (effTimeMs < 180) c.nscale8_video((uint8_t)((effTimeMs * 255UL) / 180UL));
            return c;
        }
        if (wipeMode == 2 && !isWipeEff) {
            if (isSnapEff) return waiting ? solidCol : CRGB::Black;
            if (isFadeEff) {
                if (waiting) return solidCol;
                float fadeDurMs = fmaxf(500.0f, beatMs * 1.5f);
                float p = fminf(1.0f, (float)effTimeMs / fadeDurMs);
                float ease = 0.5f + 0.5f * cosf(p * 3.1415926f);
                CRGB c = solidCol;
                c.nscale8_video((uint8_t)(ease * 255.0f));
                return c;
            }
            if (!waiting && effTimeMs >= 300) return CRGB::Black;
            uint32_t animT = waiting ? clockMs : effTimeMs;
            CRGB c = evalSharedEffectPixel(blk.effectId, idx, tot, nx, ny, animT, blk.bpm, blk.direction, pixColA, colB, isFairy, 0, false);
            if (!waiting) c.nscale8_video((uint8_t)(((300UL - effTimeMs) * 255UL) / 300UL));
            return c;
        }
        return evalSharedEffectPixel(blk.effectId, idx, tot, nx, ny, effTimeMs, blk.bpm, blk.direction, pixColA, colB, isFairy, wipeMode, dualOver);
    };

    bool doFront = (blk.layerMask & LAYER_FRONT_PANEL) != 0;
    bool doBack  = (blk.layerMask & LAYER_BACK_PANEL) != 0;
    bool doFairy = (blk.layerMask & LAYER_FAIRY_LIGHTS) != 0;

    fill_solid(leds, MAX_LEDS_CAPACITY, CRGB::Black);

    if (isCurrentFloatMatrix16x16()) {
        int activeCount = getMatrixActiveLedCount();
        uint8_t winCount = 51;
#if !(defined(FLEET_BUILD) && FLEET_BUILD) && defined(MATRIX_WINDOW_LED_COUNT)
        winCount = MATRIX_WINDOW_LED_COUNT;
#elif defined(HAS_FLEET_MATRIX_CONFIG) && HAS_FLEET_MATRIX_CONFIG
        winCount = pgm_read_byte(&FLOAT_MATRIX_WINDOW_COUNT[floatIdx]);
#endif
        bool isPirateShipMat = (myFloatNumber == 5);
        for (int a = 0; a < activeCount && a < 256; a++) {
            uint8_t physIdx = getMatrixPhysicalIndex(a);
            uint8_t row = physIdx / 16;
            uint8_t col = (row % 2 == 0) ? (15 - (physIdx % 16)) : (physIdx % 16);

            // Fetch this pixel's authentic artwork color (preserving dark rgb(0,0,0) sky/water/smoke cells!)
            CRGB artCol = themeCol;
#if defined(HAS_CUSTOM_PALETTE) && HAS_CUSTOM_PALETTE
            #if defined(COMPILED_FLOAT_ID)
            if (myFloatNumber == COMPILED_FLOAT_ID) {
                artCol = ARTWORK_PALETTE[a];
            } else {
                #if defined(HAS_DEFAULT_FLOAT_PALETTES) && HAS_DEFAULT_FLOAT_PALETTES
                artCol = DEFAULT_FLOAT_PALETTES[floatIdx][a];
                #endif
            }
            #else
            artCol = ARTWORK_PALETTE[a];
            #endif
#elif defined(HAS_DEFAULT_FLOAT_PALETTES) && HAS_DEFAULT_FLOAT_PALETTES
            artCol = DEFAULT_FLOAT_PALETTES[floatIdx][a];
#endif
            // Keep off-artwork cells (Pirate Ship water, Pete's Dragon smoke/sky, dark background) strictly OFF!
            if (artCol == CRGB(0, 0, 0)) continue;
            if (isPirateShipMat && a < winCount && isPirateShipOceanWindow(row, col)) continue;

            float nx = (float)col / 15.0f;
            float ny = (float)row / 15.0f;
            CRGB pixColA = (blk.paletteMode == PALETTE_FLOAT_THEME) ? artCol : colA;
            CRGB c = evalBlkPixel((uint16_t)a, (uint16_t)activeCount, nx, ny, false, pixColA);
            if (blk.envelope < 255) c.nscale8_video(blk.envelope);

            // Apply authentic window vs backlight brightness calibration
            if (isPirateShipMat) {
                if (a < winCount) {
                    applyPirateShipDimmedWindow(c, 50);
                    c.nscale8_video(128);
                } else {
                    c.nscale8_video(242);
                }
            } else {
                c.nscale8_video((a < winCount) ? 128 : 64);
            }
#if !COMPILED_COLOR_ORDER_IS_GRB
            uint8_t tmpR = c.r; c.r = c.g; c.g = tmpR;
#endif
            if (doFront && physIdx < MAX_LEDS_CAPACITY) {
                leds[physIdx] = c;
            }
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
            #if defined(HAS_FLOAT1_BACK_MATRIX) && HAS_FLOAT1_BACK_MATRIX
            if (doBack && myFloatNumber != 1 && (281 + (int)physIdx) < MAX_LEDS_CAPACITY) {
                leds[281 + (int)physIdx] = c;
            }
            #else
            if (doBack && (281 + (int)physIdx) < MAX_LEDS_CAPACITY) {
                leds[281 + (int)physIdx] = c;
            }
            #endif
#endif
        }

#if ((defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)) && defined(HAS_FLOAT1_BACK_MATRIX) && HAS_FLOAT1_BACK_MATRIX
        // Float 1 Dual-Panel Back (Casey Jr. Locomotive on 281..536)
        if (doBack && myFloatNumber == 1) {
            for (int j = 0; j < FLOAT1_BACK_MATRIX_ACTIVE_COUNT; j++) {
                uint8_t bPhys = pgm_read_byte(&FLOAT1_BACK_MATRIX_INDICES[j]);
                if ((281 + (int)bPhys) >= MAX_LEDS_CAPACITY) continue;
                CRGB bArt(
                    pgm_read_byte(&FLOAT1_BACK_PALETTE[j].r),
                    pgm_read_byte(&FLOAT1_BACK_PALETTE[j].g),
                    pgm_read_byte(&FLOAT1_BACK_PALETTE[j].b)
                );
                if (bArt == CRGB(0, 0, 0)) continue;
                uint8_t row = bPhys / 16;
                uint8_t col = (row % 2 == 0) ? (15 - (bPhys % 16)) : (bPhys % 16);
                float nx = (float)col / 15.0f;
                float ny = (float)row / 15.0f;
                CRGB pixColA = (blk.paletteMode == PALETTE_FLOAT_THEME) ? bArt : colA;
                CRGB cb = evalBlkPixel((uint16_t)j, (uint16_t)FLOAT1_BACK_MATRIX_ACTIVE_COUNT, nx, ny, false, pixColA);
                if (blk.envelope < 255) cb.nscale8_video(blk.envelope);
                cb.nscale8_video((j < FLOAT1_BACK_MATRIX_WINDOW_COUNT) ? 128 : 64);
#if !COMPILED_COLOR_ORDER_IS_GRB
                uint8_t tmpBR = cb.r; cb.r = cb.g; cb.g = tmpBR;
#endif
                leds[281 + (int)bPhys] = cb;
            }
        }
#endif
    } else {
        uint16_t count = FRONT_LEDS;
        if (doFront) {
            for (uint16_t i = 0; i < count && i < MAX_LEDS_CAPACITY; i++) {
                float nx = (float)i / (float)max((uint16_t)1, (uint16_t)(count - 1));
                CRGB c = evalBlkPixel(i, count, nx, 0.5f, false, colA);
                if (blk.envelope < 255) c.nscale8_video(blk.envelope);
                leds[i] = c;
            }
        }
        if (doBack) {
            duplicateFrontToBack(true);
        }
    }

    // 3. 50 Side Fairy Lights (256..280 Right, 537..561 Left)
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
    if (doFairy && MAX_LEDS_CAPACITY >= 562) {
        for (uint16_t k = 0; k < 25; k++) {
            float fy = 1.0f - ((float)k / 24.0f);
            CRGB fColR = (blk.paletteMode == PALETTE_FLOAT_THEME) ? getFloatFairyBulbColor(myFloatNumber, 1, k) : colA;
            CRGB fColL = (blk.paletteMode == PALETTE_FLOAT_THEME) ? getFloatFairyBulbColor(myFloatNumber, 2, k) : colA;
            CRGB cR = evalBlkPixel(256 + k, 562, 0.12f, fy, true, fColR);
            CRGB cL = evalBlkPixel(537 + k, 562, 0.88f, fy, true, fColL);
            if (blk.envelope < 255) { cR.nscale8_video(blk.envelope); cL.nscale8_video(blk.envelope); }
            leds[256 + k] = toFairyWireColor(cR);
            leds[537 + k] = toFairyWireColor(cL);
        }
    }
#endif

    FastLED.show();
    delay(15);
}

void loop() {
    uint32_t now = millis();
    static bool fullPowerUnlocked = false;
    if (!fullPowerUnlocked && now > 5000) {
        fullPowerUnlocked = true;
        FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MILLIAMPS);
    }

    // ========================================================================
    // 1. DUAL HARDWARE BUTTON CONTROLLER (Button 1: GPIO 4/0, Button 2: GPIO 33)
    // ========================================================================

    // --- 0. STARTUP SAFETY GUARD & PIN ARMING ---
    // Prevents entering Float ID Config or Standby if pins are grounded/shorted at power-on.
    // Pins must be read as HIGH (released) at least once before arming press/hold detection.
    static bool b1Armed = false;
    static bool b2Armed = false;
    static uint32_t lastStuckWarning = 0;

    bool b1Raw = isButton1Down();
    bool b2Raw = isButton2Down();

    if (!b1Armed) {
        if (!b1Raw) {
            b1Armed = true;
            Serial.println("[BUTTON] Button 1 armed (pin released HIGH).");
        } else if (now - lastStuckWarning > 2500) {
            lastStuckWarning = now;
            Serial.printf("[HARDWARE WARNING] Button 1 is grounded LOW at boot (GPIO %d or BOOT GPIO %d)! Check wiring for short to GND.\n",
                          BUTTON_1_PIN, BUTTON_BOOT_PIN);
        }
    }

    if (!b2Armed) {
        if (!b2Raw) {
            b2Armed = true;
            Serial.println("[BUTTON] Button 2 armed (pin released HIGH).");
        } else if (now - lastStuckWarning > 2500) {
            lastStuckWarning = now;
            Serial.printf("[HARDWARE WARNING] Button 2 is grounded LOW at boot (GPIO %d)! Check wiring for short to GND.\n",
                          BUTTON_2_PIN);
        }
    }

    // --- BUTTON 1: PRIMARY SHOW DIRECTOR (GPIO 4 + BOOT GPIO 0) ---
    // - Leader Single Tap: In sleep -> Wakes fleet into Solo Show Mode; While awake -> Toggle 30s fleet routine
    // - Follower Single Tap: In sleep -> Wakes locally into Solo Show Mode; While awake -> Local sequence
    // - Leader Double Tap (< 400ms): 4-Second Rapid Attendance Roll Call (Mode 0x44)
    // - Long Hold (>= 5.0s): Float ID Configuration Mode (1s-4s white charging meter)
    static bool b1WasPressed = false;
    static uint32_t b1DownTime = 0;
    static bool b1LongHoldHandled = false;
    static uint8_t b1PendingTaps = 0;
    static uint32_t b1FirstTapReleaseTime = 0;

    bool b1Pressed = b1Armed && b1Raw;

    if (b1Pressed && !b1WasPressed) {
        b1WasPressed = true;
        b1DownTime = now;
        b1LongHoldHandled = false;
        Serial.println("[BUTTON 1] Press detected (LOW)...");
    } else if (b1Pressed && b1WasPressed) {
        uint32_t holdElapsed = now - b1DownTime;
        if (!b1LongHoldHandled) {
            if (holdElapsed >= 5000) {
                b1LongHoldHandled = true;
                b1PendingTaps = 0;
                handleFloatConfigMode();
                b1WasPressed = false;
                return;
            } else if (holdElapsed >= 1000) {
                // Progressive charging indicator (1 to 4 LEDs lit in crisp white)
                uint8_t chargeCount = (holdElapsed / 1000);
                if (chargeCount > 4) chargeCount = 4;

                for (int i = 0; i < FRONT_LEDS; i++) {
                    leds[i] = (i < chargeCount) ? CRGB(255, 255, 255) : CRGB::Black;
                }
                duplicateFrontToBack();
                FastLED.show();
                return;
            }
        }
    } else if (!b1Pressed && b1WasPressed) {
        b1WasPressed = false;
        uint32_t pressDuration = now - b1DownTime;
        Serial.printf("[BUTTON 1] Released (duration: %u ms)\n", pressDuration);

        if (pressDuration >= 1000 && !b1LongHoldHandled) {
            Serial.printf("[BUTTON 1] Hold aborted after %u ms -> returning to baseline with zero changes.\n", pressDuration);
        }

        if (!b1LongHoldHandled && pressDuration >= 50 && pressDuration < 600) {
            if (b1PendingTaps == 1 && (now - b1FirstTapReleaseTime <= 400)) {
                // DOUBLE TAP DETECTED
                b1PendingTaps = 0;
                if (isLeader) {
                    startRapidRollCall(now);
                    broadcastRapidRollCallPacket();
                    Serial.println("[LEADER] ⚡ 4-Second Rapid Attendance Roll Call started via Button 1 double-tap!");
                } else {
                    Serial.printf("[FOLLOWER] Float %d Button 1 double tap ignored (Roll call wave reserved for Leader).\n", myFloatNumber);
                }
            } else {
                b1PendingTaps = 1;
                b1FirstTapReleaseTime = now;
            }
        }
    }

    // Evaluate Button 1 single tap once double-tap window expires (400ms)
    if (b1PendingTaps > 0 && !b1Pressed && (now - b1FirstTapReleaseTime > 400)) {
        b1PendingTaps = 0;

        if (currentStandaloneMode == SHOW_MODE_CORRAL_STANDBY || currentStandaloneMode == SHOW_MODE_PHOTO_STATIC || currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
            if (isLeader) {
                // Leader: Wake ENTIRE FLEET into Solo Show Mode (parade baseline, does NOT start 30s fleet routine)
                if (currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
                    broadcastWarmWhitePacket(0x49);
                } else if (currentStandaloneMode == SHOW_MODE_PHOTO_STATIC) {
                    broadcastPhotoModePacket(0x47);
                } else {
                    broadcastStandbyPacket(0x51);   // Wake entire fleet into solo show mode
                }
                previousStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
                currentStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
                autonomousShowStartTime = now;

                uint8_t wakeFloatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                CRGB wakeColor = FLEET_ROSTER_INFO[wakeFloatIdx].color;

                fillActiveCostumeSolid(wakeColor); // Float signature color flash
                FastLED.show();
                digitalWrite(STATUS_LED_PIN, HIGH);
                delay(150);
                fillActiveCostumeSolid(CRGB::Black);
                FastLED.show();
                digitalWrite(STATUS_LED_PIN, LOW);

                Serial.println("[LEADER] ☀️ Button 1 Tap -> Woke ENTIRE FLEET into Solo Show Mode! (Tap again while awake to start 30s Fleet Show)");
            } else {
                // Follower: Wake LOCALLY to baseline solo show animation (do NOT start theatrical fleet routine)
                previousStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
                currentStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
                autonomousShowStartTime = now;

                uint8_t wakeFloatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                CRGB wakeColor = FLEET_ROSTER_INFO[wakeFloatIdx].color;

                fillActiveCostumeSolid(wakeColor); // Float signature color flash
                FastLED.show();
                digitalWrite(STATUS_LED_PIN, HIGH);
                delay(150);
                fillActiveCostumeSolid(CRGB::Black);
                FastLED.show();
                digitalWrite(STATUS_LED_PIN, LOW);

                Serial.printf("[FOLLOWER] Float %d Single Tap -> Woke locally into Solo Show Mode.\n", myFloatNumber);
            }
        } else if (isLeader) {
            // Leader active toggle
            if (currentStandaloneMode == SHOW_MODE_FLEET_30S_ROUTINE || currentStandaloneMode == SHOW_MODE_RAPID_ROLL_CALL) {
                currentStandaloneMode = SHOW_MODE_AUTONOMOUS_SEQUENCE;
                broadcastFleetRoutinePacket(0x00, 0);
                Serial.println("[LEADER] Early stop triggered via Button 1 -> returning to baseline.");

                for (int f = 0; f < 2; f++) {
                    fillActiveCostumeSolid(CRGB(255, 140, 0));
                    FastLED.show();
                    digitalWrite(STATUS_LED_PIN, HIGH);
                    delay(120);
                    fillActiveCostumeSolid(CRGB::Black);
                    FastLED.show();
                    digitalWrite(STATUS_LED_PIN, LOW);
                    delay(80);
                }
            } else {
                fleetRoutineCycle++;
                fleetRoutineStartTime = now;
                previousStandaloneMode = currentStandaloneMode;
                currentStandaloneMode = SHOW_MODE_FLEET_30S_ROUTINE;
                broadcastFleetRoutinePacket(0x30, 0);
                Serial.printf("[LEADER] 30s Fleet Show started via Button 1! (Cycle #%u)\n", fleetRoutineCycle);
            }
        } else {
            // Follower active: Button 1 is ignored while awake (only wake-up from Standby and 5s Hold Config are processed)
            Serial.printf("[FOLLOWER] Float %d Button 1 tap ignored while awake (wake-up only; fleet show reserved for Leader).\n", myFloatNumber);
        }
    }

    // --- BUTTON 2: AUXILIARY / PHOTO & STANDBY SWITCH (GPIO 33) ---
    // - Leader Single Tap: Toggle Castle Photo Mode across ENTIRE FLEET
    // - Follower Single Tap: Toggle Castle Photo Mode LOCALLY only
    // - Double & Triple Taps: Disabled
    // - Long Hold (>= 3.0s): Leader puts ENTIRE FLEET into Corral Standby; Follower puts local costume into Corral Standby
    static bool b2WasPressed = false;
    static uint32_t b2DownTime = 0;
    static bool b2HoldHandled = false;
    static uint8_t b2PendingTaps = 0;
    static uint32_t b2FirstTapReleaseTime = 0;

    bool b2Pressed = b2Armed && b2Raw;

    if (b2Pressed && !b2WasPressed) {
        b2WasPressed = true;
        b2DownTime = now;
        b2HoldHandled = false;
        Serial.println("[BUTTON 2] Press detected (LOW)...");
    } else if (b2Pressed && b2WasPressed) {
        uint32_t holdElapsed = now - b2DownTime;
        if (!b2HoldHandled) {
            if (holdElapsed >= 3000) {
                // 3-SECOND LONG HOLD: ENTER CORRAL STANDBY / SLEEP
                b2HoldHandled = true;
                currentStandaloneMode = SHOW_MODE_CORRAL_STANDBY;

                if (isLeader) {
                    broadcastStandbyPacket(0x50);
                    Serial.println("[LEADER] 🌙 Button 2 Held 3s -> Dropped ENTIRE FLEET into Corral Standby Mode!");
                } else {
                    Serial.printf("[FOLLOWER] Float %d Button 2 Held 3s -> Dropped locally into Corral Standby Mode.\n", myFloatNumber);
                }

                for (int f = 0; f < 3; f++) {
                    fillActiveCostumeSolid(CRGB(30, 60, 255)); // 3 Soft Indigo pulses
                    FastLED.show();
                    digitalWrite(STATUS_LED_PIN, HIGH);
                    delay(80);
                    fillActiveCostumeSolid(CRGB::Black);
                    FastLED.show();
                    digitalWrite(STATUS_LED_PIN, LOW);
                    delay(60);
                }
                // Wait until Button 2 is physically released so extended holds (>3s) never latch a false tap into Photo Mode
                while (isButton2Down()) {
                    delay(10);
                }
                b2WasPressed = false;
                b2HoldHandled = false;
                Serial.println("[BUTTON 2] Physically released after 3s sleep hold -> staying firmly in Corral Standby Mode.");
                return;
            } else if (holdElapsed >= 1000) {
                // Soft indigo/blue progressive charging meter on first 3 pixels
                uint8_t chargeCount = (holdElapsed / 1000);
                if (chargeCount > 3) chargeCount = 3;
                for (int i = 0; i < FRONT_LEDS; i++) {
                    leds[i] = (i < chargeCount) ? CRGB(30, 60, 255) : CRGB::Black;
                }
                duplicateFrontToBack();
                FastLED.show();
                return;
            }
        }
    } else if (!b2Pressed && b2WasPressed) {
        b2WasPressed = false;
        uint32_t pressDuration = now - b2DownTime;
        Serial.printf("[BUTTON 2] Released (duration: %u ms)\n", pressDuration);

        if (b2HoldHandled) {
            b2HoldHandled = false;
            Serial.println("[BUTTON 2] Released after hold completed -> staying in current mode.");
            return;
        }

        if (pressDuration >= 1000) {
            Serial.printf("[BUTTON 2] Sleep hold aborted after %u ms -> returning to baseline with zero changes.\n", pressDuration);
            return;
        }

        // Button 2 Tap & Double-Tap detection (< 400ms double-tap window)
        if (!b2HoldHandled && pressDuration >= 50 && pressDuration < 600) {
            if (b2PendingTaps == 1 && (now - b2FirstTapReleaseTime <= 400)) {
                // DOUBLE TAP DETECTED on Button 2: Toggle 3% Warm White Starlight Mode!
                b2PendingTaps = 0;
                if (currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
                    // Turn OFF Warm White Mode -> return to Solo Show
                    currentStandaloneMode = previousStandaloneMode;
                    if (isLeader) {
                        broadcastWarmWhitePacket(0x49);
                        Serial.println("[LEADER] ✨ Button 2 Double-Tap -> Warm White Mode turned OFF for ENTIRE FLEET!");
                    } else {
                        Serial.printf("[FOLLOWER] Float %d Button 2 Double-Tap -> Warm White Mode turned OFF (local only).\n", myFloatNumber);
                    }
                    uint8_t wakeFloatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
                    fillActiveCostumeSolid(FLEET_ROSTER_INFO[wakeFloatIdx].color);
                    duplicateFrontToBack();
                    FastLED.show();
                    delay(100);
                } else {
                    // Turn ON Warm White Mode!
                    previousStandaloneMode = currentStandaloneMode;
                    if (isLeader) {
                        broadcastWarmWhitePacket(0x48);
                        Serial.println("[LEADER] ✨ Button 2 Double-Tap -> 3% Warm White Starlight Mode engaged for ENTIRE FLEET!");
                    } else {
                        Serial.printf("[FOLLOWER] Float %d Button 2 Double-Tap -> 3% Warm White Starlight Mode engaged (local only).\n", myFloatNumber);
                    }
                    // Visible confirmation: 2 distinct warm white pulses (150ms ON, 100ms OFF)
                    for (int f = 0; f < 2; f++) {
                        fillActiveCostumeSolid(CRGB(255, 185, 110));
                        FastLED.show();
                        delay(150);
                        fillActiveCostumeSolid(CRGB::Black);
                        FastLED.show();
                        delay(100);
                    }
                    currentStandaloneMode = SHOW_MODE_WARM_WHITE_SPARKLE;
                }
            } else {
                b2PendingTaps = 1;
                b2FirstTapReleaseTime = now;
            }
        }
    }

    // Evaluate Button 2 single tap once double-tap window expires (400ms)
    if (b2PendingTaps > 0 && !b2Pressed && (now - b2FirstTapReleaseTime > 400)) {
        b2PendingTaps = 0;
        if (currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
            // Single tap while in Warm White Mode exits back to Solo Show
            currentStandaloneMode = previousStandaloneMode;
            if (isLeader) {
                broadcastWarmWhitePacket(0x49);
                Serial.println("[LEADER] ☀️ Button 2 Tap -> Exited Warm White Mode for ENTIRE FLEET into Solo Show!");
            } else {
                Serial.printf("[FOLLOWER] Float %d Button 2 Tap -> Exited Warm White Mode locally into Solo Show.\n", myFloatNumber);
            }
            uint8_t wakeFloatIdx = (myFloatNumber >= 1 && myFloatNumber <= 7) ? (myFloatNumber - 1) : 0;
            fillActiveCostumeSolid(FLEET_ROSTER_INFO[wakeFloatIdx].color);
            duplicateFrontToBack();
            FastLED.show();
            delay(100);
        } else if (isLeader) {
            // Leader: Toggle Castle Photo Mode across ENTIRE FLEET
            if (currentStandaloneMode == SHOW_MODE_PHOTO_STATIC) {
                currentStandaloneMode = previousStandaloneMode;
                broadcastPhotoModePacket(0x47);
                Serial.println("[LEADER] 📸 Button 2 Tap -> Castle Photo Mode turned OFF for ENTIRE FLEET!");
            } else {
                previousStandaloneMode = currentStandaloneMode;
                currentStandaloneMode = SHOW_MODE_PHOTO_STATIC;
                broadcastPhotoModePacket(0x46);
                Serial.println("[LEADER] 📸 Button 2 Tap -> Castle Photo Mode turned ON for ENTIRE FLEET!");
            }
        } else {
            // Follower: Toggle Castle Photo Mode LOCALLY only
            if (currentStandaloneMode == SHOW_MODE_PHOTO_STATIC) {
                currentStandaloneMode = previousStandaloneMode;
                Serial.printf("[FOLLOWER] Float %d Button 2 Tap -> Castle Photo Mode turned OFF (local only).\n", myFloatNumber);
            } else {
                previousStandaloneMode = currentStandaloneMode;
                currentStandaloneMode = SHOW_MODE_PHOTO_STATIC;
                Serial.printf("[FOLLOWER] Float %d Button 2 Tap -> Castle Photo Mode turned ON (local only).\n", myFloatNumber);
            }
        }
    }

    // 2. Check for incoming live stream packets from Python Simulator
    static CRGB liveBackMatrixBuf[256];
    static uint32_t liveBackMatrixTime = 0;
    int packetSize = 0;
    while ((packetSize = udp.parsePacket()) > 0) {
        static uint8_t buffer[2048];
        int len = udp.read(buffer, sizeof(buffer));
        if (len >= 7 && 
            buffer[0] == 'M' && buffer[1] == 'S' && buffer[2] == 'E' && buffer[3] == 'P') {
            
            bool frameAccepted = false;
            int pIdx = 0;
            uint16_t frameLeds = 0;

            if (buffer[4] == 0x04 && len >= 8) {
                // Opcode 0x04: Independent 256-LED Back Matrix (indices 281..536) for 562-LED full costume
                uint8_t targetFloatId = buffer[5];
                if (targetFloatId == 0 || targetFloatId == myFloatNumber) {
                    uint16_t backCount = (buffer[6] << 8) | buffer[7];
                    int bIdx = 8;
                    int limit = min((int)backCount, 256);
                    for (int i = 0; i < limit && (bIdx + 2) < len; i++) {
                        uint8_t r = buffer[bIdx++];
                        uint8_t g = buffer[bIdx++];
                        uint8_t b = buffer[bIdx++];
#if !COMPILED_COLOR_ORDER_IS_GRB
                        liveBackMatrixBuf[i] = CRGB(g, r, b);
#else
                        liveBackMatrixBuf[i] = CRGB(r, g, b);
#endif
                    }
                    liveBackMatrixTime = now;
                }
                continue; // Wait for the paired front+fairy packet to call FastLED.show()
            } else if (buffer[4] == 0x01) {
                // Opcode 0x01: Universal broadcast frame (accepted by any float role)
                frameLeds = (buffer[5] << 8) | buffer[6];
                pIdx = 7;
                frameAccepted = true;
            } else if (buffer[4] == 0x02 && len >= 8) {
                // Opcode 0x02: Addressed Fleet Frame (filtered by float role)
                uint8_t targetFloatId = buffer[5];
                if (targetFloatId == 0 || targetFloatId == myFloatNumber) {
                    frameLeds = (buffer[6] << 8) | buffer[7];
                    pIdx = 8;
                    frameAccepted = true;
                }
            } else if (buffer[4] == 0x11 && len >= 27) {
                // Opcode 0x11: Fleet Building-Block Command v2 (28 bytes — 43 generic effects + stagger/layer/palette/envelope)
                uint8_t flags = buffer[26];
                if (flags & 0x01) {
                    liveCommandActive = true;
                    liveCommandLastRxMs = now;
                    liveCmdBlock.shirtMask     = buffer[5];
                    liveCmdBlock.effectId      = buffer[6];
                    liveCmdBlock.layerMask     = buffer[7];
                    liveCmdBlock.paletteMode   = buffer[8];
                    liveCmdBlock.colorA        = CRGB(buffer[9], buffer[10], buffer[11]);
                    liveCmdBlock.colorB        = CRGB(buffer[12], buffer[13], buffer[14]);
                    liveCmdBlock.bpm           = ((uint16_t)buffer[15] << 8) | buffer[16];
                    liveCmdBlock.direction     = (buffer[17] == 0xFF) ? -1 : 1;
                    liveCmdBlock.staggerMode   = buffer[18];
                    liveCmdBlock.staggerMs     = ((uint16_t)buffer[19] << 8) | buffer[20];
                    liveCmdBlock.sharedClockMs = ((uint32_t)buffer[21] << 24) | ((uint32_t)buffer[22] << 16) | ((uint32_t)buffer[23] << 8) | (uint32_t)buffer[24];
                    liveCmdBlock.envelope      = buffer[25];
                    liveCmdBlock.flags         = flags;
                } else {
                    liveCommandActive = false;
                }
                continue;
            } else if (buffer[4] == 0x10 && len >= 18) {
                // Opcode 0x10: Backward-compatible v1 command packet (18 bytes)
                uint8_t targetFloatId = buffer[5];
                uint8_t flags = buffer[17];
                if (flags & 0x01) {
                    liveCommandActive = true;
                    liveCommandLastRxMs = now;
                    liveCmdBlock.shirtMask     = (targetFloatId == 0) ? 0xFF : (1U << (targetFloatId - 1));
                    liveCmdBlock.effectId      = buffer[6];
                    liveCmdBlock.layerMask     = LAYER_ALL;
                    liveCmdBlock.paletteMode   = (flags & 0x02) ? PALETTE_COLOR_A : PALETTE_FLOAT_THEME;
                    liveCmdBlock.colorA        = CRGB(buffer[7], buffer[8], buffer[9]);
                    liveCmdBlock.colorB        = liveCmdBlock.colorA;
                    liveCmdBlock.bpm           = ((uint16_t)buffer[10] << 8) | buffer[11];
                    liveCmdBlock.direction     = (buffer[12] == 0xFF) ? -1 : 1;
                    liveCmdBlock.staggerMode   = STAGGER_NONE;
                    liveCmdBlock.staggerMs     = 0;
                    liveCmdBlock.sharedClockMs = ((uint32_t)buffer[13] << 24) | ((uint32_t)buffer[14] << 16) | ((uint32_t)buffer[15] << 8) | (uint32_t)buffer[16];
                    liveCmdBlock.envelope      = 255;
                    liveCmdBlock.flags         = flags;
                } else {
                    liveCommandActive = false;
                }
                continue;
            } else if (buffer[4] == 0x03 && len >= 6) {
                // Opcode 0x03: Corral Roll Call & Radar Diagnostics
                uint8_t cmd = buffer[5];
                uint8_t targetFloatId = (len >= 7) ? buffer[6] : 0;
                if (cmd == 0x02) {
                    // Identify Flash
                    if (targetFloatId == 0 || targetFloatId == myFloatNumber) {
                        triggerIdentifyFlash();
                    }
                } else if (cmd == 0x03) {
                    // ⚡ Rapid Attendance Roll Call
                    startRapidRollCall(millis());
                    broadcastRapidRollCallPacket();
                }
            }

            if (frameAccepted) {
                int hdrBytes = pIdx;
                if (isCurrentFloatMatrix16x16() && frameLeds >= 256) {
                    // Direct physical 16x16 matrix frame (0..255 = front matrix)
                    fill_solid(leds, MAX_LEDS_CAPACITY, CRGB::Black);
                    bool hasLiveBack = (liveBackMatrixTime != 0) && ((now - liveBackMatrixTime) < 500);
                    for (int i = 0; i < 256 && (pIdx + 2) < len; i++) {
                        uint8_t r = buffer[pIdx++];
                        uint8_t g = buffer[pIdx++];
                        uint8_t b = buffer[pIdx++];
#if !COMPILED_COLOR_ORDER_IS_GRB
                        CRGB mc(g, r, b);
#else
                        CRGB mc(r, g, b);
#endif
                        leds[i] = mc;
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
                        if ((281 + i) < MAX_LEDS_CAPACITY) leds[281 + i] = hasLiveBack ? liveBackMatrixBuf[i] : mc;
#elif !defined(DUPLICATE_FRONT_TO_BACK) || DUPLICATE_FRONT_TO_BACK
                        if ((256 + i) < MAX_LEDS_CAPACITY) leds[256 + i] = mc;
#endif
                    }
#if (defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE) || (defined(NUM_LEDS) && NUM_LEDS == 562)
                    if (frameLeds >= 306) {
                        // Right fairy (256..280) and Left fairy (packed at 281..305 or full 537..561)
                        // Simulator streams sRGB values; apply dim8_video (gamma ~2.0) + seed-bulb Green balance (96/176)
                        // + toFairyWireColor() so streamed colors match the hardware-calibrated Parade Gold/Red/Blue/Green!
                        for (int f = 256; f <= 280; f++) {
                            int off = hdrBytes + f * 3;
                            if (off + 2 < len) {
                                uint8_t rLin = dim8_video(buffer[off]);
                                uint8_t gLin = (uint8_t)(((uint16_t)dim8_video(buffer[off + 1]) * 139U) / 255U);
                                uint8_t bLin = dim8_video(buffer[off + 2]);
                                leds[f] = toFairyWireColor(CRGB(rLin, gLin, bLin));
                            }
                        }
                        int leftBaseIdx = (frameLeds >= 562) ? 537 : 281;
                        for (int k = 0; k < 25; k++) {
                            int off = hdrBytes + (leftBaseIdx + k) * 3;
                            if (off + 2 < len) {
                                uint8_t rLin = dim8_video(buffer[off]);
                                uint8_t gLin = (uint8_t)(((uint16_t)dim8_video(buffer[off + 1]) * 139U) / 255U);
                                uint8_t bLin = dim8_video(buffer[off + 2]);
                                leds[537 + k] = toFairyWireColor(CRGB(rLin, gLin, bLin));
                            }
                        }
                    }
#endif
                } else {
                    int ledsToUpdate = min((int)frameLeds, (int)FRONT_LEDS);
                    for (int i = 0; i < ledsToUpdate && (pIdx + 2) < len; i++) {
                        leds[i].r = buffer[pIdx++];
                        leds[i].g = buffer[pIdx++];
                        leds[i].b = buffer[pIdx++];
                    }
                    // Duplicate front LEDs to back LEDs (or scatter active LEDs across 16x16 matrix)
                    duplicateFrontToBack();
                }
                
                FastLED.show();
                lastStreamPacketTime = now;
                isLiveStreaming = true;
                digitalWrite(STATUS_LED_PIN, HIGH); // Solid blue during active stream
                return; // Handled our frame, stay in live streaming mode!
            }
        }
    }

    // 3. Check if live stream recently ended (> 2.5 seconds timeout)
    if (isLiveStreaming && (now - lastStreamPacketTime > 2500)) {
        isLiveStreaming = false;
        Serial.println("[MODE] Live stream ended. Resuming standalone mode.");
    }

    // 4. If simulator is NOT streaming raw pixels, prioritize live 28B Command Sync (Opcode 0x11), then standalone mode!
    if (!isLiveStreaming) {
        if (liveCommandActive && (now - liveCommandLastRxMs) < 2500) {
            renderFleetBuildingBlock(liveCmdBlock, now, liveCommandLastRxMs);
        } else if (currentStandaloneMode == SHOW_MODE_PHOTO_STATIC) {
            renderCastlePhotoMode();
            FastLED.show();
            digitalWrite(STATUS_LED_PIN, HIGH);
            delay(20);
        } else if (currentStandaloneMode == SHOW_MODE_WARM_WHITE_SPARKLE) {
            renderWarmWhiteSparkle(now);
            FastLED.show();
            digitalWrite(STATUS_LED_PIN, HIGH);
            delay(20);
        } else if (currentStandaloneMode == SHOW_MODE_CORRAL_STANDBY) {
            renderCorralStandby(now);
            if (!isCurrentFloatMatrix16x16()) {
                duplicateFrontToBack();
            }
            FastLED.show();
            delay(20);
        } else if (currentStandaloneMode == SHOW_MODE_RAPID_ROLL_CALL) {
            uint32_t elapsedMs = now - rapidRollCallStartTime;
            if (elapsedMs < RAPID_ROLL_CALL_TOTAL_MS) {
                static uint32_t lastRollCallSyncTx = 0;
                if (isLeader && (now - lastRollCallSyncTx >= 150)) {
                    lastRollCallSyncTx = now;
                    broadcastRapidRollCallPacket(elapsedMs, false);
                }
                renderRapidRollCall(elapsedMs);
            } else {
                currentStandaloneMode = previousStandaloneMode;
                fillActiveCostumeSolid(CRGB::Black);
                FastLED.show();
                Serial.println("[ROLL CALL] ⚡ Rapid Attendance Roll Call complete -> returned to baseline.");
            }
        } else if (currentStandaloneMode == SHOW_MODE_FLEET_30S_ROUTINE) {
            uint32_t elapsedMs = now - fleetRoutineStartTime;
            if (elapsedMs < FLEET_ROUTINE_TOTAL_MS) {
                static uint32_t lastRoutineSyncTx = 0;
                if (isLeader && (now - lastRoutineSyncTx >= 250)) {
                    lastRoutineSyncTx = now;
                    broadcastFleetRoutinePacket(0x30, elapsedMs, false);
                }
                render30sFleetRoutine(elapsedMs);
            } else {
                // Routine complete! Return automatically to regular individual program at t=0
                autonomousShowStartTime = now;
                currentStandaloneMode = previousStandaloneMode;
                Serial.printf("[FLEET] %u ms Fleet Routine finished -> restarted all solo shows at t=0.\n", FLEET_ROUTINE_TOTAL_MS);
            }
        } else if (currentStandaloneMode == SHOW_MODE_AUTONOMOUS_SEQUENCE) {
            runAutonomousShowSequence(now);
        } else {
            runFleetSync(now);
        }
    }
}
