#include <Arduino.h>
#include <FastLED.h>

// ============================================================================
// WDW COSTUMES: 570 LED BENCH TEST (PANELS + FAIRY LIGHTS + PANELS)
// ============================================================================
// Physical Layout on a Single GPIO 16 Data Line:
// 1. Panel 1 (Front 16x16) : 256 LEDs  [Indices   0 .. 255] -> Native GRB
// 2. Fairy Lights Strand   :  50 LEDs  [Indices 256 .. 305] -> Native RGB (Swapped R&G)
// 3. Panel 2 (Back 16x16)  : 256 LEDs  [Indices 306 .. 561] -> Native GRB
// 4. Safety Padding        :   8 LEDs  [Indices 562 .. 569] -> Native GRB
// Total                    : 570 LEDs
// ============================================================================

#define PANEL_1_COUNT   256
#define FAIRY_COUNT     50
#define PANEL_2_COUNT   256
#define PAD_COUNT       8
#define NUM_LEDS        (PANEL_1_COUNT + FAIRY_COUNT + PANEL_2_COUNT + PAD_COUNT) // 570

#define DATA_PIN        16      // Default GPIO 16
#define LED_TYPE        WS2812B
#define COLOR_ORDER     GRB     // Primary controller stream tuned for 16x16 panels
#define STATUS_LED_PIN  2       // Onboard blue status LED

// Power safety limits (bench test powered via ESP32 USB / VIN header)
#define BRIGHTNESS      12      // Safe dim test brightness (0-255)
#define MAX_MILLIAMPS   850     // Strict USB protection ceiling

CRGB leds[NUM_LEDS];

// Main Street Electrical Parade Warm Gold / Amber
const CRGB DIM_GOLD = CRGB(255, 150, 15);

// Helper function to handle mixed color orders on the same data line
void setPixel(int i, CRGB color) {
    if (i >= PANEL_1_COUNT && i < (PANEL_1_COUNT + FAIRY_COUNT)) {
        // Fairy lights are RGB chips on a GRB data stream:
        // Swapping R and G corrects the green tint to match the warm gold!
        leds[i] = CRGB(color.g, color.r, color.b);
    } else {
        // Panels 1 & 2 (and trailing padding) are native GRB
        leds[i] = color;
    }
}

void applyAllLeds(CRGB color) {
    for (int i = 0; i < NUM_LEDS; i++) {
        setPixel(i, color);
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println();
    Serial.println("================================================================");
    Serial.println("🏰 MSEP BENCH TEST: DUAL PANELS + 50 FAIRY LIGHTS");
    Serial.println("================================================================");
    Serial.printf("Panel 1 (Front 16x16) : LEDs   0 to %d (GRB)\n", PANEL_1_COUNT - 1);
    Serial.printf("Fairy Lights (Strand) : LEDs %d to %d (RGB Color-Corrected)\n", PANEL_1_COUNT, PANEL_1_COUNT + FAIRY_COUNT - 1);
    Serial.printf("Panel 2 (Back 16x16)  : LEDs %d to %d (GRB)\n", PANEL_1_COUNT + FAIRY_COUNT, PANEL_1_COUNT + FAIRY_COUNT + PANEL_2_COUNT - 1);
    Serial.printf("Padding               : LEDs %d to %d\n", PANEL_1_COUNT + FAIRY_COUNT + PANEL_2_COUNT, NUM_LEDS - 1);
    Serial.printf("Total Configured      : %d LEDs\n", NUM_LEDS);
    Serial.printf("FastLED Safety Cap    : 5V @ %d mA\n", MAX_MILLIAMPS);
    Serial.println("================================================================");

    pinMode(STATUS_LED_PIN, OUTPUT);
    digitalWrite(STATUS_LED_PIN, HIGH);

    FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MILLIAMPS);
    FastLED.addLeds<LED_TYPE, DATA_PIN, COLOR_ORDER>(leds, NUM_LEDS)
           .setCorrection(TypicalLEDStrip);
    FastLED.setBrightness(BRIGHTNESS);

    applyAllLeds(DIM_GOLD);
    FastLED.show();

    Serial.println(">> SUCCESS: All 570 LEDs matched to Warm Gold!");
    Serial.println(">> Panels and Fairy Lights should now match identically.");
    Serial.println("================================================================");
}

void loop() {
    applyAllLeds(DIM_GOLD);
    FastLED.show();

    digitalWrite(STATUS_LED_PIN, HIGH);
    delay(500);
    digitalWrite(STATUS_LED_PIN, LOW);
    delay(500);
}
