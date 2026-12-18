import os

# 1. Update simulator/app.js
with open('simulator/app.js', 'r', encoding='utf-8') as f:
    app_text = f.read()

old_app_func = """// Reparameterizes the 562-LED closed loop into a physically balanced progress space [0.0, 1.0)
// Gives generous, graceful pacing to the fairy lights (20% of cycle for each 25-LED strand),
// so waves and sweeps deliberately slow down along the ribcage and shoulders instead of flashing by.
function getCostumeNormalizedLoopCoord(index) {
    if (typeof currentHardwareMode === 'undefined' || currentHardwareMode !== 'full_costume') {
        return index / Math.max(1, (typeof leds !== 'undefined' ? leds.length : 200));
    }

    // Segment 0: Front 16x16 Panel (0..255) -> 30% of wave duration (0.00 to 0.30)
    if (index >= 0 && index <= 255) {
        return (index / 256.0) * 0.30;
    }
    // Segment 1: Right Fairy Loop (256..280, 25 LEDs) -> 20% of wave duration (0.30 to 0.50)
    // Slower speed: ~6.8x more time per LED than panel pixels!
    else if (index >= 256 && index <= 280) {
        return 0.30 + ((index - 256) / 25.0) * 0.20;
    }
    // Segment 2: Back 16x16 Panel (281..536) -> 30% of wave duration (0.50 to 0.80)
    else if (index >= 281 && index <= 536) {
        return 0.50 + ((index - 281) / 256.0) * 0.30;
    }
    // Segment 3: Left Fairy Loop (537..561, 25 LEDs) -> 20% of wave duration (0.80 to 1.00)
    // Slower speed: ~6.8x more time per LED than panel pixels!
    else if (index >= 537 && index <= 561) {
        return 0.80 + ((index - 537) / 25.0) * 0.20;
    }
    return (index % 562) / 562.0;
}"""

new_app_func = """// Symmetrical theatrical wave progression for 562-LED costume [0.0, 1.0):
// 1. Down the Front 16x16 Panel (0..255, Row 0 -> Row 15): 28% of cycle (0.00 to 0.28)
// 2. Out & Up along Front Fairy Lights at the same time (Left & Right mirrored): 22% of cycle (0.28 to 0.50)
// 3. Down & Over Back Fairy Lights at the same time (Left & Right mirrored): 22% of cycle (0.50 to 0.72)
// 4. Up the Back 16x16 Panel (281..536, Row 15 -> Row 0): 28% of cycle (0.72 to 1.00)
function getCostumeNormalizedLoopCoord(index) {
    if (typeof currentHardwareMode === 'undefined' || currentHardwareMode !== 'full_costume') {
        return index / Math.max(1, (typeof leds !== 'undefined' ? leds.length : 200));
    }

    // Stage 1: Down the Front Panel (Row 0 -> Row 15)
    if (index >= 0 && index <= 255) {
        const row = Math.floor(index / 16.0); // 0 (top) to 15 (bottom)
        return 0.00 + ((row + 0.5) / 16.0) * 0.28;
    }

    // Stage 2: Out and Up Along Front Fairy Lights (Left & Right mirrored)
    // Right Front: 256..266 (ribs i=0..10), 267 (shoulder i=11)
    else if (index >= 256 && index <= 267) {
        const i = index - 256;
        return 0.28 + (i / 11.0) * 0.22;
    }
    // Left Front: 561..551 (ribs i=0..10), 550 (shoulder i=11)
    else if (index >= 550 && index <= 561) {
        const i = 561 - index;
        return 0.28 + (i / 11.0) * 0.22;
    }

    // Stage 3: Down and Over Back Fairy Lights (Left & Right mirrored)
    // Right Back: 268 (shoulder j=0), 269..280 (ribs j=1..12)
    else if (index >= 268 && index <= 280) {
        const j = index - 268;
        return 0.50 + (j / 12.0) * 0.22;
    }
    // Left Back: 549 (shoulder j=0), 548..537 (ribs j=1..12)
    else if (index >= 537 && index <= 549) {
        const j = 549 - index;
        return 0.50 + (j / 12.0) * 0.22;
    }

    // Stage 4: Up the Back Panel (Row 15 -> Row 0)
    else if (index >= 281 && index <= 536) {
        const mIdx = index - 281;
        const row = Math.floor(mIdx / 16.0); // 0 (top) to 15 (bottom)
        const upFrac = ((15 - row) + 0.5) / 16.0;
        return 0.72 + upFrac * 0.28;
    }

    return (index % 562) / 562.0;
}"""

