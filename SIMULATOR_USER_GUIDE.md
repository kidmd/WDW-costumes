# 🏰 Main Street Electrical Parade Costume Simulator
## Complete User Guide & Theatrical Lighting Manual

Welcome to the **Main Street Electrical Parade (MSEP) Costume Simulator** — a comprehensive browser-based theatrical lighting design console and hardware integration engine for synchronized, wearable addressable LED floats.

This guide walks you through every feature of the simulator, from placing and wiring your physical LEDs to orchestrating multi-layer 90-second parade show routines, live streaming to your ESP32, and compiling standalone firmware.

> ⚡ **Short on time?** Check out the 2-minute [**Simulator Quickstart Guide (TL;DR)**](SIMULATOR_QUICKSTART.md) for quick-reference shortcuts, clip dragging/trimming, and flasher workflows!

---

## Table of Contents
1. [Introduction & System Architecture](#1-introduction--system-architecture)
2. [Launching the Simulator](#2-launching-the-simulator)
3. [Canvas Navigation & Interactive Controls](#3-canvas-navigation--interactive-controls)
4. [Studio Workbench: 4 Focused Tabs, Slide-Over Tools Drawer & Settings Popover](#4-studio-workbench-4-focused-tabs-slide-over-tools-drawer--settings-popover)
5. [LED Placement, Inspection & Color Tuning](#5-led-placement-inspection--color-tuning)
6. [Multi-LED Selection & Animation Groups](#6-multi-led-selection--animation-groups)
7. [Physical Wiring Route Optimization & BTF-LIGHTING Strip Preview](#btf-lighting-ws2812b-60-ledm-strip-preview--staggered-matrix-engine)
8. [Artwork & Graphic Management](#8-artwork--graphic-management)
9. [Master Timeline Scrubber & Multi-Layer Tracks](#9-master-timeline-scrubber--multi-layer-tracks)
10. [Parade Cue Director (90-Second Theatrical Sequences)](#10-parade-cue-director-90-second-theatrical-sequences)
11. [Lighting Patterns & Effects Library](#11-lighting-patterns--effects-library)

> 🌊 **Full Costume Wave Choreography & Dual-Domain Mapping:** In Full Costume Mode (562 LEDs), wave and sweep effects (`traveling_wave`, `chase`, `comet`, `scanner`, `rainbow_cycle`, `color_wipe`, and `write_on_off`) utilize anatomically calibrated loop pacing (`getCostumeNormalizedLoopCoord`). The visual animation on the simulator canvas and the physical wearable firmware operate in unified harmony:
1. **Down the Front Panel:** Row 0 to Row 15 down the chest matrix badge (28% of cycle, `u` 0.00 to 0.28).
2. **Out & Up Along Front Fairy Strands (Mirrored):** Starts at the bottom center and ascends smoothly along both sides of the ribcage simultaneously to the shoulders (22% of cycle, `u` 0.28 to 0.50):
   - **Simulator Canvas Display:** Pure linear visual progression along canvas nodes (Right Front: `#256..267`; Left Front: `#561..550`), creating a completely smooth, continuous, non-jumping climb.
   - **Wearer Hardware Firmware:** Maps this progression via `FAIRY_STRAND1_LOOP_POS` and `FAIRY_STRAND2_LOOP_POS` to the physical folded wire numbers (`[8, 1, 9, 7, 2, 10, 6, 3, 11, 5, 4, 12, 13]`), ensuring real physical lights illuminate in the identical spatial order.
3. **Down & Over Back Fairy Strands (Mirrored):** Cascades over both shoulders and descends smoothly down the back ribs in mirror symmetry (22% of cycle, `u` 0.50 to 0.72):
   - **Simulator Canvas Display:** Pure linear visual progression along canvas nodes (Right Back: `#268..280`; Left Back: `#549..537`).
   - **Wearer Hardware Firmware:** Maps to the physical back folded wire sequence (`[14, 15, 22, 21, 16, 23, 20, 17, 24, 19, 18, 25]`).
4. **Up the Back Panel:** Row 15 to Row 0 ascending up the back matrix badge (28% of cycle, `u` 0.72 to 1.00), smoothly wrapping back to the top of the chest panel.
This provides ~6.8× more dwell time per fairy bulb, guarantees a visually pure, continuous progression on screen, and keeps the physical hardware completely synchronized.

12. [Profile Management, Saving & JSON Import/Export](#12-profile-management-saving--json-importexport)
13. [7-Shirt Fleet Show Creator, Preset Manager & Corral Radar](#13-7-shirt-fleet-show-creator--preset-manager)
14. [Hardware Integration: Live Wi-Fi Streaming, Standalone USB Flashing & Battery Power Budget](#14-hardware-integration-live-wi-fi-streaming-standalone-usb-flashing--battery-power-budget)
15. [ESP32 Firmware: Debounced Button Control, Fleet Routine Trigger & Early Stop](#15-esp32-firmware-debounced-button-control-fleet-routine-trigger--early-stop)
16. [3D-Printable Flexible Wearable TPU Panels (Snapmaker U1 / Bambu Lab / 95A TPU)](#16-3d-printable-flexible-wearable-tpu-panels-snapmaker-u1--bambu-lab--95a-tpu)
17. [Keyboard Shortcuts & Quick Reference Cheat Sheet](#17-keyboard-shortcuts--quick-reference-cheat-sheet)

---

## 1. Introduction & System Architecture

The simulator acts as a virtual workbench and lighting console for your WS2812B addressable LED costumes:
- **Full Costume Architecture (562 LEDs):** Full 360° closed-loop wearable simulation featuring Front 16×16 Badge (0..255), Right Fairy Strand (256..280), Back 16×16 Badge (281..536), and Left Fairy Strand (537..561).
- **Front ⇄ Back Flip View:** Toggle dynamically with the `F` key or the `🔄 Front View` / `🔄 Back View` canvas button to inspect and wire both front and back chest badges and ribcage light loops.
- **Multi-Track Master Timeline:** Dedicated tracks for 16×16 Panels (Front & Back) and Fairy Strands (Left & Right), plus a Global 360° Overrides track that sweeps traveling waves around the runner's entire body.
- **Design in the Browser:** Visually position up to 100 LEDs on any costume shirt graphic, match colors from the artwork pixels, organize LEDs into zone animation groups (e.g. carriage wheels, lanterns, dragon crest), and sequence rich multi-layered theatrical cues along a 90-second timeline.
- **Preview with 60 FPS Fidelity:** The canvas simulates the optical diffusion, bloom, and incandescent decay of vintage parade light bulbs.
- **Direct Hardware Link (Zero-Latency Wi-Fi UDP):** Stream the exact animation frames from the browser directly to an ESP32 over local Wi-Fi at 30 FPS.
- **Standalone FastLED Firmware:** Generate standalone C++ code and flash your ESP32 with one click. In the theme park, the ESP32 runs autonomously off a USB battery pack, controlling **200 LEDs (100 Front + 100 Back Duplicated)** with an onboard button to toggle between your individual float show and wireless ESP-NOW fleet synchronization.

```
┌────────────────────────────────────────────────────────┐
│                   BROWSER SIMULATOR                    │
│  - Multi-Layer Timeline & 90s Parade Cue Director     │
│  - Zone Groups (Wheels, Lanterns, Flame Crest)         │
│  - Continuous Wiring Route Optimizer                   │
│  - runDisney 10K Race Bib (#1952) & BibBoards Overlay  │
└──────────────────────────┬─────────────────────────────┘
                           │
             ┌─────────────┴─────────────┐
             ▼                           ▼
┌──────────────────────────┐   ┌──────────────────────────┐
│   LIVE WI-FI UDP STREAM  │   │  STANDALONE USB FLASH    │
│   (Port 4210 @ 30 FPS)   │   │  (PlatformIO / FastLED)  │
│   100 Front LEDs Live    │   │  200 LEDs (Front + Back) │
└────────────┬─────────────┘   └─────────────┬────────────┘
             │                               │
             └───────────────┬───────────────┘
                             ▼
               ┌───────────────────────────┐
               │    ESP32 COSTUME NODE     │
               │  - Mode 0: 90s Show Seq   │
               │  - Mode 1: ESP-NOW Sync   │
               │  - Output: 200 LEDs (G16) │
               │  - Button: GPIO 0 (BOOT)  │
               └───────────────────────────┘
```

---

## 2. Launching the Simulator

1. **Start the Local Server:**
   Open a terminal in the project directory and run:
   ```bash
   python simulator.py
   ```
   *(Or double-click `start_simulator.bat` on Windows or `start_simulator.command` on macOS).*
2. **Open Your Browser:**
   Navigate to:
   ```
   http://localhost:8000
   ```
3. The simulator will load with default artwork, pre-configured palettes, and an active transport control bar.

---

## 3. Canvas Navigation & Interactive Controls

The central workspace renders an interactive, hardware-accelerated preview of your shirt and LEDs.

### Pan & Zoom
- **Zoom In / Out:** Scroll your mouse wheel anywhere over the canvas. You can also press the `+` / `-` keys on your keyboard, or click the **Zoom In (+)** and **Zoom Out (-)** buttons in the top-left toolbar.
- **Reset Zoom:** Click the **⟲ 100%** button or press the `0` key to restore the default centered view.
- **Panning:**
  - **Right-Click Drag:** Hold down the right mouse button and drag across the canvas.
  - **Spacebar + Drag:** Hold the `Spacebar` (the cursor turns into a grab hand ✋) and drag with the left mouse button.
  - *Note:* A quick tap and release of the `Spacebar` (without dragging) toggles **Play / Pause** on the timeline!

### Universal Undo / Redo Engine (`Ctrl+Z` / `Ctrl+Y`)
- **50-Step Historical Memory Stack:** A non-destructive snapshot buffer records every garment modification across single LED drags, whole-group moves, 90° rotations, horizontal/vertical flips, spatial scaling, group pasting, group deletions, drawn paths, and automatic unassigned pool redistributions.
- **Toolbar Buttons:** Dedicated **`↩️ Undo`** and **`↪️ Redo`** buttons in the floating canvas toolbar dynamically display the next action to be reversed or restored in their hover tooltip.
- **Keyboard Shortcuts:**
  - **Undo:** `Ctrl + Z` (Windows/Linux) or `Cmd + Z` (macOS).
  - **Redo:** `Ctrl + Y` or `Ctrl + Shift + Z` (Windows/Linux) or `Cmd + Shift + Z` (macOS).
- **Smart Drag Batching:** Moving an LED or an entire group captures the baseline at click-down and commits a single clean undo step only on mouseup if actual movement took place, preventing accidental clicks from creating blank undo steps.

---

## 4. Studio Workbench: 4 Focused Tabs, Slide-Over Tools Drawer & Settings Popover

The simulator features a calm, high-efficiency **Studio Workbench** interface designed around the production **562-LED Full Costume / 16×16 Matrix** workflow, keeping everyday tools front-and-center while tucking secondary, pre-race, and legacy 200-LED tools into an instant slide-over drawer with **zero lost functionality**:

### Slim Single-Row Header Bar
- **Left:** `MSEP 10K` badge + compact `👕 Single` / `🏃 7-Fleet` view switcher.
- **Center:** Persistent **1–7 Float Switcher** (`#1` through `#7` with signature accent dots) plus a 1-click **`📸` Mickey Photographer** standalone shortcut right next to `#7` — eliminating duplicate float switchers across tabs.
- **Right:** Quick toggles for **`📸 Photo`** (Castle Photo Mode) and **`🎵 Music`** (Baroque Hoedown synthesizer), the **`🧰 Tools`** button (with live Animation Groups count badge), and the **`⚙️` Settings** gear popover.

### ⚙️ Settings Popover (Hardware Architecture, Optics & Quick Links)
Click the **`⚙️`** icon in the top-right header to open the anchored Settings Popover:
- **Hardware Architecture Mode:** Switch cleanly between **`✨ Full Costume` (562 LEDs: Dual 16×16 + 50 Fairy Lights)**, **`🔲 16×16 Matrix Only` (256 LEDs Front Plate — auto-selected for Mickey Photographer)**, and **`🧵 Legacy Fairy Lights` (200 LEDs Freeform)**.
- **Simulator Display Optics:** Adjust the browser canvas **LED Bloom / Glow Radius** (`8px–40px`) without affecting compiled ESP32 firmware.
- **Quick Links:** Direct shortcuts to **`📁 Upload Artwork`** and the **`⚡ Web Flasher`** (`/web_flasher.html`).

### 🧰 Slide-Over Workbench Tools Drawer
Click **`🧰 Tools`** in the top bar (or press `Esc` to close) to open the slide-over drawer organized into 3 clean sections:
1. **`👥 Groups`**: Full Animation Groups allocation overview, 3-mode Group Creation Hub (From Selection, Click-to-Draw, Shape & Fireworks Stamp Library), Active Groups list, and contextual inspector mount.
2. **`🛰️ Corral & Radar`**: **Corral Standby Mode (`<120mA`)** toggle + Wake Fleet, **Pre-Race Corral Roll Call & ESP-NOW Fleet Radar**, and the **Dual-Button Hardware Simulator (`GPIO 4` + `GPIO 33`)**.
3. **`🧵 Legacy 200`**: All original 200-LED freeform fairy light prototype tools (Graphic Placement & Print Guide, LED Layout & Wiring Optimizer, BTF Strip Matrix Preview, Bilateral Symmetry & Mirror, Cricut Cut SVG Exporter, and Legacy Dual TPU Armor Panels), complete with a 1-click button to switch into Legacy mode when needed.

### Smart Auto-Dock Master Timeline & Auto-Appearing LED Inspector
- **Smart Auto-Dock Master Timeline:** Automatically collapses to a slim 1-row transport strip (`▶ ⏹ 00:00.0 / 01:30.0 · ⤢ Expand`) when working on **Costume** or **Deploy** tabs so the shirt canvas gets maximum viewport height, and auto-expands to full multi-layer cue tracks when switching to **Show** or **Fleet** (with full manual `⤢ Expand / Minimize` control anytime).
- **Trimmed Canvas Toolbar:** Centered cleanly at the top of the canvas (non-overlapping with the top-left active float watermark) with essential controls (`➕`, `➖`, `⟲ 100%`, `🔄 Front/Back`, `⬚ Select`, `All`, `Clear`, `↩️ Undo`, `↪️ Redo`); legacy-only buttons (`✏️ Draw`, `🖨️ Guide`) appear only in Legacy 200-LED mode.
- **Auto-Appearing Compact LED Inspector:** Completely hidden when no LED is selected; automatically slides open right below Active Costume when you click any cell/LED on the canvas, surfacing **16×16 Cell Role (`Window` / `Backlit` / `Dark`)**, Color Swatch + Hex, and 12 Disney Quick Swatches up front, with **RGB Sliders, LED Well Angle, Copy Next 5, and Group Assignment** tucked inside a collapsible `⚙️ Advanced` accordion.

### The 4 Focused Sidebar Tabs (Single-Row Navigation)
All daily-driver controls live in a crisp 1-row, 4-tab right sidebar (`🎨 Costume` | `🎬 Show` | `🏃 Fleet` | `⚡ Deploy`):

1. **🎨 Tab 1: Costume ("Artwork, 16×16 Matrix & Save/Load"):**
   - **🎭 Active Costume Card:** Compact float banner, Character/Float Artwork dropdown (including Standalone `📸 Mickey Photographer`), quick `📁` Upload button, and `🏷️ runDisney 10K Bib (#1952)` toggle.
   - **Auto-Appearing LED Inspector:** Appears automatically when any LED/cell is clicked on the canvas.
   - **🔲 16×16 Matrix Configuration & 3D Plate:** Hybrid Windowed/Backlit sliders, quick presets, collapsible `⚙️ 3D Plate & Slicer Parameters`, live 256-pixel telemetry, and **`🧊 Open 3D Square Plate Preview`** (whose modal now features a clean header with a collapsible **`⚙️ Print Settings`** drawer instead of a horizontally scrolling pill ribbon).
   - **💾 Save & Export Custom Floats:** Save Float, Load Saved Float, Export/Import JSON.

2. **🎬 Tab 2: Show ("Ambient Baseline + 90s Individual Float Cue Director"):**
   - **✨ Default Ambient Lighting (Collapsible Card):** Default Background Pattern (61+ float-signature & universal effects), Travel Direction + 7-mode 3D Flow Path, Speed/Tempo BPM with quick chips, Sparkle Frequency with quick chips, Sparkle Temperature, and Ambient Color Palette Mode.
   - **🎬 90s Individual Float Cue Director:** Loop duration, example routines, `➕ Add Cue`, and generous scrollable cue card stack.

3. **🏃 Tab 3: Fleet ("30s Synchronized Fleet Show & 7-Runner Lineup"):**
   - **562-LED Full Costume Fleet Canvas + Sideline Mickey (#8):** Renders all 7 parade runners with true-to-scale `176×176mm` square black armor plates, aspect-ratio-locked current float graphics, live 16×16 matrix LED animations (each runner executing its real saved 90s cue sequence / signature float effect in Baseline mode!), and glowing **50-LED side fairy-light ribcage & shoulder loops** (Front & Back views). Directly below **Runner #04 (*The Spinning Snail*)** sits a smaller **📸 Mickey Photographer (#8)** front-panel-only shirt running his 30s Camera Show in Baseline mode and syncing **1:1 with Snail** during 30s Fleet Shows & 4s Roll Call (both in simulation and over ESP-NOW on race day!).
   - **📡 8-Shirt Live Wi-Fi Stream (20 FPS):** Clicking `📡 Wi-Fi Stream` on the Fleet page broadcasts addressed real-time UDP frames (`~8.0 KB/frame`) to **all 8 ESP32s simultaneously** — Float 1 (`562 LEDs` dual-panel), Floats 2–7 (`306 LEDs` compact mirrored + 50 fairy), and Shirt #8 Mickey Photographer (`256 LEDs` front-only, synced with Snail during Fleet Shows).
   - **👑 30s Fleet Show Creator:** One-click activation, Front/Back fleet view toggle (`Title Drum` Front ⇄ `Casey Jr.` Back), live choreography monitor, profile selector, C++ export, 19-type Add Choreography Block builder, and scrollable Choreography Stack.
   - **7-Runner Baseline Presets:** Master Fleet Bundle Export/Import, global lineup actions, and 7 individual runner cards, plus a quick-jump button straight into the Tools Drawer's `🛰️ Corral & Radar` view.

4. **⚡ Tab 4: Deploy ("USB Flash, Live Wi-Fi Stream, 3D Export & Battery Budget"):**
   - **⚡ ESP32 Firmware Flasher (USB):** Port status, active canvas float target banner (using the top bar's persistent 1–7 switcher), 1-click Flash button, and C++ code viewer.
   - **📡 Real-Time Wi-Fi Stream:** Live streaming toggle, Wi-Fi Settings modal, Hardware LED Output brightness slider, and live mA/runtime strip.
   - **🔲 3D-Printable 16×16 Plate Export:** 3D Preview, Recompile STLs & 3MF, primary `🖨️ Bambu .3MF` & `📦 Multi-STL ZIP` downloads, plus a collapsible `🧩 Individual Component STLs` accordion.
   - **🧪 Bench Test Firmware & Web Flasher (Collapsible Card):** Universal Warm-White + Sparkle Panel Test firmware flasher, precompiled `.BIN`, Web Flasher link, and ROM Rebuilder.
   - **🔋 Race-Day Battery & Power Budget Calculator:** Full 7-float finish-line battery modeler.

---

### Detailed Reference by Subsystem (All Legacy & Advanced Capabilities Preserved)

The sections below document the full technical specifications for every feature across the 4 tabs and the `🧰 Tools` Drawer:

1. **🎨 Costume & Matrix Reference:**
   - **🔲 16×16 Matrix Configuration (Primary in Default Mode):**
     - **Hybrid 256-LED Allocation (Windowed / Backlit / Dark):** Interactive count sliders (`0–200`) for 🔆 **Windowed LEDs** (through-hole apertures for crisp point-source sparkles) and ✨ **Backlit LEDs** (diffused subsurface glow shining through thin colored PLA at 50% brightness), with remaining pixels kept dark.
     - **Quick Allocation Presets:** Direct 1-click actions: 🎯 Spread 50 Win + 25 Glow, 💡 Auto-Backlight Colored Areas (Keep Windows & Black Dark), 🌟 100% All-Backlight Mode (0 Windows • No Cutouts), and 🔄 Reset Counts. Loading any saved preset automatically synchronizes its window configuration—toggling off All-Backlight mode and unlocking the Windowed count slider whenever windows are present, or cleanly activating All-Backlight mode when 0 cutouts are specified. Instant background re-compilation ensures 3D previews and STL specs always match the loaded float file.
     - **⚙️ Collapsible 3D Plate & Slicer Parameters Card:** Expandable settings card tucked neatly above presets allowing instant fine-tuning of 3D print specs:
       - **Plate Thickness (Full-Z Inlays):** `0.48mm`, `0.60mm ★` (Default), `0.80mm`, `1.00mm`.
       - **LED Standoff Gap (Internal Ledge):** `0mm ★` (Default - No Lip, 2mm Frame Only), `1mm`, `2mm`, `3mm`, `4mm`, `5mm`.
       - **156.4×156.4mm Clear Diffuser Layer (2mm Shelf Gap):** `None`, `0.2mm`, `0.4mm ★` (Default cross-ply), `0.6mm`, `0.8mm`, `1.0mm`.
       - **Translucent Light Pipes / Lenses:** Toggle `ON` / `OFF ★` (Default OFF).
       - **Rear Retaining Frame & Lip:** Toggle `ON ★` / `OFF`.
       - **Soft Rounded Corners (6mm Fillet):** Toggle `Rounded ★` / `Sharp 90°`.
     - **Live 256-Pixel Telemetry Card:** Real-time feedback showing Windowed, Backlit, and Dark LED counts, plate geometry (`176×176×0.60mm`), and peak current consumption (`~1.35A max @ 5V` safe for 2.0A battery limit).
     - **Direct 3D Preview Button:** `🧊 Open 3D Square Plate Preview` launches the Three.js 3D modal directly in 176×176mm square plate mode.
   - **🎭 Active Parade Float Banner & 7-Shirt Quick Switcher:** Unmistakable banner at the very top of the Layout tab showing exactly which float is being edited: Float number (#01 to #07), character name, parade role (`👑 Fleet Leader (Broadcast)` / `📡 Follower Float`), signature accent color, and lineup tag.
   - **⚡ 7-Button Float Switcher Grid:** Direct 1-click switcher buttons (`[ 1 ]` through `[ 7 ]`) featuring live glowing indicator dots in each float's signature color. Seamlessly switch between Casey Jr., Title Drum, Turtle, Snail, Pirate Ship, Pete's Dragon, and To Honor America with unsaved-change protection!
   - **🏷️ Top Navigation & Canvas Watermark Badge:** The top navigation tab updates dynamically (`👕 Single Shirt (#6 Elliott)`), while a translucent floating watermark badge in the top-left canvas corner keeps the active float number and name clearly visible while positioning LEDs.
   - **Float / Character Artwork Picker:** Unified dropdown allowing quick selection between the 7 official parade floats (including `assets/Simpletrain.png` for Float 1: The Train as a production 4-color transparent PNG with discrete Black, Red, Yellow, and Golden Bronze layers for 3D printing, `assets/SimpleSnail.png` for Float 4: The Snail, and `assets/Pirateshipsimple.png` for Float 5: Pirate Ship), **Standalone Layouts (Not in Fleet)** such as `📸 Mickey Photographer (4-Color Print)` (`assets/mickey_camera.png`, automatically switching to **Front 16×16 Panel Only** — 256 LEDs, no fairy lights, no back panel — with 100% backlit colored cells + 1 windowed flash LED at Row 3, Col 5 and a 30s 3-cue camera showcase show without modifying any of the 7 fleet slots), or selecting "Upload Custom Artwork..." which launches the **📁 Upload Character Artwork Modal**. The modal is also accessible at any time via the top header `📁 Upload Artwork` button!
   - **runDisney 10K Race Bib (#1952):** Clean toggle overlay to verify physical clearance with running gear, permanently locked to authentic runDisney specifications (57% torso height, 100% scale).
   - **💾 Save & Export Custom Profiles:** Dedicated section for naming and saving custom design tweaks to browser cache, exporting standalone JSON costume files, or importing existing configurations.
    - **🎛️ LED Count Slider (50–100 LEDs) & Manual Re-distribute Button:**
      - **Target LED Count Slider (`50` to `100` LEDs):** Continuous slider allowing runners to select any target count from 50 to 100 LEDs. Moving the slider updates the target count badge without unexpectedly modifying or scattering placed LEDs.
      - **`[ 🔄 Re-distribute ]` Button:** Dedicated re-distribution button placed directly adjacent to the slider. Clicking it scatters the selected LED count across the active graphic with color matching and re-routes the strand.
      - **Wiring Sequence Selector (`[ 🔗 Nearby (Default) | 🔀 Wide Spacing ]`):**
        - **🔗 Nearby (Default):** Starts at an LED adjacent to the bottom entrance portal, visits consecutive near neighbors without skipping, eliminates link crossovers with 2-opt uncrossing, and terminates at an LED adjacent to the lower-right lateral wire exit portal.
        - **🔀 Wide Spacing:** Dispersed jump routing targeting ~6.8 cm inter-bulb spacing with slack optimization.
      - **Plate Sizing Selector (`Small ~6.5"` / `Medium ~8.0"` / `Large ~9.65"`):** Sizing directly sets the target width for the flexible TPU armor plate (Small = 165.1mm / 6.5", Medium = 203.2mm / 8.0", Large = 245.0mm / 9.65" capped to fit 245mm build envelope). Both Front and Back plates dynamically scale to the selected width and recompile.
    - **🔌 LED Placement & Wiring Route:** Consolidated toolbar uniting all bulb generation and routing in one dedicated location:
      - `🌈 100 Scatter`: Evenly disperses 100 LEDs across the character with color matching.
      - `✨ 50 Auto-Outline`: Traces the outer silhouette contour with 50 LEDs.
      - `🎨 Sample`: Samples colors from the underlying artwork for each bulb.
      - `🔄 Fill Graphic with Remaining LEDs`: Redistributes non-grouped LEDs to fill open space without moving any grouped LEDs.
      - `🔌 Optimize Wiring Route`: Renumbers LEDs along the continuous physical route using the active sequence mode (`Nearby` or `Wide Spacing`).
      - `Show Wiring Trace` and `Show Bulb Numbers` inspection toggles. When active, displays green `⚡ IN (P1)` bottom entrance and red `OUT ➔` lateral exit badges with dotted leader wires to the first and last LEDs.
     - **🧵 Show Vinyl Pill Slots (6×3mm) & Tangent Pebble LEDs:** Toggles ultra-realistic fabrication view modeling the physical mesh pinnie vest. Renders the exact $6.0\,\text{mm} \times 3.0\,\text{mm}$ HTV vinyl pill cutout exposing the dark mesh weave, with tangent-aligned $4.0\,\text{mm} \times 3.0\,\text{mm}$ clear epoxy resin pebble LEDs oriented along the natural flow of the wire to minimize wire bending and solder fatigue.
     - **✂️ Export Cut SVG (with 6×3mm Pill Slots):** 1-Click button in Section 2 opening the **Cricut HTV Cut File Exporter Modal**. Allows instant download of the complete multi-layer artwork with pre-punched tangent pill slots, mat-by-mat SVGs for each color vinyl sheet with 4-corner heat press registration marks, or standalone cutout templates.
      - **🧵 Wire Tension & Physical Spacing Heatmap (in cm) & Single-LED Wire Isolation:** Real-time physical distance validation between consecutive LEDs ($18" \times 24"$ garment model) displayed in centimeters (`cm`) and meters (`m`). Color-codes segments as 🔵 Fold (`<4.5 cm`), 🟢 Optimal Slack (`4.5–8.5 cm`), 🟡 Snug (`8.5–9.2 cm`), or 🔴 Taut Alert (`>9.2 cm`), displays strand metrics (total length, average pitch, max span), and includes a `🔍 Inspect Max Span` tool to immediately locate tight spans. Selecting any single LED on canvas automatically isolates and displays only its incoming ($i-1 \rightarrow i$) and outgoing ($i \rightarrow i+1$) wire segments, eliminating visual clutter!
   - **🪞 Bilateral Symmetry & Mirror Tool:**
     - `Show Centerline Axis (x = 50%)`: Dashed purple/cyan vertical guide with illuminated badges for precise centering.
     - `Live Mirror Drag (Sync Paired LEDs)`: Dragging any bulb automatically mirrors the movement of its symmetrical partner across the centerline in real time.
     - `⇄ Mirror Left → Right` / `⇆ Mirror Right → Left`: 1-click reflection that clones coordinates, preserves animation groups, auto-samples colors, and commits to Undo history.
   - **🔲 BTF 16×16 Matrix (256-LED) Hybrid Window + Backlight Mode & Square 3D Plate:**
     - **Toggle & Physical Geometry:** Models a commercial **BTF-LIGHTING WS2812B ECO 16×16 (256-pixel) Flexible FPCB Matrix** (.0\,\text{mm} \times 160.0\,\text{mm}$, .0\,\text{mm}$ pixel pitch) covered by a **.0\,\text{mm} \times 176.0\,\text{mm}$ flat black square 3D-printed plate** (.0\,\text{mm}$ mounting border with **4 corner $\varnothing 2.8\,\text{mm}$ shirt-stitching holes**).
     - **Content-Aware Graphic Maximization & Transparent Margin Trimming:** Automatically scans non-transparent content bounding boxes for all float artworks (e.g. Pete's Dragon, Spinning Turtle, Spinning Snail, Title Drum, or user uploads). Crops out empty transparent file margins and scales the visible character to span the full .0\,\text{mm} \times 168.0\,\text{mm}$ active envelope without aspect ratio distortion, more than doubling active LED coverage (e.g. Pete's Dragon expands from 59 to 128 active LEDs across all 16 rows and 16 columns from horns to tail) in 100% exact parity with the Python 3D plate compiler.
     - **Hybrid 256-LED Allocation (Windowed / Backlit / Dark):** Uses deterministic **Farthest-Point Sampling (FPS)** across colored graphic pixels to evenly spread **Windowed LEDs** ($\varnothing 3.4\,\text{mm}$ round through-hole apertures in the 3D plate for crisp point-source sparkle) and **Backlighting LEDs** (no window cutout—soft diffused glow shining through thin colored PLA), while keeping the remaining LEDs **Dark (Off)**. Includes target count sliders (`0–200`), a reactive `🎯 Spread <W> Win + <G> Glow` button, a `🔍 Show 16×16 Grid` toggle, and **interactive 2D canvas click-cycling** on any of the 256 grid cells (`Windowed` ➔ `Backlit` ➔ `Dark` ➔ `Windowed`).
     - **Full Preset Persistence & ESP32 Firmware Serpentine Mapping:** Saving a float preset (`💾 Save Float`) automatically persists `btfMatrix16x16Active`, `btfMatrix16x16Config`, and the exact `matrixWindowedLeds` and `matrixBacklightLeds` serpentine indices ($0 \dots 255$) and sampled colors. When compiled or flashed to an ESP32 (`src/main.cpp` / `arduino/MSEP_Costume/MSEP_Costume.ino`), `duplicateFrontToBack()` automatically maps the active LEDs to their exact physical serpentine matrix indices ($0 \dots 255$ Front + $256 \dots 511$ Back) while keeping all un-windowed/non-backlit dark cells strictly `CRGB::Black`.
      - **Live Master Timeline & Theatrical Show Sequence Playback:** Pressing **Play** on the Master Timeline (or tapping the `Spacebar`) dynamically drives all active Windowed and Backlit matrix cells according to the Parade Cue Director's 90-second choreography (starlight sparkles, color matches, chases, waves, sweeps, pulses, and group cues). Direct window cutouts render vibrant outer blooms, animated aperture rim colors, and specular hot-die cores that brighten and fade with effect intensity, while backlit cells project subsurface diffuse glow through the colored faceplate plastic with 70/30 emitter-to-plastic color blending. Scrubbing or seeking along the timeline scrubs matrix animation in real time.
      - **Physical 3D Print Hardware Alignment & Zero-Drift Coordinate Restoration:** When loading float presets with configured matrix cutouts, the simulator uses resilient multi-key coordinate matching (`(row, col)`, `(plateX, plateY)`, and serpentine `id`) to directly restore the exact physical through-hole apertures and backlit positions printed on the 3D build plate. Bypasses client-side canvas color-threshold discarding, ensuring 100% parity between on-screen animation and physical wearable hardware.
      - **50% Backlight LED Dimming Standard:** Backlight LEDs (the pixels hidden beneath thin colored PLA without through-hole cutouts) render at exactly **50% of the brightness of windowed LEDs** (`bLightMult = 0.50`). This prevents diffuse subsurface glow from overpowering direct point-source aperture lenses, creating an authentic, high-contrast theatrical depth. Fully synchronized across the 2D canvas simulator (`drawBtfMatrix16x16Overlay`) and ESP32 dual-target firmware (`duplicateFrontToBack` in `src/main.cpp` and `arduino/MSEP_Costume/MSEP_Costume.ino` using FastLED `nscale8_video(64)` for backlights vs `128` for windowed LEDs).
      - **Authentic Artwork Color Preservation Across Show Cues:** Master Timeline animation cues (`candle_flicker`, `rainbow_cycle`, `traveling_wave`, `fire_breath`, and `filament_glow`) strictly preserve each cell's native physical artwork colors (`effC` / `ARTWORK_PALETTE`). Sweeps, waves, ripples, and flickers modulate brightness and starlight sparkles over the character's physical color palette rather than overriding green dragon scales to orange-red or pink wings to blue.
     - **3D Preview Modal Default & Selectable Plate Thickness (`0.60mm ★` Default):** When 16×16 Matrix Mode is enabled in the Layout tab, opening the **🖨️ 3D Print Preview Modal** automatically defaults to **`🔲 16×16 Matrix Plate`** mode (`176×176mm` flat square plate, 100% full-Z color inlays, zero walls/collars/tunnels) with selectable thickness chips (**`0.48mm`**, **`0.60mm ★` default**, **`0.80mm`**, **`1.00mm`**) synced with the Python OpenSCAD/Trimesh STL & 5-color `.3mf` compiler.
      - **3mm LED Standoff Gap with 5mm Frame & 2mm Internal Ledge (Selectable 0, 1, 2, 3mm ★ Default, 4, 5mm):** Provides an integrated 5.0mm-high rear frame with an internal 2.0mm-wide, 1.0mm-thick perimeter supporting ledge that separates the flexible LED matrix from the front panel by a 3.0mm standoff gap. In the Z-direction, the plate features the front panel (0.8mm), 2.0mm open standoff frame, 1.0mm internal supporting ledge (156.4x156.4mm aperture), and a 2.0mm rear pocket (160.4x160.4mm) that snugly holds the 160x160mm flexible FPCB LED matrix, giving an exact total Z height of 5.8mm (0.8 + 2.0 + 1.0 + 2.0 = 5.8mm). The standoff gap is selectable (0mm, 1mm, 2mm, 3mm ★ Default, 4mm, 5mm) in both the Layout tab and 3D Print Preview modal. The outer frame is 164.4x164.4mm (leaving a 5.8mm flange for the corner sewing holes). Includes an open 16mm wide bottom wire exit notch (X = 80..96mm) for the JST connector and power injection leads. The plate prints face-down with zero support material required.
   - **Quick-Link to Groups:** Fast-jump button to the Groups Tab for drawing paths or stamping fireworks.

2. **✨ Tab 2: Ambient ("Garment Baseline Atmosphere"):**
   - **Baseline Concept Clarity:** Clarifies the core architecture: these patterns, speeds, and sparkle dynamics set the continuous default look for all LEDs not assigned to a specialized 👥 Animation Group (such as spinning wheels, eyes, scales, or fireworks). Specialized groups overlay their own animations on top of this background canvas.
   - **Real-Time Baseline Allocation Badge:** Displays live coverage metrics (e.g. `100 of 100 LEDs (100% Baseline)` or `64 of 100 LEDs (64% Baseline)` when groups exist).
   - **Baseline Lighting Pattern & Direction:** Select from continuous background patterns (Steady Sparkle, Color Match, Fire Breath, Traveling Wave, Marquee, Fireworks, Photo Mode, Comet, Scanner, Color Wipe, Pixie Dust, etc.) with selectable **Travel Direction** (`Forward ➡️ Head to Tail` or `Reverse ⬅️ Tail to Head`) matching the animation direction conventions of Tabs 3 and 4.
   - **Microcontroller Firmware Dynamics (ESP32 Flash):**
     - **Speed / Tempo BPM with Quick Chips:** Adjust continuous animation tempo via slider or one-touch speed chips: `🚶 90 BPM` (Parade Walk), `🏃 120 BPM` (MSEP Cadence), `⚡ 144 BPM` (Upbeat Swing), `🚀 180 BPM` (Theatrical Sprint).
     - **Sparkle Frequency with Quick Chips:** Regulate random starlight frequency from 0% to 10% via slider or instant chips: `🌑 0%` (Static/Clean), `✨ 0.5%` (Subtle Starlight), `🌟 1.5%` (Classic Main Street), `💫 3.5%` (Enchanted Swarm).
     - **Sparkle Appearance & Color Temperature:** Selectable filament starlight styles:
       - `✨ Warm 2700K Filament (Soft Golden White)`: Replicates vintage Edison filament light bulbs.
       - `💎 Diamond Cool White (Pure Starlight)`: High-energy crisp white starlight.
       - `🌟 Pixie Dust Golden Amber`: Rich fantasy amber-gold starlight.
     - **Ambient Color Palette Mode:** Switch between 4 palette engines:
       - `🎨 Sampled Artwork Colors`: Default multi-color palette sampled directly from character artwork pixels.
       - `🏰 Float Signature Theme Color`: Automatically tint the garment baseline to the float's official theme color (Casey Jr. Locomotive Red, Drum Gold, Turtle Shell Teal, Snail Magenta, Pirate Ship Crimson, Pete's Dragon Emerald, America Patriot Red/White/Blue).
       - `💡 Vintage Incandescent`: 2700K warm-white uniform wash replicating classical parade bulb strings.
       - `🎯 Custom Uniform Color`: User-selected uniform tint with live color picker.
     - *(Note: Legacy single-float green hue slider has been retired in favor of the full 4-mode color palette system; the 140° emerald hue is retained silently as a procedural fallback for Pete's Dragon).*
   - **Simulator Display Optics (Browser Canvas Only):** Visually separated preview control for **LED Bloom / Glow Radius** (8px to 40px) to simulate optical light diffusion on fabric without affecting compiled ESP32 firmware.

3. **👥 Tab 3: Groups ("Group Creation Hub & Manager"):**
   - **LED Allocation Overview Box:** Real-time visual progress bar tracking how many LEDs are assigned to animation groups versus unassigned baseline.
   - **Unified Group Creation Hub:** 3 dedicated creation modes with full 16+ effect parity and one-touch tempo quick chips (`🚶 90`, `🏃 120`, `⚡ 144`, `🚀 180 BPM`):
     - 📦 **From Selection:** Save or update groups directly from canvas marquee box selections with 12 Disney palette swatches plus a native **Custom Hex Color Picker**.
     - ✏️ **Click-to-Draw Path:** Sequentially place LEDs directly on the shirt with full effect selection, speed chips, and a checkable option to auto-rearrange remaining unassigned LEDs to fill the graphic.
     - 🎆 **Fireworks Stamper:** Radial starburst generator with serpentine wiring, radius scale, and color themes.
   - **Docked Group Inspector Parity:** Selecting any group or member LED exposes identical 16+ animation effects, one-touch tempo chips, directional controls, palette swatches, and a dedicated **Custom Hex Color Picker** directly in the docked Inspector card.
   - **Active Groups Browser:** Card list of all configured groups with instant selection, badge metrics, and deletion controls.

4. **🎬 Tab 4: Float Show ("Individual Float Routine & Cue Timeline"):**
   - **Individual Standby Routine Scope:** Explicitly scripts theatrical animation sequences for **this specific float only** (e.g., carriage wheels spinning, dragon breath bursts, locomotive chuffing) while running autonomously between fleet shows.
   - **Fleet Routine Priority & Override:** When a synchronized **Fleet Show** triggers (from Tab 5 or a physical ESP32 button press), the fleet routine temporarily overrides all 7 costumes. As soon as the fleet routine concludes, this float seamlessly resumes its individual show sequence or baseline pattern!
   - **Active Float Banner & Fleet Quick-Jump:** An illuminated header displays the active float currently being sequenced (with signature accent styling) and includes a one-click jump button (`🏃 Fleet Tab ➔`) to transition directly to the 7-shirt fleet coordinator.
   - **Parade Cue Director & Per-Cue Customization:**
     - **90-Second Sequence Loop:** Sequence ON/OFF toggle, loop duration input, and expanded library of 6 float-themed example routines.
     - **Per-Cue Direction Control:** Independent travel direction selector (`➡️ Forward` / `⬅️ Reverse`) per cue card, allowing traveling waves, sweeps, or comets to reverse on cue.
     - **One-Touch Quick Chips:** Instant duration chips (`5s`, `10s`, `15s`, `30s`) and tempo BPM chips (`90`, `120`, `144`, `180`) right inside each cue card.
   - **Active Cue List:** Clean, scrollable cue cards displaying start time, duration, target layer/group, effect, direction, BPM, and quick delete.
   - **Quick Cue Insertion:** `➕ Add Cue at Playhead`, `⚡ Auto-Schedule Bursts`.

5. **🏃 Tab 5: Fleet ("7-Shirt Fleet Lineup & Routine Director"):**
   - **👑 30s Choreographed Parade Routine:**
     - Fully customizable multi-phase fleet routine coordinating all 7 costumes.
     - One-shot activation (`[Space]` / `[F]` hotkeys or button) with automatic return to baseline float programs upon completion.
     - Early return / emergency cancel support.
   - **Corral Radar & Roll Call:** Live ping monitoring of all 7 ESP32 nodes in the starting corral.
   - **Battery Life & Power Budget Calculator:** Real-time milliamp consumption modeling for 10K race endurance on portable 2.0A USB banks.
   - **7 Runner Slot Cards (Bib #01 to #07):** Assign presets to each runner, view live LED counts and pattern pills.
   - **1-Click Bidirectional Editing:** Jump any runner's preset directly into the Single Shirt editor (`✏️ Edit in Single View`), or copy the active single-shirt editor design to any runner or all 7 runners (`📥 Assign Editor`).

6. **⚡ Tab 6: Deploy ("The Workshop & Hardware Hub"):**
   - **🔲 3D-Printable 16×16 Backlight Armor Plate (Production Standard):**
     - Direct download links for Snapmaker U1 (270×270mm) & Bambu Lab (250×250mm) fabrication:
       - `🖨️ Bambu .3MF`: Native multi-material project file with pre-assigned filament slots for chassis, color inlays, diffuser, lenses, and rear centering frame.
       - `📦 Multi-STL ZIP`: Standalone binary STLs split by color component.
       - `⬇️ Monolithic Plate STL`: Single-extruder solid black plate STL.
       - `✨ Clear Diffuser Backing STL`: 0.40mm dual-layer cross-ply diffuser sheet.
       - `🖼️ Rear Centering Frame STL`: 5.0mm rear perimeter frame with 2mm internal supporting lip.
       - `💎 Translucent Lenses STL`: Light-pipe cylinders spanning from matrix to front panel.
     - `✨ Preview 16×16 Plate in 3D`: 1-Click launcher opening the interactive Three.js 3D inspection modal.
     - `⚙️ Recompile 16×16 Plate STLs & 3MF`: Live background compilation trigger.
   - **🎽 Legacy 3D TPU Armor Panels (Visible in Legacy Mode):** Dual 10.0mm flexible TPU armor panels (185mm Front / 240mm Back) with snap clips, wire channels, and debossed bulb pockets.
   - **USB Standalone Flashing (with Auto-Save Protection):** Auto-detected COM port, connection status badge, 1-Click Flash firmware, View/Copy C++ code modal. Automatically saves any unsaved float layout or 16×16 matrix changes to disk and updates `presets/fleet_lineup.json` before flashing or rebuilding ROMs so no work is ever lost.
   - **📡 Real-Time Wi-Fi Live Stream:** Stream live colors & animations directly to physical LEDs over Wi-Fi without flashing ROM. Wi-Fi credentials modal.
   - **Web Serial Flasher:** Quick launch button for zero-install browser-based flashing.

### 💡 Contextual Inspector (Available in Tab 1: Layout, Tab 3: Groups, and Tab 6: Deploy)
Instead of taking up vertical space in the middle of your workflow, the Contextual Inspector lives as a versatile, dockable inspector hosted seamlessly across **Tab 1 (`🎨 Layout`)**, **Tab 3 (`👥 Groups`)**, and **Tab 6 (`⚡ Deploy`)**:
- **Tri-Tab Dynamic Mounting:** Switching between the Layout tab, Groups tab, and Deploy tab automatically moves the inspector dock (`#ledInspectorSection`) into the active tab without destroying state, values, or canvas selection.
- **⟲ Color Revert Button:** The inspector tracks the initial resting color when any LED or 16×16 matrix cell is selected. If you scrub the RGB sliders, test swatches, or pick a color in the native color picker, the **`⟲ Revert`** button illuminates in amber. Clicking it instantly rolls back the color to what it was before you started making changes.
- **Real-Time Scrubbing:** Scrubbing the Red, Green, or Blue sliders updates the selected LED or 16×16 matrix cell on the canvas instantly in real time.
- **Standby State (No Selection or Draw Mode):** When no bulbs are selected, or while actively drawing a path on the shirt (`✏️ Click-to-Draw`), the Inspector rests as a quiet, compact status chip (`👆 Click an LED or drag on canvas to inspect`). It stays collapsed during drawing so you can place sequential points on the garment without distracting UI jumps or unwanted dock expansions.
- **Active State (Selected LED, Group, or 16×16 Matrix Cell):** When 1 or more LEDs or a 16×16 matrix cell are selected (or when editing a saved group), the Inspector automatically expands with an illuminated gold accent border:
  - LED / Cell number stepper (`◀ Prev`, `Next ▶`, `⌖ Focus`).
  - Color preview swatch, Hex & RGB badges, and live RGB sliders/number inputs.
  - **🔲 16×16 Matrix Cell Mode Card (Active in 16×16 Matrix Architecture):**
    - **Interactive Role Switcher:** One-click segmented buttons to set the cell's hardware role: `🔆 Window` (Ø 3.4mm front aperture), `✨ Backlit` (diffused thin PLA glow), or `⬛ Dark` (unlit SMD footprint).
    - **Default Resting Color Tuning:** Adjusting the color picker, RGB sliders, or palette swatches directly sets the cell's default resting color (`selectedMatrixCell.color`), which is saved to preset JSONs and baked into firmware.
    - **Bulk Role Color Application:** One-click `✨ Apply to Backlit` and `🔆 Apply to Windows` buttons let you instantly propagate the current color as the default across all cells of that role.
  - **🔄 LED Well & Channel Rotation Card (Active in Legacy Fairy Light Mode):**
    - **Live Angle & Mode Badge:** Displays exact rotation in degrees (e.g. `45.0°`) and badge status (`[ 〰️ Tangent ]` or `[ 🔒 Custom XX° ]`).
    - **Continuous Rotation Slider ($0^\circ$ to $360^\circ$):** Smoothly scrub to rotate the selected LED(s) in real time on the canvas.
    - **`[ 〰️ Auto ]` Reset Button:** Clears manual angle override and restores the natural wire path tangent.
    - **Quick Angle Presets & Nudges:** Instant angle buttons (`0° Horiz`, `45°`, `90° Vert`, `135°`) plus `⟲ -15°` (`Shift+R`) and `⟳ +15°` (`R`) precision nudges.
    - **Visual Orientation Axis:** Selected LEDs display a directional green axis arrow showing the socket orientation in real time.
  - Quick Disney Palette Swatches (12 signature theme park colors).
  - Group Animation Effect creator (Zone Name, Effect Pattern, Speed BPM, Direction, Resting Baseline, and Firework Burst Radius slider).
  - One-click deselect button (`✖`).

#### 🔲 16×16 Matrix Canvas Mouse Interaction Standards
- **Left-Click:** Selects the matrix cell on the canvas and focuses it in the LED Inspector dock (showing pulsing gold/cyan brackets on the canvas). No longer rotates roles on left-click.
- **Right-Click:** Opens the popover role context menu (`#matrix16ContextMenu`) directly under the mouse pointer with one-click choices for:
  - `🔆 Windowed Cutout` (Ø 3.4mm front lens aperture)
  - `✨ Backlit Glow` (subsurface thin PLA diffused glow)
  - `⬛ Dark (Off)` (unlit SMD footprint)
- **Right-Click Drag (on empty canvas):** Seamlessly pans the canvas as usual.

### ⤢ Collapsible Master Timeline
- Click **`⤢ Minimize`** in the transport bar to collapse the multi-layer cue tracks into a slim transport bar, giving the canvas full vertical workspace.
- Click **`⤢ Expand`** to restore the full multi-layer cue tracks and ruler when arranging show sequences.

### 🛡️ Zero-Risk Rollback System
The pre-overhaul UI state is permanently tagged and archived:
- Git Tag: `v1.0-pre-ui-overhaul` (`git checkout v1.0-pre-ui-overhaul -- simulator/`)
- Backup Archive: `simulator/archive_v1/` containing exact copies of `index.html`, `style.css`, and `app.js`.

---

## 5. Multi-LED Selection, Group Creation Hub & Click-to-Draw Path Tool

To create localized zone animations (like carriage wheels spinning, lanterns pulsing, spinal ridges glowing, or radiating starburst fireworks), you can organize LEDs into **Animation Groups**.

### Selecting Multiple LEDs
1. **Marquee Box Select:**
   - Click the **⬚ Box Select** button in the top toolbar, then click and drag a rectangular bounding box across any area of the canvas.
   - *Quick Shortcut:* Hold down the `Shift` key and drag anywhere on the canvas to draw a selection box immediately!
2. **Select All:** Click the **All** button or press `Ctrl + A` (`Cmd + A` on Mac) to select all LEDs on the float.
3. **Clear Selection:** Click **Clear** or press `Escape` to deselect all LEDs.

---

### ➕ The Unified Group Creation Hub (`👥 Groups` Tab)

The Group Creation Hub provides 3 dedicated, purpose-built workflows under unified tabs:

#### 1. 📦 Mode 1: From Selection
- Select 2 or more LEDs using **⬚ Box Select** or `Shift + Click`.
- The Hub automatically displays the number of selected LEDs and their index range (e.g. `✨ 16 LEDs Selected · Indices: #12–27`).
- If the selection matches an existing group, fields automatically populate and the button reflects **`💾 Update Group "[Name]"`**.
- Otherwise, configure Group Name, Effect Pattern, Direction (➡️ Forward / ⬅️ Reverse), Speed (BPM), and Resting Baseline, then click **`💾 Save Selection as Group`**.

#### 2. ✏️ Mode 2: Click-to-Draw Sequential Path Tool
The **Click-to-Draw Path Tool** lets you place sequential LEDs one-by-one directly onto the shirt canvas by simply clicking where you want each light:
- **Activation:**
  - Click the **`[✏️ Draw Group]`** button in the top canvas toolbar, OR
  - Click **`[✏️ Start Drawing on Shirt]`** in the Group Creation Hub (Draw mode), OR
  - Switch to the Groups tab and click **`✏️ Click-to-Draw`**.
- **Distraction-Free Drawing Experience:**
  - While drawing points on the shirt, the docked Inspector is automatically held in collapsed standby (`dock-empty`). Placed points are tracked cleanly without triggering premature dock expansions, button shifts, or field flashing, keeping your view on the canvas completely unobstructed.
- **Visual In-Progress Guide:**
  - A prominent floating **Canvas Drawing Banner** appears above the shirt with an active pulse indicator and placed LED count.
  - A glowing gold dashed line connects your clicks in real time.
  - Each placed point is highlighted with a gold circular badge displaying its sequence step number (`1`, `2`, `3`...).
- **Contiguous LED Allocation Algorithm:**
  - Each click takes from the available costume LEDs while preserving the strict **100-LED invariant**.
  - LED indices are allocated contiguously (#24, #25, #26...) whenever possible. This ensures directional animations like **Chase**, **Write-On / Wipe**, and **Traveling Waves** flow smoothly in the exact chronological order of your clicks!
- **Color Auto-Sampling:**
  - Each placed point automatically samples the pixel color from the underlying character graphic (Pete's Dragon, Cinderella's Coach, or custom artwork).
- **Finishing & Saving with Auto-Rearrange:**
  - Press `Enter` on your keyboard, click **`✅ Done`** on the canvas floating banner, or click **`✅ Finish & Save`** in the sidebar.
  - The newly created group is saved, immediately selected, and opened in the editor for fine-tuning.
  - **Auto-Rearrange Option (Checkable):** By default, the `🔄 Auto-rearrange remaining LEDs` checkbox is enabled (available in both the Click-to-Draw panel and the canvas floating banner). When saved, all non-grouped LEDs are automatically redistributed across open spaces of the graphic using Farthest-Point Sampling. The existing grouped LEDs serve as fixed distance anchors so remaining lights never collide with or crowd your custom path.
- **Safe Cancellation:**
  - Press `Escape` or click **`❌ Cancel`** on the canvas banner to exit draw mode without saving. All LED positions are instantly restored to their exact pre-draw coordinates.
- **Manual "Fill Graphic with Remaining LEDs" Button (Layout Tab):**
  - Located on the Layout Tab (`🎨 Layout`) under both Shirt Artwork and LED Layout (`🔄 Fill Graphic with Remaining LEDs`).
  - At any time, clicking this button scans all currently assigned groups and evenly redistributes all remaining non-grouped LEDs across the open areas of the character graphic without modifying any grouped LEDs or changing total LED count (always 100). Perfect for refreshing the background layout if points ever become uneven or after editing groups!

#### 3. 🌟 Mode 3: Shape & Flourish Stamp Library
The **Stamp Library** combines our **Fireworks Starburst Generator** with a full suite of parametric geometric shape stamps:
- **Shape Selection Grid:**
  - 💥 **Fireworks Starburst:** Multi-ray radial explosion with serpentine wiring, customizable burst radius, uniform/custom ray colors, and timeline cue auto-scheduling.
  - ⭕ **Circle / Wheel:** Perfect for Cinderella's carriage wheels, Casey Jr.'s locomotive drivers, and turtle shell rings (configurable radius, LED count 4–30, and full $360^\circ$ vs. arc span).
  - 🌈 **Arch / Canopy:** Parabolic and catenary arches for carriage roofs, dragon brows, and turtle shell domes (upright vs. inverted curvature).
  - 🌊 **Wave / Serpentine:** Sine wave puffs for locomotive steam trails, Elliott's dragon fire breath, and water ripples (configurable amplitude, length, and 1–5 cycle count).
  - ⭐ **Star / Sparkle:** 4-point sparkles and 5-point starbursts for Disney starlight flourishes.
  - ▬ **Straight Line / Ruler:** Evenly-spaced horizontal, vertical, or diagonal line bars for marquee borders, flag stripes, and cowcatcher slats.
- **Position Placement Options:**
  - Quick Presets: `↖ Top-Left`, `↗ Top-Right`, `⏺ Center`.
  - Precision Sliders: Move X% and Move Y% sliders.
  - **`🎯 Click Canvas to Place`**: Click anywhere on the garment canvas to drop the stamp centroid $(\bar{x}, \bar{y})$ directly at your cursor location!
- **Automatic Budget & Unused Pool Management:**
  - Every stamped shape verifies available unassigned LEDs to enforce the **100-LED invariant**.
  - Automatically resamples underlying graphic pixel colors and redistributes remaining unassigned LEDs across open graphic space.
  - Fully integrated with the **Universal Undo / Redo Engine (`Ctrl+Z`)**.

#### 4. 🛠️ Mode 4: Group Transformations Suite & Clipboard (Copy, Paste, Rotate, Flip, Scale)
The Animation Groups editor includes full spatial transformations and cross-shirt group clipboard support:
- **📋 Copy & Paste Group (Within & Between Shirt Designs):**
  - Click **`📋 Copy`** on any group card or in the docked Inspector dock, or press `Ctrl + C` (`Cmd + C`).
  - Switch to any runner slot or shirt design (Float 1 through Float 7) and click **`📋 Paste Group`** (in the section header, Inspector, or press `Ctrl + V`).
  - **100-LED Unused Pool Budget Guard:** Pasted LEDs are automatically allocated from the target shirt's unused LED pool. If the target shirt has fewer unused LEDs available than required, a toast warning blocks the action to maintain our 100-LED invariant.
  - **Relative Coordinate Mapping & Artwork Color Sampling:** Member LEDs map relative to the target shirt's chest graphic area ($\text{relX}, \text{relY}$) and dynamically resample artwork pixel colors for a crisp visual match!
- **🔄 Rotate Group (90° Quick Action & Continuous Angle):**
  - Click **`🔄 Rotate 90°`** (or press `Ctrl + R`), or use card action **`🔄 90°`** to rotate member LEDs around the group's centroid $(\bar{x}, \bar{y})$.
- **↔️ Flip Horizontal & ↕️ Flip Vertical:**
  - Mirror groups across their bounding centroid to adapt left-shoulder or right-shoulder flourishes across paired costumes.
- **🔍 Scale LED Spacing (Expanding / Contracting Size):**
  - Click **`🔍+ 110%`** (Expand) or **`🔍- 90%`** (Contract), or use the continuous **Scale LED Spacing Slider (50% to 200%)** to adjust spacing between LEDs around the centroid while maintaining the exact geometric shape!
- **🖱️ Group Canvas Dragging (Click & Drag Entire Group):**
  - Simply click and drag **any LED** belonging to an animation group on the canvas. The entire group automatically selects and moves together as a unified cluster, preserving internal LED spacing while resampling underlying graphic colors upon release.
- **Auto-Rearrange Integration:**
  - After pasting or transforming a group, remaining unassigned LEDs ($100 - \text{total assigned}$) are **automatically redistributed** evenly across open graphic space using Farthest-Point Sampling.

---

### 👥 LED Allocation Overview & Active Groups Browser
- **Allocation Progress Bar:** Real-time visual progress bar tracking how many LEDs are assigned to animation groups versus unassigned. Displays total assigned percentage and count (e.g. `24 / 100 LEDs (24%) assigned to groups`).
- **Quick Selection Actions:**
  - **`👥 Select All Grouped`**: Instantly selects all LEDs currently belonging to any group across the entire costume for bulk review.
  - **`⚡ Select Unassigned`**: Immediately highlights all ungrouped LEDs so you can quickly bundle remaining costume LEDs into a new zone with one click!
- **Rich Interactive Group Cards (`#activeGroupsList`):**
  - **Header:** Group emoji icon (e.g., 🎆 for fireworks, 🎡 for chase, 🎪 for marquee), bold group name, and total LED count badge.
  - **Badges:** Effect pill (`🎡 Chase @ 140 BPM`), Starburst geometry details (for fireworks: ray count and burst radius), Resting Baseline pill (`Idle: Off / Unlit`), and physical LED index ranges (`LEDs: #0–15`).
  - **Action Buttons:** `🎯 Select`, `📋 Copy`, `🔄 90°`, `➕ Cue`, `🗑️ Delete`.
  - **Instant Selection & Canvas Focus:** Clicking anywhere on a group card or clicking **`🎯 Select`** highlights all member LEDs on the canvas, opens their properties in the docked Inspector, and marks the card with a glowing active border.
  - **1-Click Show Cue Shortcut:** Click the **`➕ Cue`** button directly on any card to create a synchronized Show Cue on the Master Timeline—pre-configured with the group's effect and tempo—and immediately jump to the Parade Cue Director tab!
  - **One-Click Deletion:** Click the red **🗑️** button to delete a group, return its LEDs to the global baseline, and clean up associated timeline cues.

### 🎨 Group Color Palette Override & Multi-LED Color Control
When a group is selected (or when editing an existing group), changing its color applies cleanly across all member LEDs while maintaining group selection:
- **Dedicated Palette Swatches in Group Hub & Docked Inspector:** Click any of the 12 signature Disney parade color swatches (Dragon Green, Flame Orange, Electric Pink, Cinderella Blue, Belle Gold, Starlight White, Cheshire Violet, Mickey Red, Electric Lime, Alice Cyan, Coral Rose, Deep Indigo) or use the native color picker and RGB sliders.
- **Bulk Multi-LED Application:** The selected color updates every individual LED in the group, sets `activeGrp.colorMode = 'custom'` and `activeGrp.customColor`, and dynamically colors the group's animation routine on the canvas without collapsing the multi-LED selection.
- **Use Artwork Colors Reset Button:** Click **`Use Artwork Colors`** in the Group Hub to instantly restore the original sampled costume artwork colors for all member LEDs and reset `activeGrp.colorMode = 'original'`.

### 💡 Contextual Inspector Workflow: Explicit "Save Group" & Reliable In-Place Editing
Creating and editing groups is seamlessly integrated into both the Group Creation Hub (`From Selection` panel) and the docked Inspector at the bottom of the sidebar:
1. **Clear Empty State with Quick Group Chips:** When 0 LEDs are selected, the Inspector displays clickable group chips (e.g. `[🎆 Fireworks 1 (20)]`, `[🎡 Front Wheel (16)]`). Clicking any chip immediately selects that group from anywhere in the application!
2. **Dynamic Action Button & State Tracking:**
   - **New Group Creation:** When new LEDs are selected, the primary action button clearly reads **`💾 Save Selection as Group`** (green accent).
   - **Reliable In-Place Editing:** Clicking **`🎯 Select & Edit`** on any group card sets the active edit context (`selectedGroupId`). All form fields in both the Groups Hub and the docked Inspector automatically populate with that group's settings. The button dynamically shifts to **`💾 Update Group "[Name]"`** (blue accent).
   - **Bidirectional Two-Way Form Sync:** Modifying the Name, Effect, Speed (BPM), Direction, Resting Baseline, or Fireworks Burst Radius in either the Hub or the docked Inspector instantly syncs to the other.
   - **Immutable ID Preservation:** Clicking **`💾 Update Group`** saves changes directly to the existing group in-place using its unique group ID. Renaming a group updates its name immediately without creating unwanted duplicates or losing member LED assignments.
3. **Group Configuration Parameters:**
   - **Direction:** Select **Forward (➡️)** or **Reverse (⬅️)** for directional chase animations (crucial for ensuring left and right carriage wheels appear to roll forward!).
    - **🔄 Phase Offset ($0^\circ \dots 360^\circ$) & Dual-Wheel Anti-Phase:**
      - Adjust the **Phase Offset Slider ($0^\circ \dots 360^\circ$)** to control the exact rotational or wave timing of the group relative to the global beat clock ($\text{effectiveTimeMs} = \text{timeMs} + \frac{\text{deg}}{360} \cdot T_{\text{beat}}$).
      - **Quick Preset Badges:** One-click presets for `0° (Synced)`, `90° (Quarter Phase)`, `180° (Anti-Phase)`, and `270° (3/4 Phase)`.
      - **Dual Wheel Anti-Phase Simulation:** Set the front carriage wheel to $0^\circ$ and the rear carriage wheel to $180^\circ$ so that as one wheel's spoke crests at 12 o'clock, the other crests at 6 o'clock—creating mesmerizing organic mechanical realism!
    - **🔗 Sync Speed With (Master-Follower Tempo Coupling):**
      - Link any child group to a master group (e.g., link *Rear Wheel* to *Front Wheel*). Whenever you modify the master group's BPM slider, all follower groups dynamically inherit the new tempo in real time while maintaining their independent phase offsets!
    - **🔀 Auto-Stagger Phase Button:**
      - In the Active Groups section header, click **`🔀 Auto-Stagger Phase`** to automatically divide and distribute full $360^\circ$ phase cycles evenly across all active groups ($360^\circ / N$). Perfect for multi-tier turtle/snail whorls or starburst cascades. Fully undoable via `Ctrl+Z`.
   - **Group Effect:** Choose an effect from the dropdown:
     - *🎡 Chase / Wheel Spin:* Chases illuminated heads around the ring.
     - *💓 Breathing Glow Pulse:* Pulses the group in sync or out of phase with the baseline.
     - *💡 Slow Flashing / Blink:* Theatrical blinking.
     - *✨ Sparkle Storm:* High-energy glitter and sparkle storm.
     - *🎪 Theater Marquee:* 3-phase theatrical marquee chase.
     - *🌈 Rainbow Color Wave:* Smooth cycling rainbow wave across the group.
     - *🎆 Fireworks (Radiating Starburst):* 4-phase pyrotechnic explosion with center ignition flash, outward expanding spark trails with decaying ember tails, starlight tip crackles, and dark sky resets. Uses serpentine wiring geometry for maximum solder efficiency.
     - *🌑 Off / Completely Unlit:* Keeps the group unlit.
   - **Dedicated Firework Burst Scale / Radius Controls:** When an inspected group is set to `fireworks`, an interactive **Firework Burst Scale / Radius** panel automatically appears directly inside the Group Inspector card:
     - *Dynamic Radius Slider:* Continuously scale the explosion radius from **5%** (tight, compact burst) to **28%** (wide, theatrical starburst across the entire upper torso).
     - *Quick Preset Buttons:* Instant one-click size presets: **S (8%)**, **M (13% - Default)**, **L (18%)**, and **XL (24%)** with visual active-state highlighting.
     - *Bidirectional Live Sync:* Adjusting size in the Group Inspector instantly synchronizes the Section 5a Fireworks Generator card, updates LED positions on the canvas, recalculates wiring lengths, and reflects across all inspector coordinate readouts.
   - **Resting Baseline Effect (When Idle / No Cue):** Configure what the group does when resting outside active timeline cues in Sequence Mode (100% option parity with Tab 2 Ambient patterns):
     - *🌐 Follow Overall Baseline (Default):* The group seamlessly follows the overall float background pattern/cue (e.g. `steady_sparkle`), matching all non-grouped float LEDs.
     - *🌑 Off / Completely Unlit:* The group stays 100% dark (pitch black) outside active cues. Default for fireworks, and ideal for theatrical accents like carriage lanterns, Elliott's dragon fire breathing, or Casey Jr.'s headlight until detonated/triggered on the timeline!
     - *✨ Steady Colors + Occasional Sparkle:* Calm starlight twinkling on group pixels.
     - *🌬️ Slo-Glo Breath (Color-Matched Glow):* Gentle ~30–45 BPM breathing glow preserving sampled artwork hues.
     - *☄️ Meteor / Comet Trail:* Continuous looping comet head with a glowing exponential tail circling group perimeters.
     - *🛸 Larson Scanner (Ping-Pong Sweep):* Dynamic back-and-forth beam sweep with smooth turnaround wakes.
     - *✍️ Color Wipe / Progressive Fill:* 4-phase write-on fill, radiant hold, wipe-off, and rest.
     - *💫 Pixie Dust Drift:* Drifting starlight shimmer cascade rolling across the group.
     - *⚡ Vintage 1972 Filament:* Micro-voltage analog warmth mimicking Walt Disney World's original incandescent parade bulbs.
     - *🕯️ Candle / Lantern Flame:* Warm amber/gold organic flame flicker with random multi-harmonic micro-jitter.
     - *🌊 Tidal Ripple:* Radial wavefront expanding and contracting from group centroid.
     - *🚂 Locomotive Piston Chug:* 4-stroke mechanical cadence pulse with sharp power stroke and exhaust.
     - *🎪 Classic Marquee Chase:* 3-phase chasing incandescent border.
     - *🎆 Fireworks (Radiating Starburst):* Full pyrotechnic explosion sequence.
     - *🌈 Rainbow Wave:* Flowing chromatic wave across the group.
     - *📸 Castle Photo Mode:* 100% solid maximum radiance for photo stops.
     - *🔦 Flashlight / Searchlight Roam:* 2D roaming light pool wandering smoothly across the garment with a soft Gaussian beam wake.
     - *🐭 Scurrying Mouse (Single Dot + Tail):* Single ultra-bright point (1 LED) with a long trailing glowing tail (~20 LEDs) that races and scampers along the strand in non-linear bursts with quick direction reversals.
     - *Cue Crossfading:* When an active cue on that group fires, the show engine smoothly crossfades from the group's configured resting baseline into the active cue effect, and seamlessly returns to baseline when the cue ends.

---

## 6. Physical Wiring Route Optimization (10cm Wire Pitch & Slack-Aware Tour)

Attaching LEDs to a shirt by hand can easily result in tangled wire spaghetti or severe wire bunching if the layout ignores physical wire pitch. The simulator solves this with an advanced **10cm physical wire slack-targeted routing optimizer**.

### How It Works
1. **10cm Physical Wire Pitch Calibration:** Wearable WS2812B pebble/fairy light strands have a fixed **10.0 cm (100 mm / ~3.94") wire pitch** between consecutive nodes.
2. **Slack-Targeted Cost Function:** Instead of blindly connecting to the closest spatial neighbor (which averages only 1.6 cm apart and forces 8+ cm of excess wire to be accordion-folded on every step!), the router targets an optimal **6.0 cm to 8.0 cm (2.4" to 3.15") straight-line span**.
3. **Gentle Natural Slack (Zero Accordion Folding):** This leaves **2.0 cm to 4.0 cm (20% to 40%) of relaxed, comfortable wire slack** behind the mesh. The wire hangs in a natural, flat curve that flexes with the runner's body over the 10K course without requiring any folding, looping, or tape bundles!
4. **Hard Physical Reach Constraints:** Strictly bounds every span to $\le 9.2\text{ cm}$, guaranteeing no wire segment is pulled taut or strained.
5. **Interactive Controls:**
   - Click **`🔌 Optimize Wiring Route (10cm Slack)`** in Tab 1 to re-route all LEDs with this slack optimization.
   - Toggle **`🧵 Wire Tension Heatmap`** to view color-coded segments:
      - 🔵 **Blue (`<4.5 cm`):** Excess Slack / Folding Warning.
      - 🟢 **Green (`4.5–8.5 cm`):** Optimal Slack Sweet Spot (Flat, zero-fold fit).
      - 🟡 **Yellow (`8.5–9.2 cm`):** Snug (minimal slack).
      - 🔴 **Red (`>9.2 cm`):** Overstretched Alert (Taut).
   - Toggle **`⚓ Show Strain Relief Bridges (10mm Keep-Out)`**:
      - Renders the exact physical 3D bridge footprints and **True 3D STL Perimeter Rim Wall Contour** directly on the 2D layout canvas positioned 1:1 with the 3D STL chassis geometry inside the character silhouette:
        - **3D STL Perimeter Rim Wall & 5mm Keep-Out Guide:** Renders the actual organic outer perimeter wall contour polygon directly from the compiled 3D STL specs (`contour_pts` in cyan `#38bdf8`), along with a dashed inner 5.0mm clearance guide line. LEDs must be located inside this 3D STL contour and maintain at least 5.0mm clearance from the wall.
        - **Bottom IN Bridge:** Sits on the bottom foot contour floor ($8.0\text{ mm W} \times 7.2\text{ mm H}$, Accent Emerald `#00ff88`) with its $3.2\text{ mm} \times 2.8\text{ mm}$ zip-tie tunnel, rim U-notch, and direct leader wire to LED #0.
        - **Lateral Right OUT Bridge:** Sits on the right flank contour floor ($7.2\text{ mm W} \times 8.0\text{ mm H}$, Accent Coral `#ff4d6d`) with its zip-tie tunnel, rim U-notch, and direct leader wire from LED #(N-1).
      - Displays the **$2.0\text{ mm}$ Collar Keep-Out Zone** around both strain relief bridge footprints, ensuring that the sides of LED collars, wire entrances, and corridors maintain at least $2.0\text{ mm}$ physical clearance from the bridge structures.
   - Toggle **`⚠️ Show Placement Warnings (<5mm Wall / <2.5mm Wire)`**:
      - Enables or disables real-time visual clearance alerts and floating badges on canvas.
      - When active, dragging, selecting, or hovering over an LED that violates physical clearances displays dynamic warning badges and red collar/ring indicators:
        - 🚫 **`⚠️ Outside 3D STL Wall`:** Triggered immediately when any part of an LED well—especially the sides where wires enter ($\pm 6.8\text{ mm}$ along the orientation axis) or the $2.5\text{ mm}$ wire corridors ($\pm 9.3\text{ mm}$)—is positioned outside the contoured perimeter wall of the 3D STL armor panel.
        - 🛡️ **`⚠️ <5.0mm 3D STL Wall (X.Xmm)`:** Triggered when the sides of the LED well where the wires enter, the wire corridors, or the collar outer envelope are within $5.0\text{ mm}$ of the contoured perimeter rim wall. The specific wire entrance notch violating the clearance lights up red on the collar for instant directional diagnosis. During redistribution ("Re-distribute" or changing LED count), candidate sampling strictly pre-filters all points so LEDs are never placed within this 5.0mm perimeter buffer.
        - ⚓ **`⚠️ Entrance/Exit Bridge Keep-Out (<2.0mm collar clearance: X.Xmm)`:** Triggered when the LED collar sides, wire entrance openings ($\pm 6.8\text{ mm}$), wire corridors ($\pm 9.3\text{ mm}$), or collar envelope are within $2.0\text{ mm}$ of the entrance or exit strain relief bridge blocks ($8.0 \times 7.2\text{ mm}$ and $7.2 \times 8.0\text{ mm}$).
        - 💥 **`⚠️ Collar Collision`:** Triggered when two LED collars physically overlap ($d < 8.65\text{ mm}$).
        - 🧵 **`⚠️ <2.5mm Wire Channel`:** Triggered when an adjacent LED collar obstructs wire entry/exit corridors.
      - Silencing the toggle removes all red alert highlights and badges for an uncluttered visual preview.
   - **Single LED Selection Isolation:** Selecting any individual LED automatically isolates the wiring visualization to only the segment arriving at the LED ($i-1 \rightarrow i$) and the segment departing from it ($i \rightarrow i+1$), removing background wire clutter for focused alignment.

### 🎆 Fireworks Starburst Generator, Multi-Burst Stamping, & Scaling
Creating radial fireworks bursts requires clean geometry, flexible placement, and predictable physical wiring:
1. **Multi-Burst Stamping & Smart Offset Positioning:**
   - Click **"🎆 Stamp Fireworks Burst (+ Add Another)"** to stamp one or more firework bursts onto the costume.
   - **Smart Offset Placement:** The first burst defaults to the upper corner (**↖ Top-Left corner** at $x = 28\%, y = 22\%$, above the race bib clearance zone). Subsequent bursts are automatically positioned with a distinct visual offset (Firework #2 at $x = 58\%, y = 26\%$, Firework #3 at $x = 38\%, y = 40\%$, etc.) so you can immediately see multiple fireworks side-by-side without any overlap.
   - **Active Firework Group Selector:** When multiple fireworks exist, an **Active Firework Group** dropdown appears directly in the controls card. Selecting any firework instantly syncs the Move X/Y sliders, radius slider, and color controls to that specific cluster, and highlights its LEDs on the canvas.
   - **One-Click Group Deletion:** Click **"🗑️ Remove"** next to the active firework selector to cleanly delete that specific firework group, remove its timeline cues, and automatically re-distribute the reclaimed LEDs back to the character graphic.
   - **Direct Canvas Selection:** Clicking or dragging any LED of a firework cluster on canvas automatically selects that firework in the Active Group dropdown and updates all sliders in real time!
2. **Move & Scale Controls (Geometry Box & Quick Presets):**
   - **Consolidated Position & Scale Geometry Box:** Section 5a groups Move X, Move Y, and Scale / Burst Radius together in a dedicated high-contrast dark panel (`📐 Position & Scale (Size)`) right above the color controls.
   - **Move X & Move Y Sliders:** Fine-tune position horizontally ($15\% - 85\%$) and vertically ($15\% - 55\%$) with live badge percentage feedback.
   - **Scale / Burst Radius Slider & Quick Presets:** Dynamically expand or contract the burst diameter ($5\% - 28\%$, default $13\%$) with live slider feedback or click any of the 4 quick preset buttons:
     - **S (8%):** Tight, compact accent burst.
     - **M (13%):** Standard balanced Disney fireworks burst (default).
     - **L (18%):** Expanded starburst spanning the upper chest.
     - **XL (24%):** Grand finale burst spanning the entire upper chest width.
   - **Dual-Card Synchronization:** The Scale / Burst Radius slider and S/M/L/XL buttons are available and bidirectional across **both** Section 5a (Fireworks Card) and Section 5b (Group Animation Inspector).
   - **Direct Canvas Multi-Drag:** Simply click and drag any LED belonging to any firework cluster directly on the costume canvas! The entire starburst moves as a unified group, and the Move X/Move Y sliders update synchronously in real-time.
3. **Uniform Color per Firework Group (Presets & Custom Color Picker):**
   - **Uniform Ray Color:** All rays of a firework group share the **exact same uniform color** (e.g. all 5 rays Golden Amber, all 5 rays Alice Cyan, etc.) for a clean, coherent theatrical pyrotechnic burst.
   - **Automatic Palette Rotation:** Stamping additional fireworks automatically assigns a contrasting color from the signature palette (**✨ Golden Amber**, **💠 Alice Cyan**, **💖 Coral Rose**, **⚡ Electric Lime**, **💜 Royal Violet**, **🔥 Blazing Red-Orange**, or **⭐ Starlight White**).
   - Select **🎨 Custom Hex Color...** to open an interactive native color picker and dial in any specific hex color.
   - Changing colors updates all rays of the active cluster in real time while maintaining warm incandescent shifts along the trailing rays.
4. **Persistent Center Trailing Effect & Completely Off (Unlit) Baseline:**
   - In previous iterations, all LEDs dimmed out as the wavefront moved or bled into global background patterns. Now:
     - *Completely Off (Unlit) Baseline:* Outside active explosion cues, all firework LEDs remain **100% off (unlit)**. They do not participate in global background chases or ambient sparkles, keeping the firework location dark and invisible until detonation. Unlit LEDs render realistically on canvas as dark SMD pixel beads (`rgba(22, 26, 33, 0.85)`) without artificial central white filament cores or glow bloom.
     - *Phase 1 (Ignition):* Center flashes with white-hot brilliance while outer unreached LEDs remain completely dark (unlit).
     - *Phase 2 (Expanding Wavefront):* Center LEDs hold at high intensity ($\sim 70\%$) while trailing embers bridge the line out to the spark head, creating a continuous radiating streak of fire. Ahead of the expanding wavefront, outer LEDs stay completely unlit.
     - *Phase 3 (Tip Crackle):* Center stays lit ($\sim 50\%$) as a visual anchor while outer tips crackle; burned-out inner steps turn completely off.
     - *Phase 4 (Rest / Idle):* Burst concludes, all firework LEDs fade out completely to **0% intensity (black/unlit)** until the next scheduled burst.
5. **Master Timeline Scheduling & Explosion Cue Director:**
   - **Automatic Timeline Auto-Placement:** Stamping a fireworks cluster automatically creates and schedules fireworks explosion cues on the Master Timeline in the Parade Cue Director and turns Sequence Mode ON.
   - **Orchestrated Multi-Firework Staggering:** When stamping multiple fireworks, burst cues are automatically staggered by $+2.5\,\text{s}$ per group index (e.g. Firework #1 detonates at 6.0s, Firework #2 detonates at 8.5s) to produce an orchestrated, multi-stage fireworks show across your costume!
   - **Auto-Schedule Bursts:** Click **"⚡ Auto-Schedule Bursts"** in the Fireworks card to re-populate recurring explosion bursts evenly spaced across the full loop duration.
   - **Single Cue at Playhead:** Click **"⏱️ Add at Playhead"** to drop a burst cue for the active firework right at the current scrubber playhead position.
   - **Cue-Relative Phase Sync:** The firework explosion phase automatically synchronizes with the cue's start time ($t = \text{startTime}$ triggers Phase 0 ignition), ensuring the starburst explodes precisely on the theatrical cue!
   - You can schedule multiple fireworks cues throughout your parade loop, adjust BPM, and customize crossfade in/out times.
6. **Rays & Length Customization:**
   - Choose between **4, 5, or 6 Rays** radiating from the explosion origin.
   - Choose between **3, 4, or 5 LEDs per Ray** (e.g. 5 rays $\times$ 4 LEDs = 20 LEDs; $100 - 20 = 80$ other LEDs).
7. **Serpentine Wiring Geometry:**
   - To eliminate long, messy return wires from outer spoke tips back to the center hub, the generator utilizes **continuous serpentine routing**:
     - *Even Rays (0, 2, 4):* Wire travels outward (**Center $\to$ Tip**).
     - *Odd Rays (1, 3, 5):* Wire travels inward (**Tip $\to$ Center**), with a short 1-inch jump between adjacent spoke tips.
   - The animation engine automatically compensates for reversed rays, ensuring all lines visually radiate outward from the center simultaneously!
8. **Strict 100-LED Invariant & Full-Graphic Re-Distribution:**
   - Placing firework clusters claims LEDs from the float pool, preserving exactly **100 LEDs on screen** at all times ($N_{\text{float}} + \sum N_{\text{fw}} = 100$).
   - Click **"🔄 Re-distribute Other LEDs (Full Graphic)"** to re-distribute non-firework LEDs across the **entire character graphic** (without any exclusion zone) while keeping all existing firework clusters intact at their configured coordinates.
9. **Canvas Numbering & Identification:**
   - With **Show Numbers** active or when inspecting bulbs, each firework LED displays its exact ray and step badge: e.g. `R1:1 (CTR)`, `R1:4 (TIP)`, `R2:1 (CTR)`, `R2:4 (TIP)`.
   - The LED Inspector displays the full role breakdown: e.g. `Ray 2 of 5 • Trail Step 3 (Mid-Trail)`.

---

### BTF-LIGHTING WS2812B Strip Preview & Staggered Matrix Engine (60 / 100 / 144 LEDs per 3.2ft)

To explore alternatives to discrete individual pebble/seed pixels, the Layout tab features a dedicated **BTF-LIGHTING WS2812B IP67 LED Strip Preview Panel** (Section 3c: `#btfStripPreviewToggle`).

This feature models the exact optical geometry, silicone sheathing, solder cut intervals, and electrical current draw of **BTF-LIGHTING WS2812B IC RGB LED Strips (UL Listed, DC 5V IP67)** with selectable densities of **60, 100, or 144 LEDs per 3.2ft (1 meter)** arranged across the runner's chest in staggered rows or columns.

#### 1. Non-Destructive Canvas Overlay
- **Zero Impact on Baseline Design:** Toggling the strip preview **ON** (`#btfStripPreviewToggle`) temporarily replaces the canvas pebble rendering with a high-fidelity strip visualizer without modifying or deleting your placed LEDs, animation groups, wiring paths, or 3D TPU panel definitions.
- **Instant Toggling:** Switching the preview toggle **OFF** immediately restores your exact pebble LED layout and wiring tour.
- **Suppressed Background Wires:** When strip preview is active, discrete pebble wiring lines and slack tension arcs are automatically hidden to maintain visual clarity.

#### 2. Selectable Strip Densities (60, 100, 144 LEDs per 3.2ft / 1m)
Three quick-toggle density options are available (`#btfDensity60Btn`, `#btfDensity100Btn`, `#btfDensity144Btn`):
- **60 LEDs / 3.2ft (16.7mm pitch):** Standard density, linear pitch $P = \frac{1000\text{ mm}}{60} \approx 16.6667\text{ mm}$ (~0.656"). Lower overall LED count, low power draw.
- **100 LEDs / 3.2ft (10.0mm pitch):** Medium density, linear pitch $P = \frac{1000\text{ mm}}{100} = 10.0000\text{ mm}$ (~0.394"). Perfectly matches the 10mm width of the silicone ribbon sheath.
- **144 LEDs / 3.2ft (6.9mm pitch):** High density, linear pitch $P = \frac{1000\text{ mm}}{144} \approx 6.9444\text{ mm}$ (~0.273"). Ultra-high resolution matrix for crisp character silhouettes.

#### 3. Orientation, Staggering & Boundary Masking
- **Orientation Modes:**
  - **`↔️ Rows`:** Horizontal strip ribbons spanning across the chest.
  - **`↕️ Columns`:** Vertical strip ribbons running down the torso.
- **Stagger Alignments:**
  - **`🧱 50% Brick Stagger` (Recommended):** Shifts alternating rows/columns by half a pixel pitch ($\Delta = P_{\text{linear}} / 2$), creating an organic hexagonal/honeycomb LED packing density that eliminates rigid grid artifacts.
  - **`▦ Aligned`:** Standard orthogonal Cartesian matrix grid.
- **Boundary Masking Modes:**
  - **`✂️ Float Artwork`:** Only illuminates strip LEDs whose centers fall within the opaque silhouette of the active float artwork (alpha $> 35$), sampling vibrant character colors directly from the graphic.
  - **`🔲 Chest Panel`:** Fills the upper chest panel armor trapezoid above the race bib ($y = 0.17$ to $0.555$).

#### 4. Pitch Spacing, Flush Placement & Quick Presets
- **Proportional Plate Size Scaling (Small, Medium, Large):**
  - **📐 Small (~6.5" / 165mm):** Scales the float artwork silhouette down ($0.8125\times$), yielding fewer LEDs (e.g. ~21–26 LEDs on Pete's Dragon at 60/m).
  - **📐 Medium (~8.0" / 203mm):** Standard reference chest scale ($1.000\times$, e.g. ~28–41 LEDs on Pete's Dragon at 60/m).
  - **📐 Large (~10.0" / 254mm):** Expands the artwork silhouette ($1.250\times$) across the upper chest, generating significantly more LEDs (e.g. ~50–68 LEDs on Pete's Dragon at 60/m) while strictly preserving clearance above the race bib ($y \le 0.555$).
- **Strip-to-Strip Pitch Slider (`#btfSpacingSlider`):** Dynamically adjusts center-to-center pitch between adjacent ribbons from **6.9 mm to 40.0 mm** (with 0.1 mm precision). The live readout displays both pitch and physical gap between the 10mm silicone sheaths: e.g. `10.0 mm (0.0mm Gap - Flush)` or `16.7 mm (Gap: 6.7mm)`.
- **Quick Presets:**
  - **`📐 Match LED Pitch` (`#btfMatchPitchBtn`):** Sets the strip-to-strip pitch to exactly match the active linear LED pitch ($16.7\text{ mm}$ for 60/m, $10.0\text{ mm}$ for 100/m, $6.9\text{ mm}$ for 144/m). This forms an isotropic square or hexagonal staggered matrix.
  - **`⚡ Flush (10mm)` (`#btfFlushBtn`):** Places strips immediately side-by-side with zero gap ($10.0\text{ mm}$ center-to-center pitch), modeling solid ribbon panels.
  - **`🎯 Auto-Fit ~100` (`#btfAutoFit100Btn`):** An iterative numerical solver automatically calculates the strip spacing to land on **~95–105 LEDs**, perfectly satisfying the 2.0A portable power bank current envelope.
  - **`🌿 Relaxed (25mm)` (`#btfSparsePresetBtn`):** Sets relaxed 25.0 mm ribbon spacing for ultralight, low-current layouts.

#### 5. Real-Time Telemetry & Hardware Safety Budget
The telemetry card continuously updates as sliders, presets, or plate sizes change:
- **Total LEDs (`#btfTotalLedsVal`):** Current active SMD 5050 LED count across all strip runs.
- **Solder Cut Segments (`#btfTotalCutsVal`):** Number of discrete strip segments requiring cut/solder jumper wires (labeled `S1`, `S2`, `S3`... on canvas).
- **Total Strip Length (`#btfTotalLengthVal`):** Combined linear length in meters and feet (e.g. `1.63 m (5.4 ft)`).
- **5V Current Draw (`#btfEstCurrentVal`):**
  - **Max Current (Full White @ 50mA):** $I_{\max} = N_{\text{LED}} \times 0.050\text{ A}$
  - **Typical Animated Average (@ 20mA):** $I_{\text{avg}} = N_{\text{LED}} \times 0.020\text{ A}$
- **Hardware Safety Badge (`#btfStatusBadge`):**
  - 🟢 **`100-LED Safe (~2.0A Bank)`:** Highlighted in emerald green when $N_{\text{LED}} \le 105$.
  - ⚠️ **`Exceeds 100-LED Budget`:** Highlighted in crimson warning when power draw would overload a 2.0A portable power bank without aggressive FastLED software capping.

#### 6. Photorealistic IP67 Canvas Visualization (10mm Strips / 5mm LEDs)
- **10.0mm Translucent Silicone Tube Ribbons:** Renders strictly calibrated **10.0 mm wide** IP67 translucent white silicone sheathing ribbons with rounded caps, sealed perimeter borders, and copper solder cut tick marks between pixel packages.
- **Proportional 5.0mm SMD 5050 Packages & Radiant Phosphor Glow:** Draws square black SMD 5050 bodies (`#0d1117`) scaled to **strictly 5.0 mm wide** (occupying exactly 50% of the 10.0mm strip width with 2.5mm silicone margins on each side). Features circular phosphor emitter lenses ($3.2\text{ mm}$ die diameter), specular lens highlights, and breathing radial bloom glow.
- **Segment Callout Badges:** At higher zoom levels, each segment displays a high-contrast identifier (`S1`, `S2`...) indicating where physical cuts and 3-pin solder jumpers (5V, Data, GND) will be required.

#### 7. BTF-LIGHTING WS2812B 16×16 (256-LED) Flexible Matrix Mode & 3D Plate Integration
For runners using the **BTF-LIGHTING WS2812B ECO RGB 16×16 (256-Pixel) Flexible FPCB Matrix** ($160.0\text{ mm} \times 160.0\text{ mm}$ with $10.0\text{ mm}$ pitch):
- **176.0mm × 176.0mm Flat Square Plate (All Legacy Tray Features Stripped):** Generates a pure flat square plate with **no LED channels, no side walls, no screw holes, no outer eyelets, and no zip-tie tunnels**. Includes **4 corner sewing holes** ($\varnothing 2.8\text{ mm}$ at $(4, 4), (172, 4), (4, 172), (172, 172)\text{ mm}$, clearing the $160\times 160\text{ mm}$ FPCB).
- **Maximized Graphic Sizing & Full-Z Color Thickness:** Automatically maximizes the active float graphic to fit across the panel ($168.0\text{ mm}$ maximum dimension) centered at $(x=88.0, y=88.0)\text{ mm}$ while strictly preserving aspect ratio. Every color part of the image extends **100% from top to bottom of the entire Z-thickness** ($Z = 0$ to $T$). All area outside the graphic is solid black filament.
- **Dynamic LED Allocation & 1-Click Redistribution:**
  - **Windowed LEDs ($\varnothing 3.4\text{ mm}$ Round Cutout Holes):** Sliders allow selecting target count (`0–200`, default `50`). Windowed LEDs are cut as $\varnothing 3.4\text{ mm}$ circular through-holes in the plate for crisp direct beam illumination.
  - **Backlighting LEDs (Glow Thru Thin PLA):** Sliders allow selecting target count (`0–200`, default `25`). Backlit LEDs shine directly beneath solid thin PLA with no window cutouts, producing a soft diffused subsurface glow.
  - **Remaining LEDs Dark (Off):** Kept off to maintain low current draw (~1.35A max, safe for 2.0A portable power banks).
  - **Dynamic Spread Button (`#btfMatrixAutoSpreadBtn`):** The button label dynamically tracks the active slider targets: **`🎯 Spread <W> Win + <G> Glow`**. A single click redistributes the chosen counts evenly across the maximized graphic using Farthest-Point Sampling (FPS) and automatically recompiles the 3D files.
  - **💡 Auto-Backlight Colored Areas Button (`#btfMatrixAllBacklightColoredBtn`):** A dedicated 1-click option that automatically analyzes all 256 matrix cells using a **neighbor-spanning Voronoi catchment area** (scanning the full 10.0×10.0mm physical footprint halfway to neighboring LEDs in all directions, ±5.0mm). Even if a black line, contour, or chassis border crosses directly over the center of the LED, the algorithm searches the surrounding catchment area for nearby color; if any color is found, the LED is auto-backlit in the **predominant color** (vibrancy-boosted for WS2812Bs). If the entire catchment area is pure black chassis or transparent background, the LED stays strictly **Dark (Off)**. Existing **Windowed** LEDs are strictly preserved.
  - **🌟 100% All-Backlight Mode Button (`#btfMatrixAllBacklightNoWindowsBtn`):** A dedicated 1-click action for runners seeking a sleek, solid front plate with zero aperture holes. Sets every LED on or near colored artwork to Backlight mode and sets Windowed LEDs to **0**. The resulting 3D armor plate is compiled with a completely continuous, watertight front surface, bathing the graphic in pure diffused subsurface glow without any through-hole cutouts. Clicking the button again seamlessly toggles back and restores previous windowed counts.
  - **Individual Cell Toggling:** Clicking any of the 256 matrix cells in the Layout canvas manually cycles its role: `Window ➔ Backlight ➔ Dark ➔ Window`.
- **Automatic 50% Brightness Scaling:** To prevent blinding glare and ensure low operating temperatures on high-density 16×16 flexible matrices, firmware automatically halves the master brightness (`c.nscale8_video(128)` in `duplicateFrontToBack()` and `FastLED.setBrightness(effectiveBrightness / 2)` in `setup()`) whenever 16×16 mode is active.
- **Selectable Plate Thickness (Default 0.60mm):** Quick-select buttons for `0.48mm`, `0.60mm ★`, `0.80mm`, and `1.00mm`. Toggling 16×16 Matrix Mode or changing thickness automatically compiles the flat square 3D STLs and 3MF bundles in the background.

---

## 7. Artwork Management & runDisney 10K Race Bib Overlay

You can choose from pre-loaded Disney parade artwork or upload your own high-resolution shirt graphics, complete with realistic race bib collision checking.

### Built-in Graphic Presets
Use the **Costume Graphic** dropdown in the Layout tab (Section 1) to instantly switch between all official parade units with automatic preset loading:
- **🚂 Float 01: Casey Jr. Locomotive (`casey_jr_train`):** Iconic circus engine with spinning drive wheels, illuminated cab, and flashing strobe headlight.
- **🥁 Float 02: The Title Drum (`title_drum`):** Massive illuminated bass drum with amber chase rim and classic marquee lighting. Powered by a high-resolution transparent 5-color multi-material graphic asset (`assets/Drumcleanedup.png` / `assets/title_drum.png`) featuring the authentic Hidden Mickey silhouette on the rear yellow swallowtail flag as seen on the real MSEP float, optimized for Bambu AMS 3D printing (Black chassis/drum face/Mickey silhouette, Gold rim, text & flag, Red body panels & streamer, Blue pennant tip, and Green lead flag).
- **🐢 Float 03: The Spinning Turtle (`spinning_turtle`):** Whimsical sea turtle with concentric spinning shell spiral and glowing fins.
- **🐌 Float 04: The Spinning Snail (`spinning_snail`):** Colorful garden snail with multi-tier shell whorls, golden spiral & antennae, and red body (`assets/newsnail.png`, transparent RGBA PNG with all background elements removed).
- **🏴‍☠️ Float 05: The Pirate Ship (`pirate_ship`):** Billowing crimson sails, antique gold masts & decks, emerald ocean waves, and black hull. Powered by a high-resolution transparent 5-color multi-material graphic asset (`assets/Pirateshipsimple.png`) optimized for Bambu AMS 3D printing and Cricut HTV cutting.
- **🐉 Float 06: Pete's Dragon (Elliott) (`builtin_dragon`):** Powered by the official high-resolution transparent 5-color multi-material graphic asset (`assets/petes_dragon_transparent.png`), featuring emerald body scales, magenta hair crest, yellow belly, and incandescent starlight sparkles.
- **🦅 Float 07: To Honor America (`honor_america_eagle`):** Grand patriotic eagle finale with sweeping red, white, and blue wing chases.
- **💡 Bonus Float: Lightning Bug / Firefly (`lightning_bug`):** Vibrant glowing parade firefly with segmented accordion tail (Lower Red $\to$ Middle Black $\to$ Upper Red $\to$ Glowing Amber/Yellow lantern tip), translucent blue wing with organic curved inner divider line echoing the outer wing taper and adorned with authentic bold black curly filigree scrollwork decorations (matching the iconic MSEP parade float wireframe light curls), alternating yellow and green horizontal belly stripes, green head and cheeks, extended red beanie cap smoothly touching the forehead contour past the first eyelash, cute cartoony spinning propeller atop the beanie rendered in high-visibility all-yellow (solid yellow spindle, hub, blades, and spin arcs optimized for printing against black chassis), expressive Disney-style cartoon eye with a sunny yellow dual-twinkle catchlight (primary $2.8\text{ px}$ and secondary $1.4\text{ px}$ micro-sparkle), and 3 fine radiating eyelashes directly above the eye (faithfully matching the parade float's wireframe light eyelashes; confirmed not antennae). Powered by a high-resolution 5-color multi-material graphic asset (`assets/lightning_bug.png`).

> [!TIP]
> **Instant Float & Artwork Synchronization:** Whenever you refresh the simulator or switch between runners using the 7-Button Float Switcher Grid (`[ 1 ]` to `[ 7 ]`), the canvas instantly synchronizes both the background artwork and the 100-LED contour layout to that float's authentic geometry on the very first click, completely eliminating any lingering dragon shapes or mismatched startup graphics.

### 🖨️ Assembly & Print Placement Guide Mode (Legacy Fairy Light Architecture Only)
For physical assembly and workshop workbench printing of legacy mesh vests and wire channels, the simulator features an **Assembly & Print Placement Guide**.
> [!NOTE]
> **Scoped to Legacy Hardware Mode:** Because 16×16 FPCB matrix plates use full-color multi-material PLA/TPU inlays and direct through-hole aperture grids, Placement Guide controls and printing cards are automatically hidden when in **🔲 16×16 Matrix (Default)** mode to keep the interface clean. They remain fully functional and visible whenever switching to **🧵 Fairy Lights (Legacy)** mode.
- **🪞 Mirrored Back View (Workbench Assembly):** Flips the placement guide canvas and artwork image horizontally (default **Active**) so that when placing LEDs, TPU panels, and wiring from behind the costume on your workbench, left/right on screen matches your physical perspective looking at the back! Includes a toggle button to switch between `🪞 Mirrored Back` and `👕 Normal Front` as needed.
- **Faint Character Artwork Watermark:** Subdues the float artwork to a faint background opacity (default **22%**, customizable from 10% to 60%) so you can clearly see the float's physical boundaries and features without clashing with the LED indicators.
- **Exact 3×3 mm Square Windows:** Replaces live lighting glow blooms with crisp, physical **3.0 mm × 3.0 mm square apertures** with high-contrast borders and precision center registration marks matching physical 3D TPU armor panel optical pockets.
- **Crisp LED Numbers Right Above Windows:** Automatically renders each LED's strand index ($0 \to N$) directly above its corresponding 3×3 mm square window. Sized compactly at **bold 8px** with a dark contrast halo outline for maximum legibility without cluttering adjacent pixels.
  - **LED #0:** Highlighted in green (`#00ff88` / `#16a34a`) for 5V + DIN strand start.
  - **Last LED (#74 / #99):** Highlighted in red (`#ff4d6d` / `#dc2626`) for strand termination.
- **Sheet Styles (Dark Garment vs. Light Print Paper):** Toggle between **👕 Dark Garment** (black tech shirt backing) and **📄 Light Paper** (crisp blueprint style that saves black printer toner).
- **🛡️ 5mm Perimeter Wall Keep-Out Clearance:** Automatically enforces a strict **5.0 mm safety buffer inside all perimeter walls** of the 3D TPU armor panel / chest plate area when placing or auto-scattering LEDs. Prevents LEDs from crowding outer panel rims or strain relief walls, with real-time clearance status checking and canvas overlay guides.
- **🖨️ Print / Save Placement Sheet:** One-click button that generates a high-resolution, print-ready document or PNG download featuring float title, view perspective (Mirrored Back View), pixel counts, aperture dimensions, wiring route trace, and a color-coded strand legend.

### 🏷️ runDisney 10K Race Bib (#1952) with Chip & Dale
Section 4 features an authentic runDisney race bib overlay (default **8.0" wide by 7.0" high**, matching physical runDisney bib specs on an 18" x 24" running shirt) on the lower torso to verify physical clearance with your running gear:
- **Mostly Yellow Tyvek Theme:** Official sunny yellow gradient background (`#fef9c3` to `#facc15`), golden amber trim (`#ca8a04`), subtle athletic speed chevrons, and red/blue racing side stripes.
- **Official Chip 'n' Dale Mascots:**
  - **Chip (Left Flank):** Chocolate chip black nose, single centered buck tooth, dark chocolate brown fur, cream muzzle, and red runner's headband.
  - **Dale (Right Flank):** Signature big shiny red nose, messy hair tuft between ears, two separated buck teeth, playful winking eye, and royal blue & gold runner's headband.
  - **Acorn Accents:** Golden acorns (`🌰`) flanking the runner sub-label `MSEP RUNNER`.
- **Top Header Banner:** Royal Disney Navy banner (`#1e1b4b` ➔ `#312e81`) with gold trim, `★ runDisney`, `WALT DISNEY WORLD® 10K`, official `CHIP 'N' DALE 10K` title ribbon, and `CORRAL A` badge.
- **Center Race Number:** High-contrast athletic number **`1952`** with crisp white outline and dark slate fill.
- **PhotoPass Barcode:** Lower barcode window with `DIS-1952-10K`.
- **BibBoards Fasteners:** Accurately renders the snap-and-lock circular pucks at all 4 corners (outer casing, cyan accent ring, center dome button with specular highlight) so you can visually verify clearance before pinning your shirt!
- **Interactive UI Controls:**
  - **Toggle Checkbox (`🏷️ runDisney 10K Bib (#1952)`):** Show/Hide the bib overlay with one click in the Layout tab. Sizing is locked to authentic runDisney race standards (57% torso height, 100% scale) to eliminate redundant slider clutter while guaranteeing physical clearance.

### Custom Artwork Upload Modal
1. Click the **📁 Upload Artwork** button in the top navigation tab bar (or select "Upload Custom Artwork..." in the Layout tab dropdown).
2. The dedicated **Custom Character Artwork Modal** opens, showing the active float identity (number, icon, and title).
3. Drag and drop any transparent PNG, SVG, or high-contrast JPG image into the drop zone, or click to browse your files.
4. The simulator immediately renders your artwork in the center of the shirt canvas and updates the modal's thumbnail preview and pixel dimensions.
5. A one-click **🔄 Restore Preset** button inside the modal lets you return to the active float's official design at any time!
6. Click **"✨ Scatter 100 Color-Matched LEDs"**:
   - The simulator uses a multi-pass Poisson disk scatter to distribute 100 LEDs evenly across your graphic.
   - It samples the true RGB pixel color beneath each LED, automatically creating a color-matched palette!
5. Click **"🔄 Resample Colors from Artwork"** at any time to re-sample pixel values if you change or replace the artwork.

### ✂️ Cricut Heat Transfer Vinyl (HTV) Cut Files & Exporter Suite
Production-ready layered vector SVG files for all 7 floats are included in `assets/cricut_svg/`:
- **The Train / Casey Jr.:** [`assets/cricut_svg/casey_jr_train.svg`](assets/cricut_svg/casey_jr_train.svg) (4 mats: Red, Gold, Cyan, White)
- **The Title Drum:** [`assets/cricut_svg/title_drum.svg`](assets/cricut_svg/title_drum.svg) (4 mats: Navy, Gold, Cyan, White)
- **The Spinning Turtle:** [`assets/cricut_svg/spinning_turtle.svg`](assets/cricut_svg/spinning_turtle.svg) (4 mats: Teal, Yellow, Red, White)
- **The Spinning Snail:** [`assets/cricut_svg/spinning_snail.svg`](assets/cricut_svg/spinning_snail.svg) (4 mats: Yellow, Pink, Cyan, White)
- **The Pirate Ship:** [`assets/cricut_svg/pirate_ship.svg`](assets/cricut_svg/pirate_ship.svg) (5 mats: Red, Light Gold, Dark Gold, Green, Black)
- **Pete's Dragon (Elliott):** [`assets/cricut_svg/petes_dragon.svg`](assets/cricut_svg/petes_dragon.svg) (4 mats: Green, Pink, Orange, White)
- **To Honor America (Flag & Eagle):** [`assets/cricut_svg/honor_america_eagle.svg`](assets/cricut_svg/honor_america_eagle.svg) (4 mats: Blue, Red, Gold, White)
- **Interactive Visual Catalog:** Double-click [`assets/cricut_svg/cricut_catalog.html`](assets/cricut_svg/cricut_catalog.html) to inspect layers, preview specs, and download files.
- See **[`CRICUT_ARTWORK_GUIDE.md`](CRICUT_ARTWORK_GUIDE.md)** for complete step-by-step Cricut Design Space upload, mat mirroring, multi-layer tack press temps, and LED attachment guides.

#### 🌟 1-Click Cricut Cut Exporter Modal (`✂️ Export Cut SVG`)
Clicking **`✂️ Export Cut SVG`** on Tab 1 (Layout) opens a dedicated production dialog with 3 export workflows:
1. **🌟 Master All-in-One Multi-Layer SVG (Recommended for Cricut):**
   - Combines the full multi-colored vector character artwork with all 100 tangent-oriented $6.0\,\text{mm} \times 3.0\,\text{mm}$ pill slots and 4-corner heat press registration marks into a single SVG file.
   - Cricut Design Space automatically parses the file and sorts each color onto its own cutting mat, with the pill cutouts already positioned in place!
2. **🎨 Mat-by-Mat SVGs (Single Color Mats):**
   - Individual download buttons for each color vinyl sheet (e.g. Green Mat, Pink Mat, Orange Mat, White Mat).
   - Each file isolates one color layer, includes 4-corner registration crosshairs, and embeds only the pill cutouts sitting on that specific color.
   - Includes a **`📦 Download All Mats`** button to download all color sheets in one sequence.
3. **🕳️ Standalone 100-Pill Cutouts Layer:**
   - Isolated $6\times 3\,\text{mm}$ pill cutouts layer with 4 registration crosshairs (ideal for custom templates or manual overlay).

#### 🐲 Pete's Dragon Uniform Pink Crest, Wings & Tail Spines Rule
In both the pixel sampling engine (`boostLedVibrancy`) and the Cricut cut exporter:
- **Strict Green Scale Protection:** Any pixel with a dominant green channel or hue in the yellow-green to cyan-green spectrum (55° to 180°)—including dark green scale shading, contours, and lime underbelly tones—is strictly guarded and guaranteed to resolve to vibrant dragon green (`#00cc66` / `CRGB(15, 255, 35)`). Green scales are never misclassified as pink regardless of spatial bounding boxes.
- **Authentic Dragon Pink Features:** The **Wild Jagged Hair Crest** on the head, the **Dragon Wings**, and the **Dorsal Spine Plates & Tail Spines** are uniformly classified as signature **Disney Dragon Pink** (`CRGB(255, 25, 230)` / `#ff19e6` / `#ff007f`).
- Pixels sampled across these genuine pink zones are protected against dark line art or green shadow misclassification and automatically route to **Mat 2: Pink HTV Vinyl**.

#### 🥁 Float #2: The Title Drum 5-Color Authentic Sampling Rule
When Float #2 (The Title Drum) is selected, `boostLedVibrancy` activates an authentic 5-color mapping engine matching the 3D-printable and vinyl artwork palette:
- **Marquee Gold (`#facc15` / `[250, 204, 21]`):** High-vibrancy parade golden amber (`{ r: 255, g: 204, b: 21 }`). Accents the outer marquee ring, chassis trim, wheels, and the gold border on the driver cab square flag.
- **Body & Streamers Red (`#ef4444` / `[239, 68, 68]`):** Radiant crimson red (`{ r: 239, g: 68, b: 68 }`). Highlights the cab body panels, arches, streamer ribbons, and the **Red Hidden Mickey silhouette** centered inside the square flag.
- **Lead Pennant Green (`#10b981` / `[16, 185, 129]`):** Electric flag green (`{ r: 16, g: 200, b: 129 }`).
- **Flags & Pennants Blue (`#2563eb` / `[37, 99, 235]`):** Electric royal blue (`{ r: 37, g: 99, b: 255 }`).
- **Drum Face & Chassis Black (`#11161d` / `[17, 22, 29]`):** Warm incandescent starlight white (`{ r: 255, g: 245, b: 220 }`), representing the illuminated vintage interior starlight bulbs of the Electrical Parade drum face and the black field of the square cab flag rather than remaining unlit or falling back to Pete's Dragon pink/green.
- **Clean Silhouette & Flag Architecture:** The right-hand front flagpole and swallowtail pennant have been cleanly removed down to the smoothed fender contour. The central gold marquee ring is rendered with an authentic, continuous, unbroken circular curve that sweeps smoothly around the drum without flat cutoffs. The large square flag on the cab roof features an 18px gold perimeter border, solid black field, and an authentic 3-circle Mickey silhouette in vibrant red aligned with the flag's 16° tilt.
- **Robust Image Guarding:** All sampling routines (`sampleColorAtNorm`, `resampleAllLedColors`, `rearrangeRemainingLedsOnGraphic`, `scatterLedsOnGraphic`) verify that the float artwork image is fully decoded (`naturalWidth > 0`), ensuring crisp instant resampling upon float switching, scattering, or group rearrangement.


---

## 8. Master Timeline Scrubber & Multi-Layer Tracks

The **Master Timeline Bar** is anchored at the bottom of the canvas view and operates like a digital audio workstation (DAW) or non-linear video editor (NLE).

```
┌────────────────────────────────────────────────────────────────────────────────────────┐
│  ▶  ⏹  00:32.4 / 01:30.0   [ 3 Layers ] [ Active: Royal Carriage Glow + Wheels Spin ]  │
├────────────────────────────────────────────────────────────────────────────────────────┤
│  TIMELINE   |00:00        |00:15        |00:30        |00:45        |01:00        |01:30  │
├─────────────┴──────────────────────────────────────────────────────────────────────────┤
│  🌐 Global:  [ Opening Sparkle (25s) ] [ Royal Carriage Glow (40s) ]                  │
│                                                     [ Grand Finale Wave (30s) ]        │
├────────────────────────────────────────────────────────────────────────────────────────┤
│  🎡 Wheels:                [ Carriage Wheels Spin (35s) ]                              │
├────────────────────────────────────────────────────────────────────────────────────────┤
│  💡 Lanterns:                               [ Lanterns Pulse (25s) ]                   │
└────────────────────────────────────────────────────────────────────────────────────────┘
```

### Transport Controls
- **▶ Play / ⏸ Pause:** Starts or pauses continuous 60 FPS theatrical playback. Press the `Spacebar` anywhere on the page to toggle.
- **⏹ Stop / Rewind:** Immediately stops playback and rewinds the playhead to `00:00.0`.
- **Time Readout:** Displays current position down to tenths of a second alongside total loop length (`00:15.5 / 01:30.0`).
- **🔁 Loop Button:** When active (green), playback seamlessly wraps from the end back to `00:00.0`.
- **Unified Master Timeline Engine:** The timeline is always active and looping. When cues are scheduled on the timeline, they execute precisely during their scheduled intervals. When no cues are scheduled (an empty timeline) or during gaps between cues, the costume automatically falls back to its **ambient artwork programming** (the sampled chest graphic colors with rare starlight sparkles), while animation groups execute their resting baseline routines.

### Context-Aware Master Timeline (Single Shirt vs. Fleet Tab Modes)
The Master Timeline dynamically switches display and transport logic depending on whether you are editing a single costume or orchestrating the 7-shirt fleet:

1. **Single Shirt Editing Mode (`Single View` / Tabs 1–5):**
   - **Ruler & Duration:** 0:00 to 01:30.0 (or custom loop duration up to 300s) with formatted MM:SS.S ticks.
   - **Multi-Layer Tracks:** Displays `🌐 Global Float` and all localized `🎡 [Group Name]` lanes with automatic sub-lane stacking for overlapping cues.
   - **Transport Controls:**
     - `▶` Play / `⏸` Pause: Controls playback along the master timeline (`Spacebar`).
     - `⏹` Stop: Rewinds cue sequence to `00:00.0`.
     - `🔁 Loop`: Toggles seamless continuous sequence looping.
     - **Status Badge:** Dynamically reports active cue names or displays `Ambient Program (Fallback)` during intervals without cues.
   - **Interaction:** Clicking cue blocks seeks playhead time and highlights the corresponding cue card in the Parade Cue Director.

2. **Fleet Tab Mode (`Fleet View` / Tab 5):**
   - **Ruler & Duration:** 0.0s to 30.0s (or active fleet show duration) with decimal second ticks.
   - **Fleet Show Choreography Track:** Displays color-coded fleet block bars with block icons (e.g. 🌊 Forward Wave, 💓 Fleet Pulse, ⛈️ Sparkle Storm) spanning all 7 costumes.
   - **Transport Controls:**
     - `👑` / `▶` Activate / `⏸` Stop: Triggers the one-shot 30-second synchronized fleet routine (`Spacebar` or `[F]` hotkey with 300ms debounce protection).
     - `⏹` Stop: Immediately terminates the fleet routine early and returns all 7 shirts to their baseline programs.
     - `👑 Fleet Show: ON / ⚡ Baseline: ON`: Context badge indicating whether the fleet routine is currently firing or running in baseline float program standby.
     - `🔁 Loop`: Hidden during fleet playback to guarantee clean one-shot execution returning to baseline.
   - **Interaction:** Clicking fleet blocks or dragging the scrubber seeks smoothly across the 30-second routine with real-time 7-shirt canvas preview.

### The Multi-Layer Track System (Scenario B Stacking)
- **Dedicated Track Lanes:**
  - **Track 1 (`🌐 Global Float`):** Displays all cues affecting the whole float baseline.
  - **Tracks 2+ (`🎡 [Group Name]`):** Displays cues targeting localized groups (e.g. `Front Wheel`, `Rear Wheel`, `Lanterns`).
- **Automatic Sub-Lane Stacking:** When multiple cues on the same layer overlap in time (e.g., crossfading between two global cues), the track automatically expands into stacked sub-lanes so **both cues remain 100% visible** without overlapping or clipping!
- **Interactive Cue Blocks & NLE Drag-and-Drop Editing:**
  - Displays the cue's title, total duration, and visual fade-in/fade-out gradient indicators.
  - When a cue is actively firing, it lights up with a glowing white/cyan border.
  - **Drag-to-Move (Slip Clip):** Click and drag the central body of any cue block (`cursor: grab` / `cursor: grabbing`) to slide its position earlier or later along the timeline without altering its duration. Snaps to clean 0.1s increments and stays bounded within the timeline loop length.
  - **Left Edge Trimming (`.handle-left`):** Hover over the left border of a clip (`cursor: ew-resize`) and drag left or right to adjust the cue's **Start Time**. The right end time stays firmly locked in place while the start time and duration adjust dynamically (minimum duration clamped to 0.5s).
  - **Right Edge Trimming (`.handle-right`):** Hover over the right border of a clip (`cursor: ew-resize`) and drag left or right to lengthen or shorten the cue's **Duration**. The start time stays locked in place.
  - **Real-Time Floating Tooltip:** While dragging or trimming, an elevated cyan timecode badge floats directly above the cursor displaying live readouts: `Start: 12.4s | End: 28.6s (Dur: 16.2s)`.
  - **Live Sidebar Synchronization:** Dragging or resizing immediately synchronizes the numeric inputs (`.cue-start-input`, `.cue-dur-input`) and time badges on the corresponding card in the Parade Cue Director and flags the shirt configuration as modified (`isSingleShirtDirty = true`).
  - **Smart Click Discrimination:** A 4-pixel movement threshold ensures that short clicks without dragging cleanly jump the playhead to that cue's start time and smoothly scroll the sidebar directly to its editing card without accidental position shifts.
- **Synchronized Playhead Needle:** A vertical cyan line extends across all tracks from top to bottom, moving smoothly with playback to show exactly which cues are active at the current moment.
- **Seek Ruler:** Formatted time ticks (`00:00`, `00:15`, `00:30`, etc.) display along the top. Click or drag anywhere across the ruler or track lanes to scrub in real time.

---

## 9. Parade Cue Director (Individual Float Standby Sequences)

Located in **Tab 4 (`🎬 Show`)** of the left sidebar, the **Parade Cue Director** scripts the theatrical 90-second timeline for the **active individual float** (e.g., Casey Jr.'s locomotive puffing, the Pirate Ship's billowing sail chase, or Elliott's dragon crest flames).

> [!IMPORTANT]
> **Individual Standby vs. Synchronized Fleet Routine:**
> * **Individual Routine (Tab 4):** Each of the 7 floats runs its own independent 90-second show sequence or continuous baseline pattern while running on the course.
> * **Fleet Takeover (Tab 5):** When a runner single-taps their ESP32 onboard BOOT button or when you trigger the 30-second Fleet Routine in the **🏃 Fleet** tab, ESP-NOW wireless broadcasts immediately take over all 7 shirts to execute the synchronized routine (waves, synchronized pulses, sparkle storms).
> * **Automatic Return:** The moment the 30-second fleet routine finishes, every float seamlessly returns to its individual show sequence or baseline program!

### Structuring a Cue
Click **➕ Add Cue** to create a new cue card with the following settings:
- **Cue Name:** A custom theatrical label (e.g., `Billowing Sails Chase`, `Snout Fire Breath`, or automatic `[Group Name] Routine`).
- **Target Layer:** Select either `🌐 Global Float` or any active animation group (e.g. `🎡 Group: Front Wheel`).
  - **Group Preset Inheritance:** When an animation group is selected in the Target Layer dropdown (or when clicking **`➕ Add Cue`** while a group is active), the cue automatically inherits the **Pattern / Effect**, **Direction**, and **BPM (Tempo)** configured when the group was created, saving setup time while still allowing you to freely change the effect in the dropdown!
- **Pattern / Effect (Lighting Dynamics & Color):** Select from the unified library of 16+ built-in lighting effects (e.g. `Traveling Wave`, `Chasing Beam`, `Comet`, `Larson Scanner`, `Color Wipe`, `Rainbow Cycle`, `Theater Marquee`, `Tidal Ripple`). Controls **light quantity, shape, fill dynamics, sparkle density, and color behavior** across active pixels.
- **Direction:** Select `➡️ Forward` or `⬅️ Reverse` for traveling animations.
- **Flow Path / Progression (Spatial Trajectory):** Governs the **physical spatial direction and path** along which light flows across the 562-LED costume:
  - `🌊 Waterfall (Default)`: Down the chest badge $\rightarrow$ out from bottom center and ascending both front ribs in mirror image $\rightarrow$ cascading down back ribs $\rightarrow$ ascending the back badge.
  - `🪐 360° Torso Orbit`: Closed-loop unbroken planetary ring orbiting continuously around front chest $\rightarrow$ right ribs $\rightarrow$ back badge $\rightarrow$ left ribs.
  - `💥 Radial Shockwave`: Concentric expansion radiating outward from chest center across ribs and shoulders to the back.
  - `🌅 Horizon Lift`: Ground-to-sky altitude scan moving strictly upward from waist hem to shoulder epaulets.
  - `🐉 Dragon Wings`: High-altitude dive originating at shoulder crests and plunging downward across both ribs and panels.
  - `↔️ Lateral Barrel Roll`: Transverse horizontal roll sweeping from left ribs across chest/back badges to right ribs.
  - `⚡ Dual Collision`: Opposing wavefronts ascending simultaneously up front and back, clashing at shoulder apexes with harmonic rebound.
- **🔲 Panels Color (Adaptive by Target Layer):**
  - **`🖼️ Graphic Colors (Default)`:** Panel LEDs shine with authentic sampled colors obtained directly from the float's chest graphic artwork.
  - **`🌟 Float Baseline Colors`:** Illuminates matrix panels with the float's 2 or 3 signature baseline colors.
  - **`🎨 Custom Colors (1 to 3 Colors)`:** Allows selecting 1, 2, or 3 custom colors for the matrix panels during this cue.
- **✨ Fairy Lights Color (Adaptive by Target Layer):**
  - **`🌟 Float Baseline (Default)`:** Assigns the official 2 or 3 baseline colors for that specific float, physically distributed in alternating triplets (groups of 3 bulbs):
    - **Float 1 (Casey Jr.):** Red & Gold (`#E63946`, `#FFB703`)
    - **Float 2 (Title Drum):** Red & Gold (`#E63946`, `#FFB703`)
    - **Float 3 (The Turtle):** Yellow, Blue, Green (`#FFD700`, `#0088FF`, `#00CC44`)
    - **Float 4 (The Snail):** Red, Blue, Green (`#E63946`, `#0088FF`, `#00CC44`)
    - **Float 5 (The Pirate Ship):** Red & Gold (`#E63946`, `#FFB703`)
    - **Float 6 (Pete's Dragon):** Green & Yellow (`#00FF88`, `#FFD700`)
    - **Float 7 (To Honor America):** Red, White, Blue (`#E63946`, `#FFFFFF`, `#3A86FF`)
  - **`🎨 Custom Colors (1 to 3 Colors)`:** Enables selecting 1, 2, or 3 custom hex colors with individual color pickers and an instant **Reset Float Baseline** button.
  - **Dynamic Multi-Color Effects:**
    - **Alternating Bulbs (Marquee & Static):** The 2 or 3 colors alternate across bulbs (in groups of 3 bulbs on fairy lights, reflecting the folded triplet strand structure).
    - **Wave Pulse Cycling (Waves, Chases, Comets, Pulses):** Successive wave and beam passes cycle sequentially through Color 1 $\rightarrow$ Color 2 $\rightarrow$ Color 3.
  - **Adaptive Card Visibility:** Global 360° cues display both Panels and Fairy Lights color selectors; Panel cues display only the Panels color selector; Fairy cues display only the Fairy Lights color selector.
- **Start Time (s):** Time offset in seconds from the beginning of the show loop (0.5s resolution).
- **Duration (s):** How long the cue runs before fading out (with instant quick chips: `5s`, `10s`, `15s`, `30s`).
- **BPM (Tempo):** The speed of the animation during this specific cue (with instant quick chips: `90`, `120`, `144`, `180 BPM`).
- **Crossfades (Fade In / Fade Out):**
  - **In (s):** Smooth ramp-up blend from baseline color into the effect (`0.0s` for an instant cut, up to `5.0s` for a soft cinematic blend).
  - **Out (s):** Smooth ramp-down blend back into the baseline pattern.

### 1-Click Example Show Routines
Use the **Load Example Routine** dropdown to test fully orchestrated 90-second sequences:
- **🎭 90s Classic Routine (4-Phase Showcase):**
  - `0.0s – 30.0s`: Phase 1: Sampled Starlight Sparkle (Sampled artwork colors with starlight sparkle)
  - `30.0s – 60.0s`: Phase 2: Theatrical Breathing Glow (Gentle breathing pulse)
  - `60.0s – 75.0s`: Phase 3: Dynamic Traveling Chase Beam (8-LED white chasing beam)
  - `75.0s – 90.0s`: Phase 4: Solo Electrical Parade Wave (Traveling wave on dim background)
- **🏴‍☠️ Pirate Ship 90s (Sails & Ocean Waves):**
  - `0.0s – 25.0s`: Opening Starlight Sparkle (Global baseline)
  - `15.0s – 50.0s`: Crimson Billowing Sails Chase (Group chase overlay)
  - `25.0s – 65.0s`: Emerald Ocean Wave Breathing Pulse (Group pulse overlay)
  - `35.0s – 60.0s`: Golden Masthead Lantern Beacon (Mast sparkle overlay)
  - `60.0s – 90.0s`: Grand Finale Electrical Wave (Cascading electrical wave)
- **🐉 Pete's Dragon 90s (Crest Flame & Snout):**
  - `0.0s – 30.0s`: Comic Starlight Sparkle
  - `20.0s – 50.0s`: Flame Hair Crest Fire Pulse
  - `30.0s – 65.0s`: Snout Fire-Breathing Pulse
  - `65.0s – 90.0s`: Broadway Electrical Marquee Finale
- **🚂 Casey Jr. 90s (Pistons & Marquee):**
  - `0.0s – 25.0s`: Opening Steam & Sparkle (Sampled starlight)
  - `20.0s – 50.0s`: Piston Chug Acceleration (Locomotive pistons chugging at 144 BPM)
  - `45.0s – 75.0s`: Full Head of Steam Comet Sweep (180 BPM comet trail)
  - `70.0s – 90.0s`: Casey Jr. Circus Marquee Finale (Classic 144 BPM incandescent marquee)
- **🐢 Turtle & Snail 90s (Shell Spin & Ripple):**
  - `0.0s – 30.0s`: Enchanted Garden Pixie Dust (Gentle 90 BPM golden sparkle drift)
  - `25.0s – 60.0s`: Rotating Shell Spin (120 BPM concentric shell spin chase)
  - `55.0s – 80.0s`: Tidal Ripple Expansion (120 BPM concentric expanding wavefront)
  - `75.0s – 90.0s`: Rainbow Shell Spiral Finale (144 BPM vibrant chromatic wave)
- **🎆 America Grand Finale 90s (Fireworks & Marquee):**
  - `0.0s – 25.0s`: Red White & Blue Starlight (Steady patriotic sampled sparkle)
  - `20.0s – 50.0s`: Main Street Parade Wave (144 BPM traveling electrical wave)
  - `45.0s – 75.0s`: Grand Starburst Fireworks (140 BPM pyrotechnic explosions)
  - `70.0s – 90.0s`: Golden Age 1972 Theater Marquee (High-cadence 180 BPM grand finale chase)
- **🗑️ Clear All Cues:** Wipes the cue list clean so you can start from scratch.

---

## 10. Lighting Patterns & Effects Library

The simulator includes a unified **58-effect catalog** (`EFFECT_CATALOG` in `simulator/app.js`) organized into **7 Float-Specific Signature `<optgroup>` sections (Floats 1–7)** at the top followed by **6 Universal functional `<optgroup>` categories** across Whole-Shirt Ambient (Tab 2), Group Creation & Docked Inspector (Tab 3), and Timed Show Cues (Tab 4), with live 1-line helper descriptions and full ESP32 firmware parity (`COSTUME_PATTERN_*` IDs `0..58`):

1. **🏃 Chases & Sweeps:** `chase` (Wheel Spin), `comet` (Meteor Trail), `scanner` (Larson Ping-Pong), `marquee` (Classic Marquee Chase), `piston_chug` (Locomotive Chug), `mouse_scamper` (Scurrying Mouse), `flashlight` (Searchlight Roam), `traveling_wave` (Traveling Parade Wave), `dual_chase` (Dual Opposing Chase), `barber_pole` (Barber Pole Stripes), `triplet_chase` (Classic 3-Bulb Triplet Chase — all LEDs lit in repeating 3-bulb float colors, connecting both 25-bulb fairy strands into one continuous 50-bulb loop), `spotlight_swap` (Spotlight Swap — 8-beat call-and-response alternating 4 beats of opposing Z-fold fairy counter-motion over gently breathing chest panels with 4 beats of full-brightness panel showcase framed by steady 3-bulb marquee strands), `drum_spin` (Drum Rim & Tire Spin — clockwise dual-comet chase around the Title Drum's 12-window circle synchronized at the exact same angular speed with both 4-window tires, bright warm-yellow drum backlighting, and dimmed accent/fairy lights), `turtle_spin` (Spinning Turtle Optical Spin & Torque Arcs — optical left-to-right shell conveyor wave across the blue/green shell paired with opposite-direction comic-book torque arcs sweeping the 5 side-rib fairy bulbs), `snail_spiral` (Spinning Snail Hypnotic Shell Spiral — true 2D Archimedean spiral arm winding outward across the Blue & Green shell in artwork colors with a soft pulsing fairy-light halo), `snail_pinwheel` (Spinning Snail Jewel Pinwheel — rotating 4-color MSEP jewel pinwheel across the circular shell with a soft pulsing fairy-light halo)
2. **🖌️ Wipes & Fills:** `color_wipe` (Progressive Fill), `curtain_wipe` (Center-Out Curtain Wipe), `random_dissolve` (Random Dissolve Fill), `tri_color_wipe` (Tri-Color Wipe — sequentially wipes the entire costume in Blue, then wipes Red directly over Blue, then wipes White directly over Red), `snail_spiral_wipe` (Spinning Snail Spiral Fill & Unwind — traces outward in an Archimedean spiral from the center of the shell to light every shell LED, holds briefly, then spirals off from the center outward)
3. **⚡ Flashes & Strobes:** `flash_slow` (Slow Blink), `fireworks` (Radiating Starburst), `lightning_bug` (Lightning Bug / Firefly Pulse), `paparazzi` (Paparazzi Camera Pops), `double_blink` (Syncopated Double-Blink), `turtle_flash` (Spinning Turtle Blue ↔ Green Flash — vintage 1972 MSEP incandescent toggle alternating all Blue and Green shell LEDs, windowed + backlit, while yellow head/legs/tail and red details stay steadily lit), `snail_flash` (Spinning Snail Blue ↔ Green Flash — vintage incandescent Blue/Green shell toggle with twinkling yellow antennae and Blue/Green/Magenta fairy triplets)
4. **🌬️ Glows & Pulses:** `color_match` (Slo-Glo Breath), `pulse` (Breathing Glow Pulse), `filament_glow` (Vintage 1972 Filament), `candle_flicker` (Lantern Flame), `tidal_ripple` (Tidal Ripple), `dim_glow` (Subtle Ambient Glow), `heartbeat` (Heartbeat 10K Cadence), `flag_ripple` (Waving Flag & Sparklers — diagonal billowing fabric wave across the chest/back panels paired with steady Red/White/Blue fairy strands and crackling July 4th sparkler twinkles), `two_tone_fade` (Two-Tone Crossfade)
5. **✨ Sparkles & Magic:** `steady_sparkle` (Steady + Occasional Sparkle), `sparkle_storm` (Sparkle Storm), `pixie_dust` (Pixie Dust Drift), `dragon_sparkle` (Dragon Emerald Sparkle), `fire_breath` (Snout Fire Breath), `dragon_smoke` (Elliott Nostril Smoke — dims dragon body to ~26% while billowing rising, expanding, fading misty-white smoke puffs up & out from Elliott's snout and upper-right fairy strand), `confetti` (Confetti Shimmer), `cinderella_twinkle` (Cinderella Crystalline Twinkle)
6. **🌈 Color & Utility:** `rainbow_cycle` (Rainbow Wave), `photo_mode` (Castle Photo Mode — Solid), `off` (All Off / Blackout)

| Effect ID | Effect Name | Description | Best Suited For |
|---|---|---|---|
| `chase` | **Chase / Wheel Spin** | Concentric or sequential single-point circulating chase with exponential decay wake. | Carriage wheels, train drivers, shell spirals |
| `pulse` / `color_match` | **Breathing Glow / Slo-Glo** | Organic sinusoidal breathing pulse that preserves true sampled artwork hues (~30-60 BPM). | Main float bodies, resting groups, warm accents |
| `flash_slow` | **Slow Flashing / Blink** | Classical synchronized rhythmic on/off beacon blinking. | Headlights, signals, warning markers |
| `sparkle_storm` | **Sparkle Storm (Glitter)** | High-density diamond sparkle blizzard cascading across member LEDs. | Starbursts, pixie wands, climaxes |
| `steady_sparkle` | **Steady Colors + Sparkles** | Holds constant artwork color palette with occasional incandescent starlight twinkles. | Entry / ambient float scenes, resting baseline |
| `comet` | **Meteor / Comet Trail** | High-velocity white-hot comet head shooting along wiring/group perimeter with fading exponential tail. | Wheels, locomotive borders, shooting stars |
| `scanner` | **Larson Scanner (Ping-Pong Sweep)** | Dynamic back-and-forth beam sweep with smooth turnaround wakes and radiant core. | Cowls, dragon wings, sweeping searchlights |
| `color_wipe` | **Color Wipe / Progressive Fill** | 4-phase write-on fill along wiring path, radiant hold, wipe-off, and brief dark rest. | Float entrances, theatrical reveals |
| `pixie_dust` | **Pixie Dust Drift** | Shimmering starlight cascade combining traveling swell envelopes with diamond sparkle bursts. | Fairy wings, magic wands, musical crescendos |
| `filament_glow` | **Vintage 1972 Filament** | Analog micro-voltage warmth mimicking Walt Disney World's original 1972 incandescent bulbs. | Antique marquees, vintage Edison looks |
| `candle_flicker` | **Candle / Lantern Flame** | Warm amber/gold organic flame flicker with random multi-harmonic micro-jitter. | Carriage lanterns, torches, Elliott nostrils |
| `tidal_ripple` | **Tidal Ripple** | Outward-expanding and contracting concentric wavefront from group or float centroid. | Water ripples, shockwaves, radial pulses |
| `piston_chug` | **Locomotive Piston Chug** | 4-stroke mechanical cadence pulse with sharp power stroke and soft exhaust compression. | Casey Jr. boiler, train wheels, driving rhythms |
| `marquee` | **Theater Marquee Chase** | 3-phase alternating incandescent bulb chase (dots 1, 2, 3). | Outer float frames, title drum borders |
| `traveling_wave` | **Traveling Parade Wave** | Electrical parade wavefront cascading smoothly across the garment contour. | Grand finales, dynamic transitions |
| `fireworks` | **Fireworks Starburst** | 4-phase pyrotechnic explosion with center flash, outward expanding fire trails, and starlight tip crackle. | Finales, celestial bursts, chest stars |
| `rainbow_cycle` | **Rainbow Color Wave** | Flowing chromatic wave cycling across the strand or group contour. | Vibrant rainbow flourishes, electric transitions |
| `mouse_scamper` | **Scurrying Mouse (Single Dot + Tail)** | Single ultra-bright head dot darting smoothly across 2D space with a directional history tail showing where the mouse has scampered (no circular spotlight halo). | Whimsical character motion, playful roaming, high-energy flourishes |
| `flashlight` | **Flashlight / Searchlight Roam** | Continuous 2D roaming circular light pool sweeping across the float's sampled artwork like a focused searchlight. | Theatrical inspection, focused searchlights, nighttime reveals |
| `spotlight_swap` | **Spotlight Swap (Artwork ↔ Fairy)** | 8-beat alternation between opposing Z-fold fairy shoulder sweeps (beats 0–4 over softly breathing artwork) and a rolling full-brightness panel spotlight framed by solid 3-bulb marquee strands (beats 4–8). | Full-costume 562-LED showcase cues & lively race-corral idle |
| `tri_color_wipe` | **Tri-Color Wipe (Blue → Red → White)** | Sequential 6-beat cascade that paints the entire costume Blue, then wipes Red directly over Blue, then wipes White directly over Red with a bright leading edge. | Patriotic To Honor America showcases & high-contrast full-body sweeps |
| `flag_unfurl` | **🇺🇸 Flag Unfurl** | 9.0-second patriotic cycle (2× in 18s cue): keeps the Eagle & Fireworks completely dark, starts from blackout (`0–1.0s`), illuminates the Blue & White star field (`1.0–2.4s`), then unfurls the Red & White stripes in a slow wave along the flag's flow (right-to-left & down) through and past the *"To Honor America"* banner (`2.4–6.8s`), holding full flag (`6.8–9.0s`). | To Honor America (Float 7) Solo Show flag-unfurl showcase (ID `69`) |
| `patriotic_fireworks` | **🎆🇺🇸 Patriotic Fireworks Finale** | 15.0-second grand finale: keeps the Flag & Eagle in 100% solid steady color (no sparkle) while triggering bright cannon-like flashes across all windowed + backlit cells of each of the 3 fireworks—alternating **Blue → Red → White** (`0–10s`), then accelerating into a high-frequency 3-firework Red/White/Blue explosion finale (`10–15s`) with matching upper fairy reflections. | To Honor America (Float 7) Solo Show grand finale (ID `70`) |
| `flag_ripple` | **🇺🇸 Waving Flag & Sparklers** | Diagonal billowing fabric wave flowing from the eagle (top-right) down along the flag toward the banner (bottom-left) (`(15-col)*0.30 + row*0.24`), or following any custom non-default `waveProgression`, paired with steady Red/White/Blue fairy strands and crackling July 4th warm-white/gold sparkler twinkles. | Signature To Honor America finale, patriotic parades & photo ops |
| `dragon_smoke` | **🐉💨 Elliott Belly Burn & Nostril Smoke** | 5.0-second cycle (4× in a 20s cue): Elliott's yellow belly (`row 5..14, col 7..12`) heats up with a flickering amber-gold "rumbly in his tumbly" burn (`0–2.1s`) while the body stays dimmed, then billows rising, expanding misty-white smoke puffs up & out from his nostrils (`row 0..4, col 10..15`) and upper fairy strands (`2.1–4.7s`) before cooling back down. | Pete's Dragon (Elliott) signature belly-burn & smoke cue |
| `dragon_disappear` | **🐉🫥 Elliott Disappear & Reappear** | 6.5-second vanishing act (3× in a 20s cue): Elliott magically disappears from the **outside in** with a pixie-dust edge (`0–1.8s`), stays completely dark for **2.0 seconds** (`1.8–3.8s`), then reappears from the **inside out** (`3.8–5.65s`) across both the 16×16 chest/back panels and fairy strands. | Pete's Dragon (Elliott) signature parade disappearing act cue (ID `68`) |
| `train_smoke` | **🚂💨 Casey Jr. Smokestack Smoke** | 3-act theatrical 8-beat locomotive cycle: (1) Central red boiler (`row 8..13, col 6..11`, windowed + backlit) pulsates bright fiery red 3 building times (*CHUG-CHUG-CHUG*) while lower fairy lights throb in sync; (2) a crisp white steam bolt shoots straight up the smokestack (`row 7 → 1, col 9..12`, windowed + backlit); (3) all 14 upper smoke windows (`row 1 col 8,9,12,13` + `row 0 col 6..15`) erupt into a wide billowing white steam cloud followed by rising shoulder fairy light wisps. | Casey Jr. Locomotive (Float 1) signature steam chug cue |
| `pirate_waves` | **🏴‍☠️🌊 Pirate Ship Rolling Ocean Waves** | Showcases the Pirate Ship in **boosted backlit silhouette mode** (`3.8×` backlight boost → ~95% hardware duty cycle) with **very dim ship windowed LEDs** (~6% hardware output, with low-PWM golden-yellow green-channel compensation so rigging lights stay warm yellow instead of red-shifting) and softly dimmed upper fairy bulbs (~13%), bringing the **46 sculpted ocean windows outside the hull** (kept strictly OFF `rgb(0,0,0)` during the default slow `steady_sparkle` baseline and Castle Photo Mode, both of which balance the Pirate Ship with ~10% dimmed gold-compensated windows and ~95% boosted backlights) and the lower fairy curve alive with slow 2D undulating ocean swells (deep royal blue → sapphire → turquoise crests → whitecap foam, with dark troughs). | Pirate Ship (Float 5) Solo Parade & Cue Director ocean showcase cue |
| `pirate_tidal_wave` | **🌊🏴‍☠️ Pirate Ship Rogue Wave & Rise from Sea** | 12-second theatrical cycle: a giant deep-blue rogue wave with a turquoise-whitecap crest surges diagonally from the opposite front-bottom corner (`row 15, col 15`, `0–3.5s`) to submerge the entire ship & fairy strands, holds shimmering deep ocean blue (`3.5–7.0s`), then wipes smoothly from the top down (`7.0–10.5s`) to reveal the ship's normal golden/crimson/emerald colors as it rises back out of the sea (`10.5–12.0s`). | Pirate Ship (Float 5) post-wave dramatic rise-from-the-sea cue |
| `pirate_battle` | **⚔️🔴 Pirate Ship Cannon Battle & Red Flash** | 16-second battle cycle with the ocean kept strictly OFF: starts with normal ship colors (`0–0.5s`) hit by a cannonball impact & expanding red shockwave (`0.5–3.0s`) into calm battle-red, fires bright alternating cannon flashes back-and-forth twice (L➔R➔L➔R, `3.0–7.5s`), then ignites an upward-rising flickering flame background with 0.5×-rate (`0.44s`) balanced battle-reflection flashes superimposed on top (`7.5–15.0s`) before a `1.0s` settle. | Pirate Ship (Float 5) Solo Parade red battle climax cue |
| `pirate_cannon` | **🏴‍☠️💥 Pirate Ship Broadside Cannon & Smoke** | Staggered twin broadside cannon blasts firing from the two green-hull cannon portholes (`row 11.5, col 8.5` & `col 11.5`): blazing yellow-white/orange/crimson muzzle flashes, optional toggleable 3-row sapphire-blue ocean water & shimmering fiery reflections (`🌊 Show Ocean Water & Cannon Reflections` checkbox under Pattern), and 3 rising, expanding billowing **cool-white** gunpowder smoke puffs strictly on **windowed LEDs** (with anti-pink fade compensation and dimmed backlit sails behind the cloud), accompanied by lower-curve fairy flash reflections and upper-shoulder cool-mist smoke wisps. | Pirate Ship (Float 5) dramatic broadside cannon battle cue |
| `drum_spin` | **🥁 Drum Rim & Tire Spin** | Clockwise-rotating golden-yellow arc spanning ~1/3 of the 12-window Title Drum ring (~4 windows lit) synchronized at the exact same angular RPM with both 3×4 tire zones (2 adjacent windows + surrounding bright-yellow tire backlights), bright golden-yellow backlighting (`rgb(255,195,16)`) behind the drum title & panel, dimmed golden accent windows (~23%), and all 50 fairy lights lit 100% solid golden yellow (`rgb(255,196,12)`) for a warm full-load border. | Title Drum (Float 2) signature rotating showcase cue |
| `turtle_flash` | **🐢💡 Spinning Turtle Blue ↔ Green Flash** | Vintage 1972 MSEP incandescent toggle (smooth ~160ms cosine filament warm-up/cool-down, dipping the off color to a ~13% ember floor) slowly alternating all Blue shell LEDs (windowed + backlit) against all Green shell LEDs (windowed + backlit) while the yellow head/neck/legs/tail breathe gently with a subtle occasional eye wink, accompanied by matching alternating Blue/Green fairy-strand triplets. | Spinning Turtle (Float 3) Act 1 vintage parade shell-flash cue |
| `turtle_spin` | **🐢🌀 Spinning Turtle Optical Spin & Torque Arcs** | Combines an optical left-to-right specular conveyor wave sweeping smoothly across the Blue & Green shell columns (`col 6..15`, windowed + backlit) while the yellow body & red collar remain rock-steady, paired with solid **3-bulb glowing whirlpool bars** separated by 3-bulb dark gaps (`[● ● ● · · ·]`) gliding smoothly along the full curved side arcs (`step 0–11` front, `12–24` back) — UP on the viewer's left and DOWN on the viewer's right — in crisp aqua-white with zero flicker. | Spinning Turtle (Float 3) signature spinning motion cue |
| `turtle_lagoon` | **🐢🌊 Spinning Turtle Lagoon Wave & Swimming Life** | Concentric aqua-emerald-sapphire ocean ripples radiating outward from the shell center (`row 7.0, col 10.5`), paired with gentle swimming flipper/head bob, a cute occasional eye wink on the red accent (`row <= 7, col <= 4`), and bioluminescent lagoon-tide fairy strands. | Spinning Turtle (Float 3) Act 2 ocean ripple & swimming life cue |
| `turtle_turbo_spin` | **🐢⚡ Spinning Turtle Turbo Shell Spin Finale** | Accelerating 2D rotational pinwheel vortex around the shell center (`row 7.0, col 10.5`) paired with dazzling counter-rotating aqua-white 3-bulb fairy whirlpool bursts and energetic flipper paddle. | Spinning Turtle (Float 3) Act 3 high-energy finale cue |
| `snail_flash` | **🐌💡 Spinning Snail Blue ↔ Green Flash** | Vintage 1972 MSEP incandescent toggle (~160ms cosine filament ramp, ~13% ember floor) slowly alternating all Blue shell LEDs (windowed + backlit) vs. all Green shell LEDs (windowed + backlit), with playfully twinkling Yellow antennae (`row 2–3, col 0–4`), steady Magenta body, and synced Blue/Green/Magenta fairy triplets. | Spinning Snail (Float 4) vintage shell-flash cue |
| `snail_spiral` | **🐌🌀 Spinning Snail Hypnotic Shell Spiral** | True 2D polar Archimedean spiral (`row 7.0, col 10.2` hub) winding a glowing specular arm continuously outward across all 39 Blue & Green shell LEDs in authentic artwork colors while the Magenta head/foot & golden trim stay anchored, framed by a soft pulsing fairy-light halo. | Spinning Snail (Float 4) hypnotic artwork-color spiral cue |
| `snail_pinwheel` | **🐌🎡 Spinning Snail Jewel Pinwheel** | Classic MSEP rotating 4-color jewel pinwheel (Electric Blue, Emerald Green, Hot Magenta, Golden Yellow) with graceful spiral blade twist spinning around the circular shell hub (`7.0, 10.2`), anchored Magenta body & golden trim, framed by a soft pulsing fairy-light halo. | Spinning Snail (Float 4) high-contrast multi-color pinwheel cue |
| `snail_glide` | **🐌✨ Scooting Snail & Winking Antennae** | Character storytelling animation combining a smooth peristaltic inchworm gliding wave along the curving Magenta foot (`row >= 9`), cute alternating winking Yellow antennae (`row <= 3, col <= 4`), concentric expanding ripples radiating outward from the shell hub (`7.0, 10.2`), and a soft pulsing fairy-light halo. | Spinning Snail (Float 4) playful gliding character cue |
| `snail_spiral_wipe` | **🐌🌀 Spinning Snail Spiral Fill & Unwind** | Traces outward along a true 3-turn Archimedean spiral from the shell center hub (`row 7.0, col 10.2`) with a sparkling leading tip to progressively light all 62 shell LEDs (Blue, Green, and Yellow spiral scroll, windowed + backlit), holds full briefly, then traces outward from the center again to spiral every shell LED off while the Magenta body & Yellow antennae stay steadily lit and fairy lights breathe in a soft halo. | Spinning Snail (Float 4) center-out spiral write-on / write-off cue |
| `bug_firefly_glow` | **🪲💡 Lightning Bug Firefly Tail & Swarm** | Bioluminescent firefly lantern pulse on the glowing tail/abdomen (`row 5–14, col 0–2`: fast warm-up → hot golden-amber peak → dreamy slow fade) while the yellow body gently dims so the tail pops, paired with an organic drifting firefly swarm across the fairy lights. | Lightning Bug (Float 2) signature firefly lantern cue |
| `bug_propeller_flutter` | **🪲🧢 Lightning Bug Beanie-Copter & Buzzing Wing** | Spins a bright golden-white highlight rapidly back and forth across the 6 yellow beanie propeller LEDs (`row 0, col 6–11`) while shimmering a brisk iridescent wing-flutter ripple across the 38 royal-blue wing LEDs (`row 0–9, col 1–5`), paired with an upward lift-off fairy breeze. | Lightning Bug (Float 2) playful buzzing & propeller cue |
| `bug_march` | **🪲👟 Lightning Bug Marching Legs & Smile** | Alternates the 4 green legs (`row 11–15`: Legs 1 & 3 ↔ Legs 2 & 4) in a crisp 10K marching stride synced to BPM, paired with a periodic cheerful gleam sweeping across the red smile (`row 8–10, col 11–15`) and bouncing fairy cadence. | Lightning Bug (Float 2) 10K running stride cue |
| `bug_alive` | **🪲✨ Living Lightning Bug (All-In-One)** | Harmonious all-in-one showcase combining the whirling beanie propeller, buzzing blue wing shimmer, pulsing firefly tail lantern, alternating marching green legs, steady warm body/cap, and drifting firefly swarm on the fairy lights. | Lightning Bug (Float 2) full character showcase cue |
| `mickey_photo_shoot` | **📸✨ Mickey's Classic Photo Shoot (All-In-One)** | 5-act camera story tailored to the standalone Mickey Photographer 16×16 panel: autofocus lens ring spin (`row 3–5, col 3–5`), 3 accelerating self-timer blinks & bottom-to-top yellow rim charge-up (`row 2–5, col 2`), mechanical lens shutter blink (`row 4, col 4`) + blinding cool-white xenon double-flash on the single windowed flashbulb (`row 3, col 5`), radial flash-bounce wash, warm tungsten filament cooldown, and happy alternating yellow shoe tap + shorts button double-twinkle. | Standalone Mickey Photographer hero showcase cue (ID `59`) |
| `mickey_paparazzi` | **📸⚡ Red-Carpet Paparazzi Burst** | High-energy 3-shot motor-drive burst strobing the windowed flashbulb (`row 3, col 5`) in 3 crisp pops with mechanical lens shutter flickers, expanding radial light ripples across Mickey's backlit body, and a rapid yellow-rim capacitor reload bar. | Standalone Mickey Photographer high-energy burst cue (ID `60`) |
| `mickey_ambient_flash` | **📸🌟 Classic Park Portrait (Steady + Flash)** | Calm, battery-friendly steady 4-color backlit Mickey with a gentle clockwise lens ring shimmer, playful shorts button twinkle, and a single dignified vintage flashbulb pop + warm tungsten fade every ~6 seconds. | Standalone Mickey Photographer ambient walking/photo cue (ID `61`) |
| `wipe_bottom_up` | **⬆️ Synced Wipe: Bottom → Top** | True physical-altitude full-costume wipe across all 562 LEDs: starts exclusively on the lower fairy lights beneath the panel, smoothly picks up the 16×16 panel & ribcage fairy lights in lockstep row-by-row, and finishes at the shoulder apexes with a crisp glowing leading edge before sweeping clear. | Full-costume rising reveals, synchronized panel + fairy cascades |
| `wipe_top_down` | **⬇️ Synced Wipe: Top → Bottom** | True physical-altitude downward wipe: starts at the shoulders, cascades down the 16×16 panel & ribcage fairy lights in exact horizontal lockstep, and finishes along the lower fairy curve under the panel. | Theatrical waterfall curtains, dramatic top-down drops |
| `wipe_left_right` | **➡️ Synced Wipe: Left → Right** | True 3D anatomical horizontal sweep (wearer's left → wearer's right): begins on the wearer's left fairy strand (front, back & both left shoulder bulbs together), crosses both 16×16 panels in 3D lockstep, and finishes on the wearer's right strand. | Left-to-right parade waves, lateral transitions |
| `wipe_right_left` | **⬅️ Synced Wipe: Right → Left** | True 3D anatomical mirror sweep (wearer's right → wearer's left) from the wearer's right fairy strand across both 16×16 panels to the wearer's left fairy strand. | Opposing lateral waves, call-and-response sweeps |
| `wipe_diag_bl_tr` | **↗️ Synced Wipe: Diagonal Sweep** | True 2D diagonal wipe gliding from the lower-left fairy strand diagonally across the chest panel up to the upper-right shoulder (inverts with the Direction toggle). | Dynamic diagonal slashes & high-energy transitions |
| `wipe_center_out` | **✴️ Synced Wipe: Center → Out** | True 2D radial wipe expanding outward from the center of the 16×16 panel into the surrounding ribcage fairy lights, lower curve, and shoulders. | Starburst reveals, chest-outward blooms |
| `off` | **Off / Completely Unlit** | Complete blackout (0% intensity) for dramatic contrast, dormant stage cues, or unlit baseline. | Dark baseline, countdown blackouts, dormant groups |

### Ambient Baseline Tempo & Theatrical Cadence
Ambient baseline patterns operate with a calm, cinematic default tempo of **48 BPM** (adjustable from **20 to 180 BPM** via the Speed / Tempo slider in Tab 2).
- **Organic Breath Rate:** `Slo-Glo Breath` cycles at a relaxed 24 breaths/minute, mimicking a resting living creature rather than rapid strobing.
- **Continuous Directional Sweeps:** Larson scanners, comets, and tidal ripples respond proportionally to the tempo slider, allowing slow majestic glides or rapid theatrical flourishes.
- **Universal Blackout (`off`):** Selecting `🌑 All Off / Completely Dark` zeroes all LEDs with 0% current draw, enabling floats to begin dormant in total darkness until a cue or fleet routine wakes them.

### 2D Spatial Lighting Engine (Coordinate-Aware Animations)
In real-world garment wiring, LEDs are routed non-linearly across branches and contours to minimize wire tension and optimize slack. As a result, adjacent physical bulbs often have discontinuous electrical index numbers (e.g., LED #14 might sit physically next to LED #58).

To prevent animations from jumping erratically across wire branches, the simulator and firmware use a **2D Spatial Lighting Engine**:
- **Normalized Spatial Coordinates ($x, y$):** Every LED's 2D coordinate on the shirt is mapped into continuous spatial bounds.
- **Physical Progressive Fill (`color_wipe`):** Lights LEDs strictly in physical vertical order (bottom hem $\rightarrow$ chest $\rightarrow$ collar when `dir = 1`, or top-down when `dir = -1`), creating a smooth, organic fluid-fill effect regardless of electrical wiring route.
- **Directional Sweeps & Planar Waves (`traveling_wave`, `scanner`):** Larson scanner beams and traveling parade waves sweep smoothly across horizontal space along physical $X$ coordinates.
- **Centroid-Based Radial Waves (`tidal_ripple`):** Ripples expand outwardly from the true 2D physical centroid $(\bar{x}, \bar{y})$ of the float or group.
- **Zero-Overhead Microcontroller Optimization:** When flashing firmware or exporting C++, the spatial ranks and normalized coordinates are pre-computed into compact 8-bit PROGMEM flash lookup tables (`SPATIAL_RANK_Y`, `SPATIAL_X_BYTE`, `SPATIAL_Y_BYTE`, `SPATIAL_RADIUS_BYTE`). The ESP32 executes smooth 60 FPS spatial lighting sweeps with zero floating-point math overhead or memory allocation.

### 🌊 Selectable 7-Mode Theatrical Wave Progression Suite
In Full Costume Mode (562 LEDs), wave and sweep effects (`traveling_wave`, `chase`, `comet`, `scanner`, `rainbow_cycle`, `color_wipe`, and `tri_color_wipe`) can be directed along **7 distinct kinetic trajectories** around the runner's body. Each cue in the **Parade Cue Director** features a dedicated **Wave Progression** dropdown selector (with `🌊 Waterfall / Fountain` set as the default):

| Progression Mode | Icon | Kinetic Trajectory & Choreography | Best Theatrical Pairing |
|---|:---:|---|---|
| `waterfall` **(Default)** | 🌊 | **Bilateral Fountain & Waterfall:** Cascades down chest panel (0..28%), bursts outward & ascends front ribs simultaneously to shoulders (28..50%), rolls over shoulders & cascades down back ribs (50..72%), and ascends up back panel (72..100%). | Majestic parade processional, liquid flourishes |
| `orbit` | 🪐 | **360° Closed Torso Orbit (Planetary Ring):** Continuous 3D spiral wrapping unbroken around the entire body: Front panel (0..25%) $\rightarrow$ Right ribs & shoulder (25..50%) $\rightarrow$ Back panel (50..75%) $\rightarrow$ Left shoulder & ribs (75..100%). | Casey Jr. locomotive wheels, fast-tempo batons (144+ BPM) |
| `radial_burst` | 💥 | **Heartbeat Radial Shockwave:** Ignites at center of chest badge, expands outwardly as concentric ring, shoots up front ribs to shoulders, cascades down back ribs, and implodes into back badge center. | Fanfare hits, firework launches, bass drops |
| `horizon_lift` | 🌅 | **Ground-to-Sky Horizon (Altitude Scan):** Pure geodesic altitude scan strictly by physical height off the ground ($Y$). Waist hem & lower panels light first ($u=0.0$), rising like water to illuminate chest center, peaking at top rows & shoulders ($u=1.0$). | To Honor America, patriotic starbursts, laser scans |
| `dragon_wings` | 🐉 | **Dragon Wings (Shoulders-Down Dive):** Ignites simultaneously at both shoulder apexes ($u=0.0$), then dives downward in 4 parallel streams (front ribs, back ribs, front panel, back panel) splashing into the waist hem ($u=1.0$). | Pete's Dragon Elliott, dramatic drops, majestic bow |
| `lateral_roll` | ↔️ | **Lateral Barrel Roll (Left-to-Right):** Vertical light bar sweeps sideways across the runner from viewer's left ribs ($u=0.0$), through center badges ($u=0.5$), to right ribs ($u=1.0$). | Passing spectator crowds along Main Street |
| `dual_collision` | ⚡ | **Dual-Collision Shockwave (Shoulder Clash):** Waves launch simultaneously from front and back badges, race up both ribcages, smash into each other in a blinding white flash at the shoulder apexes ($u=0.50$), and rebound back to the panels. | Pirate Ship cannon battles, high-voltage clashes |

*Selector Locations:* Available individually inside every cue card in **Tab 4 (Float Show Cue Director)**, as well as globally in **Tab 2 (Whole-Shirt Ambient Lighting)** for baseline sweeps.

---

## 11. Decimal Sparkle Frequency & Starlight Twinkle

Authentic Disney parade floats use warm, incandescent filament bulbs that twinkle softly like distant stars. High sparkle rates can look like chaotic strobes.

### Fine Decimal Control (`0.0% – 10.0%`)
The **Sparkle Frequency Slider** in Section 3 supports fine decimal percentages with `0.05%` resolution:
- **`0.0%`:** Completely steady colors; zero sparkles.
- **`0.10% – 0.50%` (Recommended Starlight Twinkle):** An authentic, subtle starlight twinkle. Roughly 1 to 3 random LEDs sparkle every second across the entire costume.
- **`1.0% – 2.0%`:** A lively, playful sparkle suitable for active musical passages.
- **`5.0% – 10.0%`:** A fast-paced sparkle storm for grand finales.

*Firmware Note:* When exporting C++ code or flashing firmware, the engine uses 16-bit random thresholds (`random16()`), ensuring that decimal frequencies (like `0.25%`) translate with 100% mathematical fidelity to the microcontroller without rounding down to zero.

---

## 12. Float Management, Saving & JSON Import/Export

You can save and export complete float configurations so you never lose your LED arrangements, group definitions, or cue timelines.

### 📦 Master Fleet Parade Bundle (Export & Import All 7 Floats)
Beyond saving single float configurations, the simulator lets you export and import the **complete 7-float parade configuration** (all 7 costume float designs, LED coordinate placements, zone animation groups, standalone timeline cues, baseline ambient dynamics, and 30s fleet choreography blocks) in a single unified JSON file (`msep_fleet_parade_master.json`).

- **📥 Export Master Fleet Bundle:**
  - Authoritative location on the `🏃 Tab 5: Fleet` tab (Section 2: 7-Runner Baseline Presets & Master Fleet Suite via `📦 Export Fleet Bundle`).
  - Captures in-memory modifications from all 7 runner slots and current single-shirt editor states.
  - Generates a timestamped JSON bundle file (`msep_fleet_parade_master_YYYY-MM-DD.json`).
- **📂 Import Master Fleet Bundle with Selective-Float Modal:**
  - Click **`📂 Import Fleet Bundle`** on the Fleet tab to load any master parade JSON bundle.
  - An interactive **Import Confirmation Modal** appears displaying bundle metadata, export timestamp, parade title, and 30s choreography block count.
  - **Selective Checkbox Grid:** Select specific floats to overwrite (or use **Select All** / **Deselect All**), with real-time metrics showing LED counts, group counts, and standalone cues for each float in the bundle.
  - Toggle whether to import the master 30s fleet choreography blocks.
  - Integrated with the **Universal Undo / Redo Engine (`Ctrl+Z`)** so you can safely preview or revert applied bundles with one keystroke.

### Saving Floats (Layout Tab - Section 2) & Duplicate Protection
1. **Single Authoritative Location for Saving Floats:**
   - Float saving is consolidated strictly into **Section 2 (`💾 Save & Export Floats`)** on the Layout tab via **`💾 Save Float`** (`#saveProfileBtn`). Section 3 (`LED Layout & Wiring Route`) is kept clean for geometry and routing tools with a single `🔄 Reset Layout to Default` button.
   - Launches the dedicated **Save Float Configuration Modal** (`#savePresetModal`).
   - Displays real-time overview metrics: active float identity, physical canvas LED count (e.g. 50, 75, or 100), active animation group count, and sequenced theatrical cues.
   - **Timestamped Default Name:** The input box automatically populates with `<FloatName> <YYYY-MM-DD HH-mm>` (e.g., `Title Drum 2026-10-08 13-45`).
   - Shows live filename preview as you type (`Will save as: presets/<clean_name>.json`).
2. **Comprehensive Float State Capture:**
   - Every saved float captures:
     - Exact normalized $(x, y)$ coordinates and count of all LEDs on the canvas.
     - Sampled RGB colors, brightness, and ambient lighting parameters.
     - All float-specific animation groups (wheel rotations, rim chases, fireworks, dragon crest pulses).
     - Full theatrical show sequence cues (Parade Cue Director 90-second timeline).
     - Float metadata (float ID 1–7, name, role, tag, race bib number, accent color).
     - 3D armor plate parameters (selected plate size, width in mm, AMS filament color mappings).
3. **Duplicate File Checking & Rename Capability:**
   - The backend checks whether a preset with the target sanitized filename already exists in `presets/`.
   - If a duplicate is detected, the modal displays a red **⚠️ File Already Exists** banner with two options:
     - **Change Name:** Simply edit the float name in the input box; the filename preview updates live.
     - **⚠️ Overwrite Existing:** Click the red overwrite button to deliberately replace the file on disk.
4. **Dual Storage & Fleet Lineup Sync:**
   - Floats are saved to the server's `presets/` directory and backed up to browser `localStorage`.
   - Automatically links the saved float file to the active runner card slot in the 7-Shirt Fleet Lineup and refreshes the float selector dropdowns across the simulator.

### Loading Floats & Category-Organized Preset Dropdown (Layout Tab - Section 2)
1. **Dedicated `[ 📂 Load ]` Button & Categorized Dropdown:**
   - Section 2 features a prominent **`[ 📂 Load ]` button** (`#loadPresetBtn`) alongside the float selector dropdown (`#presetSelect`).
   - The dropdown categorizes files into clean, organized `<optgroup>` sections:
     - `⭐ Official Float Presets (Defaults)`: Fast access to pristine factory presets for all 7 floats (Float 1 Casey Jr., Float 2 Title Drum, Float 3 Turtle, Float 4 Snail, Float 5 Pirate Ship, Float 6 Pete's Dragon, Float 7 Honor America Eagle).
     - `💾 Custom Saved Floats (Disk)`: All user-created and timestamped float profiles stored in `presets/` with filename and LED count badges.
     - `🌐 Browser Cache Presets (LocalStorage)`: Client-side browser backups.
2. **Active Float Badge Confirmation (`#presetLoadedBadge`):**
   - Displays a clean status badge above the dropdown (e.g. `✓ Float 6 - Pete's Dragon` or `✓ my_dragon_large_81led_2026-10-30`) confirming exactly which file is currently active in the editor.
3. **Pristine Cache Isolation (Deep Clone Standard):**
   - All loaded data (LED coordinates, animation groups, timeline cues, and matrix cells) is deep-cloned upon loading. Editing LEDs or changing groups in the editor will never taint the in-memory cache or corrupt default presets.
4. **Hardware Mode Preservation (16×16 Matrix vs. Legacy):**
   - Loading any official preset in 16×16 Matrix mode (`currentHardwareMode === 'matrix16'`) guarantees matrix mode remains active, computes the 16×16 cell layout on the float's graphic, and seamlessly restores any saved custom windowed/backlit cell roles without falling back to legacy fairy light scattering.
5. **Cache-Busted Disk Loading:**
   - Server requests incorporate microsecond cache-busting queries (`?t=${Date.now()}`), guaranteeing that recently saved or overwritten presets are retrieved fresh from disk without stale HTTP 304 browser cache artifacts.
6. **Clean State Reset:**
   - Successfully loading a profile automatically clears the unsaved dirty flag (`isSingleShirtDirty = false`), resets the undo/redo stacks, updates the top float selector banner, and synchronizes the active runner slot.

### Exporting & Importing Configuration JSON
- **⬇ Download / Export Configuration JSON:**
  Click **"Export JSON"** (Section 2) or **"⬇ Export JSON"** (Section 3) to download a `.json` file containing the complete float configuration.
- **📂 Import Configuration JSON:**
  Click **"Import JSON"** and choose any previously saved `.json` file. The simulator instantly restores your LEDs, coordinates, groups, settings, and cues.

### Generating FastLED C++ Code
Click **"💻 Export FastLED C++ Code"** (Section 5) to open the code modal:
- Generates a complete C++ PROGMEM flash array storing the sampled color palette for all physical LEDs (`CRGB ARTWORK_PALETTE[NUM_LEDS]`).
- Auto-generates the `runAutonomousShowSequence` routine matching your active timeline cues.
- Click **"📋 Copy to Clipboard"** to paste directly into your Arduino or PlatformIO sketch!

## 13. 7-Shirt Fleet Show Creator & Preset Manager

> 🔄 **Front / Back Fleet View Toggle (`👕 Front View (Drum)` ↔ `🔄 Back View (Casey Jr.)`):** Located at the top of the **Fleet** tab (`tabFleet`), lets you flip the entire 7-runner lineup between **Front View** (showing **Title Drum** on Float 1 + runDisney race bibs) and **Back View** (showing **Casey Jr. Locomotive** on Float 1's back panel with bibs hidden). Clicking Float 1 in Back View opens Casey Jr. in the Solo Editor; **Float 2** is dedicated to **Lightning Bug** for full solo editing, and **Floats 1 & 7 (To Honor America)** are configured as the two **👑 Fleet Leaders** (with Floats 2–6 strictly as **📡 Followers**).

The simulator includes a dedicated **7-Shirt Fleet Show Creator & Preset Manager** (Tab 5 in the sidebar navigation or via the top header's **"7-Shirt Fleet Lineup"** view toggle).

This feature coordinates costume profiles, LED mapping, and real-time animation synchronization across all 7 runners in the Main Street Electrical Parade fleet, while providing a powerful block-based choreography studio for authoring synchronized fleet routines.

### Baseline vs. One-Shot Fleet Routine Architecture
- **Baseline Mode (Default):** All 7 shirts continuously run their own independent float programs and animation groups (e.g., Casey Jr's spinning wheels, Pirate Ship's billowing sails, Elliott's breathing crest, patriotic starbursts).
- **One-Shot Fleet Routine Trigger:**
  - Clicking the prominent **"⚡ ACTIVATE 30s FLEET SHOW"** button (`#fleetShowActivateBtn`) or pressing the **`[Space]`** / **`[F]`** hotkeys triggers the synchronized fleet routine once.
  - The routine plays for its exact duration (e.g., 30.0 seconds), with a live phase countdown badge, active color pill indicator, and glowing canvas progress bar.
  - Upon completion, all 7 shirts automatically transition back to their regular individual float programs!
- **Early Stop / Exit:**
  - Clicking the button while the fleet show is active (which transforms into a pulsing red **"⏹ STOP FLEET SHOW (EARLY RETURN)"** button), pressing `[Space]` / `[F]`, or tapping the physical ESP32 BOOT button immediately stops the routine and returns all 7 shirts to their baseline programs.
- **Visual Rendering Cleanliness:** During fleet routine playback, all color transitions, waves, pulses, and sparkle storms are rendered strictly through the discrete addressable LED nodes on the costumes. Outer rectangular card frames and glowing bounding boxes around each shirt are omitted during playback to prevent visual clutter and keep total focus on the costume lighting.
- **Debounce Protection:**
  - The activation button and keyboard hotkeys enforce a **300ms software debounce lockout** in the simulator to prevent accidental double-triggers.
  - The physical ESP32 firmware enforces a **50ms hardware debounce** and **300ms inter-press lockout**.

---

### The 19 Fleet Block Types Palette
The fleet choreography engine features 19 specialized multi-float lighting block types:
1. 🌑 **Dramatic Blackout (`blackout`):** All 7 shirts go completely dark (unlit) for theatrical anticipation or scene transitions.
2. 🌊 **Forward Wave (`wave_forward`):** High-energy light wave sweeping from Float 1 to Float 7 with an authentic ~2-shirt trailing decay of decreasing brightness and incandescent crest.
3. 🔙 **Reverse Wave (`wave_reverse`):** Wave reversing direction from Float 7 to Float 1, maintaining the same wave color and 2-shirt trailing falloff.
4. 💓 **All-Fleet Pulse (`fleet_pulse`):** All 700 LEDs across all costumes ignite in unison and breathe smoothly with peak flare.
5. 💥 **Center Burst (`center_burst`):** Energy originates at center Float 4 and erupts symmetrically outward to Float 1 and Float 7.
6. 🎯 **Converge to Center (`converge_center`):** Light beams ignite at outer Floats 1 and 7 and race inwards meeting at Float 4.
7. 🎪 **Marquee Wig-Wag (`wig_wag`):** Odd floats (1, 3, 5, 7) and Even floats (2, 4, 6) alternate in an energetic parade marquee cadence (120 BPM).
8. 🏃 **Baton Chase (`baton_chase`):** A high-intensity beam leaps from runner to runner sequentially down the parade line.
9. ✨ **Sparkle Storm (`sparkle_storm`):** All 700 LEDs erupt into a dazzling sparkle storm combining high-frequency Starlight White flashes and wave color shimmers (75% density).
10. 🏓 **Ping-Pong Wave (`ping_pong_wave`):** A traveling wave that rebounds back and forth across the 7 runners over multiple bounces.
11. 🎨 **Color Wash Chase (`color_wash_chase`):** A progressive hue wash that rolls across the costumes, transitioning each float's base color.
12. 🌈 **Rainbow Sweep (`rainbow_sweep`):** A full 360° spectrum sweep running across the entire 7-runner formation.
13. ⚡ **All-Fleet Strobe (`strobe_all`):** High-frequency white and primary strobing for climatic musical accents.
14. 🌌 **Shimmer Drift (`shimmer_drift`):** Gentle ambient shimmer drifting smoothly across the lineup like stardust.
15. 🎆 **Carnival Finale Crescendo (`grand_finale`):** Multi-layered grand finale crescendo combining accelerating wig-wag, synchronized pulses, and full-spectrum sparkle bursts.
16. 💥 **Dual Collision & Supernova Shockwave (`color_collision`):** Dual high-speed energy pulses launch from outer Floats 1 & 7, collide with blinding white brilliance at Float 4, and erupt outward in a devastating starlight shockwave back to 1 & 7.
17. 🌊 **Silky Cascade Dissolve (`cross_dissolve_chase`):** A smooth, organic sinusoidal cross-dissolve flowing sequentially from Float 1 through Float 7, transitioning costumes seamlessly between signature themes.
18. 🦋 **Mirror Pair Echo / Butterfly Ripple (`ripple_echo`):** A rhythmic butterfly ripple originating at center Float 4, echoing harmonically outward to symmetric mirror pairs (3&5, 2&6, then 1&7) with organic pulse breathing.
19. 🧚 **Fairy Dust Waterfall Cascade (`sparkle_cascade`):** A flowing, gravity-fed waterfall of Pixie Dust sparkles that sweeps across the lineup (1 ➔ 7), leaving golden-white trailing embers in its wake.

---

### Fleet Show Creator Studio Controls
- **Fleet Routine Profile Dropdown (`#fleetShowSelect`):** Select pre-choreographed signature shows, including:
  1. 👑 **30s Grand Electrical Parade Show (Default):** The full parade processional with traveling waves, center bursts, marquee wig-wags, sparkle storms, and grand finale.
  2. 💥 **The Supernova Spectacular (30s):** High-octane choreography featuring the signature Dual Collision Shockwave, Butterfly Ripple Echo, Fairy Dust Waterfall, and an explosive Grand Finale.
  3. 🎪 **Baroque Hoedown Encore (30s):** Fast-tempo, rhythmic choreography tuned to the iconic parade beat with syncopated wig-wags, forward/reverse wave volleys, collision bursts, and a roaring hoedown crescendo.
  4. ✨ **Classic 20s Fleet Routine:** Compact 20-second parade sequence.
  5. 🧚 **Pixie Dust Processional (20s):** Lyrical, enchanted starlight showcase featuring golden fairy dust waterfalls, silky cascade dissolves, starlight twinkle tempests, and gentle ambient stardust.
  Profiles are loaded dynamically via REST API from `presets/fleet_shows/*.json`.
- **➕ Add Block (`#fleetAddBlockBtn`):** Pick any of the 19 block types from the palette and append it to the stack.
- **🧱 Solo Effect Building Blocks (`#fleetBuildingBlocksPanel`):**
  - Build custom multi-shirt cues using any of the 43 generic solo effects or 3 fleet directives (`Play Each Float's Own Signature`, `Run Each Float's Own Solo Show`, `Hold / Freeze Current Frame`), with **Target Shirts**, **Layer Target**, **Per-Shirt Stagger** (Unison, Forward 1➔7, Reverse 7➔1, Center-Out, Ping-Pong), **Palette Mode**, and **Playback / On-Off Mode** (`#fleetBbWipeMode`):
    - **🔁 Normal / Loop (Cycle):** Standard continuous animation (default).
    - **⬆️ Turn On & Stay On (Wipe / Fade / Snap On):** Works universally across **all** effects! Shirts stay completely dark until their stagger turn arrives, then:
      - *12 Wipes / Curtain / Dissolve:* Sweep ON once and lock 100% lit.
      - *Glows / Fades (`pulse`, `heartbeat`, `dim_glow`, `two_tone_fade`):* Smoothly cosine-fade from 0% → 100% and stay 100% lit.
      - *Solid (`photo_mode`):* Snap instantly ON in your chosen palette (Own Float Theme, Uniform Color A, Dual A/B, Rainbow per Shirt, or Starlight White) and stay solid ON.
      - *All other live effects (`steady_sparkle`, `pixie_dust`, `rainbow_cycle`, `confetti`, `play_own_signature`, `run_solo_show`, etc.):* Ignite in stagger order and stay running that live effect for the entire block.
    - **⬇️ Turn Off & Stay Off (Wipe / Fade / Snap Off):** Starts 100% lit (or running the live effect) across all targeted floats, then extinguishes each float one by one in stagger order (wiping off, smoothly fading off, snapping off, or fading out of the live effect) and stays completely dark until the next block.
  - **⚡ Low-Bandwidth Command Sync (28B vs 8KB):** When checked, sends 28-byte Opcode `0x11` packets (with Playback / On-Off Mode packed into `flags` bits 2–3) for 60 FPS local rendering on updated firmware.
- **Dynamic Block Stack Editor (`#fleetBlocksStackContainer`):**
  - Displays each block's name, type, start time, duration, and parameter controls (speed BPM, trail length, color modes).
  - **Per-Block Transitions (`Transition`, `In (s)`, `Out (s)`):** Every Fleet Show block (both Building Blocks and classic choreography blocks) includes a transition selector:
    - **⚡ Cut:** Crisp instant transition (`0.0s`).
    - **🌅 Fade:** Silky cosine Fade In / Fade Out envelope (`0.0s`–`5.0s`, auto-defaults to `0.6s` on selection), synced live to the 28-byte ESP32 `envelope` field and exported C++ firmware.
    - **🔀 Crossfade:** Seamlessly alpha-blends the end of the previous block directly into the start of the current block over `In (s)` seconds (auto-defaults to `0.8s`) with zero dip to black.
  - Reorder blocks with **▲ Up** and **▼ Down** buttons.
  - Duplicate blocks with **⎘ Duplicate**.
  - Delete blocks with **✕ Delete**.
  - During playback, the currently active block is highlighted with an emerald border and glowing indicator.
- **⏱️ Snap to 30.0s (`#fleetSnap30Btn`):** Proportionately scales all block durations in the stack so the total sequence runtime equals exactly 30.0 seconds.
- **💾 Save Show (`#fleetSaveShowBtn`):** Opens the interactive **Save 30s Fleet Show Modal** (`#saveFleetShowModal`):
  - **Timestamped Default Name:** Automatically populates with `<ShowName> <YYYY-MM-DD HH-mm>` (e.g. `Grand Parade 2026-10-08 14-20` or `Fleet Show 2026-10-08 14-20`).
  - **Live Filename Preview:** `presets/fleet_shows/<clean_slug>.json`.
  - **Overview Metrics:** Displays total loop duration (e.g. `30.0s Loop`) and active choreography block count.
  - **Duplicate File Protection:** Verifies disk status via backend REST API; offers rename input or `⚠️ Overwrite Existing` button upon collision.
  - Clears `isFleetShowDirty` and immediately refreshes the show selection dropdown.
- **✨ New Show (`#fleetNewShowBtn`):** Initializes a fresh blank timeline for custom choreography with default name `Fleet Show <YYYY-MM-DD HH-mm>`.
- **📋 View C++ Code (`#fleetViewCppBtn`):** Generates and displays the clean FastLED C++ `render30sFleetRoutine(uint32_t elapsedMs)` code for your custom fleet choreography in an in-browser modal with a 1-click "Copy to Clipboard" button.
- **⚡ Apply to Firmware (`#fleetApplyFirmwareBtn`):**
  - Exports the custom choreography routine directly into the ESP32 firmware source files (`src/main.cpp` and `arduino/MSEP_Costume/MSEP_Costume.ino`) between dedicated sentinels.
  - Automatically updates the `#define FLEET_ROUTINE_TOTAL_MS` runtime macro to match the routine's exact length.
  - Performs an automated background compilation check using PlatformIO (`pio run`) to ensure zero syntax or FastLED errors before flashing.

---

### Master Timeline & Interactive Block Editor
When viewing the 7-Shirt Fleet Lineup, the Master Timeline becomes a fully interactive digital editing console:
- **Color-Coded Category Theming:** Blocks are automatically color-coded by category:
  - 🌊 *Traveling Waves & Directional:* Electric Blue (`.fleet-block-cat-waves`)
  - 💓 *Synchronous Illuminations:* Emerald Green (`.fleet-block-cat-sync`)
  - 🎪 *Theatrical & Dynamics:* Vivid Amber (`.fleet-block-cat-theatrical`)
  - 🌑 *Theatrical Blackouts:* Dark Graphite (`.fleet-block-cat-blackout`)
- **Directional Motion Badges:** Each directional block displays a live motion badge directly on the timeline bar (`1 ➔ 7`, `7 ➔ 1`, `4 ➔ 1&7`, `1&7 ➔ 4`, `1&7 ➔ 4 ➔ 1&7`, `1,3,5,7 ⇄ 2,4,6`, etc.).
- **Drag-to-Stretch Duration (Right Handle):** Hover over the right edge of any block to reveal the resize grip. Click and drag horizontally to stretch or shrink its duration with real-time decimal precision (0.1s increments). A floating tooltip displays the live duration and end-time in real time. Subsequent blocks automatically ripple forward smoothly.
- **Rolling Transition Trim (Left Handle):** Drag the left edge of any block to adjust the transition split point between the previous block and the current block without shifting the rest of the timeline.
- **Drag-and-Drop Horizontal Reordering:** Click and drag the body of any block horizontally across the track. A glowing blue insertion drop indicator marks the destination slot. Releasing the mouse instantly reorders the blocks, updates start times sequentially, and synchronizes the sidebar stack editor.
- **Click-to-Seek & Bi-directional Highlighting:** Clicking any block seeks the timeline playhead to its start time, applies a golden selection glow, and automatically scrolls and highlights the corresponding card in the sidebar editor.
- **Full Scrubber Fidelity:** Scrubbing or playing the timeline renders all 700 LEDs across all 7 costumes in real time at 60 FPS.

---

### The 7-Runner Roster & Float Assignments
Each of the 7 runners is represented by a dedicated preset card and canvas athlete:

| Slot | Float # | Unit / Float Name | Tag | Theme Palette | Default Cricut Artwork & Preset |
|:---:|:---:|:---|:---:|:---:|:---|
| **0** | **01** | **The Train (Casey Jr.)** | `CASEY JR.` | 🔴 Red & Gold | `casey_jr_train.svg` / `casey_jr_train.json` |
| **1** | **02** | **The Title Drum** | `THE DRUM` | 🟡 Gold & White | `title_drum.svg` / `title_drum.json` |
| **2** | **03** | **The Turtle** | `TURTLE` | 🟢 Teal & Emerald | `spinning_turtle.svg` / `spinning_turtle.json` |
| **3** | **04** | **The Snail** | `SNAIL` | 🌸 Hot Pink & Magenta | `spinning_snail.svg` / `spinning_snail.json` |
| **4** | **05** | **The Pirate Ship** | `PIRATE` | 🔴 Crimson & Gold | `pirate_ship.svg` / `pirate_ship.json` |
| **5** | **06** | **Pete's Dragon** | `ELLIOTT` | 🟢 Emerald & Lime | `petes_dragon.svg` / `petes_dragon.json` |
| **6** | **07** | **To Honor America** | `HONOR AMERICA` | 🔴⚪🔵 Patriotic Blue | `honor_america_eagle.svg` / `honor_america_eagle.json` |

---

### Bidirectional Preset Workflow & Live Editor Integration
- **Live Single-Shirt Preset Synchronization:**
  - Fleet View automatically uses the **live in-memory version** of the costume currently open in the Single Shirt Editor for the active runner slot.
  - Any live edits made in the Single Shirt Editor—such as changing LED positions, adjusting brightness, picking hues, tweaking speed BPM, or modifying animation groups—are immediately reflected on that runner's shirt on the Fleet View canvas in real time.
- **Visual Status Badges & Unsaved Indicators:**
  - **Runner Cards:** Cards display explicit status badges showing preset status:
    - **`✏️ Unsaved Live Edit`:** Displayed when live modifications exist in the single-shirt editor that haven't been saved yet.
    - **`✨ Live Editor Active`:** Displayed when previewing the live editor session without unsaved changes.
    - **Preset Label Note:** Clear `✏️ Previewing Unsaved Edit` label next to the preset dropdown indicator.
  - **Fleet Canvas:** The 7-shirt preview canvas area displays a high-contrast badge directly above the runner's shirt:
    - **`✏️ UNSAVED LIVE PREVIEW`** (orange) when previewing unsaved live editor changes.
    - **`✨ LIVE PREVIEW`** (cyan) when previewing the active live editor session.
    - **Header Subtitle:** Explicit header subtitle note indicating which float is being previewed and its unsaved status.
- **Saving Floats to Fleet Lineup:**
  - When a single-shirt design is saved as a new float (via **"💾 Save Float"**), Fleet View automatically recognizes the save:
    - Updates the active runner's assigned preset (`fleetRunners[slot].preset = 'server:' + filename`).
    - Clears the unsaved dirty state (`isSingleShirtDirty = false`).
    - Immediately refreshes the runner card dropdowns and badges to display the new saved preset name.
- **Saving Parade Fleet (`💾 Save Parade Fleet`):**
  - Consolidated into the single authoritative button on the Fleet page (Section 2: 7-Runner Baseline Presets via **`💾 Save Parade Fleet`** `#fleetSaveConfigBtn`).
  - Executes a strict **Two-Step Safety Prerequisite Check**:
    1. **Unsaved Float Verification:** Verifies if any float currently active in the Single Shirt Editor has unsaved changes (`isSingleShirtDirty === true`). If unsaved changes are detected, a confirmation prompt notifies you:
       > *"⚠️ Unsaved Float Changes Detected! Float X ([Name]) currently has unsaved layout or animation changes on the canvas. Floats must be saved before saving the Parade Fleet suite so the fleet links to the updated design."*
       - Clicking **OK** opens the **Save Float Modal** to save that float first, then immediately proceeds.
       - Clicking **Cancel** cleanly aborts saving the fleet so no work is lost.
    2. **Unsaved Fleet Show Verification:** Verifies if the active 30s Fleet Show routine has unsaved choreography modifications (`isFleetShowDirty === true`). If detected, a confirmation prompt notifies you:
       > *"⚠️ Unsaved Fleet Show Detected! '[Show Name]' currently has unsaved choreography changes. The 30s Fleet Show must be saved before saving the Parade Fleet suite so the fleet links to the updated choreography."*
       - Clicking **OK** saves the active fleet show (`saveActiveFleetShow()`), clears `isFleetShowDirty`, and immediately proceeds to the fleet save.
       - Clicking **Cancel** cleanly aborts saving the fleet.
    3. **Save Parade Fleet Modal:**
       - Opens with a default timestamped title: `Parade Fleet <YYYY-MM-DD HH-mm>` (e.g., `Parade Fleet 2026-10-08 13-45`).
       - Shows live file preview: `presets/parade_fleet_YYYY-MM-DD_HH-mm.json`.
       - Captures all 7 runner slots linking to their saved float files, plus the 30-second fleet choreography show blocks, sync architecture, and wave cycle settings.
       - Enforces duplicate file collision checking with instant rename and overwrite options.
- **Smart Navigation & Unsaved Edits Safety:**
  - **Returning to Active Runner:** Clicking **"Single View"** or clicking **"✏️ Edit in Single View"** on the float currently loaded in memory returns immediately to your active workspace without reloading from disk or overwriting unsaved live changes.
  - **Tab Memory:** Navigating back from Fleet View automatically restores the exact single-shirt tab (`Layout`, `Groups`, `Director`, `Flashing`, etc.) that was open prior to entering Fleet View (`lastSingleShirtTab`).
  - **Interactive Unsaved Changes Modal (`#unsavedChangesModal`):**
    When switching from a float with unsaved edits to edit another float (or selecting a different preset in the Layout dropdown), an interactive dialog appears offering three clear choices:
    1. **💾 Save Float & Switch:** Prompts for a float name (pre-populated with `<FloatName> <YYYY-MM-DD HH-mm>`). Clicking save stores the float preset in local storage and backend server, links it to that runner's fleet slot, clears the dirty state, and cleanly switches to the new runner.
    2. **🗑️ Discard & Switch:** Discards live unsaved modifications and immediately loads the target runner.
    3. **Cancel:** Dismisses the dialog and remains on the current view without losing any work.
  - **✏️ Edit in Single View (1-Click or Double-Click):**
    Clicking the **"Edit in Single View"** button on any runner card (or **double-clicking the card or canvas runner**) initiates single-view editing for that float.
- **📥 Assign Editor:** Copies your active single-shirt editor design into that runner slot.
- **📋 Assign Editor to All:** Duplicates your current single-shirt design across all 7 runners with one click.
- **🔁 Parade Defaults:** Instantly resets all 7 runners to the official Electrical Parade float presets.

---

### Pre-Race Corral Roll Call & ESP-NOW Fleet Radar (Collapsible Console)

In the dark, chilly 3:30 AM staging corrals outside Epcot, our 7 family runners need instant, foolproof verification that all costumes are powered on, receiving wireless timing packets, and mapped to unique float numbers. To keep the Fleet Tab clean and focused on choreography and presets, the **Corral Roll Call & Fleet Radar** is positioned directly below the 7-Runner Lineup and **starts minimized by default**:

```
┌────────────────────────────────────────────────────────────────────────┐
│  🛰️ Corral Roll Call & Fleet Radar       🟢 7/7 READY   [▼ Open Checks] │
│  4s Attendance Wave, ESP-NOW channel status & 7-float wireless telemetry│
└────────────────────────────────────────────────────────────────────────┘
```

#### Minimized Console & One-Click Expansion:
- **Default Minimized State:** Shows a compact status bar with real-time fleet health (`🟢 7/7 READY`) and summary caption without crowding the screen.
- **Header Toggle:** Click anywhere on the header bar or the **`▼ Open Checks`** button to smoothly expand into the full telemetry and control console (button flips to **`▲ Minimize`**).
- **Quick Jump Buttons:** Click **`🛰️ Corral Radar`** in the **30s Fleet Show Creator** header or the **7-Runner Baseline Presets** header to instantly expand the console and smoothly scroll into view with an accent pulse.
- **Auto-Expansion on Trigger:** Triggering the rapid roll call wave (via button or physical double-tap) automatically expands the console so all 7 visual status cards can be monitored.

#### Key Capabilities & Pre-Race Checks:
1. **Fleet Readiness Banner:**
   - **`🟢 7/7 READY`:** All 7 floats detected, synchronized to Leader Float 1 (Casey Jr.), with healthy signal and battery voltage.
   - **`🟡 X/7 READY`:** Identifies missing runners (e.g. Float 4 Snail still in the gear-check or restroom line).
   - **`🔴 CONFLICT`:** Flags duplicate float assignments (e.g. if two runners accidentally configured their boards as Float 6 Pete's Dragon!).
2. **Real-Time Telemetry Cards (Floats 1 through 7):**
   - **Signature Avatar & Color:** Displays float icon (`🚂`, `🥁`, `🐢`, `🐌`, `🩵`, `🐉`, `🦅`) and character name.
   - **Role Badge:** `👑 LEADER (The Train)` vs `📡 FOLLOWER`.
   - **Wireless Signal (RSSI):** 4-pip meter displaying signal quality:
     - `●●●●` **-44 dBm:** Excellent (within 5 meters in corral pack).
     - `●●●○` **-65 dBm:** Good (normal corral spacing).
     - `●●○○` **-78 dBm:** Fair.
     - `●○○○` **-88 dBm:** Weak link / outer range limit.
   - **Battery & USB Voltage:** Live readout (`5.12V / 98%`) to verify power bank connection.
   - **Heartbeat Counter:** Displays last contact freshness (`Just now`, `1s ago`, `No response`).
3. **Interactive Visual Identification (`✨ Identify`):**
   - Click **`✨ Identify`** on any float card to command that specific runner's shirt to execute **3 rapid full-brightness flashes** in its signature color.
   - **Simulator Canvas Integration:** The corresponding mini-shirt on the canvas strobes in real time while the radar card pulses with that float's signature color.
   - **Physical Hardware:** Transmitted via ESP-NOW (`Mode 0x42`) or UDP (`Opcode 0x03, cmd 0x02`), causing the physical bench or wearable ESP32 to strobe its 200 LEDs without interrupting autonomous mode.
4. **Lineup Sequential Flash (`✨ Flash Lineup (1➔7)`):**
   - Illuminates all 7 floats down the line in rapid succession (Float 1 ➔ 2 ➔ 3 ➔ 4 ➔ 5 ➔ 6 ➔ 7) to visually confirm the entire parade formation in person before stepping across the starting timing mat.
5. **⚡ 4-Second Rapid Attendance Roll Call Wave (Simulate BOOT Double-Tap):**
   - Click or double-tap **`⚡ 4s Rapid Attendance Wave (Simulate BOOT Double-Tap)`** in the toolbar, or **double-tap the physical BOOT button on ANY costume node in the corral**:
     - **Auto-Switch to Fleet View:** If triggered while editing a single shirt, the simulator automatically brings all 7 runners into view.
     - **0.0s – 3.5s (500ms per float):** Floats 1 through 7 illuminate sequentially solo in their signature colors (1 Red ➔ 2 Gold ➔ 3 Teal ➔ 4 Pink ➔ 5 Cyan ➔ 6 Green ➔ 7 Blue). While one runner's shirt calls roll, the other 6 stay dark so the spotlighted float pops unmistakably across the crowd!
     - **3.5s – 4.0s (Unison Double-Green Flash):** All 7 family runners flash bright emerald green twice together (`#00FF50`), with all 7 radar cards pulsing emerald green, visually signaling: *"All 7 present and accounted for, ready to run!"*
     - **Full Athletic Runner Mannequins:** All 7 runners feature natural athletic runner figures—clean athletic head silhouettes (no visors/hats), athletic arms in mid-stride, technical running shorts with vertical racing stripes, toned muscular legs in warm athletic skin tone (`#d4a373`), white quarter socks, and running sneakers planted squarely on the Main Street road surface.
     - **Pure Hardware Operation:** Requires zero phones, zero routers, and zero internet. Transmitted peer-to-peer over ESP-NOW (`Mode 0x44`) or broadcast UDP (`Opcode 0x03, cmd 0x03`).
6. **Bench Simulation Scenarios:**
   - Test your pre-race checklist under real-world conditions:
     - `🟢 All 7 Online & Ready`: Perfect corral scenario.
     - `⚠️ Float 4 Missing`: Simulates runner disconnection with red `OFFLINE` badge.
     - `🔴 Float 6 Conflict`: Simulates duplicate ID conflict with red alarm styling.
     - `🟡 Float 7 Weak Signal`: Simulates runner 30 meters back with `-88 dBm` RSSI.
     - `⚡ Live Hardware Only`: Displays only physical ESP32 boards actively detected.

---

## 14. Hardware Integration: Live Wi-Fi Streaming, Standalone USB Flashing & Battery Power Budget

The simulator connects directly to physical ESP32 hardware via two powerful workflows:

```
[ BROWSER SIMULATOR ] ──(UDP Port 4210 @ 30 FPS)──▶ [ ESP32 NODES (1-7) ] ──▶ [ 200-LED COSTUMES ]
```

### Real-Time Live Wi-Fi UDP Streaming (Single Costume & Multi-Float Fleet)
Preview animations on physical shirts in real time without flashing ROM:
1. **Connect ESP32s to Wi-Fi:** Ensure your ESP32 boards are connected to your local 2.4 GHz Wi-Fi network (or the built-in `MSEP-Costume-AP` hotspot).
2. **Dual-Tab Streaming Bar & Hardware LED Output:** Launch streaming from either the **Fleet Tab** (`#fleetWifiStreamBtn`) or the **Deploy & Hardware Tab** (`#toggleWifiStreamBtn`), where the **Hardware LED Output** slider (default **100%**) sits right above the stream button. Click the gear icon (`⚙️`) to set your Wi-Fi SSID, password, and target broadcast IP (`255.255.255.255`).
3. **Multi-Float Fleet Streaming (Opcode `0x02`):**
   - When on the **Fleet Tab** or during active Fleet Show playback, the simulator packages each of the 7 floats into an addressed high-speed UDP packet:
     ```
     [ 'M', 'S', 'E', 'P' ] [ 0x02 ] [ float_id (1-7) ] [ num_leds (2 bytes) ] [ R, G, B, ... ]
     ```
   - Each bench ESP32 inspects `float_id` against its saved NVS Float ID (`myFloatNumber`). If it matches (or if `float_id == 0`), it renders the 100 front LEDs, duplicates them to the 100 back LEDs, and displays them via FastLED. Packets addressed to other floats are dropped instantly with zero CPU overhead.
   - **Simultaneous Bench Testing:** You can power on multiple ESP32s on your workbench at once. In **Baseline Mode**, Float 1 (Casey Jr.) chugs its warm white headlights, Float 6 (Pete's Dragon) breathes fiery orange scales, and Float 2 (The Drum) rolls its golden marquee.
   - **Live Fleet Show Testing:** Click **"👑 Activate 30s Fleet Show"** (or hit <kbd>Space</kbd> / <kbd>F</kbd>), and every physical ESP32 on your desk executes traveling waves, dual collision shockwaves, butterfly ripples, and starlight sparkle cascades in exact lockstep with the simulator canvas—without burning a single write cycle to flash ROM!
4. **Single-Costume Streaming (Opcode `0x01`):**
   - When viewing or editing an individual shirt in the Layout or Patterns tabs, the simulator streams universal Opcode `0x01` frames. Any single ESP32 on your desk immediately mirrors the design you are currently painting or sequencing.
5. **Zero Perceived Latency:** At 30 FPS, the entire 7-float lineup consumes just ~65 KB/sec (~0.5 Mbps) of UDP broadcast bandwidth. High-performance non-blocking queue draining ensures instant responsiveness with zero packet queuing lag.

### USB Firmware Flashing Workflows (In-Simulator Compiler vs Zero-Install Web Flasher)

The project provides two complementary flashing methods to suit both developers and family members:

#### Method 1: Zero-Install Browser Web Flasher (`web_flasher.html` — Recommended for Family)
- **Local URL (When Simulator is Running):** `http://localhost:8000/web_flasher.html` *(or click **`⚡ Web Flasher`** in the top header)*.
- **Standalone Cloud URL (For Blank Laptops / Nothing Downloaded):** `https://kidmd.github.io/WDW-costumes/simulator/web_flasher.html`.
- **How It Works:** Uses the HTML5 **Web Serial API** built into Google Chrome and Microsoft Edge. Flashes pre-compiled `.bin` binaries directly into the ESP32 in ~15 seconds with **zero Python, zero compilers, zero drivers, and zero software installation**.
- **Role Assignment:** Click any float card (1 through 7) to arm that runner's identity, plug in USB, and click **Install**.
- **`🔨 Rebuild ROMs` (With Integrated Canvas & Show Auto-Sync Guards):**
  - Located directly in **Tab 6: Deploy & Hardware** next to the Web Flasher button.
  - **Unsaved Canvas & Show Guard:** When clicked, the simulator verifies that neither the active canvas nor the 30s fleet choreography have unsaved edits. If unsaved edits exist, it prompts you to save or cancel so that no stale code or outdated coordinates are compiled.
  - **Automatic C++ Routine Synchronization:** Automatically pre-exports the active timeline choreography into `src/main.cpp` and `arduino/MSEP_Costume/MSEP_Costume.ino`.
  - **Automatic Fleet Palette Synchronization:** Automatically extracts all 100-LED sampled background colors across all 7 floats from `presets/fleet_lineup.json` and updates `include/fleet_palettes.h` and `arduino/MSEP_Costume/fleet_palettes.h`, ensuring any moved LEDs or new color assignments are 100% baked into the Web Flasher binaries.

#### Method 2: In-Simulator Custom C++ Compiler (Deploy Tab — Unified Flashing Station)
- **Location:** **Tab 6: Deploy & Hardware** ➔ **`⚡ Flash Float X: [Active Float] to ESP32 (USB)`**.
- **WYSIWYG Paradigm ("What You See Is What You Flash"):** The simulator compiles and flashes the exact costume design, custom artwork, color-matched palette, and timeline choreography **currently visible on your canvas**.
- **Quick-Switch Grid:** Use the 7-button selector right above the flash button to switch any float onto your canvas for instant visual inspection before flashing.
- **How It Works:** Compiles your active custom colors, sampled palette, and timeline cue triggers on the fly using **PlatformIO** installed on the development PC.
- **Note:** `start_simulator.bat` launches Python for the browser visualizer. If PlatformIO is not installed on a secondary computer, use **Method 1 (Web Flasher)** instead.

#### Method 2B: Universal Panel & Bench Test Flasher (Warm White + Sparkles Across All LEDs)
- **Location:** **Tab 6: Deploy & Hardware** ➔ **`⚡ Flash Panel Test: Warm White + Sparkles`** (Gold Card).
- **Purpose:** Bench-test 3D armor plates, diffuser layers, matrix solder joints, and pebble LED strands without worrying about assigned float configurations, graphic masks, or choreography loops.
- **Immediate Power-On Visuals:**
  - **All LEDs Illuminated:** Unlike parade firmware which only illuminates active graphic/windowed LEDs, this test firmware drives **all connected LEDs** (up to 512 pixels / full 16×16 BTF matrices / 200-LED strands).
  - **Authentic Warm Incandescent Base:** Centered at ~2500K vintage filament glow (`CRGB(255, 185, 110)` scaled to 64, identical ~3.1% duty cycle to Button 2 double-tap mode).
  - **Starlight Sparkles:** 0.5% subtle random starlight pops (`CRGB(255, 255, 255)` scaled to 192, ~3x brighter pop).
  - **Zero Setup Required:** Powers directly into this mode on boot with zero button presses or ESP-NOW synchronization needed.
- **Hardware Bench Controls (Optional):**
  - **BOOT / Button 1 (GPIO 4 or GPIO 0):** Tap to toggle color order dynamically between `GRB` (default for 16×16 BTF-LIGHTING panels) and `RGB` (for standard seed/pebble strands). Two quick flashes on onboard blue LED confirm toggle.
  - **Button 2 (GPIO 33):** Tap to cycle test modes: `Warm White + Sparkles` ➔ `Solid Warm White (No Sparkles / Photo Inspection)` ➔ `Subpixel RGB Inspection (Red ➔ Green ➔ Blue ➔ White)`.
- **Precompiled Binaries & Zero-Install Web Flashing:**
  - Standalone `.bin` available in `assets/firmware_warm_white_sparkle_test.bin` and `firmware/firmware_panel_test.bin`.
  - Also selectable in **Web Flasher** (`/web_flasher.html`) under the `✨ Panel & Bench Test` card for Chrome/Edge Web Serial flashing.
  - Windows one-click batch flasher: run `flash_panel_test.bat`.
  - Arduino IDE sketch: available at `arduino/MSEP_Panel_Test/MSEP_Panel_Test.ino`.

---

### One-Click Standalone USB Firmware Flashing (200 LEDs: 100 Front + 100 Back)
When you are ready to prepare a shirt for autonomous use:
1. Connect your ESP32 to your computer using a standard micro-USB or USB-C data cable.
2. The top status indicator will detect your COM port and turn green: `● ESP32 on COMx (Ready)`.
3. Verify the float you want to flash is on your canvas. If not, click its button `[1..7]` on the **Switch Float on Canvas to Flash** grid or the top float selector.
4. Click **"⚡ Flash Float X: [Float Name] to ESP32 (USB)"**.
5. The simulator compiles and flashes standalone firmware configured for **200 LEDs**:
   - **Front 100 LEDs (0 – 99):** Your custom-placed, color-matched chest artwork lighting.
   - **Back 100 LEDs (100 – 199):** Real-time duplicate of the front animation for 360° visibility and battery life benchmarking.
   - **Power Management:** FastLED power limit configured up to **2000 mA (2.0A)** for safe operation from portable 5V USB power banks.
6. The live terminal modal displays compilation output and upload progress.
### Race-Day Battery Life & Power Budget Calculator (200 LEDs / 5V 2.0A Limit)

To ensure that **no runner goes dark on course** during the runDisney 10K, the Deploy & Hardware tab features both a **Live Mode / Livestream Power & Runtime Meter** (calculated directly from the active pixel stream at 5V, 2.0A cap) and an interactive race-day power budget planner:

- **200-LED Duplicated Load:** 100 front chest artwork LEDs + 100 back LEDs run concurrently to guarantee 360° visibility in the dark pre-dawn corrals and through Epcot.
- **Hardware Power Clamping:** Firmware enforces FastLED's safety limiter:
  ```cpp
  FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000); // 5V, 2.0A max limit
  ```
  Even during peak white flash starlight bursts, current consumption never exceeds the USB power bank's 2.0A delivery threshold.
- **Microcontroller & Quiescent Overhead:**
  - ESP32 Dual-Core (240 MHz + Wi-Fi / ESP-NOW radio active): ~130 mA steady.
  - WS2812B quiescent standby current: ~1.0 mA per node $\times$ 200 LEDs = 200 mA.
- **7-Float Baseline vs. Show Peak Current:**
  - **Casey Jr. Train (#1):** 750 mA baseline (amber headlights, red engine, spinning wheels) / 1,120 mA show peak.
  - **Title Drum (#2):** 620 mA baseline (gold marquee chase, blue/red twinkle) / 1,050 mA show peak.
  - **The Turtle (#3):** 660 mA baseline (teal shell whirl, green rim) / 1,080 mA show peak.
  - **The Snail (#4):** 670 mA baseline (pink spiral swirl, yellow chase) / 1,090 mA show peak.
  - **The Pirate Ship (#5):** 690 mA baseline (crimson sails, golden decks, emerald waves) / 1,100 mA show peak.
  - **Pete's Dragon (#6):** 720 mA baseline (emerald scales, violet spine, orange fire breath) / 1,150 mA show peak.
  - **Flag & Eagle (#7):** 780 mA baseline (patriotic red/white waves, blue starfield) / 1,180 mA show peak.
- **Interactive Controls:**
  - **USB Power Bank Size:** Select 5,000 mAh (~18.5 Wh, 3,500 mAh @ 5V), 10,000 mAh (~37 Wh, 7,000 mAh @ 5V - Recommended), 15,000 mAh (~55.5 Wh), or 20,000 mAh (~74 Wh). Factors in real-world 3.7V-to-5.0V boost converter efficiency (~70% delivered capacity).
  - **Race + Corral Duration Slider:** Adjust from 30 minutes (fast sprint) up to 240 minutes (4-hour corral wait + leisurely walking pace).
  - **30s Fleet Show Trigger Cadence:** Choose trigger frequency (every 2m, 4m, 8m, or baseline only).
- **Instant Finish-Line Metrics:**
  - **Battery Remaining %:** Dynamic color-coded gauge (Green $\ge 50\%$, Yellow $35-49\%$, Orange $15-34\%$, Red $< 15\%$).
  - **Total Battery Life:** Calculated hours until complete battery depletion.
  - **Visual Buffer Bar:** Displays exact mAh consumed vs. available 5V capacity.
  - **Expandable Roster Breakdown:** Click `▼ Show` to inspect exact baseline mA, show peak mA, finish %, and total runtime for each runner's float.
  - **One-Click Quick Jump:** Click the **"🔋 Battery Budget"** badge in the 30s Fleet Show Creator header to immediately view and test power metrics.

> 🎒 **Field Preparation & Race Morning Operations:**  
> For the complete pre-race hardware packing checklist, power bank prep, emergency repair kit, and chronological corral countdown playbook, see the **[`RACE_DAY_PACKING_CHECKLIST.md`](RACE_DAY_PACKING_CHECKLIST.md)**.

---

## 15. ESP32 Firmware: Leader-Centric Authority, Corral Standby Mode & Button Controls

The unified firmware in [`src/main.cpp`](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/src/main.cpp) and [`arduino/MSEP_Costume/MSEP_Costume.ino`](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/arduino/MSEP_Costume/MSEP_Costume.ino) implements FastLED hardware power limiting (`FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000)`), controls **200 LEDs** (100 front + 100 back duplicated), and enforces the **Leader-Centric Fleet Authority Model**:

### 👑 Dual-Leader Authority Model
- **Float 1 (Casey Jr. / Primary Leader):** Head locomotive pulling the parade with master command over the fleet. Float 1 can wake all 7 floats from standby, trigger 4-second attendance roll calls, launch the 30-second fleet show, command Castle Photo Mode, and put the whole group into battery-saving standby.
- **Float 7 (Flag & Eagle / Co-Leader & Rear Marshal):** Rear anchor equipped with full co-leader authority. If the family splits into front and rear packs during the 10K, Float 7 can command the rear pack independently; when united, Float 1 naturally takes master precedence.
- **Floats 2 to 6 (Followers):** Followers have local control over their own shirt (local wake, local Photo Mode, and local standby). Single-taps during active runs and double-taps are ignored on follower boards to ensure non-technical family runners never accidentally disrupt or cancel the parade show.

### 🌙 Power-On Corral Standby Mode
Upon plugging in USB power at 3:30 AM, all costumes boot directly into **Corral Standby Mode** (12% dim midnight starlight twinkle drawing **< 120mA**). This saves 80%+ of power bank energy during the 60–90 minute starting corral wait and prevents blinding fellow runners in line.

### 🎮 Dual Hardware Button Controls (Button 1: GPIO 4 / 0, Button 2: GPIO 33):

| Button & Gesture | 🚂 Float 1 & Float 7 (Leader Role) | 🐌 Floats 2–6 (Follower Role) |
| :--- | :--- | :--- |
| **Button 1 — Single Tap** (< 600ms) | **If in Sleep or Photo Mode:** Wakes ENTIRE FLEET into **Solo Show Mode** (baseline parade animations).<br>**If Running Awake:** Launches **30s Fleet Show Routine** (tap again during show for early stop). | **If in Sleep or Photo Mode:** Wakes/exits LOCALLY into **Solo Show Mode**.<br>**If Running Awake:** **IGNORED** (keeps parade show running without accidental disruption). |
| **Button 1 — Double Tap** (< 400ms) | ⚡ Triggers **4-Second Rapid Attendance Roll Call Wave** across entire fleet. | 💡 Ignored (Roll call wave broadcast reserved for Leader). |
| **Button 1 — Long Hold (5s)**<br>*(1s–4s white charging meter)* | ⚪ Enters **Float ID Configuration Mode** (⚪ 3 white flashes, tap to cycle Floats 1–7, 🟢 4 green auto-save flashes on 4s timeout). | ⚪ Enters **Float ID Configuration Mode** (⚪ 3 white flashes, tap to cycle Floats 1–7, 🟢 4 green auto-save flashes on 4s timeout). |
| **Button 2 — Single Tap** (< 600ms) | 📸 Puts **ENTIRE FLEET** into **Castle Photo Mode** (100% steady, solid illumination with **full authentic graphic artwork background colors**). Tap again to resume parade. | 📸 Puts **LOCAL COSTUME** into **Castle Photo Mode** (solid steady glow with **full graphic background colors**). Tap again to resume parade. |
| **Button 2 — Double Tap** (< 400ms) | ✨ Toggles **3% Warm White Starlight Mode** (~2500K golden incandescent filament glow with pure diamond starlight sparkles) across **ENTIRE FLEET** (broadcasts `0x48`/`0x49`). Tap or double-tap again resumes parade show. | ✨ Toggles **3% Warm White Starlight Mode** **LOCALLY** on this costume. |
| **Button 2 — Long Hold (3s)**<br>*(1s–2s soft blue meter)* | 🌙 Puts **ENTIRE FLEET** into **Corral Standby / Sleep Mode** (broadcasts `0x50` standby packet). Stays locked in Standby even if held >3s—requiring an explicit click to enter Photo Mode. | 🌙 Puts **LOCAL COSTUME** into **Corral Standby / Sleep Mode**. Stays locked in Standby even if held >3s—waiting for physical release so it never accidentally enters Photo Mode. |

> 💡 **BOOT Button Fallback:** The onboard **BOOT button (GPIO 0)** remains active in software in parallel with Button 1, allowing bare boards to be tested on the bench without external switches wired up!

### 📸 Castle Photo Mode (Full Multi-Color Artwork Background Illumination for High-Shutter Night Photography)
High-speed camera sensors at night struggle with moving LED animation frames or high-frequency PWM dimming, often capturing dark bands or uneven brightness in race photos. **Castle Photo Mode** locks all 200 LEDs (100 front + 100 back duplicated) into a 100% solid, steady, DC-like glow displaying the **full, authentic multi-color background artwork** of that runner's float (e.g. Pete's Dragon with emerald scales, magenta spine, and warm orange fire breath; Casey Jr. with red engine, yellow trim, and cyan steam pulses) rather than a single monochromatic color. When the family gathers in front of Cinderella Castle or Spaceship Earth, a single tap of Button 2 on Float 1 lights up the entire fleet in glorious, photogenic unison.

### 🎛️ Interactive Float ID Selector (Hold Button 1 for 5 Seconds with Progressive Charging Meter)
Any board can be reassigned to any of the 7 floats in the corral without touching code or opening a laptop:
1. **Hold Button 1 (GPIO 4 or BOOT GPIO 0):**
   - **0s – 1s:** Normal baseline operation.
   - **1s – 4s (Progressive Charging Meter):** Crisp white LEDs illuminate one-by-one at each second milestone (1s: 1 LED, 2s: 2 LEDs, 3s: 3 LEDs, 4s: 4 LEDs). If you let go at any point during this charging window, the hold is aborted and your shirt returns to normal baseline immediately without launching the show.
   - **5s (Threshold Reached):** The LEDs flash **white 3 times** to enter Float ID Config Mode.
2. **Visual Feedback:** The first `N` LEDs on the strip light up in that float's signature color (1=Red, 2=Gold/Amber, 3=Teal, 4=Pink, 5=Crimson/Gold, 6=Green, 7=Patriotic Blue). The onboard blue LED blinks `N` times in sequence.
3. **Tap to Cycle:** Each short tap cycles `1 ➔ 2 ➔ 3 ➔ 4 ➔ 5 ➔ 6 ➔ 7 ➔ 1`.
4. **Auto-Save:** Leave untouched for 4 seconds. The LEDs flash **green 4 times** and the Float ID is permanently saved to ESP32 NVS flash (`Preferences.h`). Floats 1 and 7 act as Leaders; Floats 2–6 act as Followers.

#### The 7-Runner Fleet Lineup:
| Float # | Float Name | Character Tag | Signature Color | Role |
|:---:|---|---|---|:---:|
| **01** | **The Train** | CASEY JR. | 🔴 Red | **👑 PRIMARY LEADER** (Pulls the Drum & Broadcasts timing clock) |
| **02** | **The Title Drum** | THE DRUM | 🟡 Gold / Amber | Follower |
| **03** | **The Turtle** | SPINNING TURTLE | 🟢 Teal / Green | Follower |
| **04** | **The Snail** | SPINNING SNAIL | 🌸 Pink | Follower |
| **05** | **The Pirate Ship** | PIRATE | 🔴 Crimson / Gold | Follower |
| **06** | **Pete's Dragon** | ELLIOTT | 🟢 Green | Follower |
| **07** | **To Honor America** | FLAG & EAGLE | 🔴⚪🔵 Patriotic Blue | **🦅 CO-LEADER / REAR MARSHAL** (Full show & standby authority) |

### 🎵 Design Decision: Soundtrack & Audio Playback Omission
Soundtrack audio playback (e.g. Baroque Hoedown music synchronized via speakers) was evaluated and intentionally omitted based on runDisney 10K race logistics:
- **Crowded Corrals:** Runners pack closely in starting corrals; loud costume speakers would annoy surrounding participants.
- **Race Entertainment:** The event already features high-volume DJ stages in the pre-race staging area, live bands along the course, and park audio loops throughout Epcot's World Showcase.
- **Quiet Zones:** The Disney Boardwalk resort area is an enforced race quiet zone where personal music playback is discouraged.
- **Visual Focus:** Eliminating speakers saves significant battery power and weight, directing 100% of spectator attention toward the dazzling wireless synchronized LED choreography across all 7 shirts.

### 🚀 Zero-Install Web Serial Fleet Flasher Suite (Floats 1–7)
You can flash any runner's ESP32 directly from Google Chrome or Microsoft Edge with zero software installation:
- **Dedicated Float Lineup Cards (1–7):** Select any character float (🚂 *Float 1: The Train*, 🥁 *Float 2: Title Drum*, 🐢 *Float 3: The Turtle*, 🐌 *Float 4: The Snail*, 🏴‍☠️ *Float 5: The Pirate Ship*, 🐉 *Float 6: Pete's Dragon*, 🦅 *Float 7: To Honor America*, or *Generic Auto*).
- **Automatic Role Baking:** Flashing a dedicated float ROM permanently bakes that float's ID and role (👑 Master Leader vs 📡 Fleet Follower) into the ESP32's NVS flash memory on first boot.
- **Fleet Tab Flasher Link:** Click **"⚡ Go to Flasher ➔"** in the Fleet Show Creator toolbar to smoothly jump straight to the Deploy Tab's unified flashing station for the active float.
- **Deploy & Hardware Tab Unified Flashing Station:** The Deploy tab flasher features an active float banner, 7 quick-switch buttons, and a dynamic action button (**"⚡ Flash Float X: [Float Name] to ESP32 (USB)"**) adhering strictly to the WYSIWYG ("What You See Is What You Flash") paradigm.

---

## 16. 3D-Printable Flexible Wearable TPU Panels (Snapmaker U1 / 95A TPU)

For runners who want an ultra-clean, rugged armor shell holding their 100 addressable fairy light pixels ("seed/pebble" LEDs on black 3-strand enameled wire), the project includes an automated parametric 3D panel pipeline:

```
Transparent Asset + Simulator Preset
      │
      ▼
scripts/generate_3d_panel.py
      ├── 3d_panels/petes_dragon_tpu_panel.scad   (Parametric OpenSCAD Source)
      ├── 3d_panels/tpu_panel_preview.html        (Interactive 3D WebGL Inspector)
      └── 3d_panels/petes_dragon_specs.json       (Mechanical Coordinates & Sizing)
```

### 🎨 5-Color Multi-Material 3D Printing System (Bambu Lab AMS / Snapmaker Dual):
Instead of attaching a Cricut cut vinyl graphic on top of the printed plate, the front surface of the TPU armor plate directly features the multi-color character artwork via 5-material FDM 3D printing:
- **Organic Silhouette Boundary Fitting:** The outer 4mm perimeter rim and 2mm tray floor of the black structural chassis trace the organic contour of the character artwork (e.g. Pete's Dragon silhouette with spinal crest, head, snout, wings, and tail), rather than a generic rectangular block. Sizing controls on the Layout tab (Medium = 8.0" / 203.2mm) calibrate the physical dragon chassis width to exactly 8 inches.
- **Black Linework Preserved:** Each color inlay keeps its interior holes, so the dragon's black outlines (eye rings, body contours, spots) are formed by the black chassis showing through.
- **LED Numbers Option:** In the 3D Preview Modal, the `[ 🔢 Numbers On | 🚫 No Numbers ]` pill chooses whether LED numbers (1–N) are debossed into the underside; changing it regenerates the STL.
- **Zero-Overlap Jigsaw Inlay Architecture:** The structural black chassis features 0.8mm deep front pockets (4 solid layers @ 0.2mm layer height) precisely receiving the accent color inlays for rich, 100% opaque saturation (especially for light pigments like yellow) with zero dark chassis bleed-through.
- **Dynamic Float-Specific Multi-Material Color Inlays (Bambu Lab AMS 5 Slots):**
  Instead of hardcoding a single float's color palette, the multi-material compilation and 3D preview engine dynamically adapts to each float's character art, storing its color mapping directly in float JSON presets (`stlColors`):
  - **Pete's Dragon Palette:**
    1. **Slot 1 (Chassis Black `#11161d`):** 9.0mm overall plate with 7.0mm perimeter rim, 2.0mm tray floor, LED retention collars, wiring basin, and mounting eyelets.
    2. **Slot 2 (Neon Green `#00e676`):** Dragon body, neck, and scales.
    3. **Slot 3 (Magenta `#ec4899`):** Wings and spinal crest.
    4. **Slot 4 (Sunny Yellow `#facc15`):** Belly scales and facial accents.
    5. **Slot 5 (Bright White `#ffffff`):** Eyes, teeth, and highlights.
  - **The Spinning Turtle Palette (Production 5-Color Multi-Material Edition):**
    1. **Slot 1 (Chassis Black `#11161d`):** Chassis tray, 7.0mm perimeter rim (9.0mm total thickness), 16 mounting tabs, LED collars, and all crisp cartoon linework/outlines (including 3px glasses perimeter outline).
    2. **Slot 2 (Shell Plates & Feet `#21652e`):** Turtle hexagonal shell plates and walking feet/pads.
    3. **Slot 3 (Shell Grid, Glasses & Pupil `#294062`):** Structural shell grid/ribs, circular eyeglass frames, nasal bridge, temple arm, and eye pupil.
    4. **Slot 4 (Body, Head & Shirt `#eccb2e`):** Turtle head, neck, and unified full front dress shirt (clean, fully tucked front torso).
    5. **Slot 5 (Tie & Lips `#d81d17`):** Classic Disney red necktie and cheerful lips.
  - **The Lightning Bug Palette (Photoshop 5 Master Edition):**
    1. **Slot 1 (Chassis Black `#11161d`):** Chassis tray, 7.0mm perimeter rim, and unified ~5.6–6.0 px cartoon linework (authentic user-refined Photoshop 5 master linework with hand-crafted cheek dimple, delicate 2.5–3.5 px eyelashes, and bold 8.0 px outer chassis).
    2. **Slot 2 (Body, Head & Propeller `#facc15`):** Yellow body segments, head, tail lantern dome, and spinning beanie propeller blades.
    3. **Slot 3 (Belly & Head Accents `#22c55e`):** Vibrant green lower body segments and lower head contours.
    4. **Slot 4 (Wings & Hat Band `#2563eb`):** Classic electric blue wings with internal curl spirals and beanie hat ribbon.
    5. **Slot 5 (Beanie Cap & Tail Bands `#e61919`):** Bright red beanie cap dome (extending past eyelash 1 to touch the head) and re-proportioned accordion tail segments (thinner black segment with expanded red folds). Note: Clarified from parade video references that the 3 wires above the eye are the float's iconic wireframe eyelashes rather than antennae, keeping the forehead and beanie layout authentic without extraneous head appendages.
  - **The Spinning Snail Palette (Simplified 3D Print Edition):**
    1. **Slot 1 (Chassis Black `#11161d`):** Chassis tray, 7.0mm perimeter rim (9.0mm total thickness), 16 mounting tabs, LED collars, and neck contour linework.
    2. **Slot 2 (Body, Face & Lips `#ec4899`):** Uniform vibrant pink for the head, face, lips, antennae, and waving foot.
    3. **Slot 3 (Shell Body `#10b981`):** Uniform emerald green for the large shell disc background.
    4. **Slot 4 (Radial Lines `#2563eb`):** Uniform electric blue for all radial spokes radiating from the central whorl.
    5. **Slot 5 (Shell Edge & Spiral `#facc15`):** Uniform parade gold for the continuous outer shell rim and central spiral core.
- **Stale-STL Cache Protection & Dynamic Preview:**
  - Before exporting fresh multi-material inlays, the compiler automatically purges any previous float's color STLs so that previous assets never contaminate another float's 3D preview or Bambu Studio project.
  - The 3D Preview Modal (`#tpuPreviewModal`) dynamically queries the active float's inlays, rendering the correct multi-material STL meshes, floating AMS slot legend badges, and individual STL download dropdown options for that specific float.
- **Clean Optical Window Pass-Throughs:** Open $3\times 3\text{ mm}$ square or $\varnothing 3\text{ mm}$ round optical windows are cut completely through both the black chassis and color inlays, ensuring raw LED light beams directly forward without filament absorption.
- **Export Formats & Bambu Studio Workflow:**
  - **Dynamic Timestamped & Float-Named Downloads:** All 3D panel exports automatically include the float name, variant (`front` or `back`), and timestamp in the filename (`<floatname>_<variant>_<YYYY-MM-DD_HH-mm>_<type>.<ext>`):
    - Multi-Color Bundle ZIP: `title_drum_front_2026-10-08_13-45_multicolor_bundle.zip`
    - Bambu Studio Project (.3MF): `title_drum_front_2026-10-08_13-45_multicolor.3mf`
    - Rear Lid STL: `title_drum_front_2026-10-08_13-45_lid.stl`
    - Individual Inlay STLs: `title_drum_front_2026-10-08_13-45_gold.stl`
    - Monolithic Black STL: `title_drum_front_2026-10-08_13-45_monolithic.stl`
  - **Bambu Studio Multi-Part Import:** Drag and drop all STLs from the bundle or open the pre-assembled `.3mf` directly. Assign filaments 1–5 to each part in the project tree.
  - **Single Monolithic STL Option:** For single-color prints or Cricut vinyl overlays, the exporter allows switching to single monolithic STL export mode.
- **Interactive 3D WebGL Multi-Material Preview:** The 3D Preview Modal (`#tpuPreviewModal`) includes a `[ 🎨 5-Color Split | ⚪ Single Black ]` toggle, a dynamic 5-color AMS legend badge with aperture counts, and direct download buttons for 5-Color ZIP and Bambu 3MF.

#### 🦺 Wearable Architecture & Specs (Open-Chassis 10.0mm Armor Tray with 8.0mm Perimeter Wall):
1. **Open-Chassis Tray Structure (+1mm Wire Room Clearance):**
   - **Filament:** 95A Flexible TPU or Rigid PLA (e.g., Polymaker PolyFlex, Bambu PLA Basic).
   - **Dimensions:** $172.3\text{ mm W} \times 152.5\text{ mm H} \times 10.0\text{ mm}$ overall envelope (chassis tray body with perimeter tabs extending outwardly; sized cleanly within Snapmaker U1 $270 \times 270\text{ mm}$ and Bambu Lab $256 \times 256\text{ mm}$ print beds).
   - **Base Plate & Floor Recesses:** Solid continuous $2.0\text{ mm}$ thick base plate facing the runner's shirt ($Z = 0$ to $2.0\text{ mm}$), with localized **$1.0\text{ mm}$ floor recesses** directly beneath each LED pocket cavity. The front shirt-facing surface remains 100% flat and flush while the floor inside each LED socket is thinned to $1.0\text{ mm}$.
   - **Perimeter Rim Wall:** **$8.0\text{ mm}$ tall outer rim** ($Z = 2.0$ to $10.0\text{ mm}$, $2.5\text{ mm}$ wall width) surrounding the entire plate, providing an overall plate thickness of **$10.0\text{ mm}$** (giving an extra $+1.0\text{ mm}$ of vertical wire room cavity under the 2.0mm rear lid).
   - **Spacious 8.0mm Open Wire Basin:** The entire space outside the LED collars acts as a spacious $8.0\text{ mm}$ deep open basin where 3-conductor flat ribbon wire can route, loop, and fold freely with zero binding, zero restrictive trenches, and ample volume for wire slack and cushioning.
   - **Weight:** Net volume is $\approx 62\text{ cm}^3$, weighing approximately **$\approx 68–74\text{ grams}$** depending on filament type.
2. **100 Non-Overlapping Sockets ($10\text{ mm} \times 5\text{ mm} \times 3\text{ mm}$) with 50% Thicker 1.8mm Walls & Lateral Clip Clearance:**
   - **Inner Cavity & Z Coordinates:** $10.0\text{ mm} \times 5.0\text{ mm}$ oval socket with $3.0\text{ mm}$ tall walls rising from the recessed floor ($Z = 1.0$ to $4.0\text{ mm}$).
   - **Reinforced 1.8mm Collar Walls (50% Thicker):** Sockets feature heavy-duty **$1.8\text{ mm}$ thick walls** (increased 50% from 1.2mm) expanding outer collar footprint to **$13.6\text{ mm} \times 8.6\text{ mm}$** to completely eliminate wall cracking under race-day running vibration. Top retention lip extends 0.70mm past the new wall face ($15.0\text{ mm} \times 10.0\text{ mm}$ outer lip footprint).
   - **3.0mm Lateral Clip Clearance:** Guaranteed **$3.0\text{ mm}$ clear buffer** on both lateral flanks of each collar ($14.6\text{ mm}$ center-to-center minimum clearance), ensuring retention clips slide over from the side without colliding with adjacent collars or wire bundles.
   - **Selectable Alignment (Horizontal vs Tangent to Wire):**
     - **Horizontal (Default):** All LED collars align horizontally ($0^\circ$ rotation) for a clean, uniform grid look.
     - **Tangent to Wire:** Collars dynamically rotate to align tangent to the continuous incoming and outgoing wire path, minimizing sharp ribbon twists along curved character contours. Fully reflected in 2D canvas, 3D WebGL preview, and exported 3D STLs.
   - **Zero Collar Overlap (PBD Relaxation Solver):** Positions are nudged by minimal displacement so that every collar maintains $\ge 14.6\text{ mm}$ center clearance ($3.0\text{ mm}$ lateral clip clearance). Zero overlapping or merged sockets!
   - **6.0mm Pocket Headroom:** With the rim wall rising to $10.0\text{ mm}$, there is **exactly $6.0\text{ mm}$ of recessed space** above the tops of the pocket walls ($Z = 4.0\text{ mm}$ vs $10.0\text{ mm}$ rim), keeping bulbs and wires deeply sheltered inside the perimeter chassis.
   - **Wire Pass-Through Notches:** $4.0\text{ mm}$ wide notches on both ends extending down to the $1.0\text{ mm}$ floor, allowing ribbon wire to enter and exit horizontally without resistance.
    - **Heavy-Duty Strain Relief Bridges with Gussets & 2x Higher Tunnel (Entrance & Lateral Exit Portals):**
      - **Dual Parting-Line Drop-In Slots:** Symmetrical $5.5\text{ mm}$ wide $\times 3.5\text{ mm}$ tall open-top U-notches cut directly into the rim wall at the bottom entrance and lower-right lateral exit where it meets the lid parting line ($Z = 0.0$ to $3.5\text{ mm}$ in exported space). Enables both the incoming bottom strand and outgoing lateral back-strand harnesses to lay straight in from above without threading through closed tunnels.
      - **Reinforced Zip-Tie Strain Relief Bridges:** Completely eliminates holes piercing the front shirt-facing graphic floor. Both entrance and lateral exit portals feature dedicated internal zip-tie bridges with **2x thicker walls ($2.0\text{ mm}$)**, a bridge height of **$4.5\text{ mm}$**, and an under-tunnel **2x higher ($2.8\text{ mm}$ tall $\times 3.2\text{ mm}$ wide)** so miniature zip-tie heads pass through effortlessly. Reinforced with **triangular side gusset buttresses** sloping into the floor beneath the wire paths for maximum mechanical pull-out strength.
      - **Matching Symmetrical Rear Lid Cutouts:** The 2.0mm rear protective lid features matching arch cutouts at both entrance and lateral exit positions so neither wire bundle is pinched upon closure.

3. **Selectable Optical Apertures (Default: Ø 3.4mm Round) & Real-Time 3D Carry-Over:**
   - **🔘 Ø 3.4mm Round (Default):** Recommended default aperture for maximum light transmission and wide-angle visibility through the front shirt graphic.
   - **⚪ Ø 3.0mm Round:** Standard circular optical aperture for pinpoint theatrical starlight.
   - **🔲 3×3mm Square:** Classic square aperture matching traditional LED chip dies.
   - **Real-Time 3D Modal Carry-Over:** Selecting any aperture window shape in either the Layout Tab or within the 3D Preview Modal immediately updates the 2D canvas, shows the compilation loading spinner, and automatically re-compiles both Front and Back STLs so the 3D WebGL preview and downloaded files 100% match the chosen aperture geometry.

4. **2.5mm Wire Entrance/Exit Clearance & Zero Collar Overlap Enforcement:**
   - **Clearance-Aware Farthest Point Sampling (FPS):** Initial LED placement (`scatterLedsOnGraphic`), remaining LED rearrangement (`rearrangeRemainingLedsOnGraphic`), and firework sampling (`sampleRemainingGraphicLeds`) use clearance-aware candidate filtering. Candidates are evaluated with a $+1.0\text{mm} \to +0.3\text{mm}$ safety buffer against existing placed points, fixed group anchors, and strain relief bridges before selection, eliminating 95%+ of initial collisions before relaxation even starts.
   - **Orientation-Aware 5.0mm Perimeter Wall Pre-Filtering:** Pre-filtering validates candidates against the active well orientation (`params.tpuWellOrientation`), strictly enforcing $\ge 5.0\text{ mm}$ perimeter rim clearance across all 11 housing feature points without artificially restricting non-coincident perpendicular axes, preserving full packing territory throughout narrow character extremities (e.g. Pete's Dragon wings, snout, horns, and feet).
   - **Fast-Path Geometric Boundary Evaluation:** Center point checks verify depth inside the contoured panel ($d \ge \text{wallClr} + 9.35\text{ mm}$), allowing interior pixels to bypass redundant segment-to-segment tests for a 10× speedup in UI responsiveness during real-time redistribution.
   - **Symmetric Wire Opening & Collar Clearance Engine (`simulator/led_clearance.js`):**
     - Symmetrically evaluates dual wire openings ($\pm \vec{u}$) for both LEDs in physical millimetres:
       $$\text{Opening}_A \leftrightarrow \text{Collar}_B \quad \text{AND} \quad \text{Opening}_B \leftrightarrow \text{Collar}_A \quad (d < 4.3\text{mm} + \text{margin})$$
     - Evaluates spine-to-spine collar collisions ($d_{\text{spine}} < 8.65\text{mm} + \text{margin}$) and enforces $10.0\text{mm}$ strain relief keep-out buffers.
   - **Multi-Pass Relaxation & Concentric Free-Spot Search (`resolveLedClearance`):**
     - Runs high-iteration spring physics ($160$ iterations) with directional notch repulsion forces.
     - Silhouette snapping (`snapToArtwork`) prevents LEDs from drifting off the valid artwork boundary.
     - For any stubborn LED that cannot be cleared by physics alone, concentric ring nearest-spot search (`searchFreeSpot`) locates the closest valid on-artwork pixel producing zero warnings for both itself and all neighbors, automatically matching local artwork vibrancy color.
   - **Live Red Visual Warning & Highlighting:**
     - When an adjacent collar encroaches into another collar's $2.5\text{ mm}$ wire entrance corridor or physically collides with its body, the collar outline turns **Vibrant Red (`#ff3366`)** with a thicker 2.2px border.
     - Blocked wire openings display red shaded rectangular corridor indicators (`rgba(255, 51, 102, 0.35)`).
     - Dragged LEDs display a floating warning badge indicating the specific issue (`⚠️ Wire Entrance Blocked` or `⚠️ Collision`).

5. **Heavy-Duty Monolithic Strain Relief Bridges (Entrance & Lateral Exit Clearances):**
   - **Guaranteed Entrance & Exit Terminal LED Alignment:**
     - **LED #1 (Start):** The initial LED is seeded and routed directly adjacent to the **Bottom Entrance Strain Relief Bridge** on the foot contour.
     - **LED #100 / #N (End):** The final LED is guaranteed to terminate directly adjacent to the **Lateral Exit Strain Relief Bridge** on the right flank flank contour, ensuring a short, clean run directly through the exit conduit to the back panel.
     - **Pinned 2-Opt Routing:** The wiring path optimizer pins both the entrance and exit nodes, restricting 2-Opt segment uncrossing to internal edges so the terminal LED is never displaced from the exit.
   - **2.0mm Collar Side Bridge Keep-Out Buffer:** The first, last, and intermediate LEDs are strictly maintained at $\ge 2.0\text{ mm}$ physical clearance distance from both the bottom entrance (.0\text{ mm} \times 7.2\text{ mm}$) and lateral exit (.2\text{ mm} \times 8.0\text{ mm}$) strain relief bridge structures, measuring from the outer LED collar sides, wire entrance openings ($\pm 6.8\text{ mm}$), and wire corridors ($\pm 9.3\text{ mm}$) rather than just the center die.
   - **Clean Monolithic Arch Construction:** Both entrance and lateral exit bridges are engineered as clean monolithic arch boxes ($8.0\text{ mm} \times 7.2\text{ mm} \times 4.5\text{ mm}$) featuring an unobstructed $3.2\text{ mm} \times 2.8\text{ mm}$ under-tunnel for miniature zip-tie heads, a contoured $4.5\text{ mm}$ top saddle cradle, and zero misplaced interior gusset geometry under the bridge.

6. **Selectable Debossed LED Numbers (`[ 🔢 Numbers | 🚫 No Num ]`):**
   - **No Numbers (Default):** Generates a completely smooth, clean internal floor cavity with zero debossed number geometry for faster slicing and pristine pocket surfaces.
   - **Numbers On:** Debosses `1` through `N` at the absolute minimum readable size for a $0.4\text{ mm}$ nozzle (**$1.8\text{ mm}$ cap height, $0.5\text{ mm}$ deboss depth** cleanly into the interior tray floor at $Z = 1.6\text{ mm}$ to $2.2\text{ mm}$) with natural left-to-right underside reading for physical bench wiring.
   - **Instant Recompilation & State Persistence:** Toggling the button in the 3D Preview Modal updates the layout signature, preserves the choice in `localStorage`, and immediately regenerates the STL meshes with real-time feedback.

5. **Float-Agnostic 5-Color Multi-Material Inlays & Bambu Lab Export:**
   - **Dynamic Color Segmentation:** The compiler automatically analyzes the active artwork and segments it into the float's specified color components (e.g. Pete's Dragon: Black, Green, Magenta, Yellow, White; The Spinning Turtle: Black, Green, Blue, Yellow, Red).
   - **Multi-Part STL & 3MF Bundles:** Direct export options for Bambu Studio (`.3mf`), split-color STL ZIP bundles (`.zip`), and unified single-color STL files.

6. **Selectable Plate Sizes & LED Counts on Layout Tab:**
   - **Plate Size Presets:**
      - 📏 **Small:** $\approx 6.5\text{ inches}$ ($165\text{ mm}$) wide.
      - 📏 **Medium:** $\approx 8.0\text{ inches}$ ($203.2\text{ mm}$) wide (default Pete's Dragon format).
      - 📏 **Large:** $\le 245.0\text{ mm}$ ($\approx 9.65\text{ inches}$) max dimension (strictly capped to fit within standard $256 \times 256\text{ mm}$ build plates with tab margins).
   - **LED Count Presets:** Select between **50 LEDs**, **75 LEDs**, or **100 LEDs** distributed across the graphic with automatic PBD collision clearance and wire routing.

7. **Outside Perimeter Mounting Eyelets with 45° Tear-Out Gussets & Safe Perimeter Boundary Guard:**
   - 16 streamlined mounting ears placed strictly on the **OUTSIDE** of the perimeter rim wall.
   - **Smooth Circular Geometry:** Each eyelet is a concentric circular cylinder of outer diameter $6.7\text{ mm}$ (outer radius $3.35\text{ mm}$, wall thickness $2.0\text{ mm}$) with a $\varnothing 2.7\text{ mm}$ clearance through-hole, completely eliminating sharp points or knife edges.
   - **Back-Flush Orientation:** Base sits at $Z = 0.0\text{ mm}$, completely flush with the back perimeter rim touching the runner's shirt ($Z = 0.0\text{ mm}$).
   - **Dual 45° Triangular Reinforcement Gussets with Deep Wall Anchors:** Each tab is reinforced by dual $1.2\text{ mm}$ thick triangular gussets rising $3.0\text{ mm}$ up the vertical outer rim wall ($Z = 2.0$ to $5.0\text{ mm}$). Gussets feature deep $4.5\text{ mm}$ wall anchors embedded into the solid rim wall (with automated inner basin trimming), guaranteeing 100% solid contact with zero air gaps even on sharply curved or concave perimeter contours (such as the dragon's feet). This provides massive peel and tear-out resistance under tension while leaving the center $\varnothing 2.7\text{ mm}$ pin hole 100% unobstructed.
   - **Safe Collar Perimeter Keep-Out Clamping:** Automated boundary guard enforces that all LED node retention wells stay safely within `smoothed_plate_2d.buffer(-(RIM_WALL_THICK + COLLAR_OUTER_W / 2.0))` ($6.8\text{ mm}$ inward keep-out). Any LED positioned close to the edge is automatically projected into the interior tray basin, preventing LED collars from ever hanging outside the rim into thin air or printing as disconnected perimeter fragments.
   - **Puncture-Free Front Face:** The main artwork front plate remains 100% smooth and continuous.

8. **2.0mm Protective Rear Cover Plate (Lid) with Stepped Alignment Ridge & 14-Point M2 Extremity Screws:**
    - **Full Mechanical Back Enclosure:** Complete 2.0mm thick protective rear cover plate (`tpu_panel_front_lid.stl` and `tpu_panel_back_lid.stl`) shielding internal wiring, LED nodes, and runner shirts from friction and sweat during the 10K.
    - **Matching Silhouette & 16 Eyelets:** Mirrors the exact organic outer perimeter profile of the front plate, including all 16 external circular mounting eyelets perfectly aligned so safety pins or zip-ties pass through both lid and tray simultaneously.
    - **1.2mm Stepped Inner Alignment Ridge:** Continuous internal downward locator lip stepping $1.5\text{ mm}$ inward along the perimeter wall, protruding $1.2\text{ mm}$ downwards ($Z = 2.0$ to $3.2\text{ mm}$) with $0.25\text{ mm}$ per-side clearance tolerance to nest snugly into the open $8.0\text{ mm}$ tray rim. Features normal-aligned relief cutouts at the entrance and exit wire portals so battery leads are never pinched.
    - **14-Point M2 Screw Fastening Architecture (Extremity Clamping):**
      - **Extremity Anchors:** Specifically places solid $\varnothing 5.0\text{ mm}$ cylindrical screw bosses along the inner rim wall at the 7 furthest geometric extremities:
        1. Top-right ear tip
        2. Chin / neck concave nook
        3. Top-left ear crest
        4. Far-left tail tip
        5. Bottom-left foot / heel corner
        6. Far-right jaw / snout corner
        7. Lower-right flank (straight vertical wall above tab)
      - **Perimeter Distribution (Zero Center Screws):** Additional screw bosses are spaced evenly along the outer rim wall (total 14 perimeter screws, $\ge 24\text{ mm}$ spacing), providing uniform clamping pressure across the entire perimeter with strictly zero screws in the center.
      - **Main Tray Basin Boss Pillars:** Solid cylindrical screw bosses rising from floor ($Z = 2.0\text{ mm}$) to rim top ($Z = 10.0\text{ mm}$) fused seamlessly into the interior $2.5\text{ mm}$ perimeter rim wall, featuring pre-formed $1.6\text{ mm}$ diameter $\times 5.5\text{ mm}$ deep pilot holes for self-tapping M2 screws.
      - **Rear Lid Flush Boss Landings & Alignment Ridge Clearance:** The inner face of the lid ($Z = 2.0\text{ mm}$) provides completely flat, flush landings for all 14 chassis boss pillars. The downward alignment ridge is cleanly relieved with 0.3mm radial clearance ($R = 2.8\text{ mm}$, $\varnothing 5.6\text{ mm}$) around every screw boss. The outer (shirt-facing) surface features $\varnothing 3.8\text{ mm} \times 0.8\text{ mm}$ flush counterbores with $\varnothing 2.0\text{ mm}$ clearance through-holes so standard M2 screw heads sit completely below the surface, eliminating shirt snagging.
    - **Bambu AMS Bundle Inclusion:** The rear lid STL is automatically compiled and bundled into `tpu_panel_{variant}_multicolor_bundle.zip` alongside the black chassis and color inlays.

9. **Simplified 3D STL Model Viewer with Graphic Cutouts (`tpu_panel_preview.html`):**
   - **Direct STL Mesh Loading & Non-Mirrored Alignment:** Loads the exact binary `petes_dragon_tpu_panel.stl` mesh directly via Three.js `STLLoader`, oriented with the front face ($Z = 6.0\text{ mm}$) pointing toward the camera (+Z) and underside pockets ($Z = 0.0\text{ mm}$) facing the runner's shirt (-Z). This ensures the dragon head faces forward to the right identically in both ViewSTL and the WebGL inspector without any mirror reversal.
   - **Graphic with Square/Round Window Cutouts:** Projects the active float graphic directly over the front of the STL panel with real square ($3\times 3\text{ mm}$) or circular ($\varnothing 3\text{ mm}$) transparent cutouts punched out where each LED window is located, keeping the apertures completely unobstructed.
   - **LED State Simulation:** Features an interactive LED simulation bar allowing runners to toggle between **LEDs Off**, **Static On** (authentic float colors), and **Animated Parade** (60 FPS shimmer and wave chase).
   - **Minimal Floating HUD:** Replaced complex multi-layer sidebar menus with a clean floating control bar providing quick camera angles (Front, Underside/Pockets, 3D Angle) and opacity sliders for the graphic and armor plate.

10. **Deploy Tab Integration (`tabHardware`) & Dual Front & Back STL Compilation:**
   - **Dual Armor Panel System (Front & Back):** In accordance with the 200-LED costume architecture (100 front chest pixels + 100 back pixels duplicated in real time), the compiler creates two tailored armor plates:
     - **🎽 Front Chest Plate ($185\text{ mm}$ base width, $\sim 154\text{ mm}$ height):** Sized to fit comfortably on the chest above race bib #1952 with full collar and neck mobility.
     - **🎒 Back Torso Plate ($240\text{ mm}$ max dimension, $\sim 200\text{ mm}$ height):** With no race bib constraint, the back panel scales up by $\approx 1.30\times$ to maximize the running shirt back. The LED socket positions scale proportionally with the larger silhouette, maintaining the exact 1:1 firmware LED mapping while expanding wire spacing.
   - **Print Bed Safety Clearances:**
     - **Snapmaker U1 ($270 \times 270\text{ mm}$):** Leaves $\approx 50\text{ mm}$ ($2.0\text{ in}$) margin on the Front Plate and $\approx 15\text{ mm}$ ($0.6\text{ in}$) on the Back Plate.
     - **Bambu Lab ($250 \times 250\text{ mm}$ safe printable area):** Leaves $\approx 42\text{ mm}$ margin on the Front Plate and $\approx 5\text{ mm}$ safe skirt margin on the Back Plate.
   - **Interactive Front / Back 3D Preview Modal (#tpuPreviewModal):**
     - **Compact 2-Row Workspace Architecture:** Features a sleek dark header (~38px) with dynamic float mascot icons, concise title, and quick window actions, paired with a dedicated full-width options toolbar (~34px) grouping all 7 hardware toggles ([ 🎽 Front | 🎒 Back ], [ 📦 Tray Basin | 🛡️ Rear Lid (2mm) ], [ 🔲 Square | ⚪ Round ], [ 🔢 # | 🚫 No # ], [ 🔘 Nubs & Roofs | 🚫 No Nubs ], [ 🗜️ Grooves | 🧱 Solid Walls ], and [ 🎨 5-Color Split | ⚪ Single Black ]). Reclaims over 225px of vertical screen height for 3D model orbiting and inspection.
     - Switching between Tray and Lid immediately swaps the active STL mesh, displays corresponding dimensions and weight readout badges (~68g Tray vs ~44g Lid), updates technical material shading, and adjusts LED visualization.
   - **Artwork Boundary Containment Clamping:** The Position-Based Dynamics (PBD) solver features strict silhouette boundary containment (`safe_art_boundary = dragon_poly.buffer(-2.0)`). While resolving socket collision gaps ($\ge 7.9\text{ mm}$ pitch), it actively clamps all LED coordinates to remain strictly inside the artwork silhouette. This guarantees all LEDs sit inside the artwork graphic on both Front and Back panels, completely preventing sockets from bleeding out into empty air.
   - **1-Click Dual Compilation:** Clicking **`⚙️ Recompile STLs (Both Front & Back)`** runs the Python Manifold3D compiler and generates both watertight binary STLs in under 9 seconds total.
   - **Always Matches the Canvas (Stale-STL Guard):** Every compile stamps a *layout signature* (active graphic + artwork + chest bounds + window shape + LED number toggle + size + all LED positions) into `tpu_panel_specs.json`. When you click **Preview 3D TPU Armor Panel**, the simulator compares that stamp to the live canvas — if you've switched floats (e.g., Pete's Dragon → The Spinning Turtle), uploaded new artwork, or moved LEDs, it shows *"Active graphic changed — compiling fresh Front & Back STLs…"* and rebuilds both plates automatically before displaying them.
   - **Rock-Solid 3D Orbiting (Zero Z-Fighting):** The 3D WebGL renderer employs hardware `logarithmicDepthBuffer`, an optimized $1.0\text{ mm}$ near clip plane, explicit layer `renderOrder` (Plate: 0, Artwork: 2, LEDs: 3), GPU `polygonOffset` depth biasing, and a $0.35\text{ mm}$ physical surface elevation. Orbiting and tumbling the plate at any 3D angle maintains rock-solid, flicker-free graphics with zero clipping or disappearing textures.
   - **Interactive 3D Strain Relief Bridges & Wire Portal Alignment:** Both the 2D Layout View and 3D Preview Modal render the strain relief bridges with 100% spatial fidelity. In 3D, glowing bridge arch geometries, $10\text{ mm}$ keep-out rings, simulated silicone wire tubes entering the portals, and floating 3D billboard labels (`⚡ IN BRIDGE` and `⚡ EXIT BRIDGE`) clearly mark the physical zip-tie anchor points for LED 1 and LED 100.
   - **Wire Entrance Notch Clearance (Tab Nudging):** Outer fastener sewing eyelets automatically enforce a minimum $\ge 14.0\text{ mm}$ radial clearance from both the bottom entrance notch ($5.5\times 3.5\text{ mm}$) and lateral exit notch. Tabs in collision with portals are automatically shifted along the perimeter contour, ensuring the wire notches remain 100% clear and unobstructed.
   - **Optical Aperture Window Light Simulation:** Renders simulated LED lights directly centered inside the optical aperture windows (matching round Ø 3.4mm, round Ø 3.0mm, or 3x3mm square aperture profiles) with double-sided visibility (`side: THREE.DoubleSide`, `depthTest: false`). Avoids cluttering the underside cavity with extraneous square chips, ensuring pristine optical alignment where light projects through the aperture cutouts from both Front Face and Underside/Pockets views without obstruction.
   - **Shirt Geometry Aspect Ratio Alignment:** Solved the $1:1.25$ athletic jersey aspect ratio stretch formula inside `getEffectiveTpuPanelSpec()`, ensuring wide float silhouettes (Turtle, Dragon, Snail, Caterpillar) match seamlessly between 2D layout markers and the 3D STL plate.
   - **Unified Float & 3D File Naming Convention (`<float_name>_<size>_<leds>_<date>_<time>`):** All exported 3D files (.3mf, .zip, .stl), preset JSON files, Cricut cut SVGs, and placement guide sheets strictly follow the standardized pattern: `<float_name>_<size>_<leds>_<date>_<time>.<ext>` (e.g., `the_turtle_large_100led_2026-10-15_09-25.3mf`, `the_turtle_large_100led_2026-10-15_09-25.zip`, `the_turtle_large_100led_2026-10-15_09-25.json`). Omission of `_front_` and `_back_` descriptors guarantees clean file management while embedding full hardware size (`small`, `medium`, `large`), physical LED density (`100led`), and exact revision timestamp.
   - **Complete Download Suite:** Direct download buttons for ⬇️ Download STL, 🛡️ Rear Lid STL, 📦 Download Multicolor 3MF, 📦 Download Split Parts ZIP (including rear lid), and parametric OpenSCAD sources (.scad).
   - **Float 04 (The Spinning Snail) 5-Color Multi-Material Slicing (ssets/snail2.png):**
     - **Transparent Silhouette:** Fully transparent background with zero stray pixels or spectator silhouettes.
     - **Black Chassis & Divider Stripes (#11161d):** Monolithic 95A TPU tray base, 7.0mm outer rim, 100 LED wire collars, M2 screw bosses, and alternating separator bands between radial color spokes.
     - **Red Head, Neck & Foot Inlay (#ef4444):** 0.8mm front jigsaw inlay covering snail faceted head, friendly cheek, undulating neck, underbelly, and crawling foot.
     - **Gold Antennae, Spiral & Edge Inlay (#facc15):** 0.8mm front jigsaw inlay covering both curved antennae stalks, diamond eye, continuous outer shell rim, and central spiral whorl with center curl.
     - **Alternating Radial Shell Stripes:** 32 radial angular sectors repeating strictly in 4-phase sequence: Green (#10b981) -> Black (#11161d) -> Blue (#2563eb) -> Black (#11161d) -> Green... across both the inner wheel and outer hood.

11. **Layout Tab: Optical Window Visualization & Pocket Overlap Avoidance:**
   - **🖨️ Show TPU Windows Toggle:** Renders subtle $10\text{ mm} \times 5\text{ mm}$ (outer $12.4 \times 7.4\text{ mm}$) pocket socket boundaries with wire pass-through notches and crisp optical apertures with radiant light beaming through.
   - **Live Drag Repulsion:** When dragging any LED across the canvas, a collision solver ensures its $12.4 \times 7.4\text{ mm}$ collar stadium maintains $\ge 7.9\text{ mm}$ center-to-center distance from all other LEDs ($0.5\text{ mm}$ clear wall gap), preventing accidental collisions.
   - **Auto-Relaxation on Scatter & Fill:** Position-Based Dynamics (PBD) stadium separation is built into **Scatter** and **Fill Graphic with Remaining LEDs**, automatically nudging apart any overlapping collars to guarantee 100% collision-free layouts before STL compilation.

12. **💡 Optical Backlighting Test Panels (Pete's Dragon 200mm × 200mm Swatches across 4 Thicknesses):**
   - **Purpose & Optics Testing:** To evaluate filament translucency, light transmission, and diffusion under high-intensity rear LED backlighting, the generator pipeline (`scripts/generate_backlight_test_panels.py`) produces four flat multi-color test panels.
   - **Full Feature Stripping (Pure Flat Plate):** Completely removes all LED holes, channels, sidewalls, screw holes, eyelets, and zip-tie tunnels. The output is a clean, flat $200.0\text{ mm} \times 200.0\text{ mm}$ square plate.
   - **Aspect-Preserved Centered Artwork:** Pete's Dragon ($698 \times 633\text{ px}$, aspect $1.103$) is scaled to fit within a $180.0\text{ mm}$ square ($180.00\text{ mm W} \times 163.24\text{ mm H}$) and centered inside the $200\text{ mm}$ chassis at $(100.0, 100.0)\text{ mm}$ ($10.0\text{ mm}$ left/right borders, $18.38\text{ mm}$ top/bottom borders).
   - **100% Z-Thickness Colors:** All colored features (Green body, Magenta wings/crest, Yellow belly/horns, White eyes/teeth) extend completely through the full thickness from $Z = 0$ to $Z = T$. The surrounding black chassis plate and outlines are formed via Boolean subtraction ($\sum \text{Volume} = 40,000 \times T\text{ mm}^3$), guaranteeing zero gaps and zero overlaps.
   - **Four Thickness Models (`3d_panels/backlight_test/`):**
     - **1.00 mm** (`petes_dragon_backlight_test_1.00mm.3mf`): 5 layers @ 0.20mm (or 10 layers @ 0.10mm).
     - **0.80 mm** (`petes_dragon_backlight_test_0.80mm.3mf`): 4 layers @ 0.20mm (or 8 layers @ 0.10mm).
     - **0.60 mm** (`petes_dragon_backlight_test_0.60mm.3mf`): 3 layers @ 0.20mm (or 5 layers @ 0.12mm).
     - **0.48 mm** (`petes_dragon_backlight_test_0.48mm.3mf`): 3 layers @ 0.16mm (or 4 layers @ 0.12mm, or 6 layers @ 0.08mm).
   - **Deliverables & Slicer Files:**
     - Native multi-material `.3mf` files with pre-configured color slots for Bambu Studio, OrcaSlicer, and Snapmaker Luban.
     - Individual aligned `.stl` files (`chassis_black.stl`, `color_green.stl`, `color_magenta.stl`, `color_yellow.stl`, `color_white.stl`, `monolithic_panel.stl`).
     - Bundled ZIP files for each thickness, plus `petes_dragon_backlight_test_all_thicknesses.zip`.
     - Interactive 3D WebGL Backlight Simulator: `3d_panels/backlight_test_preview.html`.

13. **🔲 BTF 16×16 Matrix Plate with Stepped Standoff Frame, Internal Ledge & Translucent Light-Pipe Lenses:**
   - **Commercial Flexible FPCB Integration:** Precision-engineered $176.0\text{ mm} \times 176.0\text{ mm}$ square plate accepting standard BTF-LIGHTING WS2812B ECO 16×16 (256-pixel) flexible panels ($160.0\text{ mm} \times 160.0\text{ mm}$, $10.0\text{ mm}$ pitch).
   - **Stepped 3-Tier Rear Standoff Architecture:**
     - **Rear PCB Pocket ($Z = 0.0 \dots 2.0\text{ mm}$):** $2.0\text{ mm}$ deep recess measuring $160.4\text{ mm} \times 160.4\text{ mm}$ ($0.2\text{ mm}$ per-side clearance) for a snug friction fit holding the flexible FPCB.
     - **Internal Supporting Ledge ($Z = 2.0 \dots 3.0\text{ mm}$):** $1.0\text{ mm}$ thick step projecting inward by $2.0\text{ mm}$ ($156.4\text{ mm} \times 156.4\text{ mm}$ open aperture), supporting the non-copper FPCB perimeter margins while leaving all 256 LEDs completely unobstructed.
     - **Selectable Standoff Diffusion Chamber ($Z = 3.0 \dots 5.0\text{ mm}$):** Default $3.0\text{ mm}$ air gap chamber (selectable: `0mm`, `1mm`, `2mm`, `3mm ★`, `4mm`, `5mm`) for optical diffusion.
     - **Front Multi-Color Skin ($Z = 5.0 \dots 5.8\text{ mm}$):** $0.80\text{ mm}$ faceplate carrying full-Z multi-material artwork inlays and window apertures.
     - **Total Z Stack:** Default $0.8 + 2.0 + 1.0 + 2.0 = 5.8\text{ mm}$ overall depth.
     - **Sewing Flange & Wire Notch:** $5.8\text{ mm}$ perimeter flange leaves the 4 corner $\varnothing 2.8\text{ mm}$ sewing holes passing strictly through the thin $0.8\text{ mm}$ skin for easy garment needle stitching; open $16\text{ mm}$ wide bottom notch allows 3-pin JST harness and 5V/GND injection leads to exit freely without pinching.
   - **Translucent White Light-Pipe Lens Cylinders:**
     - **Optical Waveguides:** Solves light dispersal across the $3\text{ mm}$ air gap by generating solid vertical cylinders/prisms extending from the LED seating plane ($Z = 2.0\text{ mm}$) through the air gap and faceplate all the way to the front surface ($Z = \text{TOTAL\_Z} = 5.8\text{ mm}$).
     - **Lens Height & Alignment:** Total lens height is exactly $\text{TOTAL\_Z} - 2.0 = \text{THICK\_MM} + \text{GAP\_MM} = 3.8\text{ mm}$ (for default 3mm gap), perfectly aligned with every active window aperture ($\varnothing 3.4\text{ mm}$ round, $\varnothing 3.0\text{ mm}$ round, or $3.2 \times 3.2\text{ mm}$ square).
     - **Multi-Part Slicer Separation (`Lenses_Translucent_White`) & Slicer Auto-Centering Lock (`[0, 176] × [0, 176] mm` Bounding Box):** Unified into a single multi-body part inside `tpu_panel_front_multicolor.3mf` and exported as `tpu_panel_front_color_lenses.stl` in the split ZIP bundle. Users can select the lenses object in Bambu Studio / OrcaSlicer with one click and assign it to translucent/clear filament (PETG, PLA, or TPU) while the chassis prints in black and the character inlays print in their respective colors.
     - **UI Controls:** Toggleable via the **`Lenses`** pill button (`ON / OFF ★`) in the 3D Print Preview Modal toolbar (`#tpuModalLensesPill`) and the **`Translucent Lenses`** checkbox in the Layout Tab 16x16 Matrix Mode section (`#btfMatrixLensesToggle`). Default is set to **OFF**, keeping 3D print file generation lightweight unless translucent light-pipe cylinders are explicitly desired.
   - **✨ 156.4×156.4mm Clear Backing Layer with 2mm Black Perimeter Shelf (0.40mm Default ★ — Selectable: None, 0.2mm, 0.4mm ★, 0.6mm, 0.8mm, 1.0mm):**
     - Sits directly behind and touching the colored graphic faceplate, spanning the full $160.0 \times 160.0\text{ mm}$ active graphic envelope ($X = 8.0 \dots 168.0\text{ mm}$, $Y = 8.0 \dots 168.0\text{ mm}$).
     - **0.40mm Dual-Layer Cross-Ply (Default):** Standardized at 2 solid layers @ $0.20\text{ mm}$ layer height with alternating $90^\circ$ cross-ply raster orientation ($45^\circ$ and $135^\circ$, or $0^\circ$ and $90^\circ$) for maximum biaxial tear and puncture strength across flexible TPU or clear PETG.
     - Acts as an integrated translucent diffuser and mechanical backing plate behind the colored inlays, diffusing rear backlight LED glow evenly across graphic sections while protecting delicate artwork lines.
     - Automatically subtracts active window apertures ($\varnothing 3.4\text{ mm}$) so translucent lens cylinders pass continuously through both the clear layer and front plate without mesh collision or overlap.
     - Exported as a distinct multi-part component inside `tpu_panel_{variant}_multicolor.3mf` (`Clear_Backing_Layer_160x160`) and separate STL (`tpu_panel_{variant}_color_clear_layer.stl`) locked to the exact $[0, 176] \times [0, 176]\text{ mm}$ auto-centering bounding box.
     - Selectable via **`✨ Clear:`** pill buttons (`None`, `0.2mm`, `0.4mm ★`, `0.6mm`, `0.8mm`, `1.0mm`) in the 3D preview modal toolbar and Layout tab, with active selection persisted across sessions in browser storage.
   - **🖼️ Centering Frame & Lip Mode (ON ★ / OFF):**
     - Toggleable via the **`🖼️ Frame & Lip:`** pill (`ON ★` / `OFF`) in the 3D Preview Modal toolbar (`#tpuModalFramePill`) and the **`Centering Frame & Lip`** checkbox (`#btfMatrixFrameToggle`) in the Layout tab.
     - When **ON (Default)**: Builds the complete 3-tier stepped rear standoff frame and retaining lip to snugly cradle the $160 \times 160\text{ mm}$ matrix PCB centered and standoff-spaced from the front LEDs.
     - When **OFF**: Omits the rear walls and retaining lip, yielding a flat rear surface while the lens light-pipes maintain their full selected standoff length from $Z = 0$ to the front surface.
    - **🎯 100% User Layout Window Preservation Guarantee:**
      - **Absolute Layout Priority:** Any cell designated as a `Window` in the Layout tab (via 2D canvas clicking, group assignment, or preset restoration) is **100% guaranteed to be cut as a physical through-hole ($\\varnothing 3.4\\text{ mm}$ aperture)** in the 3D model, regardless of underlying artwork color.
      - **Zero Color Filtering:** The 3D compiler does not reject or filter out windowed LEDs falling on black chassis accents, dark fireworks bursts, or night skies.
      - **Zero Unwanted Overrides:** Farthest-Point Sampling (FPS) auto-spreading runs strictly when an empty window set is provided; user-configured window sets are never overwritten, dropped, or replaced with random candidates.
    - **🔄 Face-Down 3D Print Chirality Standard & Bed X-Mirroring ({bed} = 176.0 - X_{front}$):**
      - **Physical Print Chirality Alignment:** Because 16×16 matrix plates print face-down ( = 0.00\text{ mm}$) to achieve a rich textured PEI plate finish on the front float graphic, the 2D artwork and matrix aperture windows are mathematically mirrored across the build plate ({bed} = \text{PLATE\_SIZE\_MM} - X_{front}$, column {bed} = 15 - c_{front}$). When the finished print is removed from the bed and turned over around the vertical axis to face spectators on race day, the front artwork, character features, and text read 100% forward, un-mirrored, and authentic.
      - **3D Preview Modal Camera Alignment:** In the 3D Print Preview Modal (#tpuPreviewModal), clicking **Front View** (#tpuModalViewFrontBtn) positions the camera at 0 0 -390$ looking directly at the front face ( = -1.5\text{ mm}$) with up = (0, 1, 0). The mirrored bed mesh automatically projects right-reading onto the screen ({screen} = +X_{front}$), rendering un-mirrored artwork. Clicking **Back View** (#tpuModalViewBackBtn) positions the camera at 0 0 390$ looking down into the open .4 \times 160.4\text{ mm}$ rear cavity where the flexible 16×16 LED matrix inserts.    - **✨ 100% Solid All-Backlight Plate Mode (Zero Cutouts / Without Windows):**
      - **Seamless Diffused Faceplate:** When "without windows" (or window shape "none") is selected in the Layout Tab or 3D Preview Modal, the matrix compiler generates a 100% solid, smooth front plate with strictly 0 open through-holes, 0 windowed apertures, and 0 debossed LED numbers.
      - **Zero Ghost Bleed-Through:** Eliminates any accidental fallback coordinate bleed-through from other float presets (such as Pete's Dragon window cutouts), guaranteeing a pristine, unpunctured surface for illuminated marquee floats like the Title Drum.
    - **🏷️ Dynamic Float-Specific Naming & Multi-Project Bundles:**
      - All exported 3D files (STLs, `.3mf` multi-part projects, and bundle ZIPs) dynamically use the active float's clean slug and title (e.g. `title_drum_front_chassis_black.stl`, `title_drum_front_color_gold.stl`, `title_drum_front_Plate.3mf`, `README_TITLE_DRUM_16X16_PLATE.txt`), completely removing the legacy hardcoded Pete's Dragon fallback names and eliminating the misleading "TPU" prefix on rigid matrix plates.

   - **⭕ Rounded Plate Corners (6mm Soft Fillet — Default: Rounded ★ / Sharp):**
     - Softens the 4 exterior corners of the $176.0 \times 176.0\text{ mm}$ wearable armor plate with a smooth $6.0\text{ mm}$ fillet radius ($R = 6.0\text{ mm}$).
     - **Anti-Snag Ergonomics:** Eliminates sharp $90^\circ$ corners that can catch on technical running shirts, rub against runner rib cages during arm swing strides, or fray costume fabric over 6.2 race miles.
     - **Precision Alignment Preserved:** Registration anchors automatically switch to microscopic midpoint edge tabs flush against $X = 0$, $X = 176$, $Y = 0$, $Y = 176$, preserving the exact $[0, 176] \times [0, 176]\text{ mm}$ bounding box for instant auto-centering in Bambu Studio / OrcaSlicer with zero protruding horn artifacts.
     - **Sewing Hole Security:** Inset sewing holes ($\\varnothing 2.8\text{ mm}$) maintain a strong $>1.75\text{ mm}$ solid TPU/PLA perimeter wall from the curved fillet.
     - Controlled via the **`⭕ Corners:`** toolbar pill (`Rounded ★` / `Sharp`) in the 3D preview modal and the **`Rounded Plate Corners`** checkbox in the Layout tab.

   - **🖨️ 16×16 Matrix Panel Snap Test Coupons (KAM Size 20 Plastic Snaps):**
     - For calibrating KAM plastic snap attachment through felt and 3D-printed armor tabs before printing full-size $176\text{ mm}$ plates:
     - **[test_coupon_1mm_flat_tab.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_1mm_flat_tab.stl)** / **[.3mf](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_1mm_flat_tab.3mf)** ($45.0 \times 45.0 \times 3.0\text{ mm}$, $\approx 2.3\text{g}$ PETG):
       - Features a completely flat $1.0\text{ mm}$ solid tab ($Z = 0.0$ to $1.0\text{ mm}$) around the $\varnothing 3.2\text{ mm}$ snap hole, with zero raised rims outside the matrix frame wall.
       - Gives $100\%$ open plier clearance on both top and bottom dies and maximizes pin protrusion ($\sim 2.6\text{--}3.0\text{ mm}$ into the female socket well), allowing the plier anvil to form a thick, wide locking mushroom head that will not pull out when snapping/unsnapping.
     - **[test_coupon_1mm_recessed_tab.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_1mm_recessed_tab.stl)** / **[.3mf](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_1mm_recessed_tab.3mf)** ($45.0 \times 45.0 \times 3.0\text{ mm}$, $\approx 2.5\text{g}$ PETG):
       - Features a $1.0\text{ mm}$ floor under the $\varnothing 3.2\text{ mm}$ snap hole recessed inside an expanded $\varnothing 14.0\text{ mm} \times 2.0\text{ mm}$ deep counterbore well on the back (felt) side.
       - Outer rim rises to $3.0\text{ mm}$ flush with the matrix wall, keeping the back perimeter smooth while maintaining the thin $1.0\text{ mm}$ fastening floor for maximum rivet mushrooming.
     - **[test_coupon_1mm_combo_both.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_1mm_combo_both.stl)** / **[.3mf](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_1mm_combo_both.3mf)** ($105.0 \times 45.0 \times 3.0\text{ mm}$, $\approx 4.8\text{g}$ PETG):
       - Both test coupons arranged side-by-side with a $15\text{ mm}$ gap on a single build plate for a single $\sim 12\text{--}15$ minute test print.
     - **Recessed Snap Coupons & Floor Calibration (0.8mm, 0.6mm & 0.4mm Floors):**
       - **[test_coupon_0.8mm_recessed_tab.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_0.8mm_recessed_tab.stl)** / **[.3mf](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_0.8mm_recessed_tab.3mf)**: $0.80\text{ mm}$ floor (4 solid layers @ $0.20\text{ mm}$), $2.20\text{ mm}$ deep pocket. Perfect "Goldilocks" balance providing $+0.20\text{ mm}$ extra pin length for solid mushrooming while maintaining high tab stiffness.
       - **[test_coupon_0.6mm_recessed_tab.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_0.6mm_recessed_tab.stl)** / **[.3mf](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_0.6mm_recessed_tab.3mf)**: $0.60\text{ mm}$ floor (3 solid layers @ $0.20\text{ mm}$), $2.40\text{ mm}$ deep pocket. Provides $+0.40\text{ mm}$ extra pin length for extra-thick mushroom heads.
       - **[test_coupon_0.4mm_recessed_tab.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_0.4mm_recessed_tab.stl)** / **[.3mf](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_0.4mm_recessed_tab.3mf)**: $0.40\text{ mm}$ floor (2 solid layers @ $0.20\text{ mm}$), $2.60\text{ mm}$ deep pocket. Maximum pin exposure ($+0.60\text{ mm}$).
       - **[test_coupon_deep_recess_combo.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_deep_recess_combo.stl)** / **[.3mf](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_coupon_deep_recess_combo.3mf)**: Dual test coupons side-by-side ($105 \times 45 \times 3\text{ mm}$) for a quick 12-minute dual test print.
     - **Full All-Black 16×16 Test Panel ([test_all_black_16x16_panel_recessed_0.8mm.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_all_black_16x16_panel_recessed_0.8mm.stl) / [.3mf](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/test_all_black_16x16_panel_recessed_0.8mm.3mf)):**
       - $190.01 \times 190.01 \times 3.00\text{ mm}$ overall ($176\text{ mm}$ square base + 4 diagonal corner wings, $\approx 43.7\text{g}$ PETG, $\sim 1\text{ hr } 45\text{ min}$ print).
       - $160.4 \times 160.4 \times 2.2\text{ mm}$ matrix cavity cradles the flexible 16×16 FPCB with $0.2\text{ mm}$ perimeter tolerance.
       - $16\text{ mm}$ bottom wire notch provides snag-free exit for 3-pin JST power/data cables.
       - 4 corner snap tabs feature the calibrated $2.20\text{ mm}$ pocket with $0.80\text{ mm}$ floor under $\varnothing 3.2\text{ mm}$ holes, optimizing rivet mushroom retention and separation equilibrium.
     - **Interactive KAM Snap Tabs & Recessed Floor Thickness Selector (Simulator UI & 3D Compiler):**
       - **Layout Tab & 3D Preview Modal Controls:** Select between **`None`** (flush corners with $\varnothing 2.8\text{ mm}$ sewing holes), **`0.6mm`** (maximum rivet mushroom clearance • $2.4\text{ mm}$ recess), **`0.8mm ★`** (optimal clamp strength & pin retention • $2.2\text{ mm}$ recess • default standard), and **`1.0mm`** (rigid floor • $2.0\text{ mm}$ recess).
       - **3D Preview Modal Toolbar Pill (`🔘 KAM Snaps:`):** Instant one-click toggle across `None`, `0.6mm`, `0.8mm ★`, and `1.0mm` with live Three.js 3D inspection and automatic background compiler regeneration.
       - **Watertight Face-Down Monolithic & Multi-Material 3MF Generation:** Automatically generates seamless $190.01 \times 190.01 \times 3.00\text{ mm}$ geometry with 4 extended ear wings ($R = 7.5\text{ mm}$ at $88.0 \pm 87.503\text{ mm}$), $\varnothing 3.2\text{ mm}$ pin through-holes, and $\varnothing 14.0\text{ mm}$ back counterbore wells without any non-manifold edges (`mesh.is_watertight == True`).
       - **2D Canvas Backdrop Visualization:** When active, the simulator's shirt workbench canvas renders the 4 protruding corner ear lobes, $\varnothing 14.0\text{ mm}$ dashed pocket boundaries, and $\varnothing 3.2\text{ mm}$ through-holes in real time.
     - **Slicer Pre-Configuration & 100% Solid Infill Guarantee:** All `.3mf` files generated and exported from the simulator include embedded Bambu Studio / OrcaSlicer metadata enforcing **100% solid infill** (`sparse_infill_density: 100%`), 5 perimeter wall loops (`wall_loops: 5`), and 15 bottom/top shell layers (`bottom_shell_layers: 15`, `top_shell_layers: 15`). This prevents slicers from auto-defaulting to sparse 15% infill around corner snap tabs and earlobes, ensuring that high-strain regions around KAM snaps are printed as 100% solid plastic with maximum tear resistance.

14. **🖨️ Precision Fairy Light Wire Fold Management Clips & 90° Corner Elbows:**
   - **External Wire Fold & Corner Management:** For fairy light wire routed outside chest armor panels, precision PLA/PETG snap-fit clips and 90° elbow brackets maintain neat, parallel routing without wire kinking or conductor fatigue.
   - **Calibrated 3.2mm Wire Standard:** Verified via physical test gauge comb (.2\text{ mm}$ test slot). All sockets feature $\varnothing 3.30\text{ mm}$ inner cradles, .35\text{ mm}$ snap constriction mouths with ^\circ$ lead-in ramps, and .35\text{ mm}$ spring cantilever walls. All STLs default to flat on the build plate ( = 0$) with mouths pointing up.
   - **Straight Clip Roster (3d_panels/wire_clips/):**
     - **2-Strand Flat Parallel ([clip_2strand_flat.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/clip_2strand_flat.stl)):** .65\text{ mm W} \times 8.00\text{ mm L} \times 5.01\text{ mm H}$ (.8\text{ mm}^3$, $\approx 0.28\text{g}$). Flush hairpin return fold.
     - **3-Strand Flat Parallel ([clip_3strand_flat.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/clip_3strand_flat.stl)):** .30\text{ mm W} \times 8.00\text{ mm L} \times 5.01\text{ mm H}$ (.1\text{ mm}^3$, $\approx 0.39\text{g}$). Flat accordion/Z-fold comb.
     - **2-Strand Stacked Vertical ([clip_2strand_stacked.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/clip_2strand_stacked.stl)):** .00\text{ mm W} \times 8.00\text{ mm L} \times 8.55\text{ mm H}$ (.5\text{ mm}^3$, $\approx 0.28\text{g}$). Ultra-narrow lateral footprint with internal waist detent.
     - **3-Strand Pyramid Bundle ([clip_3strand_bundle.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/clip_3strand_bundle.stl)):** .70\text{ mm W} \times 8.00\text{ mm L} \times 7.93\text{ mm H}$ (.1\text{ mm}^3$, $\approx 0.36\text{g}$). Sized for three 3.2mm strands with top locking strand.
     - **2-Strand Pyramid Cradle ([clip_2strand_pyramid_cradle.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/clip_2strand_pyramid_cradle.stl)):** .60\text{ mm W} \times 8.00\text{ mm L} \times 6.27\text{ mm H}$ (.9\text{ mm}^3$, $\approx 0.25\text{g}$). Verified v1 geometry holding 2 strands snugly in lower lobes.
   - **90° Corner Elbow Brackets (Ribbon-on-Edge with Cantilever Snap Lips):**
     - **Floating Elbow ([clip_corner_90_single.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/clip_corner_90_single.stl)):** .45 \times 9.45 \times 5.60\text{ mm}$ (.0\text{ mm}^3$, $\approx 0.25\text{g}$). Pure 90° circular sweep with vertical .65\text{ mm} \times 3.60\text{ mm}$ slot and dual cantilever snap lips (.00\text{ mm}$ throat, .325\text{ mm}$ undercut retention shelf per side). Seats 3-strand ribbon on edge (vertical stack) so wire bends across thin ~1.2mm axis ('the easy way') with positive snap locking.
     - **Sewable Elbow ([clip_corner_90_sewable.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/clip_corner_90_sewable.stl)):** .20 \times 14.20 \times 5.60\text{ mm}$ (.6\text{ mm}^3$, $\approx 0.30\text{g}$). Same vertical ribbon elbow with cantilever snap lips plus two 100% clear, unobstructed $\varnothing 2.0\text{ mm}$ stitching eyelets shifted outside the outer channel wall for needle stitching or safety-pinning to running shirts.
   - **3-Minute Test Gauge Comb ([wire_gauge_test_comb.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/wire_gauge_test_comb.stl)):** .10 \times 6.00 \times 5.30\text{ mm}$ (.6\text{ mm}^3$, $\approx 0.90\text{g}$). 5 stepped slots (.6, 2.8, 3.0, 3.2, 3.4\text{ mm}$).
   - **Comprehensive 25-Piece Runner Plate ([wire_clips_runner_pack.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/wire_clips_runner_pack.stl)):** .00 \times 94.00 \times 8.55\text{ mm}$ ($\approx 8.5\text{g}$ PLA). Prints 4x of each straight clip (20 clips) + 2x floating 90° + 2x sewable 90° + test comb on a single build plate in ~25 minutes.
   - **Snap-On Race-Day Security Caps (10K Impact-Proof Vaults):**
     - **Armored Wire Enclosure:** .0\text{ mm}$ solid top roof with spring retention skirts that snap over exterior flank beads, physically caging wires inside clips for the full 10K.
     - **Individual Caps:** [cap_2strand_flat.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/cap_2strand_flat.stl), [cap_3strand_flat.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/cap_3strand_flat.stl), [cap_2strand_stacked.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/cap_2strand_stacked.stl), [cap_3strand_bundle.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/cap_3strand_bundle.stl), [cap_2strand_pyramid_cradle.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/cap_2strand_pyramid_cradle.stl), and [cap_corner_90.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/cap_corner_90.stl).
     - **24-Piece Caps Companion Plate ([wire_clips_caps_pack.stl](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/wire_clips_caps_pack.stl)):** .74 \times 75.34 \times 3.20\text{ mm}$ ($\approx 6.5\text{g}$ PLA). Prints 4x of each straight cap (20 caps) + 4x 90° corner caps in a single ~12-minute print! Pre-oriented flat on roof at  = 0$ (zero supports).
   - **Parametric OpenSCAD & Python Generators:** Fully parametric via [3d_panels/wire_clips/wire_clips.scad](file:///c:/Users/Kiddi/Desktop/WDW%20costumes/3d_panels/wire_clips/wire_clips.scad) (with Customizer sliders) and automated via python scripts/generate_wire_clips.py.


### 🖨️ Snapmaker U1 95A TPU Slicing Profile:
- **Nozzle Temp:** 225°C – 235°C (0.4mm nozzle).
- **Bed Temp:** 50°C (PEI textured sheet).
- **Print Speed:** 30 mm/s (First layer: 15 mm/s).
- **Layer Height:** 0.20 mm.
- **Infill:** 100% Solid.
- **Retraction:** 1.8 mm @ 20 mm/s (Direct Drive).
- **Filament Weight:** ~66 grams of TPU.
- **Print Duration:** ~2 hr 15 min.

---

## 17. Keyboard Shortcuts & Quick Reference Cheat Sheet

| Key / Action | Context | Description |
|---|---|---|
| `Spacebar` / `F` | Fleet Lineup View | **Activate 30s Fleet Show / Stop Early** (300ms debounced one-shot trigger) |
| `Spacebar` (Tap) | Single Shirt View | **Play / Pause** show sequence playback on the master timeline |
| `Spacebar` (Hold) + Drag | Canvas | **Pan** the canvas workspace smoothly |
| Right-Click + Drag | Canvas | **Pan** the canvas workspace |
| Mouse Wheel | Canvas | **Zoom** in / out centered on cursor position |
| `+` / `=` | Canvas | **Zoom In** (+20%) |
| `-` / `_` | Canvas | **Zoom Out** (-20%) |
| `0` | Canvas | **Reset Zoom** to default centered 100% view |
| `Shift` + Drag | Canvas | **Marquee Box Select** multiple LEDs |
| `Ctrl + A` / `Cmd + A` | Canvas | **Select All** LEDs |
| `Ctrl + Z` / `Cmd + Z` | Canvas / Groups | **Undo** last action (LED/group moves, 90° rotations, flips, scales, pastes, deletes, scatters, rearranges) |
| `Ctrl + Y` / `Ctrl + Shift + Z` | Canvas / Groups | **Redo** previously undone action |
| `Ctrl + C` / `Cmd + C` | Single Shirt View | **Copy Selected Group** to global clipboard |
| `Ctrl + V` / `Cmd + V` | Single Shirt View | **Paste Copied Group** from unused LED pool onto current shirt |
| `Ctrl + R` / `Cmd + R` | Single Shirt View | **Rotate Selected Group 90°** Clockwise around centroid |
| `R` | Single Shirt View | **Rotate Selected LED +15°** Clockwise (step nudge) |
| `Shift + R` | Single Shirt View | **Rotate Selected LED -15°** Counter-Clockwise (step nudge) |
| `Enter` | Draw Mode | **Finish & Save** drawn path animation group (when $\ge 2$ LEDs placed) |
| `Escape` | Draw Mode | **Cancel** drawing mode and revert uncommitted points |
| `Escape` | Normal Mode | **Deselect All** LEDs |
| Arrow Right `]` / `n` | LED Select | Select **Next LED** in wiring order |
| Arrow Left `[` / `p` | LED Select | Select **Previous LED** in wiring order |
| Click on Timeline Track | Timeline | **Seek playhead** to that exact second |
| Click on Cue Block | Timeline | **Jump to cue start** and highlight cue card in editor |
| Drag Cue Block Body | Timeline | **Move / Slip Clip** left or right along timeline (0.1s snap) |
| Drag Left Edge Handle | Timeline | **Trim Start Time** of clip (locks end time) |
| Drag Right Edge Handle | Timeline | **Trim Duration** of clip (locks start time) |

---

*Disney, Main Street Electrical Parade, Pete's Dragon, and Cinderella are registered trademarks of The Walt Disney Company. This open-source project is an unofficial tribute created for the Walt Disney World 10K runDisney event.*


### Slicer Compatibility & 3MF Multi-Material Imports (Snapmaker Orca / Bambu Studio / OrcaSlicer)
When importing `tpu_panel_front_multicolor.3mf` or `tpu_panel_back_multicolor.3mf`:
- **Single Unified Multi-Part Assembly:** The plate imports as a single root object with pre-aligned sub-components (chassis, color inlays, clear backing layer). No manual alignment or part-grouping dialog is needed.
- **Automatic Extruder / Nozzle Pre-Mapping:**
  - **Nozzle 1 (Extruder 1):** Main Black Chassis / Perimeter Frame (`1_Chassis_Black`).
  - **Nozzles 2 & 4:** Primary Artwork Color Inlays (`2_Starfield_Canton...`, `4_Marquee_Banner...`).
  - **Nozzle 3 (Extruder 3):** Clear Backing Layer (`Nozzle3_Clear_Backing_Layer_160x160`) and primary color inlays sharing slot 3.
- **Adding the Pause for Clear Filament Swap:**
  - In Snapmaker Orca, slice the plate at `0.20mm` layer height (`0.25mm` first layer).
  - Navigate to the **Preview** tab and drag the vertical layer slider to **Layer 4** (`Z = 0.60mm`), which is the exact layer where the color artwork ends and the 0.4mm clear backing layer begins.
  - Right-click the layer slider handle and select **Add Pause** (or insert `M0 Pause: Swap Nozzle 3 to Clear Filament`).
