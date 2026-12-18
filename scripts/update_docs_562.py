import os
from datetime import datetime

# 1. Update PROJECT_PROGRESS.md
with open('PROJECT_PROGRESS.md', 'r', encoding='utf-8') as f:
    prog_text = f.read()

new_log_entry = """### November 7, 2026 - 562-LED Full Closed-Loop Costume Architecture & Multi-Track Parade Timeline
- **Hardware Architecture & Topology:**
  - Designed and implemented the complete 562-LED continuous closed-loop wearable costume topology:
    - **Front 16×16 FPCB Matrix Badge:** LEDs 0..255 (Chest Badge above bib).
    - **Wearer's Right Fairy Strand:** LEDs 256..280 (25 LEDs: 11 front ribcage accordion zig-zag, 1 front shoulder, 1 back shoulder, 12 back ribcage accordion zig-zag).
    - **Back 16×16 FPCB Matrix Badge:** LEDs 281..536 (Back Badge).
    - **Wearer's Left Fairy Strand:** LEDs 537..561 (25 LEDs: 12 back ribcage accordion zig-zag, 1 back shoulder, 1 front shoulder, 11 front ribcage accordion zig-zag).
  - Both strands curve down the ribs in gentle anatomical sweeps and terminate at `(x=0.50, y=0.530)` under the front panel where the continuous loop begins.
  - Ribcage accordion zig-zag compresses physical 10cm seed LED spacing to ~3.3cm vertical pitch; shoulder apex features 30cm single strand with two 10cm spaced LEDs.
- **Simulator & Visualizer Engine (`simulator/app.js`, `simulator/index.html`, `simulator/style.css`):**
  - Added **Hardware Architecture Switcher** option: `✨ Full Costume (562 LEDs)`.
  - Added **Front ⇄ Back Flip View** (`F` key and toolbar button `🔄 Front View` / `🔄 Back View`) with seamless bib hiding on back view and matrix coordinate translation.
  - Implemented multi-track timeline layering in `renderTimelineLayers()`:
    - Track 1: `🌐 Global 360° Overrides (562 LEDs)` - traveling waves, rainbow sweeps, and chases that travel around the runner's entire body in a 360-degree loop.
    - Track 2: `🔲 16×16 Panels Track (512 LEDs)` - Front & Back panels sharing choreography.
    - Track 3: `✨ Fairy Strands Track (50 LEDs)` - Left & Right fairy loops sharing choreography.
  - Implemented independent resting baselines: Panels display float-theme shimmer and matrix colors; fairy lights display an organic 2700K warm incandescent starlight twinkle and breathing amber/gold rib glow (`evalFairyBaselineColor`).
  - Integrated hit-testing and inspector updates for both matrix cells and fairy light bulbs across Front and Back views.
- **ESP32 Firmware & Safety Standards (`src/main.cpp`, `arduino/MSEP_Costume/MSEP_Costume.ino`, `simulator.py`):**
  - Increased `MAX_LEDS_CAPACITY` from 512 to 600 LEDs in both C++ firmware files to safely allocate buffers for all 562 LEDs.
  - Enforced strict 5V 2.0A power limiting via `FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000);` (Rule 2).
  - Maintained 100% dual-core compatibility for ESP32 Arduino Core 2.x and Core 3.x+ with ESP-NOW callbacks (Rule 5).
  - Updated `simulator.py` export routine to generate `#define COSTUME_FULL_562_MODE 1` and `#define NUM_LEDS 562`.

"""

log_target = "## Progress Log\n"
if log_target in prog_text:
    prog_text = prog_text.replace(log_target, log_target + "\n" + new_log_entry, 1)
    with open('PROJECT_PROGRESS.md', 'w', encoding='utf-8') as f:
        f.write(prog_text)
    print("Updated PROJECT_PROGRESS.md successfully!")
else:
    print("Warning: ## Progress Log not found in PROJECT_PROGRESS.md")

# 2. Update SIMULATOR_USER_GUIDE.md
with open('SIMULATOR_USER_GUIDE.md', 'r', encoding='utf-8') as f:
    guide_text = f.read()

# Add Full Costume Architecture note in Section 1
guide_old_sec1 = """The simulator acts as a virtual workbench and lighting console for your WS2812B addressable LED costumes:"""
guide_new_sec1 = """The simulator acts as a virtual workbench and lighting console for your WS2812B addressable LED costumes:
- **Full Costume Architecture (562 LEDs):** Full 360° closed-loop wearable simulation featuring Front 16×16 Badge (0..255), Right Fairy Strand (256..280), Back 16×16 Badge (281..536), and Left Fairy Strand (537..561).
- **Front ⇄ Back Flip View:** Toggle dynamically with the `F` key or the `🔄 Front View` / `🔄 Back View` canvas button to inspect and wire both front and back chest badges and ribcage light loops.
- **Multi-Track Master Timeline:** Dedicated tracks for 16×16 Panels (Front & Back) and Fairy Strands (Left & Right), plus a Global 360° Overrides track that sweeps traveling waves around the runner's entire body."""

if guide_old_sec1 in guide_text:
    guide_text = guide_text.replace(guide_old_sec1, guide_new_sec1, 1)
    print("Updated SIMULATOR_USER_GUIDE.md Section 1")

# Add shortcut to Section 17 cheat sheet
shortcut_target = "| `0` (Zero) | Reset Zoom | Re-centers the shirt canvas and sets zoom to 100%. |"
shortcut_new = """| `F` | Flip Front ⇄ Back View | Toggles between Front and Back shirt view for full 562-LED costume inspection. |
| `0` (Zero) | Reset Zoom | Re-centers the shirt canvas and sets zoom to 100%. |"""

if shortcut_target in guide_text:
    guide_text = guide_text.replace(shortcut_target, shortcut_new, 1)
    print("Updated SIMULATOR_USER_GUIDE.md Section 17")

with open('SIMULATOR_USER_GUIDE.md', 'w', encoding='utf-8') as f:
    f.write(guide_text)

print("Documentation update complete.")