if old_app_func in app_text:
    app_text = app_text.replace(old_app_func, new_app_func, 1)
    with open('simulator/app.js', 'w', encoding='utf-8') as f:
        f.write(app_text)
    print("Updated simulator/app.js getCostumeNormalizedLoopCoord!")
else:
    print("Warning: old_app_func not matched in app.js")

# 2. Update src/main.cpp and arduino/MSEP_Costume/MSEP_Costume.ino
cpp_files = ['src/main.cpp', 'arduino/MSEP_Costume/MSEP_Costume.ino']

old_cpp_func = """// Physical closed-loop pacing for 562-LED costume:
// Front Panel (0..255): 30% of wave (0..299)
// Right Fairy Strand (256..280, 25 LEDs): 20% of wave (300..499) -> ~6.8x slower per LED!
// Back Panel (281..536, 256 LEDs): 30% of wave (500..799)
// Left Fairy Strand (537..561, 25 LEDs): 20% of wave (800..999) -> ~6.8x slower per LED!
inline uint16_t getCostumePacedLoopPosition(uint16_t index) {
    if (index < 256) {
        return (uint16_t)(((uint32_t)index * 300) / 256);
    } else if (index <= 280) {
        return (uint16_t)(300 + (((uint32_t)(index - 256) * 200) / 25));
    } else if (index <= 536) {
        return (uint16_t)(500 + (((uint32_t)(index - 281) * 300) / 256));
    } else if (index <= 561) {
        return (uint16_t)(800 + (((uint32_t)(index - 537) * 200) / 25));
    }
    return (uint16_t)(((uint32_t)(index % 562) * 1000) / 562);
}"""

new_cpp_func = """// Symmetrical theatrical wave progression for 562-LED costume:
// 1. Down Front Panel (0..255): 28% (0..279)
// 2. Out & Up along Front Fairy Lights mirrored (256..267 & 550..561): 22% (280..499)
// 3. Down & Over Back Fairy Lights mirrored (268..280 & 537..549): 22% (500..719)
// 4. Up Back Panel (281..536): 28% (720..999)
inline uint16_t getCostumePacedLoopPosition(uint16_t index) {
    if (index < 256) {
        uint8_t row = index / 16; // 0 (top) to 15 (bottom)
        return (uint16_t)(((uint32_t)row * 280) / 16 + 8);
    } else if (index <= 267) {
        // Right Front: 256..267 (0..11)
        uint8_t i = index - 256;
        return (uint16_t)(280 + (((uint32_t)i * 220) / 11));
    } else if (index >= 550 && index <= 561) {
        // Left Front: 561..550 (0..11)
        uint8_t i = 561 - index;
        return (uint16_t)(280 + (((uint32_t)i * 220) / 11));
    } else if (index <= 280) {
        // Right Back: 268..280 (0..12)
        uint8_t j = index - 268;
        return (uint16_t)(500 + (((uint32_t)j * 220) / 12));
    } else if (index >= 537 && index <= 549) {
        // Left Back: 549..537 (0..12)
        uint8_t j = 549 - index;
        return (uint16_t)(500 + (((uint32_t)j * 220) / 12));
    } else if (index <= 536) {
        // Back Panel (281..536): Row 15 (bottom) to Row 0 (top)
        uint16_t mIdx = index - 281;
        uint8_t row = mIdx / 16; // 0 (top) to 15 (bottom)
        uint8_t upRow = 15 - row;
        return (uint16_t)(720 + (((uint32_t)upRow * 280) / 16 + 8));
    }
    return (uint16_t)(((uint32_t)(index % 562) * 1000) / 562);
}"""

for fpath in cpp_files:
    with open(fpath, 'r', encoding='utf-8') as f:
        cpp_text = f.read()

    if old_cpp_func in cpp_text:
        cpp_text = cpp_text.replace(old_cpp_func, new_cpp_func, 1)
        with open(fpath, 'w', encoding='utf-8') as f:
            f.write(cpp_text)
        print(f"Updated {fpath} getCostumePacedLoopPosition!")
    else:
        print(f"Warning: old_cpp_func not matched in {fpath}")

print("All files updated successfully.")
