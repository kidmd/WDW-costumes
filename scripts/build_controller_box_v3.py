"""
Parametric 3D CAD Generator — WDW 10K MSEP Controller Box (V3 Snap-Fit 3-Button).

Hardware layout (from hardware-in-hand session):
  1. 38-pin ESP32 DevKit (~54 x 28 mm) on perfboard with headers (~35 x 64 mm est.),
     USB port exposed on -Y short edge ("ESP").
  2. 25 x 27 mm 5V Boost+Charger board on 2nd-story insulating bridge shelf over
     the -Y USB end (leaving ESP32 antenna at +Y open), USB-C exposed on -Y ("CHG").
  3. Three (3) 12x12mm tactile switches with snap-on plastic caps (~11-12mm) on a
     90-degree vertical perfboard along the +X long side, with protective collars.
  4. +Y short edge (opposite USB): 2-pin JST LiPo socket cutout (on perfboard edge)
     + 3-pin JST LED wire clamshell U-notch with internal strain-relief bollards.
  5. Tool-free Snap-Fit Lid (zero M3 screws) with 4 compliant snap-hook latches,
     perfboard hold-down posts, and 2-color Pete's Dragon PETG inlay.
"""

from __future__ import annotations

import json
from pathlib import Path
import zipfile

import cv2
import manifold3d as m3d
import numpy as np
from PIL import Image
import trimesh


CFG = {
    # Overall outer envelope (64 x 80 x 36 mm — accommodates 8.5mm female headers under ESP32!)
    "outer_w": 64.0,          # X width
    "outer_l": 80.0,          # Y length (fits 70mm perfboard + 2-pin JST + 3-pin bollards)
    "base_h": 33.0,           # Z height of base tub (clears ESP32 on 8.5mm headers + V713 shelf)
    "lid_h": 3.0,             # Z thickness of lid plate (total height = 36.0 mm)
    "wall": 2.4,              # Perimeter wall thickness
    "floor": 2.2,             # Bottom floor thickness
    "corner_r": 8.0,          # Outer corner fillet radius (FlipBelt-friendly)

    # Snap-fit lid lip & compliant hook latches (no screws!)
    "lip_h": 1.8,             # Inner registration lip height
    "lip_clearance": 0.25,    # XY gap between lid lip and inner wall
    "snap_overhang": 0.75,    # Snap bead protrusion into wall groove
    "snap_w": 10.0,           # Width of each snap-hook tab
    "snap_z_from_top": 3.8,   # Groove center below base rim

    # Zone A: Main Perfboard (35 x 70 mm) + 38-pin ESP32 on 8.5mm female headers
    "perf_w": 35.6,           # 35mm perfboard + 0.6mm tolerance
    "perf_l": 70.8,           # 70mm perfboard + 0.8mm tolerance
    "perf_x": -10.0,          # Shifted left (-X) to give +X button daughterboard clean room
    "esp_w": 28.0,            # 38-pin ESP32 width
    "esp_l": 54.5,            # 38-pin ESP32 length
    "esp_standoff_h": 3.5,    # Clearance under perfboard for solder joints
    "esp_header_h": 8.5,      # Female header socket height between perfboard & ESP32
    "esp_usb_w": 13.0,        # ESP32 USB cutout width on -Y
    "esp_usb_h": 8.0,         # Cutout height
    "esp_usb_z_center": 18.9, # 7.3mm perf top + 8.5mm header + 1.6mm PCB + 1.5mm half-USB

    # Zone B: 2nd-Story Insulating Shelf + 21x25mm V713 Boost+Charger (clears ESP32 on 8.5mm headers!)
    "shelf_z": 22.6,          # Z bottom of removable shelf (top = 24.2mm)
    "shelf_thick": 1.6,       # Shelf thickness
    "shelf_len": 28.0,        # Y length of shelf (covers 25mm charger, leaves +Y antenna open)
    "chg_w": 22.2,            # 21mm V713 board + 1.2mm solder/wire tolerance
    "chg_l": 26.2,            # 25mm V713 board + 1.2mm tolerance
    "chg_usb_w": 11.5,        # Charger USB-C cutout width on -Y
    "chg_usb_h": 6.8,         # Cutout height
    "chg_usb_z_center": 27.6, # 24.2mm shelf top + 5.0mm USB-C top - 1.6mm half-port = 27.6mm

    # Zone C: Three (3) 12x12mm Tactile Switches on 50x21mm 90-deg Perfboard (0.1" grid!)
    "btn_hole_d": 14.5,       # Wide 14.5mm hole so snap-on caps can be pushed onto stems from outside
    "btn_spacing": 17.78,     # Exact 0.70 inch (7x 0.1" perfboard pitch) center-to-center
    "btn_first_offset": 8.38, # Exact 0.33 inch from interior face of -Y bracket
    "btn_z_center": 17.04,    # Raised +0.1" (+2.54mm) from 14.5mm per test print
    "btn_guard_od": 21.0,     # Protective collar OD
    "btn_guard_id": 17.4,     # Finger clearance ID
    "btn_guard_protrude": 3.5,# Collar protrusion from +X wall
    "db_w": 50.6,             # 50mm 90-deg button perfboard + 0.6mm tolerance
    "db_h": 21.4,             # 21mm 90-deg button perfboard + 0.4mm tolerance
    "db_x_offset": 10.5,      # Distance inside +X inner wall (clears 12x12mm switch + cap)

    # Zone D: +Y Short Edge — 2-pin JST Socket Cutout (on perfboard) + 3-pin JST LED Wire U-Notch
    "jst2_w": 11.0,           # 2-pin JST-PH socket opening width
    "jst2_h": 8.0,            # 2-pin JST-PH socket opening height
    "jst2_z_center": 10.3,    # Perfboard top (7.3mm) + 3.0mm half-socket = 10.3mm
    "wire_notch_w": 5.2,      # 3-pin JST LED wire U-notch width
    "wire_notch_h": 4.5,      # U-notch depth from top rim
    "led_exit_x": 11.0,       # X position of 3-pin LED wire exit on +Y wall (clear of perfboard)
    "strain_post_r": 2.0,     # Internal strain-relief bollard radius
}


