# 🏃🏰 Race Day Button Field Guide & Controller Cheat Sheet
## Main Street Electrical Parade (WDW 10K) Synchronized LED Costumes

This pocket-friendly field manual explains the **ultra-simple, race-day-proof dual-button control scheme** for our **7-runner family team** at the Walt Disney World 10K.

> **Simple mental model:** *Just press the button for where you want to GO — never worry about where you came from!* There are **only 4 modes**, **zero double-taps**, **zero 5-second holds**, and **total Leader override** at any time.

---

## 1. Quick Pocket Cheat Sheet

```
   ┌────────────────────────────────────────────────────────┐
   │                  RUNNER CONTROLLER                     │
   │                                                        │
   │    [ BUTTON 1: SHOW ]             [ BUTTON 2: PHOTO ]  │
   │                                                        │
   │    • TAP: Go to Show Mode         • TAP: Photo Mode    │
   │      (Leader in Show: 30s show!)  • HOLD 3s: Sleep     │
   └────────────────────────────────────────────────────────┘
```

- **👑 Leaders (#1 & #7):** Every button press controls **ALL shirts** (always overrides any Follower mode!).
- **👥 Followers (#2–#6):** Every button press controls **YOUR shirt only** (and you never have to touch a button at all!).

---

## 2. Leader vs. Follower Roles & Lineup

| Float # | Character | Runner Role | Button Authority |
| :---: | :--- | :---: | :--- |
| **01** | **The Train (Casey Jr.)** | **👑 PRIMARY LEADER** | **Full Fleet Control:** Wake all to Show Mode, trigger/stop 30s Fleet Show, Photo Mode, and Sleep. |
| **02** | **The Title Drum** | 👥 Follower | **Local Control Only:** Wake own shirt, Photo Mode, Sleep. Show cues controlled by Leader. |
| **03** | **The Turtle** | 👥 Follower | **Local Control Only:** Wake own shirt, Photo Mode, Sleep. Show cues controlled by Leader. |
| **04** | **The Snail** | 👥 Follower | **Local Control Only:** Wake own shirt, Photo Mode, Sleep. Show cues controlled by Leader. |
| **05** | **The Pirate Ship** | 👥 Follower | **Local Control Only:** Wake own shirt, Photo Mode, Sleep. Show cues controlled by Leader. |
| **06** | **Pete's Dragon (Elliott)** | 👥 Follower | **Local Control Only:** Wake own shirt, Photo Mode, Sleep. Show cues controlled by Leader. |
| **07** | **To Honor America (Flag & Eagle)** | **🦅 CO-LEADER / REAR** | **Full Co-Leader Authority:** Commands the pack independently if runners split during the race. |

---

## 3. Actionable Button Matrix (Race Day Verified — 4 Modes Only)

### 👑 Leaders (**Float 1: Casey Jr.** & **Float 7: Flag & Eagle**)

| Button & Gesture | Current State | What Happens (Controls ALL Shirts) | Visual Confirmation |
| :--- | :--- | :--- | :--- |
| **Button 1 — Tap** (< 600ms) | 🌙 Sleep or 📸 Photo Mode | ☀️ **Always wakes ENTIRE FLEET** into **Solo Show Mode** (`0x51`). | Signature float color flash; parade starts immediately. |
| **Button 1 — Tap** (< 600ms) | 🏃 Solo Show Mode | 🎆 **Starts 30-Second Synchronized Fleet Show** across all 7 floats (opens with `1 → 7` domino wave; `0x30` sync beacon every `250 ms`). | Synchronized choreography blocks. |
| **Button 1 — Tap** (< 600ms) | 🎬 30s Fleet Show Active | ⏹ **Stops Fleet Show early**, always returning **ALL shirts to Solo Show Mode** (`0x00`). | 🟠 Amber double-flash confirmation. |
| **Button 2 — Tap** (< 600ms) | Any Mode | 📸 **Always puts ENTIRE FLEET into Castle Photo Mode** (`0x46`). *(Does not toggle back off — tap Button 1 to return to Show Mode!)* | 100% steady, solid multi-color illumination. |
| **Button 2 — Hold 3s** *(Blue meter)* | Any Mode | 🌙 **Drops ENTIRE FLEET into Sleep / Corral Standby** (`0x50`, `<120mA`). Stays locked in Sleep until Button 1 is tapped. | 1s–2s blue meter → 🔵 3 soft indigo pulses. |

### 👥 Followers (**Floats 2 to 6**: Title Drum, Turtle, Snail, Pirate Ship, Pete's Dragon)

| Button & Gesture | Current State | What Happens (Controls YOUR Shirt Only) | Visual Confirmation |
| :--- | :--- | :--- | :--- |
| **Button 1 — Tap** (< 600ms) | 🌙 Sleep or 📸 Photo Mode | ☀️ **Wakes YOUR shirt** into **Solo Show Mode**. | Signature float color flash; parade starts. |
| **Button 1 — Tap** (< 600ms) | 🏃 Solo / Fleet Show | 🛡️ **Ignored** (prevents accidental taps from disrupting the show). | Animation continues smoothly. |
| **Button 2 — Tap** (< 600ms) | Any Mode | 📸 **Always puts YOUR shirt into Castle Photo Mode**. *(Tap Button 1 to return to Show Mode!)* | 100% steady, solid multi-color illumination. |
| **Button 2 — Hold 3s** *(Blue meter)* | Any Mode | 🌙 **Drops YOUR shirt into Sleep / Corral Standby** (`<120mA`). | 1s–2s blue meter → 🔵 3 soft indigo pulses. |

> **Removed for bulletproof race-day simplicity:** Button 1 double-tap (Roll Call), Button 2 double-tap (Warm White Glow), and Button 1 hold 5s (Float ID Config) are all **disabled in firmware** so both buttons fire instantaneously with zero accidental triggers or 400ms lag. Float IDs are set directly when flashing each color-coded controller box.

---

## 4. State Flow Diagram (4 Modes Total)

```mermaid
stateDiagram-v2
    [*] --> Standby: Plug in USB Battery @ 3:30 AM

    state "🌙 Sleep (Corral Standby)" as Standby {
        twinkle: 12% Dim Starlight Twinkle (< 120mA)
    }

    state "📸 Photo Mode" as Photo {
        solid: 100% Steady Full-Color Graphic (Zero Flicker)
    }

    state "🏃 Solo Show Mode" as Solo {
        parade: Each Float's Own Animation
    }

    state "🎆 30-Second Fleet Show" as Fleet {
        sync: Synced Choreography (0x30 beacon every 250 ms)
    }

    Standby --> Solo: Button 1 Tap (Wake!)
    Photo --> Solo: Button 1 Tap (Back to Show!)

    Standby --> Photo: Button 2 Tap
    Solo --> Photo: Button 2 Tap
    Fleet --> Photo: Button 2 Tap

    Solo --> Standby: Button 2 Hold 3s
    Photo --> Standby: Button 2 Hold 3s
    Fleet --> Standby: Button 2 Hold 3s

    Solo --> Fleet: Leader Button 1 Tap
    Fleet --> Solo: 30s Timeout or Leader Button 1 Tap
```

---

## 5. Chronological Race Morning Playbook

### 🕞 3:30 AM — Hotel Departure & Bus Staging
1. Plug the USB battery pack into your ESP32 controller.
2. Every costume boots directly into **🌙 Sleep (Corral Standby)** within 1.5 seconds (`< 120mA`, dim subtle twinkle).
3. Leave the costumes asleep on the bus and while walking to the staging area to save 80%+ battery.

### 🕓 4:15 AM — Starting Corral Photos
1. **Quick Group Photo:** Leader (#1 or #7) taps **Button 2** once.
   - All 7 shirts jump straight into **📸 Photo Mode** (solid, bright, flicker-free colors).
2. **Back to Sleep after photos:** Leader holds **Button 2 for 3 seconds**.
   - All 7 shirts drop right back into **🌙 Sleep**.

### 🕔 5:00 AM — Start Wave Release
1. Leader taps **Button 1** once → **ALL 7 shirts wake simultaneously into 🏃 Solo Show Mode**.
2. Tap **Button 1** again anytime to launch the **🎆 30-second Fleet Show** (the `1 → 7` domino start also confirms every shirt is connected and in order!).

### 🏃 During the 10K Course (Miles 1 to 6.2)
1. **Spectator Crowds & Bridges:** Leader taps **Button 1** while running to launch the **🎆 30s Fleet Show**. *(Tap again to stop early, or let it finish — everyone always returns cleanly to **Solo Show Mode**!)*
2. **Disney PhotoPass Stops:** Leader taps **Button 2** to lock everyone into **📸 Photo Mode**. When done posing, Leader taps **Button 1** to snap everyone straight back into **Solo Show Mode**!
3. **If a Follower accidentally taps a button or falls asleep:** No worries! The Leader's next tap (or the 250ms `0x30` beacon during the 30s Fleet Show) automatically overrides and re-syncs that shirt.

### 🏁 Post-Race & Finish Line
1. After collecting your runDisney 10K medals, Leader holds **Button 2 for 3 seconds** to put all 7 costumes back into **🌙 Sleep**.
