import os

# 1. Update PROJECT_PROGRESS.md
with open('PROJECT_PROGRESS.md', 'r', encoding='utf-8') as f:
    prog_text = f.read()

new_log_entry = """### November 7, 2026 - Physically Paced Closed-Loop Wave Dynamics (Slower Wave Speed on Fairy Lights)
- **Visual Perception & Pacing Calibration (`simulator/app.js`, `src/main.cpp`, `arduino/MSEP_Costume/MSEP_Costume.ino`):**
  - Resolved the spatial speed imbalance between high-density matrix panels (256 pixels) and low-density ribcage fairy strands (25 LEDs).
  - Implemented `getCostumeNormalizedLoopCoord(index)` in JS and `getCostumePacedLoopPosition(index)` in C++ firmware, reparameterizing progress across 4 anatomically balanced time intervals:
    - **Front 16×16 Panel (0..255):** 30% of total wave cycle ($0.00$ to $0.30$).
    - **Wearer's Right Fairy Strand (256..280, 25 LEDs):** 20% of total wave cycle ($0.30$ to $0.50$).
    - **Back 16×16 Panel (281..536):** 30% of total wave cycle ($0.50$ to $0.80$).
    - **Wearer's Left Fairy Strand (537..561, 25 LEDs):** 20% of total wave cycle ($0.80$ to $1.00$).
  - **Dynamic Results:**
    - Per-LED travel time on fairy strands is now $\approx 6.83\times$ longer than panel pixels ($0.80\%$ of cycle per fairy bulb vs. $0.117\%$ per panel pixel).
    - Waves spend a full 40% of the entire routine traveling gracefully along the runner's ribs and shoulders (20% right side + 20% left side), eliminating the visual "flash-by" glitch.
    - Closed-loop modular distance $\Delta = \min(|s - \text{head}|, 1.0 - |s - \text{head}|)$ ensures seamless, wraparound circulation from LED 561 back to LED 0 with zero seams.
  - Applied this pacing logic across all continuous loop effects: `traveling_wave`, `chase`, `comet`, `scanner`, `rainbow_cycle`, `color_wipe`, and `write_on_off`.
  - Mirrored identical integer math pacing in ESP32 C++ firmware for autonomous and live modes.

"""

log_target = "## Progress Log\n\n"
if log_target in prog_text:
    prog_text = prog_text.replace(log_target, log_target + new_log_entry, 1)
    with open('PROJECT_PROGRESS.md', 'w', encoding='utf-8') as f:
        f.write(prog_text)
    print("Updated PROJECT_PROGRESS.md successfully!")
else:
    print("Warning: log_target not matched in PROJECT_PROGRESS.md")

# 2. Update SIMULATOR_USER_GUIDE.md Section 11 (Lighting Patterns & Effects Library)
with open('SIMULATOR_USER_GUIDE.md', 'r', encoding='utf-8') as f:
    guide_text = f.read()

guide_note = """
> 🌊 **Full Costume Wave Pacing (Slower on Fairy Strands):** In Full Costume Mode (562 LEDs), wave and sweep effects (`traveling_wave`, `chase`, `comet`, `scanner`, `rainbow_cycle`, `color_wipe`, and `write_on_off`) utilize anatomically calibrated loop pacing (`getCostumeNormalizedLoopCoord`). The 25-LED fairy light strands are allocated 20% of the wave cycle each (spending ~6.8× more time per LED than 16×16 panel pixels). This allows traveling waves to glide gracefully up the ribs, linger across the shoulder, and descend into the back panel, perfectly matching physical torso travel distance.
"""

target_guide = "### 11. Lighting Patterns & Effects Library\n"
if target_guide in guide_text:
    guide_text = guide_text.replace(target_guide, target_guide + guide_note + "\n", 1)
    with open('SIMULATOR_USER_GUIDE.md', 'w', encoding='utf-8') as f:
        f.write(guide_text)
    print("Updated SIMULATOR_USER_GUIDE.md successfully!")
else:
    # Try searching for Section 11 header
    print("Searching for alternative Section 11 header...")
    for l in guide_text.split('\n'):
        if '11.' in l and 'Effects' in l:
            guide_text = guide_text.replace(l, l + "\n" + guide_note, 1)
            with open('SIMULATOR_USER_GUIDE.md', 'w', encoding='utf-8') as f:
                f.write(guide_text)
            print(f"Matched header: {l}")
            break

print("Documentation update complete.")
