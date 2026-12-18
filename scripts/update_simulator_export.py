with open('simulator/app.js', 'r', encoding='utf-8') as f:
    app_text = f.read()

# 1. Update export payload at line ~22676
old_payload_1 = """            numLeds: totalActiveFront,
            floatId: effectiveFloatId,
            matrix16x16Mode: isMatrix16x16,"""

new_payload_1 = """            numLeds: totalActiveFront,
            floatId: effectiveFloatId,
            fullCostumeMode: (currentHardwareMode === 'full_costume'),
            matrix16x16Mode: isMatrix16x16 || (currentHardwareMode === 'full_costume'),"""

if old_payload_1 in app_text:
    app_text = app_text.replace(old_payload_1, new_payload_1, 1)
    print("Updated app.js export payload 1")
else:
    print("Warning: old_payload_1 not found in app.js")

# 2. Update export payload at line ~25685
old_payload_2 = """            includeTopNubs: params.tpuIncludeTopNubs === true,
            matrix16x16Mode: isMatrix16,"""

new_payload_2 = """            includeTopNubs: params.tpuIncludeTopNubs === true,
            fullCostumeMode: (currentHardwareMode === 'full_costume'),
            matrix16x16Mode: isMatrix16 || (currentHardwareMode === 'full_costume'),"""

if old_payload_2 in app_text:
    app_text = app_text.replace(old_payload_2, new_payload_2, 1)
    print("Updated app.js export payload 2")
else:
    print("Warning: old_payload_2 not found in app.js")

with open('simulator/app.js', 'w', encoding='utf-8') as f:
    f.write(app_text)

# 3. Update simulator.py
with open('simulator.py', 'r', encoding='utf-8') as f:
    sim_text = f.read()

old_sim_block = """            num_front = int(payload.get("numLeds", 100))
            num_back = num_front
            total_leds = num_front + num_back  # 200 LEDs (100 front + 100 back duplicated)
            matrix_16x16_mode = 1 if payload.get("matrix16x16Mode", False) else 0"""

new_sim_block = """            full_costume_mode = 1 if payload.get("fullCostumeMode", False) else 0
            matrix_16x16_mode = 1 if (payload.get("matrix16x16Mode", False) or full_costume_mode) else 0
            if full_costume_mode:
                num_front = 256
                num_back = 256
                total_leds = 562  # 562 total LEDs: Front 256 + Right Fairy 25 + Back 256 + Left Fairy 25
            else:
                num_front = int(payload.get("numLeds", 100))
                num_back = num_front
                total_leds = num_front + num_back  # 200 LEDs (100 front + 100 back duplicated)"""

if old_sim_block in sim_text:
    sim_text = sim_text.replace(old_sim_block, new_sim_block, 1)
    print("Updated simulator.py parsing block")
else:
    print("Warning: old_sim_block not found in simulator.py")

old_define_block = """#define NUM_LEDS {total_leds}
#define FRONT_LEDS {num_front}
#define BACK_LEDS {num_back}
#define DUPLICATE_FRONT_TO_BACK 1
#define COSTUME_MATRIX_16X16_MODE {matrix_16x16_mode}"""

new_define_block = """#define NUM_LEDS {total_leds}
#define FRONT_LEDS {num_front}
#define BACK_LEDS {num_back}
#define DUPLICATE_FRONT_TO_BACK 1
#define COSTUME_MATRIX_16X16_MODE {matrix_16x16_mode}
#define COSTUME_FULL_562_MODE {full_costume_mode}"""

if old_define_block in sim_text:
    sim_text = sim_text.replace(old_define_block, new_define_block, 1)
    print("Updated simulator.py defines block")
else:
    print("Warning: old_define_block not found in simulator.py")

with open('simulator.py', 'w', encoding='utf-8') as f:
    f.write(sim_text)

print("Export updates applied successfully!")