def rounded_rect_cs(w: float, l: float, r: float, segments: int = 32) -> m3d.CrossSection:
    """Create a centered 2D rounded rectangle CrossSection."""
    r = min(r, w / 2.0 - 0.01, l / 2.0 - 0.01)
    hw, hl = w / 2.0 - r, l / 2.0 - r
    pts = []
    for cx, cy, start_deg in [
        (hw, hl, 0),
        (-hw, hl, 90),
        (-hw, -hl, 180),
        (hw, -hl, 270),
    ]:
        for i in range(segments // 4 + 1):
            ang = np.deg2rad(start_deg + i * 90.0 / (segments // 4))
            pts.append([cx + r * np.cos(ang), cy + r * np.sin(ang)])
    return m3d.CrossSection([pts])


def rot_x_90(m: m3d.Manifold) -> m3d.Manifold:
    return m.transform(np.array([[1, 0, 0, 0], [0, 0, -1, 0], [0, 1, 0, 0]], dtype=np.float64))


def rot_y_90(m: m3d.Manifold) -> m3d.Manifold:
    return m.transform(np.array([[0, 0, 1, 0], [0, 1, 0, 0], [-1, 0, 0, 0]], dtype=np.float64))


def rot_x_180(m: m3d.Manifold) -> m3d.Manifold:
    return m.transform(np.array([[1, 0, 0, 0], [0, -1, 0, 0], [0, 0, -1, 0]], dtype=np.float64))


def make_cylinder(height: float, radius: float, circular_segments: int = 32, center: bool = False) -> m3d.Manifold:
    """Pure circular cylinder via CrossSection.circle().extrude() (no stray [-R,-R] vertex)."""
    cyl = m3d.CrossSection.circle(radius, circular_segments).extrude(height)
    if center:
        cyl = cyl.translate([0, 0, -height / 2.0])
    return cyl


def make_cylinder_x(radius: float, length: float, segments: int = 40) -> m3d.Manifold:
    return rot_y_90(make_cylinder(length, radius, circular_segments=segments, center=True))


def make_cylinder_y(radius: float, length: float, segments: int = 40) -> m3d.Manifold:
    return rot_x_90(make_cylinder(length, radius, circular_segments=segments, center=True))


def rounded_slot_y_cutout(w: float, h: float, depth: float) -> m3d.Manifold:
    r = min(w, h) / 2.0 * 0.45
    cs = rounded_rect_cs(w, h, r, segments=24)
    return rot_x_90(cs.extrude(depth, n_divisions=1).translate([0, 0, -depth / 2.0]))


def build_wall_label(text: str, target_h: float, depth: float) -> m3d.Manifold:
    """Render bold block text into a 3D Manifold oriented to engrave into the -Y wall."""
    canvas = np.zeros((160, 480), dtype=np.uint8)
    cv2.putText(canvas, text, (16, 125), cv2.FONT_HERSHEY_SIMPLEX, 3.6, 255, 14, cv2.LINE_AA)
    binary = (canvas > 128).astype(np.uint8)
    cnts, _ = cv2.findContours(binary, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_SIMPLE)
    polys = []
    for cnt in cnts:
        if cv2.contourArea(cnt) < 15:
            continue
        approx = cv2.approxPolyDP(cnt, 0.8, True).reshape(-1, 2)
        if len(approx) >= 3:
            polys.append([[float(x), float(-y)] for x, y in approx])
    cs = m3d.CrossSection(polys, m3d.FillRule.EvenOdd)
    min_x, min_y, max_x, max_y = cs.bounds()
    scale = target_h / max(max_y - min_y, 1e-3)
    cx, cy = (min_x + max_x) / 2.0, (min_y + max_y) / 2.0
    cs = cs.translate([-cx, -cy]).scale([scale, scale])
    return rot_x_90(cs.extrude(depth))


def build_artwork_inlay(png_path: Path, target_w: float, depth: float, lid_h: float) -> m3d.Manifold:
    """Trace an RGBA PNG silhouette into a crisp 3D inlay/engraving Manifold."""
    im = Image.open(png_path).convert("RGBA")
    alpha = (np.array(im)[:, :, 3] > 128).astype(np.uint8)
    cnts, _ = cv2.findContours(alpha, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_SIMPLE)
    polys = []
    for cnt in cnts:
        if cv2.contourArea(cnt) < 40:
            continue
        approx = cv2.approxPolyDP(cnt, 1.4, True).reshape(-1, 2)
        if len(approx) >= 3:
            polys.append([[float(x), float(-y)] for x, y in approx])
    cs = m3d.CrossSection(polys, m3d.FillRule.EvenOdd)
    min_x, min_y, max_x, max_y = cs.bounds()
    scale = target_w / max(max_x - min_x, 1e-3)
    cx, cy = (min_x + max_x) / 2.0, (min_y + max_y) / 2.0
    cs = cs.translate([-cx, -cy]).scale([scale, scale])
    return cs.extrude(depth).translate([0, 3.0, lid_h - depth])


def build_base(c: dict) -> tuple[m3d.Manifold, dict]:
    ow, ol, bh = c["outer_w"], c["outer_l"], c["base_h"]
    wall, floor, cr = c["wall"], c["floor"], c["corner_r"]
    iw, il = ow - 2 * wall, ol - 2 * wall
    ir = max(2.0, cr - wall)

    # 1. Outer shell minus inner cavity
    outer = rounded_rect_cs(ow, ol, cr, 48).extrude(bh)
    cavity = rounded_rect_cs(iw, il, ir, 48).extrude(bh - floor + 1.0).translate([0, 0, floor])
    base = outer - cavity

    # 2. Zone A: Perfboard (~35x64mm) + 38-pin ESP32 bay (shifted left for +X buttons)
    perf_x = c["perf_x"]
    perf_y = -il / 2.0 + c["perf_l"] / 2.0 + 0.6
    esp_x = perf_x
    esp_y = perf_y - (c["perf_l"] - c["esp_l"]) / 2.0 + 1.0
    rail_w, rail_h, rail_l = 2.6, c["esp_standoff_h"], c["perf_l"] - 6.0
    left_rail = m3d.Manifold.cube([rail_w, rail_l, rail_h], center=True).translate([perf_x - c["perf_w"] / 2.0 + 2.0, perf_y, floor + rail_h / 2.0])
    right_rail = m3d.Manifold.cube([rail_w, rail_l, rail_h], center=True).translate([perf_x + c["perf_w"] / 2.0 - 2.0, perf_y, floor + rail_h / 2.0])
    guide_h = rail_h + 3.5
    g_left = m3d.Manifold.cube([2.0, 14.0, guide_h], center=True).translate([perf_x - c["perf_w"] / 2.0 - 1.1, perf_y + 8.0, floor + guide_h / 2.0])
    g_right = m3d.Manifold.cube([2.0, 14.0, guide_h], center=True).translate([perf_x + c["perf_w"] / 2.0 + 1.1, perf_y + 8.0, floor + guide_h / 2.0])
    backstop = m3d.Manifold.cube([c["perf_w"] - 8.0, 2.2, guide_h], center=True).translate([perf_x, perf_y + c["perf_l"] / 2.0 + 1.2, floor + guide_h / 2.0])
    base = base + left_rail + right_rail + g_left + g_right + backstop

    # 3. Zone B: 45-deg chamfered left ledge + internal right-side support pillar + rear +Y shelf backstops
    #    (prevents the entire shelf from sliding backwards when plugging in the USB-C cable!)
    shelf_y = -il / 2.0 + c["shelf_len"] / 2.0 + 0.6
    shelf_z = c["shelf_z"]
    shelf_back_y = shelf_y + c["shelf_len"] / 2.0 + 0.35
    backstop_y_len = 2.2
    backstop_top_z = shelf_z + c["shelf_thick"] + 1.2
    ledge_w, ledge_h = 3.0, 3.0
    ledge_y_start = shelf_y - (c["shelf_len"] - 6.0) / 2.0
    ledge_y_end = shelf_back_y + backstop_y_len
    ledge_l_full = ledge_y_end - ledge_y_start
    ledge_cs_l = m3d.CrossSection([[[0, -ledge_h], [ledge_w, 0], [0, 0]]])
    ledge_left = rot_x_90(ledge_cs_l.extrude(ledge_l_full)).translate([-iw / 2.0, ledge_y_end, shelf_z])
    stop_left = m3d.Manifold.cube([ledge_w, backstop_y_len, backstop_top_z - shelf_z], center=True).translate(
        [-iw / 2.0 + ledge_w / 2.0, shelf_back_y + backstop_y_len / 2.0, shelf_z + (backstop_top_z - shelf_z) / 2.0]
    )
    # Internal support pillar in the gap between main perfboard (+7.8mm) and button backing ribs (+15.2mm)
    shelf_pillar_x = 11.5
    pillar_l = c["shelf_len"] - 6.0
    shelf_pillar = m3d.Manifold.cube([3.2, pillar_l, shelf_z - floor + 0.5], center=True).translate(
        [shelf_pillar_x, shelf_y, floor - 0.5 + (shelf_z - floor + 0.5) / 2.0]
    )
    stop_pillar = m3d.Manifold.cube([3.2, backstop_y_len, backstop_top_z - floor + 0.5], center=True).translate(
        [shelf_pillar_x, shelf_back_y + backstop_y_len / 2.0, floor - 0.5 + (backstop_top_z - floor + 0.5) / 2.0]
    )
    base = base + ledge_left + stop_left + shelf_pillar + stop_pillar
    chg_x = perf_x
    chg_y = -il / 2.0 + c["chg_l"] / 2.0 + 0.6

    # 4. Zone C: Three (3) Tactile Buttons on +X Long Side + 90-deg Daughterboard Card Slot
    # Exact 0.1" grid alignment: first button 0.33" (8.38mm) from -Y bracket interior, then 0.70" (17.78mm) spacing!
    db_w, db_h, db_t = c["db_w"], c["db_h"], 2.0
    p_bot_inner_y = -db_w / 2.0 + 1.2
    b1_y = p_bot_inner_y + c["btn_first_offset"]
    btn_ys = [b1_y, b1_y + c["btn_spacing"], b1_y + 2.0 * c["btn_spacing"]]
    btn_z = c["btn_z_center"]
    guard_add = []
    btn_holes = []
    prot = c["btn_guard_protrude"]
    for i, by_pos in enumerate(btn_ys):
        if i >= 1:
            guard_len = prot + 1.0
            guard_outer = make_cylinder_x(c["btn_guard_od"] / 2.0, guard_len, 40).translate(
                [ow / 2.0 + prot / 2.0 - 0.5, by_pos, btn_z]
            )
            gusset_cs = m3d.CrossSection([[[-0.5, -prot - 0.5], [prot, 0.0], [prot, 6.0], [-0.5, 6.0]]])
            gusset_w = c["btn_guard_od"]
            gusset = gusset_cs.extrude(gusset_w).transform(
                np.array([[1, 0, 0, 0], [0, 0, 1, 0], [0, 1, 0, 0]], dtype=np.float64)
            ).translate([ow / 2.0, by_pos - gusset_w / 2.0, btn_z - c["btn_guard_od"] / 2.0 + 0.2])
            guard_inner = make_cylinder_x(c["btn_guard_id"] / 2.0, guard_len + 2.0, 40).translate(
                [ow / 2.0 + prot / 2.0, by_pos, btn_z]
            )
            guard_add.append((guard_outer + gusset) - guard_inner)
        btn_holes.append(
            make_cylinder_x(c["btn_hole_d"] / 2.0, wall + 6.0, 36).translate([ow / 2.0 - wall / 2.0, by_pos, btn_z])
        )

    # Dovetail Sliding Shutter Track over Power Button (Y = b1_y) with generous 1.2mm vertical & 0.8mm depth clearance!
    track_y_min, track_y_max = b1_y - 16.0, b1_y + 9.5
    track_len = track_y_max - track_y_min
    # Lower rail groove floor at btn_z - 9.0, Upper rail bottom at btn_z + 9.0 -> 18.0mm clear height for 16.8mm slider!
    rail_prof_bot = m3d.CrossSection([[[-0.5, -3.2], [4.2, 0.0], [4.2, 2.4], [3.0, 2.4], [1.8, 1.2], [-0.5, 1.2]]])
    rail_bot = rot_x_90(rail_prof_bot.extrude(track_len)).translate(
        [ow / 2.0, track_y_max, btn_z - 10.2]
    )
    # Upper rail: flat-bottomed 2.8mm-spaced lip (3.0mm pocket depth for 2.0mm slider)
    rail_prof_top = m3d.CrossSection([[[-0.5, 0.0], [3.0, 0.0], [3.0, 2.0], [-0.5, 5.2]]])
    rail_top = rot_x_90(rail_prof_top.extrude(track_len)).translate(
        [ow / 2.0, track_y_max, btn_z + 9.0]
    )
    # Right end-stop (+Y end of track) with 45-deg bottom taper
    stop_prof = m3d.CrossSection([[[-0.5, -3.6], [4.0, 0.0], [4.0, 19.2], [-0.5, 19.2]]])
    track_stop = rot_x_90(stop_prof.extrude(2.0)).translate([ow / 2.0, track_y_max + 1.5, btn_z - 10.2])
    # Captive -Y end snap-stop & closed-lock detent ridge
    stop_cs = m3d.CrossSection([[[0.0, 0.0], [0.9, 0.9], [0.9, 1.8], [0.0, 1.8]]])
    captive_stop = stop_cs.extrude(6.0).translate([ow / 2.0, track_y_min, btn_z - 3.0])
    detent_cs = m3d.CrossSection([[[-0.2, -1.0], [0.85, 0.0], [0.85, 7.0], [-0.2, 7.0]]])
    detent_ridge = rot_x_90(detent_cs.extrude(1.3)).translate([ow / 2.0, b1_y - 8.2, btn_z - 3.5])
    guard_add.extend([rail_bot, rail_top, track_stop, captive_stop, detent_ridge])
    base = base + m3d.Manifold.compose(guard_add)

    # 90-deg Vertical Button Perfboard Slot along +X inner wall (compact 2.8mm brackets to clear +Y switch)
    db_x = iw / 2.0 - c["db_x_offset"]
    slot_h = db_h + 1.0
    p_bot = m3d.Manifold.cube([6.5, 2.8, slot_h], center=True).translate([db_x, p_bot_inner_y - 1.4, floor + slot_h / 2.0])
    p_top = m3d.Manifold.cube([6.5, 2.8, slot_h], center=True).translate([db_x, db_w / 2.0 + 0.2, floor + slot_h / 2.0])
    slot_cut = m3d.Manifold.cube([db_t, db_w + 2.0, slot_h + 1.0], center=True).translate([db_x, 0, floor + slot_h / 2.0 + 1.0])
    back_ribs = [
        m3d.Manifold.cube([2.4, 6.0, slot_h], center=True).translate([db_x - db_t / 2.0 - 2.6, by_pos, floor + slot_h / 2.0])
        for by_pos in btn_ys
    ]
    base = base + (p_bot + p_top - slot_cut) + m3d.Manifold.compose(back_ribs)

    # 5. Zone D: +Y Short Edge — 3-pin LED Strain-Relief Bollards
    led_x = c["led_exit_x"]
    sr_r, sr_h = c["strain_post_r"], bh - floor - 2.0
    p_led_1 = make_cylinder(sr_h, sr_r, 24).translate([led_x - 4.5, il / 2.0 - 4.5, floor])
    p_led_2 = make_cylinder(sr_h, sr_r, 24).translate([led_x + 4.5, il / 2.0 - 4.5, floor])
    base = base + p_led_1 + p_led_2

    # 6. Subtract cutouts: -Y USBs + labels, +X button holes, +Y 2-pin JST socket & 3-pin U-notch, snap-fit grooves
    esp_usb_cut = rounded_slot_y_cutout(c["esp_usb_w"], c["esp_usb_h"], wall + 6.0).translate(
        [esp_x, -ol / 2.0 + wall / 2.0, c["esp_usb_z_center"]]
    )
    chg_usb_cut = rounded_slot_y_cutout(c["chg_usb_w"], c["chg_usb_h"], wall + 6.0).translate(
        [chg_x, -ol / 2.0 + wall / 2.0, c["chg_usb_z_center"]]
    )
    lbl_depth = 0.6
    lbl_chg = build_wall_label("CHG", 4.8, lbl_depth + 0.5).translate([11.5, -ol / 2.0 + lbl_depth, c["chg_usb_z_center"]])
    lbl_esp = build_wall_label("ESP", 4.8, lbl_depth + 0.5).translate([11.5, -ol / 2.0 + lbl_depth, c["esp_usb_z_center"]])

    # +Y 2-pin JST socket cutout (3mm inward from right edge when facing +Y back wall = -X side of perfboard)
    jst2_x = perf_x - c["perf_w"] / 2.0 + 3.0 + 4.0  # 3mm edge offset + ~4mm half-socket
    jst2_cut = rounded_slot_y_cutout(c["jst2_w"], c["jst2_h"], wall + 6.0).translate(
        [jst2_x, ol / 2.0 - wall / 2.0, c["jst2_z_center"]]
    )
    # +Y 3-pin JST LED wire U-notch at rim
    nw, nh = c["wire_notch_w"], c["wire_notch_h"]
    led_notch_cyl = make_cylinder_y(nw / 2.0, wall + 6.0, 24).translate([led_x, ol / 2.0 - wall / 2.0, bh - nh + nw / 2.0])
    led_notch_rect = m3d.Manifold.cube([nw, wall + 6.0, nh], center=True).translate([led_x, ol / 2.0 - wall / 2.0, bh - nh / 2.0 + nw / 4.0])

    # Snap-fit retention grooves on -X and +X inner walls (overlap 0.5mm past inner wall to avoid coplanar faces)
    snap_ys = [-24.0, 24.0]
    snap_z = bh - c["snap_z_from_top"]
    snap_grooves = []
    for sy in snap_ys:
        snap_grooves.append(m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.8], center=True).translate([-iw / 2.0 - 0.3, sy, snap_z]))
    for sy in [-28.5, 28.5]:
        snap_grooves.append(m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.8], center=True).translate([iw / 2.0 + 0.3, sy, snap_z]))

    cutouts = m3d.Manifold.compose(
        btn_holes + snap_grooves + [esp_usb_cut, chg_usb_cut, lbl_chg, lbl_esp, jst2_cut, led_notch_cyl, led_notch_rect]
    )
    base = base - cutouts

    meta = {
        "perf_center": [perf_x, perf_y],
        "esp_center": [esp_x, esp_y],
        "chg_center": [chg_x, chg_y],
        "btn_ys": btn_ys,
        "db_x": db_x,
        "jst2_x": jst2_x,
        "led_exit_x": led_x,
    }
    return base, meta


