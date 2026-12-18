import os

# 1. Update PROJECT_PROGRESS.md
with open('PROJECT_PROGRESS.md', 'r', encoding='utf-8') as f:
    prog_text = f.read()

new_log_entry = """### November 7, 2026 - Bilateral Mirror Wave Progression (Down Front -> Out & Up Front Ribs -> Down Back Ribs -> Up Back Badge)
- **Theatrical Wave Path & Bilateral Mirroring (`simulator/app.js`, `src/main.cpp`, `arduino/MSEP_Costume/MSEP_Costume.ino`):**
  - Redesigned the 562-LED continuous wave progression from a serial circle into a theatrical, bilaterally symmetrical 4-stage waterfall cycle:
    1. **Stage 1: Down the Front Panel (`u` 0.00 to 0.28):** Wave crest moves row-by-row (Row 0 -> Row 15) down the chest badge.
    2. **Stage 2: Out & Up Along Front Fairy Strands (`u` 0.28 to 0.50):** Splits at bottom center and ascends both sides of the front ribcage simultaneously in exact mirror image up to the shoulders (Right #256..267 matches Left #561..550 step-for-step).
    3. **Stage 3: Down & Over Back Fairy Strands (`u` 0.50 to 0.72):** Cascades over the shoulder apex and down both sides of the back ribcage simultaneously in exact mirror image to the base of the back badge (Right #268..280 matches Left #549..537 step-for-step).
    4. **Stage 4: Up the Back Panel (`u` 0.72 to 1.00):** Ascends row-by-row (Row 15 -> Row 0) up the back matrix badge, smoothly wrapping back to Row 0 of the chest badge.
  - Generous pacing preserved: fairy light strands receive 44% of the total cycle time (22% ascending front ribs, 22% descending back ribs), so the wave gracefully glides across the runner's ribs and shoulders.
  - Implemented identical progression in ESP32 C++ firmware (`getCostumePacedLoopPosition`) with integer arithmetic for zero runtime overhead.

"""

log_target = "## Progress Log\n\n"
if log_target in prog_text:
    prog_text = prog_text.replace(log_target, log_target + new_log_entry, 1)
    with open('PROJECT_PROGRESS.md', 'w', encoding='utf-8') as f:
        f.write(prog_text)
    print("Updated PROJECT_PROGRESS.md successfully!")
else:
    print("Warning: log_target not matched in PROJECT_PROGRESS.md")

# 2. Update SIMULATOR_USER_GUIDE.md Section 11
with open('SIMULATOR_USER_GUIDE.md', 'r', encoding='utf-8') as f:
    guide_text = f.read()

guide_old = """The 25-LED fairy light strands are allocated 20% of the wave cycle each (spending ~6.8× more time per LED than 16×16 panel pixels). This allows traveling waves to glide gracefully up the ribs, linger across the shoulder, and descend into the back panel, perfectly matching physical torso travel distance."""

guide_new = """The wave progression follows a bilaterally symmetrical theatrical choreography:
1. **Down the Front Panel:** Row 0 to Row 15 (28% of cycle).
2. **Out & Up Along Front Fairy Strands (Mirrored):** Left and right ribcage strands ascend simultaneously as exact mirror images up to both shoulders (22% of cycle).
3. **Down & Over Back Fairy Strands (Mirrored):** Both sides cascade over the shoulder apex and down the back ribs simultaneously in mirror symmetry (22% of cycle).
4. **Up the Back Panel:** Row 15 to Row 0 up the back matrix (28% of cycle).
This provides ~6.8× more dwell time per fairy bulb while maintaining perfect visual bilateral symmetry on race day."""

if guide_old in guide_text:
    guide_text = guide_text.replace(guide_old, guide_new, 1)
    with open('SIMULATOR_USER_GUIDE.md', 'w', encoding='utf-8') as f:
        f.write(guide_text)
    print("Updated SIMULATOR_USER_GUIDE.md successfully!")
else:
    print("Warning: guide_old not matched in SIMULATOR_USER_GUIDE.md")

print("Documentation update completed.")
