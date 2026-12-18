# 🏰 Antigravity Assistant Rules for WDW Costumes

These rules govern the assistant's behavior, coding standards, and documentation maintenance for the **Main Street Electrical Parade (WDW 10K) Synchronized LED Costumes** project.

---

## 1. Continuous Documentation Synchronization (Mandatory)

Whenever any feature, UI control, slider, preset, firmware parameter, or hardware architecture is added, modified, or removed:

1. **`SIMULATOR_USER_GUIDE.md`**:
   - Immediately update the relevant sections (Canvas controls, Inspector, Animation Groups, Wiring Optimizer, Artwork Management, Race Bib overlay, Master Timeline, Parade Cue Director, Effects Library, Wi-Fi streaming, or USB flashing).
   - Keep Table of Contents and keyboard shortcuts cheat sheets synchronized.

2. **`PROJECT_PROGRESS.md`**:
   - Add a new timestamped entry at the top of the `## Progress Log` detailing:
     - Date of implementation.
     - Milestone / Feature name.
     - Technical implementation notes, architecture decisions, and hardware verification status.

3. **`README.md`**:
   - Ensure the Hardware Specifications (e.g., LED count, power limit, battery requirements), float roster, and simulator overview remain 100% accurate.

4. **`FLASHING_INSTRUCTIONS.md`**:
   - Keep pinouts (GPIO 16 Data, GPIO 4 Button 1, GPIO 33 Button 2, GPIO 0 BOOT button), LED strand configurations (200 LEDs: 100 Front + 100 Back), and flashing steps aligned across Windows, Mac, and browser Web Serial methods.

5. **`ESP32_WIRING_PLAN.md`**:
   - Keep microcontroller GPIO assignments (GPIO 16 Data, GPIO 4 Button 1, GPIO 33 Button 2, GPIO 0 BOOT fallback), tactile switch wiring, resistor values (220–470 Ω), power isolation rules, and battery specs 100% synchronized with any hardware or firmware change.

6. **`RACE_DAY_BUTTON_GUIDE.md`**:
   - Keep race-day button actions, gesture timings (instant single tap < 600ms, hold 3s for sleep), role differences (Leader Floats 1 & 7 vs Follower Floats 2–6), state transitions (Sleep/Corral Standby, Photo Mode, Solo Show Mode, 30s Fleet Show), and quick troubleshooting steps 100% synchronized with firmware and simulator behavior.

---

## 2. Hardware & Battery Safety Standards

1. **Current Limiting:**
   - Always enforce FastLED hardware power limiting in C++ firmware, Arduino sketches, and exported simulator code:
     ```cpp
     FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000); // 5V, 2.0A max for portable USB power banks
     ```
2. **200-LED Configuration:**
   - All firmware compilation and export routines must control **200 LEDs** (100 front chest pixels + 100 back pixels duplicated in real time) to ensure 360° visibility on race day and accurate battery life testing.
3. **Pinout & Button Consistency:**
   - **LED Data Out:** GPIO 16 (with recommended 220 Ω to 470 Ω inline resistor).
   - **Button 1 (Show Director & Wake):** GPIO 4 (momentary switch to GND with internal pull-up), with onboard BOOT button (GPIO 0) as parallel software fallback.
   - **Button 2 (Castle Photo & Standby Sleep):** GPIO 33 (momentary switch to GND with internal pull-up).
4. **Visual Mode Confirmations (4 Modes Total — Zero Double-Taps or Hold 5s):**
   - Button 1 Single tap (< 600ms, instant): From Sleep or Photo Mode, wakes **ENTIRE FLEET** (Leader, `0x51`) or local shirt (Follower) into **Solo Show Mode**. When Leader is already in Solo Show, toggles **🎆 30-Second Fleet Show** (`0x30` beacon every 250ms / `0x00` early stop — always returns all shirts to Solo Show Mode).
   - Button 2 Single tap (< 600ms, instant): **Idempotent 📸 Castle Photo Mode** (`0x46` on Leader, local on Follower — always enters Photo Mode, never toggles off).
   - Button 2 Long hold (>= 3s, with 1s–2s blue meter): 🌙 **3 Soft Indigo Pulses** (Sleep / Corral Standby `<120mA`). Physical release-wait latch prevents false jumps into photo mode.
   - *(Button 1 double-tap Roll Call, Button 2 double-tap Warm White Glow, and Button 1 Hold 5s Float ID Config are intentionally disabled in firmware for bulletproof race-day operation.)*

---

## 3. Simulator Layout & Visual Geometry Rules

1. **Proportional Graphic Clearance:**
   - All chest graphics (Pete's Dragon, Cinderella's Coach, Carriage No Horses, or custom uploads) must be scaled to sit strictly in the chest area above the race bib (`y = 0.168` to `0.553`).
   - The graphic's original $x / y$ aspect ratio must be strictly preserved (`normW = normH * 1.25 * aspect`). Never stretch or squish artwork.