def build_power_slider() -> m3d.Manifold:
    """Build the sliding shutter door for the Power button (prints flat at Z=0, 16.8mm tall x 15.5mm long x 2.0mm thick)."""
    door_len = 15.5
    # 16.8mm tall (-8.4 to +8.4) fits cleanly inside the 18.0mm rail gap!
    prof = m3d.CrossSection([[[-8.4, 0.0], [7.2, 0.0], [8.4, 2.0], [-7.2, 2.0]]])
    # Wait: bottom edge is 45-deg dovetail (wider at wall [-8.4, 0.0] -> [-7.2, 2.0]? No, top is flat at +8.4!)
    prof = m3d.CrossSection([[[-8.4, 0.0], [8.0, 0.0], [8.0, 2.0], [-7.2, 2.0]]])
    door_flat = rot_x_90(prof.extrude(door_len)).translate([0, 2.0, 0])
    grip = m3d.Manifold.cube([2.0, 10.0, 1.2], center=True).translate([-5.0, -door_len / 2.0, 2.6])
    return door_flat + grip


def build_shelf(c: dict, meta: dict) -> m3d.Manifold:
    ow, ol, wall = c["outer_w"], c["outer_l"], c["wall"]
    iw, il = ow - 2 * wall, ol - 2 * wall
    clr = 0.4
    # Shelf spans from -X inner wall (-29.2mm) to +13.0mm (resting on internal pillar at X=11.5mm, clearing 90-deg perfboard!)
    x_min = -iw / 2.0 + clr
    x_max = 13.0
    sw = x_max - x_min
    sx_center = (x_min + x_max) / 2.0
    sl, st = c["shelf_len"], c["shelf_thick"]
    shelf_y = -il / 2.0 + sl / 2.0 + 0.6

    plate = m3d.Manifold.cube([sw, sl, st], center=True).translate([sx_center, shelf_y, st / 2.0])
    cx, cy = meta["chg_center"]
    rail_h = 2.6
    # Side retaining rails
    r1 = m3d.Manifold.cube([1.8, c["chg_l"], rail_h], center=True).translate([cx - c["chg_w"] / 2.0 - 0.9, cy, st + rail_h / 2.0])
    r2 = m3d.Manifold.cube([1.8, c["chg_l"], rail_h], center=True).translate([cx + c["chg_w"] / 2.0 + 0.9, cy, st + rail_h / 2.0])
    # Two semicircular locking pegs that engage the V713 board's side notches!
    peg_l = make_cylinder(rail_h, 1.35, 20).translate([cx - c["chg_w"] / 2.0 + 0.3, cy, st])
    peg_r = make_cylinder(rail_h, 1.35, 20).translate([cx + c["chg_w"] / 2.0 - 0.3, cy, st])
    # Split rear backstop (leaves center gap for bottom-edge output wires!) + 45-deg snap-over lips
    back_l = m3d.Manifold.cube([5.5, 1.8, rail_h], center=True).translate([cx - c["chg_w"] / 2.0 + 2.0, cy + c["chg_l"] / 2.0 + 0.9, st + rail_h / 2.0])
    back_r = m3d.Manifold.cube([5.5, 1.8, rail_h], center=True).translate([cx + c["chg_w"] / 2.0 - 2.0, cy + c["chg_l"] / 2.0 + 0.9, st + rail_h / 2.0])
    # 45-deg sloped snap-over lips (Z = st+1.65 to st+2.45, protruding 0.7mm toward -Y over PCB rear corners)
    lip_cs = m3d.CrossSection([[[0.0, 0.0], [0.0, 0.9], [-0.7, 0.9], [-0.7, 0.7]]])
    lip_raw = lip_cs.extrude(5.5).transform(
        np.array([[0, 0, 1, 0], [1, 0, 0, 0], [0, 1, 0, 0]], dtype=np.float64)
    )
    snap_lip_l = lip_raw.translate([cx - c["chg_w"] / 2.0 - 0.75, cy + c["chg_l"] / 2.0 + 0.05, st + 1.65])
    snap_lip_r = lip_raw.translate([cx + c["chg_w"] / 2.0 - 4.75, cy + c["chg_l"] / 2.0 + 0.05, st + 1.65])

    shelf = plate + r1 + r2 + peg_l + peg_r + back_l + back_r + snap_lip_l + snap_lip_r

    # Relief cutouts for V713 solder blobs:
    # 1) 3 side-edge solder reliefs on -X rail (2 toward USB-C end above notch, 1 near +Y corner)
    side_relief_ys = [cy - 9.0, cy - 3.8, cy + 9.5]
    side_cuts = [
        m3d.Manifold.cube([3.6, 4.2, rail_h + st + 1.0], center=True).translate(
            [cx - c["chg_w"] / 2.0 - 0.6, sy, (st + rail_h) / 2.0 + 0.5]
        )
        for sy in side_relief_ys
    ]
    # 2) Underside solder blob relief slot (for the 2x 3mm dia x 1.5mm deep blobs at the +Y bottom edge)
    under_cut = m3d.Manifold.cube([14.0, 5.2, st + 2.0], center=True).translate(
        [cx, cy + c["chg_l"] / 2.0 - 2.6, st / 2.0]
    )
    return shelf - m3d.Manifold.compose(side_cuts + [under_cut])


