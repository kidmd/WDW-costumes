import os
import sys
import subprocess
import shutil
import json

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
INCLUDE_DIR = os.path.join(BASE_DIR, "include")
FIRMWARE_DIR = os.path.join(BASE_DIR, "firmware")
PIO_BUILD_DIR = os.path.join(BASE_DIR, ".pio", "build", "esp32dev")

FLOATS = [
    {"id": 1, "name": "Title Drum / Casey Jr.", "role": "LEADER", "tag": "DRUM + TRAIN"},
    {"id": 2, "name": "Lightning Bug", "role": "FOLLOWER", "tag": "LIGHTNING BUG"},
    {"id": 3, "name": "The Spinning Turtle", "role": "FOLLOWER", "tag": "TURTLE"},
    {"id": 4, "name": "The Spinning Snail", "role": "FOLLOWER", "tag": "SNAIL"},
    {"id": 5, "name": "Pirate Ship", "role": "FOLLOWER", "tag": "PIRATE"},
    {"id": 6, "name": "Pete's Dragon", "role": "FOLLOWER", "tag": "ELLIOTT"},
    {"id": 7, "name": "To Honor America", "role": "LEADER", "tag": "FLAG & EAGLE"},
]

def sync_fleet_palettes():
    """
    Synchronizes DEFAULT_FLOAT_PALETTES and 16x16 Matrix mappings in include/fleet_palettes.h
    and arduino/MSEP_Costume/fleet_palettes.h from active presets in presets/fleet_lineup.json.
    Ensures that any LED moves, newly sampled background colors, 16x16 matrix settings, or preset updates
    are 100% baked into the firmware for all 7 floats.
    """
    lineup_file = os.path.join(BASE_DIR, "presets", "fleet_lineup.json")
    if not os.path.exists(lineup_file):
        print("[WARN] presets/fleet_lineup.json not found; skipping fleet palette sync.")
        return False

    try:
        with open(lineup_file, "r", encoding="utf-8") as f:
            lineup = json.load(f)
    except Exception as e:
        print(f"[WARN] Failed to read fleet_lineup.json: {e}")
        return False

    palettes_by_float = {}
    is_matrix_by_float = {}
    active_count_by_float = {}
    window_count_by_float = {}
    matrix_indices_by_float = {}
    solo_cues_by_float = {}
    solo_loop_ms_by_float = {}
    f1_back_active = 0
    f1_back_win = 0
    f1_back_indices = [255] * 256
    f1_back_colors = [(0, 0, 0)] * 256
    f1_back_cues = []
    f1_back_loop_ms = 90000

    CUE_EFFECT_MAP = {
        "steady_sparkle": 0, "breathe": 1, "breathing_glow": 1, "color_match": 1,
        "pulse": 1, "pulse_slow": 1, "fire_breath": 2, "traveling_wave": 3,
        "marquee": 4, "photo_mode": 5, "fireworks": 6, "flash_slow": 7,
        "chase": 8, "sparkle_storm": 8, "comet": 8, "scanner": 9,
        "write_on_off": 10, "color_wipe": 10, "pixie_dust": 11, "filament_glow": 12,
        "candle_flicker": 13, "tidal_ripple": 14, "piston_chug": 15, "rainbow_cycle": 16,
        "off": 17, "flashlight": 18, "mouse_scamper": 19, "dragon_sparkle": 20,
        "dim_glow": 21, "dual_chase": 22, "barber_pole": 23, "curtain_wipe": 24,
        "random_dissolve": 25, "lightning_bug": 26, "paparazzi": 27, "double_blink": 28,
        "heartbeat": 29, "two_tone_fade": 30, "confetti": 31, "cinderella_twinkle": 32,
        "triplet_chase": 33, "spotlight_swap": 34, "tri_color_wipe": 35, "flag_ripple": 36,
        "dragon_smoke": 37, "drum_spin": 38, "wipe_bottom_up": 39, "wipe_top_down": 40,
        "wipe_left_right": 41, "wipe_right_left": 42, "wipe_diag_bl_tr": 43,
        "wipe_center_out": 44, "train_smoke": 45, "pirate_waves": 46, "turtle_flash": 47,
        "turtle_spin": 48, "snail_flash": 49, "snail_spiral": 50, "snail_pinwheel": 51,
        "snail_glide": 52, "snail_spiral_wipe": 53, "pirate_cannon": 54,
        "bug_firefly_glow": 55, "bug_propeller_flutter": 56, "bug_march": 57,
        "bug_alive": 58, "mickey_photo_shoot": 59, "mickey_paparazzi": 60,
        "mickey_ambient_flash": 61, "drum_tires_spin": 62, "drum_curtain_reveal": 63,
        "turtle_lagoon": 64, "turtle_turbo_spin": 65, "pirate_tidal_wave": 66,
        "pirate_battle": 67, "dragon_disappear": 68, "flag_unfurl": 69,
        "patriotic_fireworks": 70
    }

    for flt in lineup:
        slot = flt.get("slot", 0)
        float_id = slot + 1
        # If Float 1 has a distinct backPreset (Casey Jr. Locomotive on back of Title Drum Leader), parse it too!
        if float_id == 1 and flt.get("backPreset"):
            bp_rel = flt.get("backPreset", "").replace("server:", "").replace("local:", "")
            if bp_rel and not bp_rel.endswith(".json"):
                bp_rel += ".json"
            bp_path = os.path.join(BASE_DIR, "presets", bp_rel)
            if os.path.exists(bp_path):
                try:
                    with open(bp_path, "r", encoding="utf-8") as bpf:
                        bp_data = json.load(bpf)
                    bp_win = bp_data.get("matrixWindowedLeds", bp_data.get("matrix_windowed_leds", []))
                    bp_glow = bp_data.get("matrixBacklightLeds", bp_data.get("matrix_backlight_leds", []))
                    if len(bp_win) > 0 or len(bp_glow) > 0:
                        bp_comb = list(bp_win) + list(bp_glow)
                        f1_back_active = min(256, len(bp_comb))
                        f1_back_win = min(f1_back_active, len(bp_win))
                        f1_back_indices = []
                        f1_back_colors = []
                        for i in range(256):
                            if i < len(bp_comb):
                                entry = bp_comb[i]
                                c = entry.get("color", {})
                                f1_back_colors.append((int(c.get("r", 255)), int(c.get("g", 183)), int(c.get("b", 3))))
                                f1_back_indices.append(max(0, min(255, int(entry.get("id", i)))))
                            else:
                                f1_back_colors.append((0, 0, 0))
                                f1_back_indices.append(255)
                        print(f"[DUAL BACK MATRIX] Float 1 Back (Casey Jr.): {len(bp_win)} Windowed + {len(bp_glow)} Backlit = {f1_back_active} active LEDs.")
                    bp_seq = bp_data.get("sequence") if isinstance(bp_data.get("sequence"), dict) else {}
                    bp_raw_cues = (
                        bp_data.get("sequenceCues")
                        or bp_data.get("timelineCues")
                        or bp_data.get("cues")
                        or bp_seq.get("cues")
                        or []
                    )
                    bp_loop_sec = float(bp_data.get("sequenceLoopDuration") or bp_seq.get("loopDuration") or 90)
                    f1_back_loop_ms = max(5000, int(bp_loop_sec * 1000))
                    for q in bp_raw_cues[:16]:
                        st_ms = int(float(q.get("startTime", 0)) * 1000)
                        dr_ms = int(float(q.get("duration", 10)) * 1000)
                        en_ms = st_ms + max(100, dr_ms)
                        ef_cd = CUE_EFFECT_MAP.get(q.get("effect", "steady_sparkle"), 0)
                        bp_bpm = max(20, min(300, int(q.get("speedBpm", 120) or 120)))
                        f1_back_cues.append((st_ms, en_ms, ef_cd, bp_bpm))
                    print(f"[DUAL BACK SOLO] Float 1 Back (Casey Jr.): {len(f1_back_cues)} saved cue(s), {f1_back_loop_ms // 1000}s loop.")
                except Exception as e:
                    print(f"[WARN] Failed parsing Float 1 backPreset {bp_path}: {e}")
        preset_rel = flt.get("preset", "").replace("server:", "").replace("local:", "")
        if preset_rel and not preset_rel.endswith(".json"):
            preset_rel += ".json"
        preset_path = os.path.join(BASE_DIR, "presets", preset_rel)
        colors = []
        is_mat = 0
        act_count = 100
        win_count = 100
        mat_indices = [i for i in range(100)]
        parsed_cues = []
        loop_ms = 90000

        if os.path.exists(preset_path):
            try:
                with open(preset_path, "r", encoding="utf-8") as pf:
                    p_data = json.load(pf)

                # Extract this float's saved 90s Solo Show cues so every fleet ROM runs its own show!
                seq_obj = p_data.get("sequence") if isinstance(p_data.get("sequence"), dict) else {}
                raw_cues = (
                    p_data.get("sequenceCues")
                    or p_data.get("timelineCues")
                    or p_data.get("cues")
                    or seq_obj.get("cues")
                    or []
                )
                loop_sec = float(
                    p_data.get("sequenceLoopDuration")
                    or seq_obj.get("loopDuration")
                    or 90
                )
                loop_ms = max(5000, int(loop_sec * 1000))
                for q in raw_cues[:16]:
                    start_ms = int(float(q.get("startTime", 0)) * 1000)
                    dur_ms = int(float(q.get("duration", 10)) * 1000)
                    end_ms = start_ms + max(100, dur_ms)
                    eff_code = CUE_EFFECT_MAP.get(q.get("effect", "steady_sparkle"), 0)
                    bpm = max(20, min(300, int(q.get("speedBpm", 120) or 120)))
                    parsed_cues.append((start_ms, end_ms, eff_code, bpm))
                print(f"[SOLO SHOW] Float {float_id} ({flt.get('name', '')}): {len(parsed_cues)} saved cue(s), {loop_ms // 1000}s loop.")

                mat_active = bool(p_data.get("btfMatrix16x16Active", False) or p_data.get("matrix_16x16_mode", False))
                win_leds = p_data.get("matrixWindowedLeds", p_data.get("matrix_windowed_leds", []))
                glow_leds = p_data.get("matrixBacklightLeds", p_data.get("matrix_backlight_leds", []))

                if mat_active and (len(win_leds) > 0 or len(glow_leds) > 0):
                    is_mat = 1
                    # Keep Windowed LEDs first (0..win_count-1) and Backlight LEDs second (win_count..act_count-1)
                    # so duplicateFrontToBack() strictly dims only the backlight LEDs to 50%!
                    combined = list(win_leds) + list(glow_leds)
                    act_count = min(256, len(combined))
                    win_count = min(act_count, len(win_leds))
                    mat_indices = []
                    for i in range(256):
                        if i < len(combined):
                            entry = combined[i]
                            c = entry.get("color", {})
                            r = int(c.get("r", 255))
                            g = int(c.get("g", 183))
                            b = int(c.get("b", 3))
                            colors.append((r, g, b))
                            mat_indices.append(max(0, min(255, int(entry.get("id", i)))))
                        else:
                            colors.append((0, 0, 0))
                            mat_indices.append(255)
                    print(f"[MATRIX 16x16] Float {float_id} ({flt.get('name', '')}): {len(win_leds)} Windowed + {len(glow_leds)} Backlit = {act_count} active LEDs.")
                else:
                    leds = p_data.get("leds", [])
                    if leds:
                        act_count = min(100, len(leds))
                        win_count = act_count
                        for i in range(256):
                            if i < len(leds):
                                led_entry = leds[i]
                                c = led_entry.get("color", {})
                                r = int(c.get("r", 255))
                                g = int(c.get("g", 183))
                                b = int(c.get("b", 3))
                                colors.append((r, g, b))
                                mat_indices.append(i % 256)
                            else:
                                colors.append((0, 0, 0))
                                mat_indices.append(255)
            except Exception as pe:
                print(f"[WARN] Error reading {preset_rel} for Float {float_id}: {pe}")

        if len(colors) < 256:
            colors = colors + [(0, 0, 0)] * (256 - len(colors))
        if len(mat_indices) < 256:
            mat_indices = mat_indices + [255] * (256 - len(mat_indices))

        palettes_by_float[float_id] = colors
        is_matrix_by_float[float_id] = is_mat
        active_count_by_float[float_id] = act_count
        window_count_by_float[float_id] = win_count
        matrix_indices_by_float[float_id] = mat_indices
        solo_cues_by_float[float_id] = parsed_cues
        solo_loop_ms_by_float[float_id] = loop_ms

    lines = [
        "#ifndef FLEET_PALETTES_H",
        "#define FLEET_PALETTES_H",
        "",
        "#include <FastLED.h>",
        "",
        "#define HAS_DEFAULT_FLOAT_PALETTES 1",
        "#define HAS_FLEET_MATRIX_CONFIG 1",
        "",
        "// 16x16 BTF Matrix Mode flags, active LED counts, & windowed LED counts per float (Floats 1..7 -> indices 0..6)",
        "const uint8_t PROGMEM FLOAT_IS_MATRIX_16X16[7] = { " + ", ".join(str(is_matrix_by_float.get(fid, 0)) for fid in range(1, 8)) + " };",
        "const uint8_t PROGMEM FLOAT_ACTIVE_LED_COUNT[7] = { " + ", ".join(str(active_count_by_float.get(fid, 100)) for fid in range(1, 8)) + " };",
        "const uint8_t PROGMEM FLOAT_MATRIX_WINDOW_COUNT[7] = { " + ", ".join(str(window_count_by_float.get(fid, 100)) for fid in range(1, 8)) + " };",
        "",
        "// Physical 16x16 serpentine matrix indices (0..255) for active Windowed + Backlit LEDs",
        "const uint8_t PROGMEM FLOAT_MATRIX_INDICES[7][256] = {"
    ]

    for fid in range(1, 8):
        flt_meta = next((f for f in FLOATS if f["id"] == fid), {"name": f"Float {fid}"})
        m_idxs = matrix_indices_by_float.get(fid, [i for i in range(256)])
        idx_str = ", ".join(str(v) for v in m_idxs[:256])
        close_comma = "," if fid < 7 else ""
        lines.append(f"    {{ {idx_str} }}{close_comma} // Float {fid}: {flt_meta['name']}")

    lines.extend([
        "};",
        "",
        "// Authentic default background graphic colors for all 7 floats (256 LEDs capacity)",
        "// Automatically synchronized from active fleet presets by build_fleet_binaries.py",
        "// Used for 📸 Castle Photo Mode and default float palettes",
        "const CRGB PROGMEM DEFAULT_FLOAT_PALETTES[7][256] = {"
    ])

    for fid in range(1, 8):
        flt_meta = next((f for f in FLOATS if f["id"] == fid), {"name": f"Float {fid}"})
        lines.append(f"    // Float {fid}: {flt_meta['name']}")
        lines.append("    {")
        f_colors = palettes_by_float.get(fid, [(0, 0, 0)] * 256)
        for i, (r, g, b) in enumerate(f_colors[:256]):
            comma = "," if i < 255 else ""
            lines.append(f"        CRGB({r}, {g}, {b}){comma}")
        close_comma = "," if fid < 7 else ""
        lines.append(f"    }}{close_comma}")

    lines.append("};")
    lines.append("")
    if f1_back_active > 0:
        lines.extend([
            "// Float 1 Dual-Panel Back Matrix (Casey Jr. Locomotive on Back of Title Drum Leader)",
            "#define HAS_FLOAT1_BACK_MATRIX 1",
            f"#define FLOAT1_BACK_MATRIX_ACTIVE_COUNT {f1_back_active}",
            f"#define FLOAT1_BACK_MATRIX_WINDOW_COUNT {f1_back_win}",
            "const uint8_t PROGMEM FLOAT1_BACK_MATRIX_INDICES[256] = { " + ", ".join(str(v) for v in f1_back_indices[:256]) + " };",
            "const CRGB PROGMEM FLOAT1_BACK_PALETTE[256] = {"
        ])
        for i, (r, g, b) in enumerate(f1_back_colors[:256]):
            comma = "," if i < 255 else ""
            lines.append(f"    CRGB({r}, {g}, {b}){comma}")
        lines.append("};")
        lines.append("")

    # Per-Float 90s Solo Show Cues (each float ROM plays its OWN saved Solo Show!)
    lines.extend([
        "// Per-Float Autonomous Solo Show Cue Sequences (Floats 1..7 -> indices 0..6)",
        "#define HAS_FLEET_SOLO_CUES 1",
        "#define FLEET_MAX_SOLO_CUES 16",
        "struct FleetSoloCue {",
        "    uint32_t startMs;",
        "    uint32_t endMs;",
        "    uint8_t effect;",
        "    uint16_t speedBpm;",
        "};",
        "const uint32_t PROGMEM FLOAT_SOLO_LOOP_MS[7] = { " + ", ".join(str(solo_loop_ms_by_float.get(fid, 90000)) for fid in range(1, 8)) + " };",
        "const uint8_t PROGMEM FLOAT_SOLO_CUE_COUNT[7] = { " + ", ".join(str(len(solo_cues_by_float.get(fid, []))) for fid in range(1, 8)) + " };",
        "const FleetSoloCue PROGMEM FLOAT_SOLO_CUES[7][FLEET_MAX_SOLO_CUES] = {"
    ])
    for fid in range(1, 8):
        flt_meta = next((f for f in FLOATS if f["id"] == fid), {"name": f"Float {fid}"})
        cues = solo_cues_by_float.get(fid, [])
        padded = list(cues[:16]) + [(0, 0, 0, 120)] * (16 - len(cues[:16]))
        cue_str = ", ".join(f"{{ {s}, {e}, {ef}, {bp} }}" for (s, e, ef, bp) in padded)
        close_comma = "," if fid < 7 else ""
        lines.append(f"    {{ {cue_str} }}{close_comma} // Float {fid}: {flt_meta['name']}")
    lines.append("};")
    lines.append("")
    if f1_back_cues:
        padded_bc = list(f1_back_cues[:16]) + [(0, 0, 0, 120)] * (16 - len(f1_back_cues[:16]))
        bc_str = ", ".join(f"{{ {s}, {e}, {ef}, {bp} }}" for (s, e, ef, bp) in padded_bc)
        lines.extend([
            "#define HAS_FLOAT1_BACK_SOLO_CUES 1",
            f"#define FLOAT1_BACK_SOLO_LOOP_MS {f1_back_loop_ms}",
            f"#define FLOAT1_BACK_SOLO_CUE_COUNT {len(f1_back_cues)}",
            f"const FleetSoloCue PROGMEM FLOAT1_BACK_SOLO_CUES[16] = {{ {bc_str} }};",
            ""
        ])
    lines.append("#endif // FLEET_PALETTES_H")
    lines.append("")

    header_content = "\n".join(lines)

    target_paths = [
        os.path.join(INCLUDE_DIR, "fleet_palettes.h"),
        os.path.join(BASE_DIR, "arduino", "MSEP_Costume", "fleet_palettes.h")
    ]

    for tp in target_paths:
        os.makedirs(os.path.dirname(tp), exist_ok=True)
        with open(tp, "w", encoding="utf-8") as out_f:
            out_f.write(header_content)

    print(f"[OK] Synchronized fleet_palettes.h for all 7 floats from active presets.")
    return True