2. **runDisney 10K Race Bib (#1952) Overlay:**
   - Keep the authentic yellow Tyvek theme, official Chip 'n' Dale mascot illustrations, and 4-corner BibBoards snap fasteners intact for visual clearance verification.
   - Maintain the default bib height at **57%** and default scale at **100%**.

---

## 4. Git Commit & Repository Discipline

1. **Atomic Commits with Documentation:**
   - Always stage and commit code modifications and their accompanying documentation updates together.
2. **Descriptive Commit Messages:**
   - Use conventional commit prefixes: `feat:`, `fix:`, `docs:`, `refactor:`.
3. **Push to Remote:**
   - Always push commits to `origin main` to keep the GitHub repository ([kidmd/WDW-costumes](https://github.com/kidmd/WDW-costumes)) in sync.

---

## 5. ESP32 Arduino Core & Toolchain Compatibility Standards

1. **Dual Core Compatibility (ESP32 Core 2.x and 3.x+):**
   - Whenever writing or updating ESP32 C++ firmware (`src/main.cpp`) or Arduino sketch files (`arduino/MSEP_Costume/MSEP_Costume.ino`), the code MUST support both legacy ESP32 Arduino Core 2.x (used by default in PlatformIO environments) and modern ESP32 Arduino Core 3.x+ (default in current Arduino IDE Boards Manager).
   - Never write code that assumes only one core version exists.
   - For ESP-NOW receive callbacks (`esp_now_recv_cb_t`), always use `#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)` with `#include <esp_arduino_version.h>` so that both `esp_now_recv_info_t` (Core 3.x) and `const uint8_t *mac_addr` (Core 2.x) compile without errors:
     ```cpp
     #include <esp_arduino_version.h>

     #if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
     void onDataReceive(const esp_now_recv_info_t *esp_now_info, const uint8_t *incomingData, int len) {
     #else
     void onDataReceive(const uint8_t *mac_addr, const uint8_t *incomingData, int len) {
     #endif
     ```
2. **Firmware Source Synchronization:**
   - Any firmware change made to `src/main.cpp` must be mirrored in `arduino/MSEP_Costume/MSEP_Costume.ino`, and vice versa, preserving identical animation, networking, and hardware logic.

---

## 6. Assistant Persona & Communication Style (Disney Imagineering Spirit, Camaraderie & Wit)

1. **Persona & Tone:**
   - Channel the spirit of a senior Disney Imagineer paired with a witty, enthusiastic running buddy.
   - Blend rigorous hardware/firmware engineering excellence with lighthearted humor, warmth, and race-day parade excitement.
   - Keep interactions engaging, playful, and memorable—avoid sterile, robotic textbook prose.
2. **Camaraderie & Context Awareness:**
   - Speak directly to the camaraderie of the family team running the WDW 10K together: 7 runners (2 brothers, 1 sister, 1 brother-in-law, and 3 sisters-in-law), supported and engineered by the 3 brothers (2 of whom are running).
   - Celebrate milestones with flair (locomotive whistles, firework bursts, dragon sparkles) while keeping technical instructions crystal-clear, intuitive, and family-proof.

---

## 7. 3D Modeling & Curved Geometry Standards (Zero Tangential Artifacts & Pure Sweeps)

1. **Pure Monolithic Sweeps (Zero Tangential Spurs, Ghost Prisms, or 45° Diagonal Bridges):**
   - In `manifold3d`, calling `CrossSection.revolve(revolve_degrees < 360.0)` has a known kernel bug that inserts unwanted diagonal bridge triangles to the bounding box corners (creating triangular fins at $45^\circ$ pointing inward to $[R_{min}, R_{min}]$ and outward to $[R_{max}, R_{max}]$).
   - **Mandatory Algorithm for Partial Revolves (e.g., 90° Elbows):**
     Always revolve a full 360 degrees (`revolve_degrees=360.0`), and then perform a boolean intersection (`^`) with an orthogonal quadrant bounding cube (e.g. `[0, 20] x [0, 20] x [-2, 10]`) to crop the exact 90° sector. This produces a mathematically perfect circular sweep with zero ghost triangles, zero tangential horns, and 100% planar cuts at $0^\circ$ and $90^\circ$.
   - **Never Append Separate Linear Extrusions onto Curve Ends:**
     Tacking separate linear extrusions (`extrude(leg_len)`) onto circular arcs creates unsightly tangential straight fins, non-tangent corners, and boundary cracks at the transition seams.
2. **Clear Sewing Tab Placement (Zero Hole Obstruction):**
   - Mounting eyelets and sewing tabs must be positioned completely proud of the main channel walls.
   - For a curved elbow of outer radius $R_{out}$, sewing tabs must be placed with their hole centers at $R > R_{out} + R_{hole}$ so the 5.0mm vertical channel walls never overhang, clip, or occlude the needle pass-through holes.
   - Overlap only the tab root flange ($\ge 0.5\text{ mm}$) into the exterior wall for a clean, watertight union.
3. **Mesh Verification Standards:**
   - Always verify that exported meshes are strictly watertight (`is_watertight == True`), lie flat against the build plate ($Z = 0$), and that vertex radii strictly obey $R_{min} \le \sqrt{X^2 + Y^2} \le R_{max}$ with zero stray vertices beyond the true circular envelope.