def build_lid(c: dict, meta: dict) -> m3d.Manifold:
    ow, ol, lh = c["outer_w"], c["outer_l"], c["lid_h"]
    wall, cr = c["wall"], c["corner_r"]
    iw, il = ow - 2 * wall, ol - 2 * wall
    ir = max(2.0, cr - wall)

    lid = rounded_rect_cs(ow, ol, cr, 48).extrude(lh)

    # Inner registration lip
    clr = c["lip_clearance"]
    lip_outer = rounded_rect_cs(iw - 2 * clr, il - 2 * clr, max(1.5, ir - clr), 48).extrude(c["lip_h"])
    lip_inner = rounded_rect_cs(iw - 2 * clr - 3.2, il - 2 * clr - 3.2, max(1.0, ir - clr - 1.6), 48).extrude(c["lip_h"] + 1.0)
    lip = (lip_outer - lip_inner).translate([0, 0, -c["lip_h"]])
    # Trim lip over 3-pin LED wire exit on +Y
    trim_led = m3d.Manifold.cube([c["wire_notch_w"] + 1.2, 6.0, c["lip_h"] + 2.0], center=True).translate(
        [meta["led_exit_x"], il / 2.0 - 1.0, -c["lip_h"] / 2.0]
    )
    lid = lid + (lip - trim_led)

    # 4 Compliant Snap-Hook Latches (2 on -X at ±24mm, 2 on +X at ±28.5mm)
    hook_drop = c["snap_z_from_top"] + 1.5
    hooks = []
    for side, x_edge, ys in [(-1, -iw / 2.0 + clr, [-24.0, 24.0]), (1, iw / 2.0 - clr, [-28.5, 28.5])]:
        for sy in ys:
            arm = m3d.Manifold.cube([1.6, c["snap_w"], hook_drop], center=True).translate(
                [x_edge - side * 0.8, sy, -hook_drop / 2.0]
            )
            # Triangular snap bead facing outward into wall groove (ensure CCW winding!)
            pts = [[0.0, -1.2], [side * c["snap_overhang"], 0.0], [0.0, 1.0]]
            if side < 0:
                pts.reverse()
            bead_cs = m3d.CrossSection([pts])
            bead = rot_x_90(bead_cs.extrude(c["snap_w"])).translate(
                [x_edge - side * 0.1, sy + c["snap_w"] / 2.0, -c["snap_z_from_top"]]
            )
            hooks.append(arm + bead)
    lid = lid + m3d.Manifold.compose(hooks)

    # Perfboard Hold-Down Posts (clamps perfboard on -X/+X margins behind the 28mm shelf)
    perf_top_z = c["floor"] + c["esp_standoff_h"] + 1.6 + 0.3
    post_len = c["base_h"] - perf_top_z
    px_c = meta["perf_center"][0]
    px_off = c["perf_w"] / 2.0 - 1.7
    hold_posts = []
    for px in [px_c - px_off, px_c + px_off]:
        for py in [meta["perf_center"][1] + 4.0, meta["perf_center"][1] + c["perf_l"] / 2.0 - 4.0]:
            hold_posts.append(make_cylinder(post_len, 1.8, 20).translate([px, py, -post_len]))

    # Shelf & V713 Hold-Down Posts (locks orange shelf wings + clamps V713 steel USB-C shell!)
    shelf_top_z = c["shelf_z"] + c["shelf_thick"] + 0.3
    shelf_post_len = c["base_h"] - shelf_top_z
    cx, cy = meta["chg_center"]
    hold_posts.append(make_cylinder(shelf_post_len, 1.8, 20).translate([-25.0, cy, -shelf_post_len]))
    hold_posts.append(make_cylinder(shelf_post_len, 1.8, 20).translate([9.0, cy, -shelf_post_len]))
    # Clamp directly onto V713 steel USB-C shell (top of USB-C = shelf_top + 5.0mm = 26.1mm)
    usbc_top_z = c["shelf_z"] + c["shelf_thick"] + 5.0 + 0.2
    usbc_post_len = c["base_h"] - usbc_top_z
    hold_posts.append(make_cylinder(usbc_post_len, 2.0, 20).translate([cx, cy - 9.0, -usbc_post_len]))

    lid = lid + m3d.Manifold.compose(hold_posts)

    # 4-LED Charge Indicator Window above V713 (centered over 0..100 LEDs, past the Y=cy semicircle notch)
    cx, cy = meta["chg_center"]
    win_x = cx + 8.5   # ~2.0mm inward from +X edge of 21mm V713 board
    win_y = cy + 6.5   # Centered over 0..100 LEDs (cy+2.0 to cy+11.0, clear of Y=cy notch)
    win_w, win_l = 4.6, 8.8
    win_cut = m3d.Manifold.cube([win_w, win_l, c["lid_h"] + 2.0], center=True).translate([win_x, win_y, c["lid_h"] / 2.0])
    win_lens = m3d.Manifold.cube([win_w, win_l, 0.8], center=True).translate([win_x, win_y, c["lid_h"] - 0.4])

    return lid - win_cut, win_lens


