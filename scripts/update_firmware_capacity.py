import os

files = ['src/main.cpp', 'arduino/MSEP_Costume/MSEP_Costume.ino']

for fpath in files:
    with open(fpath, 'r', encoding='utf-8') as f:
        text = f.read()

    # 1. Update MAX_LEDS_CAPACITY from 512 to 600
    old_cap = '#define MAX_LEDS_CAPACITY   512     // Buffer capacity supporting 200 pebble LEDs or 512 (2x256) 16x16 matrix LEDs'
    new_cap = '#define MAX_LEDS_CAPACITY   600     // Buffer capacity supporting up to 562 LEDs in full closed-loop costume architecture'

    if old_cap in text:
        text = text.replace(old_cap, new_cap, 1)
        print(f'Updated MAX_LEDS_CAPACITY in {fpath}')
    else:
        print(f'Note: old_cap not matched exactly in {fpath}')

    # 2. Add COSTUME_FULL_562_MODE config handling right before FRONT_LEDS
    old_leds_def = """#ifndef FRONT_LEDS
#define FRONT_LEDS          100     // 100 LEDs on front of costume shirt
#endif

#ifndef BACK_LEDS
#define BACK_LEDS           100     // 100 LEDs on back of costume shirt
#endif

#ifndef NUM_LEDS
#define NUM_LEDS            200     // 200 total LEDs (100 front + 100 back)
#endif"""

    new_leds_def = """#if defined(COSTUME_FULL_562_MODE) && COSTUME_FULL_562_MODE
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
#endif"""

    if old_leds_def in text:
        text = text.replace(old_leds_def, new_leds_def, 1)
        print(f'Updated LED counts definition in {fpath}')
    else:
        print(f'Note: old_leds_def not matched exactly in {fpath}')

    with open(fpath, 'w', encoding='utf-8') as f:
        f.write(text)

print('Firmware capacity synchronization completed.')
