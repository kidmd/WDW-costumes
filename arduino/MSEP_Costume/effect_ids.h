#pragma once
#include <stdint.h>

// ============================================================================
// MSEP SHARED EFFECT ID TABLE (43 Generic Solo Effects + Fleet Building Blocks)
// Single source of truth synchronized with simulator/app.js (EFFECT_ID_MAP)
// ============================================================================

// --- Utility (0..2) ---
static const uint8_t EFF_OFF                = 0;
static const uint8_t EFF_PHOTO_MODE         = 1;
static const uint8_t EFF_RAINBOW_CYCLE      = 2;

// --- Sparkles (3..7) ---
static const uint8_t EFF_STEADY_SPARKLE     = 3;
static const uint8_t EFF_SPARKLE_STORM      = 4;
static const uint8_t EFF_PIXIE_DUST         = 5;
static const uint8_t EFF_CONFETTI           = 6;
static const uint8_t EFF_CINDERELLA_TWINKLE = 7;

// --- Glows & Ambient (8..15) ---
static const uint8_t EFF_COLOR_MATCH        = 8;
static const uint8_t EFF_PULSE              = 9;
static const uint8_t EFF_FILAMENT_GLOW      = 10;
static const uint8_t EFF_CANDLE_FLICKER     = 11;
static const uint8_t EFF_TIDAL_RIPPLE       = 12;
static const uint8_t EFF_DIM_GLOW           = 13;
static const uint8_t EFF_HEARTBEAT          = 14;
static const uint8_t EFF_TWO_TONE_FADE      = 15;

// --- Flashes & Strobes (16..19) ---
static const uint8_t EFF_FLASH_SLOW         = 16;
static const uint8_t EFF_FIREWORKS          = 17;
static const uint8_t EFF_PAPARAZZI          = 18;
static const uint8_t EFF_DOUBLE_BLINK       = 19;

// --- Chases & Waves (20..30) ---
static const uint8_t EFF_CHASE              = 20;
static const uint8_t EFF_COMET              = 21;
static const uint8_t EFF_SCANNER            = 22;
static const uint8_t EFF_MARQUEE            = 23;
static const uint8_t EFF_MOUSE_SCAMPER      = 24;
static const uint8_t EFF_FLASHLIGHT         = 25;
static const uint8_t EFF_TRAVELING_WAVE     = 26;
static const uint8_t EFF_DUAL_CHASE         = 27;
static const uint8_t EFF_BARBER_POLE        = 28;
static const uint8_t EFF_TRIPLET_CHASE      = 29;
static const uint8_t EFF_SPOTLIGHT_SWAP     = 30;

// --- Wipes & Sweeps (31..42) ---
static const uint8_t EFF_COLOR_WIPE         = 31;
static const uint8_t EFF_WIPE_BOTTOM_UP     = 32;
static const uint8_t EFF_WIPE_TOP_DOWN      = 33;
static const uint8_t EFF_WIPE_LEFT_RIGHT    = 34;
static const uint8_t EFF_WIPE_RIGHT_LEFT    = 35;
static const uint8_t EFF_WIPE_DIAG_BL_TR    = 36;
static const uint8_t EFF_WIPE_DIAG_BR_TL    = 37;
static const uint8_t EFF_WIPE_DIAG_TL_BR    = 38;
static const uint8_t EFF_WIPE_DIAG_TR_BL    = 39;
static const uint8_t EFF_WIPE_CENTER_OUT    = 40;
static const uint8_t EFF_CURTAIN_WIPE       = 41;
static const uint8_t EFF_RANDOM_DISSOLVE    = 42;

// --- Classic Multi-Shirt Fleet Choreography Moves (50..67) ---
static const uint8_t EFF_FLEET_WAVE_FORWARD     = 50;
static const uint8_t EFF_FLEET_WAVE_REVERSE     = 51;
static const uint8_t EFF_FLEET_PULSE            = 52;
static const uint8_t EFF_FLEET_SPARKLE_STORM    = 53;
static const uint8_t EFF_FLEET_CENTER_BURST     = 54;
static const uint8_t EFF_FLEET_CONVERGE_CENTER  = 55;
static const uint8_t EFF_FLEET_WIG_WAG          = 56;
static const uint8_t EFF_FLEET_BATON_CHASE      = 57;
static const uint8_t EFF_FLEET_PING_PONG_WAVE   = 58;
static const uint8_t EFF_FLEET_COLOR_WASH_CHASE = 59;
static const uint8_t EFF_FLEET_RAINBOW_SWEEP    = 60;
static const uint8_t EFF_FLEET_STROBE_ALL       = 61;
static const uint8_t EFF_FLEET_SHIMMER_DRIFT    = 62;
static const uint8_t EFF_FLEET_GRAND_FINALE     = 63;
static const uint8_t EFF_FLEET_COLOR_COLLISION  = 64;
static const uint8_t EFF_FLEET_CROSS_DISSOLVE   = 65;
static const uint8_t EFF_FLEET_RIPPLE_ECHO      = 66;
static const uint8_t EFF_FLEET_SPARKLE_CASCADE  = 67;

// --- Special Fleet Building-Block Directives (100..102) ---
static const uint8_t EFF_PLAY_OWN_SIGNATURE = 100; // Run this float's own signature animation
static const uint8_t EFF_RUN_SOLO_SHOW      = 101; // Resume/run this float's autonomous solo show
static const uint8_t EFF_HOLD_FRAME         = 102; // Freeze current frame on all LEDs

// --- Layer Mask Bits (Opcode 0x11) ---
static const uint8_t LAYER_FRONT_PANEL      = 0x01;
static const uint8_t LAYER_BACK_PANEL       = 0x02;
static const uint8_t LAYER_FAIRY_LIGHTS     = 0x04;
static const uint8_t LAYER_ALL              = 0x07;

// --- Palette Modes (Opcode 0x11) ---
static const uint8_t PALETTE_FLOAT_THEME    = 0; // Each shirt uses its own float theme/artwork color
static const uint8_t PALETTE_COLOR_A        = 1; // Uniform Fleet Color A
static const uint8_t PALETTE_DUAL_AB        = 2; // Alternating / gradient Color A & Color B
static const uint8_t PALETTE_RAINBOW_SHIRT  = 3; // Unique rainbow hue per shirt (1..7)
static const uint8_t PALETTE_STARLIGHT_WHT  = 4; // Warm incandescent starlight white

// --- Per-Shirt Stagger Modes (Opcode 0x11) ---
static const uint8_t STAGGER_NONE           = 0;
static const uint8_t STAGGER_FORWARD        = 1; // Float 1 -> 7
static const uint8_t STAGGER_REVERSE        = 2; // Float 7 -> 1
static const uint8_t STAGGER_CENTER_OUT     = 3; // Float 4 -> 3/5 -> 2/6 -> 1/7
static const uint8_t STAGGER_PING_PONG      = 4; // Bounces 1 -> 7 -> 1