def export_grouped_3mf(
    out_path: Path,
    base_tm: trimesh.Trimesh,
    lid_tm: trimesh.Trimesh,
    inlay_tm: trimesh.Trimesh,
    win_tm: trimesh.Trimesh,
    shelf_tm: trimesh.Trimesh,
    slider_tm: trimesh.Trimesh,
) -> None:
    """
    Export a 3MF build plate where Lid + Dragon Inlay + Charge Window are grouped
    into ONE multi-part <components> assembly object so slicers never split them apart,
    while still allowing per-subpart toolhead/color assignment.
    """
    def mesh_xml(obj_id: int, name: str, tm: trimesh.Trimesh) -> str:
        verts = "\n".join(
            f'          <vertex x="{v[0]:.4f}" y="{v[1]:.4f}" z="{v[2]:.4f}" />'
            for v in tm.vertices
        )
        tris = "\n".join(
            f'          <triangle v1="{f[0]}" v2="{f[1]}" v3="{f[2]}" />'
            for f in tm.faces
        )
        return (
            f'    <object id="{obj_id}" name="{name}" type="model">\n'
            f'      <mesh>\n'
            f'        <vertices>\n{verts}\n        </vertices>\n'
            f'        <triangles>\n{tris}\n        </triangles>\n'
            f'      </mesh>\n'
            f'    </object>'
        )

    objs = "\n".join([
        mesh_xml(1, "v3_base", base_tm),
        mesh_xml(2, "v3_lid", lid_tm),
        mesh_xml(3, "v3_dragon_inlay", inlay_tm),
        mesh_xml(4, "v3_charge_window", win_tm),
        mesh_xml(5, "v3_shelf", shelf_tm),
        mesh_xml(6, "v3_power_slider", slider_tm),
        # Object 10: Multi-part assembly grouping Lid + Dragon Inlay + Charge Window together!
        '    <object id="10" name="v3_lid_assembly" type="model">\n'
        '      <components>\n'
        '        <component objectid="2" />\n'
        '        <component objectid="3" />\n'
        '        <component objectid="4" />\n'
        '      </components>\n'
        '    </object>',
    ])

    model_xml = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">\n'
        '  <resources>\n'
        f'{objs}\n'
        '  </resources>\n'
        '  <build>\n'
        '    <item objectid="1" transform="1 0 0 0 1 0 0 0 1 -45 0 0" />\n'
        '    <item objectid="10" transform="1 0 0 0 1 0 0 0 1 45 0 0" />\n'
        '    <item objectid="5" transform="1 0 0 0 1 0 0 0 1 -45 62 0" />\n'
        '    <item objectid="6" transform="1 0 0 0 1 0 0 0 1 45 62 0" />\n'
        '  </build>\n'
        '</model>\n'
    )
    content_types = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<Types xmlns="http://schemas.openxmlformats.org/package/2006/contenttypes">\n'
        '  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml" />\n'
        '  <Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml" />\n'
        '</Types>\n'
    )
    rels = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n'
        '  <Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2015/02/3dmodel" />\n'
        '</Relationships>\n'
    )
    with zipfile.ZipFile(out_path, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml", content_types)
        zf.writestr("_rels/.rels", rels)
        zf.writestr("3D/3dmodel.model", model_xml)


def manifold_to_trimesh(m: m3d.Manifold) -> trimesh.Trimesh:
    mesh = m.to_mesh()
    verts = np.asarray(mesh.vert_properties[:, :3], dtype=np.float64)
    faces = np.asarray(mesh.tri_verts, dtype=np.int64)
    return trimesh.Trimesh(vertices=verts, faces=faces, process=False)


def write_preview_html(
    out_dir: Path,
    base_tm: trimesh.Trimesh,
    lid_tm: trimesh.Trimesh,
    shelf_tm: trimesh.Trimesh,
    inlay_tm: trimesh.Trimesh,
    window_tm: trimesh.Trimesh,
    slider_tm: trimesh.Trimesh,
    cfg: dict,
    meta: dict,
) -> Path:
    def mesh_to_json(tm: trimesh.Trimesh) -> dict:
        return {
            "vertices": np.round(tm.vertices, 3).flatten().tolist(),
            "faces": tm.faces.flatten().tolist(),
        }

    data = {
        "base": mesh_to_json(base_tm),
        "lid": mesh_to_json(lid_tm),
        "shelf": mesh_to_json(shelf_tm),
        "inlay": mesh_to_json(inlay_tm),
        "window": mesh_to_json(window_tm),
        "slider": mesh_to_json(slider_tm),
        "cfg": cfg,
        "meta": meta,
    }
    html = f"""<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <title>WDW 10K MSEP Controller Box V3 — Snap-Fit 3-Button</title>
  <style>
    body {{ margin: 0; background: #0d1117; color: #e6edf3; font-family: system-ui, sans-serif; overflow: hidden; }}
    #hud {{ position: fixed; top: 14px; left: 14px; background: rgba(22,27,34,0.9); border: 1px solid #30363d; border-radius: 10px; padding: 12px 16px; max-width: 360px; backdrop-filter: blur(8px); }}
    h1 {{ font-size: 15px; margin: 0 0 6px 0; color: #58a6ff; }}
    p, li {{ font-size: 12px; line-height: 1.45; margin: 4px 0; color: #c9d1d9; }}
    .controls {{ margin-top: 10px; display: flex; gap: 8px; flex-wrap: wrap; }}
    button {{ background: #21262d; color: #e6edf3; border: 1px solid #30363d; border-radius: 6px; padding: 5px 10px; font-size: 12px; cursor: pointer; }}
    button:hover {{ background: #30363d; }}
    .legend {{ display: flex; gap: 10px; flex-wrap: wrap; margin-top: 8px; font-size: 11px; color: #8b949e; }}
    .dot {{ display: inline-block; width: 9px; height: 9px; border-radius: 2px; margin-right: 4px; vertical-align: middle; }}
  </style>
</head>
<body>
  <div id="hud">
    <h1>WDW 10K Box V3 (Snap-Fit 3-Button)</h1>
    <p>Box: <b>{cfg['outer_w']} × {cfg['outer_l']} × {cfg['base_h'] + cfg['lid_h']} mm</b> (vs Poker Deck: 63.5 × 88.9 × 17.5 mm)</p>
    <ul>
      <li><b>+X Long Side:</b> 3× 12×12mm tactile caps on 90° perfboard + collars</li>
      <li><b>-Y Short Edge:</b> ESP32 USB ("ESP") + 25×27mm Charger USB-C ("CHG")</li>
      <li><b>+Y Short Edge:</b> 2-pin JST LiPo socket + 3-pin LED wire U-notch</li>
      <li><b>Lid:</b> Tool-free 4-point snap-fit + Pete's Dragon PETG inlay</li>
    </ul>
    <div class="legend">
      <span><i class="dot" style="background:#2ea043"></i>Perfboards</span>
      <span><i class="dot" style="background:#30363d"></i>38-pin ESP32</span>
      <span><i class="dot" style="background:#f97316"></i>Bridge Shelf</span>
      <span><i class="dot" style="background:#1f6feb"></i>25×27 Charger</span>
      <span><i class="dot" style="background:#d29922"></i>Button Caps</span>
    </div>
    <div class="controls">
      <button id="toggleLid">Toggle Lid</button>
      <button id="explodeLid">Explode Lid</button>
      <button id="toggleShelf">Toggle Shelf</button>
      <button id="toggleSlider">Slide Power Guard</button>
      <button id="toggleElec">Toggle Electronics</button>
      <button id="toggleDeck">Toggle Card Deck</button>
      <button id="resetCam">Reset View</button>
    </div>
  </div>
  <script type="importmap">
    {{
      "imports": {{
        "three": "https://unpkg.com/three@0.160.0/build/three.module.js",
        "three/addons/": "https://unpkg.com/three@0.160.0/examples/jsm/"
      }}
    }}
  </script>
  <script type="module">
    import * as THREE from 'three';
    import {{ OrbitControls }} from 'three/addons/controls/OrbitControls.js';

    const DATA = {json.dumps(data)};
    const cfg = DATA.cfg;
    const meta = DATA.meta;
    const scene = new THREE.Scene();
    scene.background = new THREE.Color(0x0d1117);

    const camera = new THREE.PerspectiveCamera(45, window.innerWidth / window.innerHeight, 0.1, 1000);
    camera.position.set(85, -110, 95);
    camera.up.set(0, 0, 1);

    const renderer = new THREE.WebGLRenderer({{ antialias: true }});
    renderer.setSize(window.innerWidth, window.innerHeight);
    renderer.setPixelRatio(window.devicePixelRatio);
    document.body.appendChild(renderer.domElement);

    const controls = new OrbitControls(camera, renderer.domElement);
    controls.enableDamping = true;
    controls.target.set(-20, 0, 14);

    scene.add(new THREE.AmbientLight(0xffffff, 0.6));
    const d1 = new THREE.DirectionalLight(0xffffff, 0.9);
    d1.position.set(60, -80, 120);
    scene.add(d1);
    const d2 = new THREE.DirectionalLight(0x88bbff, 0.45);
    d2.position.set(-80, 70, 40);
    scene.add(d2);

    function makeMesh(obj, color, opacity = 1.0) {{
      const geo = new THREE.BufferGeometry();
      geo.setAttribute('position', new THREE.Float32BufferAttribute(obj.vertices, 3));
      geo.setIndex(obj.faces);
      geo.computeVertexNormals();
      const mat = new THREE.MeshStandardMaterial({{
        color, roughness: 0.42, metalness: 0.08,
        transparent: opacity < 1.0, opacity
      }});
      return new THREE.Mesh(geo, mat);
    }}

    const baseMesh = makeMesh(DATA.base, 0x2b313a);
    const shelfMesh = makeMesh(DATA.shelf, 0xf97316, 0.92);
    shelfMesh.position.z = cfg.shelf_z;
    const lidMesh = makeMesh(DATA.lid, 0x1b1f24, 0.92);
    lidMesh.position.z = cfg.base_h + 18;
    const inlayMesh = makeMesh(DATA.inlay, 0x22c55e, 1.0);
    inlayMesh.position.z = cfg.base_h + 18;
    const winMesh = makeMesh(DATA.window, 0xe0f2fe, 0.45);
    winMesh.position.z = cfg.base_h + 18;
    const sliderMesh = makeMesh(DATA.slider, 0xef4444, 0.95);
    // Orient flat slider onto +X wall dovetail track: R_y(+90deg) maps Z->+X (outward), Y->+Y (slide), X->-Z (height)
    sliderMesh.rotation.y = Math.PI / 2;
    const b1Y = meta.btn_ys[0];
    sliderMesh.position.set(cfg.outer_w / 2.0 + 0.6, b1Y + 7.75, cfg.btn_z_center);
    scene.add(baseMesh);
    scene.add(shelfMesh);
    scene.add(lidMesh);
    scene.add(inlayMesh);
    scene.add(winMesh);
    scene.add(sliderMesh);

    const elecGroup = new THREE.Group();
    const box = (w, l, h, color, x, y, z) => {{
      const m = new THREE.Mesh(
        new THREE.BoxGeometry(w, l, h),
        new THREE.MeshStandardMaterial({{ color, roughness: 0.4, metalness: 0.2 }})
      );
      m.position.set(x, y, z);
      return m;
    }};

    // 1. Main Perfboard + 38-pin ESP32 on 8.5mm female headers
    const perfZ = cfg.floor + cfg.esp_standoff_h + 0.8;
    elecGroup.add(box(cfg.perf_w - 0.6, cfg.perf_l - 0.8, 1.6, 0x238636, meta.perf_center[0], meta.perf_center[1], perfZ));
    const espPcbZ = perfZ + 0.8 + cfg.esp_header_h + 0.8;
    elecGroup.add(box(28.0, 54.5, 1.6, 0x161b22, meta.esp_center[0], meta.esp_center[1], espPcbZ));
    elecGroup.add(box(18.0, 16.0, 3.2, 0xc9d1d9, meta.esp_center[0], meta.esp_center[1] + 15.0, espPcbZ + 2.4));
    elecGroup.add(box(8.0, 6.0, 3.0, 0x8b949e, meta.esp_center[0], meta.esp_center[1] - 25.5, espPcbZ + 2.3));

    // 2. 21x25mm V713 Boost+Charger Board on Orange Shelf + 4 Charge LEDs
    const chgZ = cfg.shelf_z + cfg.shelf_thick + 0.8;
    elecGroup.add(box(21.0, 25.0, 1.6, 0x1f6feb, meta.chg_center[0], meta.chg_center[1], chgZ));
    elecGroup.add(box(9.0, 7.2, 3.2, 0xc9d1d9, meta.chg_center[0], meta.chg_center[1] - 9.5, chgZ + 2.4));
    for (let i = 0; i < 4; i++) {{
      elecGroup.add(box(1.4, 1.0, 0.8, 0x39d353, meta.chg_center[0] + 8.5, meta.chg_center[1] + 3.5 + i * 2.0, chgZ + 1.1));
    }}

    // 3. 90-deg Button Perfboard + 3x 12x12mm Tactile Switches + Snap-on Caps (+X side)
    elecGroup.add(box(1.6, cfg.db_w, cfg.db_h, 0x238636, meta.db_x, 0, cfg.floor + cfg.db_h / 2.0));
    meta.btn_ys.forEach(by => {{
      elecGroup.add(box(5.0, 12.0, 12.0, 0x161b22, meta.db_x + 3.2, by, cfg.btn_z_center));
      const cap = new THREE.Mesh(
        new THREE.CylinderGeometry(5.6, 5.6, 6.5, 24),
        new THREE.MeshStandardMaterial({{ color: 0xd29922, roughness: 0.35 }})
      );
      cap.rotation.z = Math.PI / 2;
      cap.position.set(meta.db_x + 8.5, by, cfg.btn_z_center);
      elecGroup.add(cap);
    }});

    // 4. +Y Short Edge: 2-pin JST Socket on perfboard + 3-pin JST LED Wire
    elecGroup.add(box(8.0, 6.0, 5.5, 0xf0f6fc, meta.jst2_x, cfg.outer_l / 2.0 - 2.0, cfg.jst2_z_center));
    elecGroup.add(box(4.2, 18.0, 2.2, 0x3fb950, meta.led_exit_x, cfg.outer_l / 2.0 + 7.0, cfg.base_h - 2.2));
    elecGroup.add(box(8.5, 8.0, 5.0, 0xf0f6fc, meta.led_exit_x, cfg.outer_l / 2.0 + 19.0, cfg.base_h - 2.2));
    scene.add(elecGroup);

    // 5. Standard Poker Deck of Cards on LEFT (X = -80)
    const deckGroup = new THREE.Group();
    deckGroup.add(box(63.5, 88.9, 17.5, 0xf0f6fc, -80.0, 0, 8.75));
    deckGroup.add(box(57.0, 82.0, 17.7, 0xd1242f, -80.0, 0, 8.75));
    scene.add(deckGroup);

    const grid = new THREE.GridHelper(220, 22, 0x30363d, 0x21262d);
    grid.rotation.x = Math.PI / 2;
    scene.add(grid);

    let exploded = true;
    document.getElementById('toggleLid').onclick = () => {{
      lidMesh.visible = !lidMesh.visible;
      inlayMesh.visible = lidMesh.visible;
      winMesh.visible = lidMesh.visible;
    }};
    document.getElementById('explodeLid').onclick = () => {{
      exploded = !exploded;
      lidMesh.position.z = cfg.base_h + (exploded ? 18 : 0);
      inlayMesh.position.z = cfg.base_h + (exploded ? 18 : 0);
      winMesh.position.z = cfg.base_h + (exploded ? 18 : 0);
    }};
    let sliderOpen = false;
    document.getElementById('toggleSlider').onclick = () => {{
      sliderOpen = !sliderOpen;
      sliderMesh.position.y = (sliderOpen ? b1Y - 12.0 : b1Y) + 7.75;
    }};
    document.getElementById('toggleShelf').onclick = () => {{ shelfMesh.visible = !shelfMesh.visible; }};
    document.getElementById('toggleElec').onclick = () => {{ elecGroup.visible = !elecGroup.visible; }};
    document.getElementById('toggleDeck').onclick = () => {{ deckGroup.visible = !deckGroup.visible; }};
    document.getElementById('resetCam').onclick = () => {{
      camera.position.set(85, -110, 95);
      controls.target.set(-20, 0, 14);
    }};

    window.addEventListener('resize', () => {{
      camera.aspect = window.innerWidth / window.innerHeight;
      camera.updateProjectionMatrix();
      renderer.setSize(window.innerWidth, window.innerHeight);
    }});

    function animate() {{
      requestAnimationFrame(animate);
      controls.update();
      renderer.render(scene, camera);
    }}
    animate();
  </script>
</body>
</html>
"""
    preview_path = out_dir / "v3_controller_box_preview.html"
    preview_path.write_text(html, encoding="utf-8")
    return preview_path


def main() -> None:
    out_dir = Path("3d_panels/controller_box")
    out_dir.mkdir(parents=True, exist_ok=True)

    base_m, meta = build_base(CFG)
    shelf_m = build_shelf(CFG, meta)
    slider_m = build_power_slider()
    lid_m, win_m = build_lid(CFG, meta)
    inlay_m = build_artwork_inlay(Path("assets/petes_dragon_transparent.png"), 36.0, 0.6, CFG["lid_h"])
    lid_etched_m = lid_m - inlay_m

    base_tm = manifold_to_trimesh(base_m)
    shelf_tm = manifold_to_trimesh(shelf_m)
    slider_tm = manifold_to_trimesh(slider_m)
    lid_assy_tm = manifold_to_trimesh(lid_etched_m)
    lid_print_tm = manifold_to_trimesh(rot_x_180(lid_etched_m).translate([0, 0, CFG["lid_h"]]))
    inlay_assy_tm = manifold_to_trimesh(inlay_m)
    inlay_print_tm = manifold_to_trimesh(rot_x_180(inlay_m).translate([0, 0, CFG["lid_h"]]))
    win_assy_tm = manifold_to_trimesh(win_m)
    win_print_tm = manifold_to_trimesh(rot_x_180(win_m).translate([0, 0, CFG["lid_h"]]))

    base_tm.export(out_dir / "v3_controller_box_base.stl")
    shelf_tm.export(out_dir / "v3_controller_box_shelf.stl")
    slider_tm.export(out_dir / "v3_power_slider.stl")
    lid_print_tm.export(out_dir / "v3_controller_box_lid.stl")
    inlay_print_tm.export(out_dir / "v3_lid_dragon_inlay.stl")
    win_print_tm.export(out_dir / "v3_lid_charge_window.stl")

    # Combined ready-to-slice 3MF build plate (Lid+Dragon+Window grouped as ONE multi-part assembly!)
    plate_3mf = out_dir / "v3_controller_box_plate.3mf"
    export_grouped_3mf(plate_3mf, base_tm, lid_print_tm, inlay_print_tm, win_print_tm, shelf_tm, slider_tm)

    preview_path = write_preview_html(out_dir, base_tm, lid_assy_tm, shelf_tm, inlay_assy_tm, win_assy_tm, slider_tm, CFG, meta)

    print(f"V3 Base   watertight: {base_tm.is_watertight} | Z min: {base_tm.bounds[0][2]:.3f} | Bounds: {np.round(base_tm.extents, 2)}")
    print(f"V3 Shelf  watertight: {shelf_tm.is_watertight} | Z min: {shelf_tm.bounds[0][2]:.3f} | Bounds: {np.round(shelf_tm.extents, 2)}")
    print(f"V3 Slider watertight: {slider_tm.is_watertight} | Z min: {slider_tm.bounds[0][2]:.3f} | Bounds: {np.round(slider_tm.extents, 2)}")
    print(f"V3 Lid    watertight: {lid_print_tm.is_watertight} | Z min: {lid_print_tm.bounds[0][2]:.3f} | Bounds: {np.round(lid_print_tm.extents, 2)}")
    print(f"V3 Inlay  watertight: {inlay_print_tm.is_watertight} | Z min: {inlay_print_tm.bounds[0][2]:.3f} | Bounds: {np.round(inlay_print_tm.extents, 2)}")
    print(f"V3 Window watertight: {win_print_tm.is_watertight} | Z min: {win_print_tm.bounds[0][2]:.3f} | Bounds: {np.round(win_print_tm.extents, 2)}")
    print(f"3MF Plate: {plate_3mf} ({plate_3mf.stat().st_size / 1024:.1f} KB)")
    print(f"Preview: {preview_path}")


if __name__ == "__main__":
    main()