def write_float_config(float_id, fleet_build=True):
    os.makedirs(INCLUDE_DIR, exist_ok=True)
    config_file = os.path.join(INCLUDE_DIR, "float_config.h")
    fleet_def = "\n#define FLEET_BUILD 1\n" if fleet_build else "\n"
    content = f"""#ifndef FLOAT_CONFIG_H
#define FLOAT_CONFIG_H

// Auto-generated dedicated float identity
#ifndef COMPILED_FLOAT_ID
#define COMPILED_FLOAT_ID {float_id}
#endif
#ifndef COSTUME_FULL_562_MODE
#define COSTUME_FULL_562_MODE 1
#endif
{fleet_def}
#endif // FLOAT_CONFIG_H
"""
    with open(config_file, "w", encoding="utf-8") as f:
        f.write(content)

def build_binary(float_id=0):
    write_float_config(float_id, fleet_build=True)
    cmd = [sys.executable, "-m", "platformio", "run"]
    res = subprocess.run(cmd, cwd=BASE_DIR, capture_output=True, text=True)
    if res.returncode != 0:
        print(f"[ERROR] Build failed for Float {float_id}:\n{res.stderr or res.stdout}")
        return False
    
    os.makedirs(FIRMWARE_DIR, exist_ok=True)
    # Copy bootloader and partitions
    src_bl = os.path.join(PIO_BUILD_DIR, "bootloader.bin")
    src_pt = os.path.join(PIO_BUILD_DIR, "partitions.bin")
    src_fw = os.path.join(PIO_BUILD_DIR, "firmware.bin")

    if os.path.exists(src_bl):
        shutil.copy2(src_bl, os.path.join(FIRMWARE_DIR, "bootloader.bin"))
    if os.path.exists(src_pt):
        shutil.copy2(src_pt, os.path.join(FIRMWARE_DIR, "partitions.bin"))
    
    bin_name = f"firmware_float{float_id}.bin" if float_id > 0 else "firmware.bin"
    target_fw = os.path.join(FIRMWARE_DIR, bin_name)
    shutil.copy2(src_fw, target_fw)

    # Manifest
    float_name = "Generic / Auto"
    for f in FLOATS:
        if f["id"] == float_id:
            float_name = f"{f['name']} ({f['role']})"
            break

    manifest = {
        "name": f"MSEP Costume - {float_name}",
        "version": "1.0.0",
        "new_install_prompt_erase": False,
        "builds": [
            {
                "chipFamily": "ESP32",
                "parts": [
                    {"path": "bootloader.bin", "offset": 4096},
                    {"path": "partitions.bin", "offset": 32768},
                    {"path": bin_name, "offset": 65536}
                ]
            }
        ]
    }
    manifest_name = f"manifest_float{float_id}.json" if float_id > 0 else "manifest.json"
    manifest_path = os.path.join(FIRMWARE_DIR, manifest_name)
    with open(manifest_path, "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2)

    print(f"[OK] Successfully built Float {float_id} -> {bin_name} & {manifest_name}")
    return True

def build_panel_test():
    print("[*] Building Universal Panel Test Firmware (Warm White + Sparkle)...")
    cmd = [sys.executable, "-m", "platformio", "run", "-e", "panel_test"]
    res = subprocess.run(cmd, cwd=BASE_DIR, capture_output=True, text=True)
    if res.returncode != 0:
        print(f"[ERROR] Panel test build failed:\n{res.stderr or res.stdout}")
        return False

    os.makedirs(FIRMWARE_DIR, exist_ok=True)
    assets_dir = os.path.join(BASE_DIR, "assets")
    os.makedirs(assets_dir, exist_ok=True)

    test_build_dir = os.path.join(BASE_DIR, ".pio", "build", "panel_test")
    src_fw = os.path.join(test_build_dir, "firmware.bin")
    if not os.path.exists(src_fw):
        print(f"[ERROR] Compiled binary not found at {src_fw}")
        return False

    # Copy to firmware/ and assets/
    shutil.copy2(src_fw, os.path.join(FIRMWARE_DIR, "firmware_panel_test.bin"))
    shutil.copy2(src_fw, os.path.join(assets_dir, "firmware_warm_white_sparkle_test.bin"))
    shutil.copy2(src_fw, os.path.join(assets_dir, "panel_test_warm_white.bin"))

    manifest = {
        "name": "MSEP Costume - Universal Panel Test (Warm White + Sparkles)",
        "version": "1.0.0",
        "new_install_prompt_erase": False,
        "builds": [
            {
                "chipFamily": "ESP32",
                "parts": [
                    {"path": "bootloader.bin", "offset": 4096},
                    {"path": "partitions.bin", "offset": 32768},
                    {"path": "firmware_panel_test.bin", "offset": 65536}
                ]
            }
        ]
    }
    manifest_path = os.path.join(FIRMWARE_DIR, "manifest_panel_test.json")
    with open(manifest_path, "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2)

    print("[OK] Successfully built Panel Test Firmware -> firmware_panel_test.bin, assets/firmware_warm_white_sparkle_test.bin & manifest_panel_test.json")
    return True

def build_all():
    print("==================================================")
    print(" Building MSEP Costume ROM Binaries for All Floats")
    print("==================================================")
    
    # 1. Synchronize fleet_palettes.h from active presets
    sync_fleet_palettes()

    # 2. Build Generic and all 7 dedicated float binaries
    build_binary(0)
    for flt in FLOATS:
        build_binary(flt["id"])
        
    # Reset float_config.h back to 0 (generic/NVS mode) after dedicated builds complete
    write_float_config(0, fleet_build=False)

    # 3. Build Universal Panel Test Firmware
    build_panel_test()

    print("==================================================")
    print(" Finished building all 7 float ROM binaries & panel test firmware!")
    print("==================================================")

if __name__ == "__main__":
    if len(sys.argv) > 1:
        arg = sys.argv[1].lower()
        if arg in ["test", "panel_test", "warm_white"]:
            build_panel_test()
        elif arg.isdigit():
            fid = int(arg)
            if fid == 0 or any(f["id"] == fid for f in FLOATS):
                sync_fleet_palettes()
                build_binary(fid)
                write_float_config(0, fleet_build=False)
    else:
        build_all()

