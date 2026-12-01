"""
Parametric 3D CAD Generator — WDW 10K MSEP Controller Box (V7 Round Buttons — 5000mAh Battery + Removable Shelf + 3x 12mm PBS-33B Screw-In Buttons).

Hardware layout (V7 Round Buttons — keeps standard V7 untouched!):
  BOTTOM STORY — Integrated 5000mAh Battery Bay (Z = 2.2..13.6 mm):
    - Sized for an 82.5 x 50.0 x 10.0 mm 5000mAh LiPo pack (including packaging & BMS PCB).
    - Full-width interior cavity (57.2 x 91.2 mm) with 52.8 x 91.2 mm unobstructed top-drop chute,
      45-degree self-supporting side shelf ledges (zero print supports!), and low floor centering
      + fore/aft retaining ribs so the 82.5 x 50.0 mm battery never rattles while running.

  MIDDLE — Removable Drop-In Electronics Shelf (Z = 13.6..15.6 mm deck, prints flat with zero supports!):
    - Pre-wire everything outside the box (including tightening all three M12 hex nuts!), then drop in:
      1. -X Bay: 30 x 70 mm Perfboard with 38-pin ESP32 DevKit on 8.5 mm female headers ("ESP" USB on -Y).
      2. +X, -Y Bay: 21 x 25 mm V713 USB-C 5V Boost+Charger cradle with side-notch locking pins & rear backstop ("CHG" on -Y).
      3. +X, +Y Stepped-In Wall (7.5 mm inset): Three (3) individual 18.2 mm-wide protective alcoves at
         20.0 mm center-to-center pitch with Ø 12.3 mm circular holes for 12 mm APIELE PBS-33B waterproof
         screw-in buttons (17.5 mm bezel, ~18.5 mm rear body — clears perfboard by 20.0 mm and ESP32 by 21.3 mm!).
      4. +Y Rear Wire Pass-Through & Finger-Lift Slot (offset to -X behind perfboard, 100% clear of Button 3!).

  TOP — Tool-Free Snap-Fit Lid (Z = 38.0..41.0 mm, prints upside-down with zero supports!):
    - 4 compliant snap-hook latches locking directly into the rigid base walls (-X front/rear, +X front, +Y rear).
    - Open 4-LED V713 charge indicator window + 2-color Pete's Dragon PETG inlay.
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
    # Overall outer envelope (62.0 x 96.0 x 41.0 mm — same 62mm width & 41mm height as V7, +5mm length for 3x 12mm PBS-33B alcoves!)
    "outer_w": 62.0,           # X width (fits 50.0mm battery below, 30mm perfboard + 20mm PBS-33B depth above)
    "outer_l": 96.0,           # Y length (fits V713 + 3x 18.2mm alcoves at 20.0mm pitch cleanly!)
    "wall": 2.4,               # Perimeter wall thickness
    "floor": 2.2,              # Bottom floor thickness
    "corner_r": 4.0,           # Outer corner fillet radius (FlipBelt-friendly)

    # Bottom Story: 5000mAh Battery Bay (82.5 x 50.0 x 10.0 mm battery)
    "batt_w": 50.0,            # Nominal battery width (X)
    "batt_l": 82.5,            # Nominal battery length (Y)
    "batt_h": 10.0,            # Nominal battery thickness (Z)
    "batt_bay_h": 11.4,        # 10.0mm battery + 1.4mm headroom (shelf bottom at Z = 13.6mm)
    "ledge_w": 2.2,            # Side ledge protrusion (57.2 - 4.4 = 52.8mm clear drop > 50.0mm battery!)

    # Removable Electronics Shelf (Z = 13.6..15.6 mm deck; upper electronics shifted +13.4mm from V6)
    "shelf_z": 13.6,           # Z bottom of shelf (floor 2.2 + batt_bay_h 11.4)
    "shelf_thick": 2.0,        # Rigid PETG shelf deck thickness (deck top = 15.6mm)
    "shelf_clearance": 0.30,   # XY drop-in clearance per side inside base cavity
    "deck_z": 15.6,            # Z top of shelf deck

    # Upper Story & Lid Heights
    "base_h": 38.0,            # Z height of base tub (deck 15.6 + 22.4mm upper cavity — clears 17.5mm PBS-33B bezel!)
    "lid_h": 3.0,              # Z thickness of lid plate (total height = 41.0 mm)

    # Snap-fit lid lip & compliant hook latches (no screws!)
    "lip_h": 1.8,              # Inner registration lip height
    "lip_clearance": 0.25,     # XY gap between lid lip and inner wall
    "snap_overhang": 0.75,     # Snap bead protrusion into wall groove
    "snap_w": 10.0,            # Width of each snap-hook tab
    "snap_z_from_top": 3.6,    # Groove center below base rim

    # Zone A (-X Bay on Shelf): 30 x 70 mm Perfboard + 38-pin ESP32 on 8.5mm female headers
    "perf_w": 30.6,            # 30mm perfboard + 0.6mm tolerance
    "perf_l": 70.8,            # 70mm perfboard + 0.8mm tolerance
    "perf_x": -11.8,           # -X bay center (spans -27.1 to +3.5mm -> leaves 20.0mm to btn_wall_x=+23.5!)
    "esp_w": 28.0,             # 38-pin ESP32 width
    "esp_l": 54.5,             # 38-pin ESP32 length
    "esp_standoff_h": 3.5,     # Clearance above shelf deck for solder joints
    "esp_header_h": 8.5,       # Female header socket height between perfboard & ESP32
    "esp_usb_w": 13.0,         # ESP32 USB cutout width on -Y
    "esp_usb_h": 7.6,          # Cutout height
    "esp_usb_z_center": 34.3,  # V6 20.9 + 13.4mm deck shift

    # Zone B (+X, -Y Bay on Shelf): 21 x 25 mm V713 Boost+Charger cradle
    "chg_x": 15.6,             # +X bay center (spans +4.75 to +26.45mm)
    "chg_pedestal_h": 3.0,     # Raised pedestal on shelf (clears 1.5mm underside solder blobs)
    "chg_w": 21.7,             # 21mm V713 board + 0.7mm tolerance
    "chg_l": 26.2,             # 25mm V713 board + 1.2mm tolerance
    "chg_usb_w": 11.5,         # Charger USB-C cutout width on -Y
    "chg_usb_h": 6.8,          # Cutout height
    "chg_usb_z_center": 22.0,  # 15.6 deck + 3.0 ped + 3.4 half-USB-C

    # Zone C (+X Stepped-In Wall on Shelf): 3 Equal 18.2mm-Wide Alcoves (7.5mm deep) for 12mm PBS-33B Screw-In Buttons
    "btn_wall_inset": 7.5,     # Stepped 7.5mm inward to X=+23.5mm (shields 6-7mm bezel, leaves 20.0mm rear depth!)
    "alcove_y_start": -15.6,   # Y where +X wall steps inward (right behind V713 rear backstop at -16.2mm)
    "alcove_y_end": 45.0,      # Y where +X alcove window ends right at the solid +Y wall (inner wall +45.6mm)
    "alcove_centers_y": [-4.4, 15.6, 35.6],  # Exact 20.0mm center-to-center pitch (same proven pitch as narrow box!)
    "alcove_fin_ys": [5.6, 25.6],            # Two 1.8mm inner divider fins between the 3 alcoves
    "btn_hole_d": 12.3,        # Ø 12.0mm M12 PBS-33B thread + 0.3mm FDM tolerance
    "btn_z_center": 26.75,     # Vertically centered in Z=15.6..38.0 (clears 17.5mm bezel by 2.4mm top & bottom!)

    # Zone D (+Y Short Edge): 2-pin JST Cutout (optional external) + 3-pin JST LED Wire U-Notch
    "jst2_w": 11.0,            # 2-pin JST-PH socket opening width
    "jst2_h": 8.0,             # 2-pin JST-PH socket opening height
    "jst2_z_center": 25.7,     # V6 12.3 + 13.4mm deck shift
    "wire_notch_w": 5.5,       # 3-pin JST LED wire notch width
    "wire_notch_h": 3.0,       # Rectangular notch depth from top rim
    "led_exit_x": -3.0,        # Offset slightly -X so +Y snap-hook latch sits cleanly at X=+10.0mm!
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


def full_outer_rect_cs(c: dict) -> m3d.CrossSection:
    """Full outer rectangular footprint (62 x 96 mm) for the bottom battery bay and lid."""
    return rounded_rect_cs(c["outer_w"], c["outer_l"], c["corner_r"], 48)


def upper_outer_cs(c: dict) -> m3d.CrossSection:
    """
    2D outer wall footprint at the upper rim (Z = 38.0 mm):
    Full 62 x 96 mm rectangle with the +X button alcove bay (Y = alcove_y_start..alcove_y_end)
    stepped inward by btn_wall_inset (7.5 mm) to X = +23.5 mm.
    """
    ow = c["outer_w"]
    inset = c["btn_wall_inset"]
    y0, y1 = c["alcove_y_start"], c["alcove_y_end"]
    full_cs = full_outer_rect_cs(c)
    recess_w = inset + 2.0
    recess_l = y1 - y0
    recess_cs = m3d.CrossSection.square([recess_w, recess_l], center=True).translate(
        [ow / 2.0 - inset + recess_w / 2.0, (y0 + y1) / 2.0]
    )
    return full_cs - recess_cs


def rot_x_90(m: m3d.Manifold) -> m3d.Manifold:
    return m.transform(np.array([[1, 0, 0, 0], [0, 0, -1, 0], [0, 1, 0, 0]], dtype=np.float64))


def rot_y_90(m: m3d.Manifold) -> m3d.Manifold:
    return m.transform(np.array([[0, 0, 1, 0], [0, 1, 0, 0], [-1, 0, 0, 0]], dtype=np.float64))


def rot_x_180(m: m3d.Manifold) -> m3d.Manifold:
    return m.transform(np.array([[1, 0, 0, 0], [0, -1, 0, 0], [0, 0, -1, 0]], dtype=np.float64))


def rot_z_90(m: m3d.Manifold) -> m3d.Manifold:
    return m.transform(np.array([[0, -1, 0, 0], [1, 0, 0, 0], [0, 0, 1, 0]], dtype=np.float64))


def make_cylinder(height: float, radius: float, circular_segments: int = 32, center: bool = False) -> m3d.Manifold:
    """Pure circular cylinder via CrossSection.circle().extrude() (no stray [-R,-R] vertex)."""
    cyl = m3d.CrossSection.circle(radius, circular_segments).extrude(height)
    if center:
        cyl = cyl.translate([0, 0, -height / 2.0])
    return cyl


def make_cylinder_x(radius: float, length: float, segments: int = 48) -> m3d.Manifold:
    return rot_y_90(make_cylinder(length, radius, circular_segments=segments, center=True))


def rounded_slot_y_cutout(w: float, h: float, depth: float) -> m3d.Manifold:
    r = min(w, h) / 2.0 * 0.45
    cs = rounded_rect_cs(w, h, r, segments=24)
    return rot_x_90(cs.extrude(depth, n_divisions=1).translate([0, 0, -depth / 2.0]))


def build_wall_label(text: str, target_h: float, depth: float) -> m3d.Manifold:
    """Render bold block text into a 3D Manifold oriented to engrave into the -Y wall."""
    canvas = np.zeros((160, 720), dtype=np.uint8)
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
    return cs.extrude(depth).translate([-4.0, 6.0, lid_h - depth])


def make_chamfered_ledge(side: int, x_wall: float, y_start: float, y_end: float, z_top: float, lw: float) -> m3d.Manifold:
    """
    Build a 45-degree self-supporting shelf ledge attached to an inner vertical wall.
    side = -1 for -X wall (protrudes +X), side = +1 for +X wall (protrudes -X).
    Prints cleanly with ZERO supports!
    """
    length = y_end - y_start
    if side < 0:
        pts = [[-0.5, -(lw + 0.8)], [lw, -0.8], [lw, 0.0], [-0.5, 0.0]]
    else:
        pts = [[0.5, 0.0], [-lw, 0.0], [-lw, -0.8], [0.5, -(lw + 0.8)]]
    cs = m3d.CrossSection([pts])
    return rot_x_90(cs.extrude(length)).translate([x_wall, y_end, z_top])


def build_base(c: dict) -> tuple[m3d.Manifold, dict]:
    """
    Build the V7 Round Buttons Base Tub:
      - Full 62 x 96 mm rectangular shell from Z = 0 to Z = 38.0 mm (zero overhangs!)
      - Open side window on the +X upper wall (Y = -15.6..+45.0, Z = 13.6..38.0) where the
        removable shelf's stepped-in 3x 12mm button alcove module nests flush!
      - 45-deg self-supporting shelf ledges on -X and +X front walls (Z = 13.6 mm), leaving a
        52.8 x 91.2 mm clear drop-in chute for the 50.0 x 82.5 x 10.0 mm battery.
      - Low floor centering & end-stop ribs so the 82.5 x 50.0 mm battery stays snugly centered.
    """
    ow, ol, bh = c["outer_w"], c["outer_l"], c["base_h"]
    wall, floor = c["wall"], c["floor"]
    iw, il = ow - 2 * wall, ol - 2 * wall
    shelf_z = c["shelf_z"]
    lw = c["ledge_w"]

    # 1. Full outer rectangular tub (62 x 96 x 38.0 mm)
    outer_cs = full_outer_rect_cs(c)
    inner_cs = outer_cs.offset(-wall)
    outer = outer_cs.extrude(bh)
    cavity = inner_cs.extrude(bh - floor + 1.0).translate([0, 0, floor])
    base = outer - cavity

    # 2. Cut the +X upper alcove window (Z = shelf_z..bh, Y = alcove_y_start..alcove_y_end)
    y0, y1 = c["alcove_y_start"], c["alcove_y_end"]
    win_l = y1 - y0
    win_h = bh - shelf_z + 2.0
    alcove_window = m3d.Manifold.cube([wall + 4.0, win_l, win_h], center=True).translate(
        [ow / 2.0 - wall / 2.0, (y0 + y1) / 2.0, shelf_z + win_h / 2.0]
    )
    base = base - alcove_window

    # 3. 45-degree self-supporting shelf ledges along -X and +X front walls (Z_top = shelf_z)
    #    Clear opening between ledges = 57.2 - 2*2.2 = 52.8 mm (> 50.0 mm battery width!)
    ledge_left = make_chamfered_ledge(-1, -iw / 2.0, -il / 2.0 + 3.5, il / 2.0 - 3.5, shelf_z, lw)
    ledge_right_front = make_chamfered_ledge(1, iw / 2.0, -il / 2.0 + 3.5, y0 - 0.5, shelf_z, lw)
    base = base + ledge_left + ledge_right_front

    # 4. Low battery-centering floor ribs (side ribs for 50.0mm width + end stops for 82.5mm length!)
    rib_h = 1.6
    rib_w = 1.8
    rib_x = c["batt_w"] / 2.0 + 0.8 + rib_w / 2.0  # 26.7 mm -> 51.6 mm inner width
    rib_l_m = m3d.Manifold.cube([rib_w, 66.0, rib_h], center=True).translate([-rib_x, 0.0, floor + rib_h / 2.0])
    rib_r_m = m3d.Manifold.cube([rib_w, 66.0, rib_h], center=True).translate([rib_x, 0.0, floor + rib_h / 2.0])
    # Fore/aft gentle stops for 82.5mm battery (+2.5mm clearance -> 85.0mm between inner faces)
    end_y = c["batt_l"] / 2.0 + 1.25 + 0.9  # 41.25 + 1.25 + 0.9 = 43.4 mm (inside 45.6mm wall)
    rib_front = m3d.Manifold.cube([32.0, 1.8, rib_h], center=True).translate([0.0, -end_y, floor + rib_h / 2.0])
    rib_rear = m3d.Manifold.cube([32.0, 1.8, rib_h], center=True).translate([0.0, end_y, floor + rib_h / 2.0])
    base = base + rib_l_m + rib_r_m + rib_front + rib_rear

    # 5. Compute electronics reference coordinates (anchored to -Y inner wall!)
    perf_x = c["perf_x"]
    perf_y = -il / 2.0 + c["perf_l"] / 2.0 + 1.0
    esp_x = perf_x
    esp_y = perf_y - (c["perf_l"] - c["esp_l"]) / 2.0 + 1.0
    cx = c["chg_x"]
    cy = -il / 2.0 + c["chg_l"] / 2.0 + 1.0
    jst2_x = perf_x - c["perf_w"] / 2.0 + 3.0 + 4.0
    led_x = c["led_exit_x"]

    # 6. Subtract wall cutouts: -Y ESP & CHG USB ports + labels, +Y 2-pin JST & 3-pin LED notch, snap-fit grooves
    esp_usb_cut = rounded_slot_y_cutout(c["esp_usb_w"], c["esp_usb_h"], wall + 6.0).translate(
        [esp_x, -ol / 2.0 + wall / 2.0, c["esp_usb_z_center"]]
    ) + m3d.Manifold.cube([c["esp_usb_w"], wall + 6.0, 6.0], center=True).translate(
        [esp_x, -ol / 2.0 + wall / 2.0, bh]
    )
    chg_usb_cut = rounded_slot_y_cutout(c["chg_usb_w"], c["chg_usb_h"], wall + 6.0).translate(
        [cx, -ol / 2.0 + wall / 2.0, c["chg_usb_z_center"]]
    )
    lbl_depth = 0.6
    lbl_esp = build_wall_label("ESP", 4.2, lbl_depth + 0.5).translate([esp_x, -ol / 2.0 + lbl_depth, 23.9])
    lbl_chg = build_wall_label("CHG", 4.2, lbl_depth + 0.5).translate([cx, -ol / 2.0 + lbl_depth, 29.9])
    lbl_v7 = build_wall_label("V7 RND", 3.6, lbl_depth + 0.5).translate([0.0, -ol / 2.0 + lbl_depth, 8.0])

    jst2_cut = rounded_slot_y_cutout(c["jst2_w"], c["jst2_h"], wall + 6.0).translate(
        [jst2_x, ol / 2.0 - wall / 2.0, c["jst2_z_center"]]
    )
    nw, nh = c["wire_notch_w"], c["wire_notch_h"]
    led_notch_rect = m3d.Manifold.cube([nw, wall + 6.0, nh + 2.0], center=True).translate(
        [led_x, ol / 2.0 - wall / 2.0, bh - nh / 2.0 + 1.0]
    )

    # 4 Snap-fit retention grooves directly on the rigid base walls (-X front/rear, +X front, +Y rear at X=+10.0mm!)
    snap_z = bh - c["snap_z_from_top"]
    snap_grooves = [
        m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.8], center=True).translate([-iw / 2.0 - 0.3, -30.0, snap_z]),
        m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.8], center=True).translate([-iw / 2.0 - 0.3, 30.0, snap_z]),
        m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.8], center=True).translate([iw / 2.0 + 0.3, -30.0, snap_z]),
        m3d.Manifold.cube([c["snap_w"] + 0.8, 2.4, 1.8], center=True).translate([10.0, il / 2.0 + 0.3, snap_z]),
    ]

    cutouts = m3d.Manifold.compose(
        snap_grooves + [esp_usb_cut, chg_usb_cut, lbl_chg, lbl_esp, lbl_v7, jst2_cut, led_notch_rect]
    )
    base = base - cutouts

    meta = {
        "perf_center": [perf_x, perf_y],
        "esp_center": [esp_x, esp_y],
        "chg_center": [cx, cy],
        "chg_z": c["deck_z"] + c["chg_pedestal_h"],
        "alcove_centers_y": c["alcove_centers_y"],
        "jst2_x": jst2_x,
        "led_exit_x": led_x,
    }
    return base, meta


def build_shelf(c: dict, meta: dict) -> m3d.Manifold:
    """
    Build the V7 Round Buttons Removable Electronics Shelf (built in assembly coordinates, Z_min = 13.6 mm):
      - Flat 2.0mm thick PETG deck resting on the base ledges & +X lower wall.
      - Zone A (-X): 30x70mm perfboard rails, snap-lock guides (g_right shifted to Y=-22mm to clear all 3 PBS-33B buttons!),
        and rear backstop.
      - Zone B (+X, -Y): V713 Boost+Charger cradle.
      - Zone C (+X, +Y): Stepped-in 2.4mm vertical wall at X=+23.5mm (7.5mm deep recess!) with 3 equal
        18.2mm-wide alcoves at 20.0mm pitch and Ø 12.3 mm circular mounting holes for 12mm APIELE PBS-33B screw-in buttons!
      - +Y Rear Battery Wire Pass-Through & Finger-Lift Slot offset to X=-9.0mm (100% clear of Button 3!).
      - Prints completely flat on the build plate (translated to Z = 0) with ZERO supports!
    """
    ow, bh = c["outer_w"], c["base_h"]
    wall = c["wall"]
    shelf_z = c["shelf_z"]
    sth = c["shelf_thick"]
    deck_z = c["deck_z"]
    clr = c["shelf_clearance"]
    y0, y1 = c["alcove_y_start"], c["alcove_y_end"]

    # 1. Main inner deck plate + +X alcove floor wing resting on top of the base's +X lower wall
    inner_deck_cs = full_outer_rect_cs(c).offset(-wall - clr)
    wing_l = (y1 - y0) - 2.0 * clr
    wing_w = (ow / 2.0) - 20.0
    wing_cs = m3d.CrossSection.square([wing_w, wing_l], center=True).translate(
        [20.0 + wing_w / 2.0, (y0 + y1) / 2.0]
    )
    deck = (inner_deck_cs + wing_cs).extrude(sth).translate([0, 0, shelf_z])

    # 2. Zone A (-X Bay): 30 x 70 mm Perfboard rails, snap-lock guides, and backstop
    #    Note: g_right is positioned at Y = -22.0mm (beside the V713 charger) so the entire button zone
    #    behind X = +23.5mm has an unobstructed 20.0mm depth to the perfboard (+3.5mm) and 21.3mm to ESP32 (+2.2mm)!
    perf_x, perf_y = meta["perf_center"]
    rail_w, rail_h, rail_l = 2.4, c["esp_standoff_h"], c["perf_l"] - 6.0
    left_rail = m3d.Manifold.cube([rail_w, rail_l, rail_h], center=True).translate(
        [perf_x - c["perf_w"] / 2.0 + 1.6, perf_y, deck_z + rail_h / 2.0]
    )
    right_rail = m3d.Manifold.cube([rail_w, rail_l, rail_h], center=True).translate(
        [perf_x + c["perf_w"] / 2.0 - 1.6, perf_y, deck_z + rail_h / 2.0]
    )
    guide_h = rail_h + 3.5
    g_left_x = perf_x - c["perf_w"] / 2.0 - 0.6
    g_left = m3d.Manifold.cube([1.2, 14.0, guide_h], center=True).translate(
        [g_left_x, perf_y + 8.0, deck_z + guide_h / 2.0]
    )
    g_right_x = perf_x + c["perf_w"] / 2.0 + 0.6
    guide_h_right = guide_h + 2.5
    g_right_y = -24.0
    g_right = m3d.Manifold.cube([1.2, 12.0, guide_h_right], center=True).translate(
        [g_right_x, g_right_y, deck_z + guide_h_right / 2.0]
    )
    perf_top_z_nom = deck_z + c["esp_standoff_h"] + 1.75
    gl_bump_pts = [[-0.4, -0.7], [0.3, 0.0], [0.3, 0.3], [-0.4, 1.0]]
    g_left_bump = rot_x_90(m3d.CrossSection([gl_bump_pts]).extrude(8.0)).translate(
        [g_left_x + 0.6, perf_y + 8.0 + 4.0, perf_top_z_nom + 0.30]
    )
    gr_bump_pts = [[0.4, -0.7], [-0.3, 0.0], [-0.3, 0.3], [0.4, 1.0]]
    gr_bump_pts.reverse()
    g_right_bump = rot_x_90(m3d.CrossSection([gr_bump_pts]).extrude(8.0)).translate(
        [g_right_x - 0.6, g_right_y + 4.0, perf_top_z_nom + 0.30]
    )
    backstop = m3d.Manifold.cube([c["perf_w"] - 8.0, 2.2, guide_h], center=True).translate(
        [perf_x, perf_y + c["perf_l"] / 2.0 + 1.2, deck_z + guide_h / 2.0]
    )
    shelf = deck + left_rail + right_rail + g_left + g_left_bump + g_right + g_right_bump + backstop

    # 3. Zone B (+X, -Y Bay): Dedicated Cradle for 21 x 25 mm V713 Boost+Charger
    cx, cy = meta["chg_center"]
    ped_h = c["chg_pedestal_h"]
    chg_z = deck_z + ped_h
    rail_h_chg = 2.6

    ped_w = c["chg_w"] + 3.2
    ped_l = c["chg_l"] + 2.0
    pedestal = m3d.Manifold.cube([ped_w, ped_l, ped_h + 0.5], center=True).translate(
        [cx, cy + 0.6, deck_z - 0.5 + (ped_h + 0.5) / 2.0]
    )
    chg_r1 = m3d.Manifold.cube([1.6, c["chg_l"], rail_h_chg], center=True).translate(
        [cx - c["chg_w"] / 2.0 - 0.8, cy, chg_z + rail_h_chg / 2.0]
    )
    chg_r2 = m3d.Manifold.cube([1.6, c["chg_l"], rail_h_chg], center=True).translate(
        [cx + c["chg_w"] / 2.0 + 0.8, cy, chg_z + rail_h_chg / 2.0]
    )
    peg_h = rail_h_chg + 3.0
    px_l = cx - c["chg_w"] / 2.0 + 0.3
    px_r = cx + c["chg_w"] / 2.0 - 0.3
    peg_l = make_cylinder(peg_h, 1.35, 20).translate([px_l, cy, chg_z])
    peg_r = make_cylinder(peg_h, 1.35, 20).translate([px_r, cy, chg_z])

    def make_pin_bump(side: int) -> m3d.Manifold:
        pts = [[side * -0.4, -0.7], [side * 0.3, 0.0], [side * 0.3, 0.3], [side * -0.4, 1.0]]
        if side < 0:
            pts.reverse()
        return rot_x_90(m3d.CrossSection([pts]).extrude(1.8)).translate([0, cy + 0.9, chg_z + 2.5])

    bump_l = make_pin_bump(1).translate([px_l + 1.35, 0, 0])
    bump_r = make_pin_bump(-1).translate([px_r - 1.35, 0, 0])

    back_l = m3d.Manifold.cube([5.5, 2.2, rail_h_chg + 0.8], center=True).translate(
        [cx - c["chg_w"] / 2.0 + 2.0, cy + c["chg_l"] / 2.0 + 1.1, chg_z + (rail_h_chg + 0.8) / 2.0]
    )
    back_r = m3d.Manifold.cube([5.5, 2.2, rail_h_chg + 0.8], center=True).translate(
        [cx + c["chg_w"] / 2.0 - 2.0, cy + c["chg_l"] / 2.0 + 1.1, chg_z + (rail_h_chg + 0.8) / 2.0]
    )
    lip_cs = m3d.CrossSection([[[0.0, 0.0], [0.0, 0.9], [-0.7, 0.9], [-0.7, 0.7]]])
    lip_raw = lip_cs.extrude(5.5).transform(
        np.array([[0, 0, 1, 0], [1, 0, 0, 0], [0, 1, 0, 0]], dtype=np.float64)
    )
    snap_lip_l = lip_raw.translate([cx - c["chg_w"] / 2.0 - 0.75, cy + c["chg_l"] / 2.0 + 0.05, chg_z + 1.65])
    snap_lip_r = lip_raw.translate([cx + c["chg_w"] / 2.0 - 4.75, cy + c["chg_l"] / 2.0 + 0.05, chg_z + 1.65])

    cradle = pedestal + chg_r1 + chg_r2 + peg_l + peg_r + bump_l + bump_r + back_l + back_r + snap_lip_l + snap_lip_r
    side_relief_ys = [cy - 9.0, cy - 3.8, cy + 9.5]
    side_cuts = [
        m3d.Manifold.cube([3.6, 4.2, rail_h_chg + ped_h + 1.0], center=True).translate(
            [cx - c["chg_w"] / 2.0 - 0.6, sy, deck_z + (ped_h + rail_h_chg) / 2.0]
        )
        for sy in side_relief_ys
    ]
    under_cut = m3d.Manifold.cube([14.0, 5.2, ped_h + 0.4], center=True).translate(
        [cx, cy + c["chg_l"] / 2.0 - 2.6, deck_z + ped_h / 2.0]
    )
    cradle = cradle - m3d.Manifold.compose(side_cuts + [under_cut])
    shelf = shelf + cradle

    # 4. Zone C (+X Stepped-In Wall): Vertical button wall at X=+23.5mm + 3 equal 18.2mm-wide alcoves
    #    with Ø 12.3 mm circular mounting holes for 12mm APIELE PBS-33B waterproof screw-in buttons!
    btn_wall_x = ow / 2.0 - c["btn_wall_inset"]  # +23.5 mm (outer mounting face of button wall)
    wall_h_top = (bh - 0.2) - shelf_z
    btn_wall = m3d.Manifold.cube([wall, wing_l, wall_h_top], center=True).translate(
        [btn_wall_x - wall / 2.0, (y0 + y1) / 2.0, shelf_z + wall_h_top / 2.0]
    )
    # Front end-cap wall at Y = y0+clr (closes off the charger bay from Button 1's alcove!)
    end_cap_w = c["btn_wall_inset"] + wall
    front_cap = m3d.Manifold.cube([end_cap_w, 1.8, wall_h_top], center=True).translate(
        [btn_wall_x - wall + end_cap_w / 2.0, y0 + clr + 0.9, shelf_z + wall_h_top / 2.0]
    )
    # Two 1.8mm inner divider fins separating the 3 alcoves (rear of Alcove 3 is closed by the solid +Y base wall!)
    fin_w = c["btn_wall_inset"] + 1.0
    fin_x = btn_wall_x - 1.0 + fin_w / 2.0
    alcove_fins = [
        rounded_rect_cs(fin_w, 1.8, 0.7, 16).extrude(wall_h_top).translate([fin_x, fy, shelf_z])
        for fy in c["alcove_fin_ys"]
    ]
    shelf = shelf + btn_wall + front_cap + m3d.Manifold.compose(alcove_fins)

    # Subtract three (3) big circular Ø 12.3 mm holes for the screw-in PBS-33B buttons!
    btn_z = c["btn_z_center"]
    btn_holes = [
        make_cylinder_x(c["btn_hole_d"] / 2.0, wall + 6.0, 48).translate(
            [btn_wall_x - wall / 2.0, ay, btn_z]
        )
        for ay in c["alcove_centers_y"]
    ]

    # 5. Battery Wire Pass-Through & Finger-Lift Slot at +Y rear of shelf, offset to -X (clear of Button 3!)
    wire_slot = rounded_rect_cs(22.0, 9.0, 3.5, 24).extrude(sth + 4.0).translate(
        [-10.0, 37.5, shelf_z - 2.0]
    )

    shelf = shelf - m3d.Manifold.compose(btn_holes + [wire_slot])
    return shelf


def build_lid(c: dict, meta: dict) -> m3d.Manifold:
    """
    Build the V7 Round Buttons Tool-Free Snap-Fit Lid:
      - Full 62 x 96 x 3.0 mm top plate covering the 3 button alcoves.
      - Inner registration lip following the upper rim contour.
      - 4 compliant snap-hook latches locking into the rigid base walls (-X front/rear, +X front, +Y rear).
      - Open 4-LED V713 charge indicator window.
    """
    ow, ol, lh = c["outer_w"], c["outer_l"], c["lid_h"]
    wall = c["wall"]
    iw, il = ow - 2 * wall, ol - 2 * wall

    lid = full_outer_rect_cs(c).extrude(lh)

    # Inner registration lip following upper_outer_cs
    clr = c["lip_clearance"]
    u_cs = upper_outer_cs(c)
    lip_outer = u_cs.offset(-wall - clr).extrude(c["lip_h"])
    lip_inner = u_cs.offset(-wall - clr - 1.6).extrude(c["lip_h"] + 1.0)
    lip = (lip_outer - lip_inner).translate([0, 0, -c["lip_h"]])
    trim_led = m3d.Manifold.cube([c["wire_notch_w"] + 1.2, 6.0, c["lip_h"] + 2.0], center=True).translate(
        [meta["led_exit_x"], il / 2.0 - 1.0, -c["lip_h"] / 2.0]
    )
    trim_esp = m3d.Manifold.cube([c["esp_usb_w"] + 1.2, 6.0, c["lip_h"] + 2.0], center=True).translate(
        [meta["esp_center"][0], -il / 2.0 + 1.0, -c["lip_h"] / 2.0]
    )
    lid = lid + (lip - trim_led - trim_esp)

    # 3 Side Compliant Snap-Hook Latches (-X front/rear, +X front)
    hook_drop = c["snap_z_from_top"] + 1.5
    hooks = []
    hook_specs = [
        (-1, -iw / 2.0 + clr, -30.0, c["snap_w"]),
        (-1, -iw / 2.0 + clr, 30.0, c["snap_w"]),
        (1, iw / 2.0 - clr, -30.0, c["snap_w"]),
    ]
    for side, x_edge, sy, sw in hook_specs:
        arm = m3d.Manifold.cube([1.6, sw, hook_drop], center=True).translate(
            [x_edge - side * 0.8, sy, -hook_drop / 2.0]
        )
        pts = [[0.0, -1.2], [side * c["snap_overhang"], 0.0], [0.0, 1.0]]
        if side < 0:
            pts.reverse()
        bead_cs = m3d.CrossSection([pts])
        bead = rot_x_90(bead_cs.extrude(sw)).translate(
            [x_edge - side * 0.1, sy + sw / 2.0, -c["snap_z_from_top"]]
        )
        hooks.append(arm + bead)

    # 4th Compliant Snap-Hook Latch on the +Y rear wall at X = +10.0 mm (clear of LED notch & JST2!)
    y_edge = il / 2.0 - clr
    sw_y = c["snap_w"]
    arm_y = m3d.Manifold.cube([sw_y, 1.6, hook_drop], center=True).translate(
        [10.0, y_edge - 0.8, -hook_drop / 2.0]
    )
    pts_y = [[0.0, -1.2], [c["snap_overhang"], 0.0], [0.0, 1.0]]
    bead_y = rot_z_90(rot_x_90(m3d.CrossSection([pts_y]).extrude(sw_y))).translate(
        [10.0 - sw_y / 2.0, y_edge - 0.1, -c["snap_z_from_top"]]
    )
    hooks.append(arm_y + bead_y)
    lid = lid + m3d.Manifold.compose(hooks)

    # Open 4-LED Charge Indicator Window above V713
    cx, cy = meta["chg_center"]
    win_x = cx + 8.5
    win_y = cy + 6.5
    win_w, win_l = 4.6, 8.8
    win_cut = m3d.Manifold.cube([win_w, win_l, lh + 2.0], center=True).translate([win_x, win_y, lh / 2.0])

    return lid - win_cut


def export_grouped_3mf(
    out_path: Path,
    base_tm: trimesh.Trimesh,
    shelf_tm: trimesh.Trimesh,
    lid_tm: trimesh.Trimesh,
    inlay_tm: trimesh.Trimesh,
) -> None:
    """Export a single 3MF build plate with Base, Removable Shelf, and grouped Lid+Inlay assembly."""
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
        mesh_xml(1, "v7_round_buttons_base", base_tm),
        mesh_xml(2, "v7_round_buttons_shelf", shelf_tm),
        mesh_xml(3, "v7_round_buttons_lid", lid_tm),
        mesh_xml(4, "v7_round_buttons_dragon_inlay", inlay_tm),
        '    <object id="10" name="v7_round_buttons_lid_assembly" type="model">\n'
        '      <components>\n'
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
        '    <item objectid="1" transform="1 0 0 0 1 0 0 0 1 -72 0 0" />\n'
        '    <item objectid="2" transform="1 0 0 0 1 0 0 0 1 0 0 0" />\n'
        '    <item objectid="10" transform="1 0 0 0 1 0 0 0 1 72 0 0" />\n'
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
    shelf_tm: trimesh.Trimesh,
    lid_tm: trimesh.Trimesh,
    inlay_tm: trimesh.Trimesh,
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
        "shelf": mesh_to_json(shelf_tm),
        "lid": mesh_to_json(lid_tm),
        "inlay": mesh_to_json(inlay_tm),
        "cfg": cfg,
        "meta": meta,
    }
    html = f"""<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <title>WDW 10K MSEP Controller Box V7 Round Buttons — 5000mAh Battery + 3x 12mm PBS-33B</title>
  <style>
    * {{ box-sizing: border-box; margin: 0; padding: 0; font-family: system-ui, -apple-system, sans-serif; }}
    body {{ background: #0f172a; color: #e2e8f0; overflow: hidden; }}
    #hud {{
      position: fixed; top: 14px; left: 14px; z-index: 10;
      background: rgba(15, 23, 42, 0.90); border: 1px solid #334155;
      border-radius: 12px; padding: 14px 16px; max-width: 420px; backdrop-filter: blur(8px);
    }}
    h1 {{ font-size: 15px; font-weight: 700; color: #38bdf8; margin-bottom: 6px; }}
    p {{ font-size: 12px; color: #cbd5e1; line-height: 1.45; margin-bottom: 10px; }}
    .btns {{ display: flex; flex-wrap: wrap; gap: 6px; }}
    button {{
      background: #1e293b; color: #f8fafc; border: 1px solid #475569;
      border-radius: 7px; padding: 6px 10px; font-size: 12px; cursor: pointer;
    }}
    button:hover {{ background: #334155; border-color: #38bdf8; }}
    .legend {{ margin-top: 10px; font-size: 11px; color: #94a3b8; display: grid; grid-template-columns: 1fr 1fr; gap: 4px; }}
    .dot {{ display: inline-block; width: 9px; height: 9px; border-radius: 50%; margin-right: 5px; }}
  </style>
  <script type="importmap">
  {{
    "imports": {{
      "three": "https://unpkg.com/three@0.160.0/build/three.module.js",
      "three/addons/": "https://unpkg.com/three@0.160.0/examples/jsm/"
    }}
  }}
  </script>
</head>
<body>
  <div id="hud">
    <h1>🐉 MSEP Controller Box V7 Round Buttons (3× 12mm PBS-33B)</h1>
    <p>62 × 96 × 41 mm two-story PETG enclosure (zero print supports!). Bottom bay fits 82.5 × 50 × 10 mm 5000mAh LiPo pack; removable shelf features 3× 18.2mm alcoves (20mm pitch) with Ø 12.3mm holes for screw-in PBS-33B buttons (20.0mm rear clearance to perfboard!).</p>
    <div class="btns">
      <button id="toggleExplode">Explode View</button>
      <button id="toggleLidVis">Toggle Lid</button>
      <button id="toggleShelfVis">Toggle Shelf</button>
      <button id="toggleElec">Toggle Internals</button>
      <button id="toggleXray">X-Ray Base</button>
      <button id="resetCam">Reset Camera</button>
    </div>
    <div class="legend">
      <span><i class="dot" style="background:#334155"></i>Base Tub</span>
      <span><i class="dot" style="background:#64748b"></i>Removable Shelf</span>
      <span><i class="dot" style="background:#22c55e"></i>Pete's Dragon Inlay</span>
      <span><i class="dot" style="background:#f97316"></i>5000mAh Battery</span>
      <span><i class="dot" style="background:#38bdf8"></i>ESP32 & V713</span>
      <span><i class="dot" style="background:#ef4444"></i>3× 12mm PBS-33B</span>
    </div>
  </div>
  <script type="module">
    import * as THREE from 'three';
    import {{ OrbitControls }} from 'three/addons/controls/OrbitControls.js';

    const DATA = {json.dumps(data)};
    const cfg = DATA.cfg;
    const meta = DATA.meta;

    const scene = new THREE.Scene();
    scene.background = new THREE.Color(0x0f172a);
    const camera = new THREE.PerspectiveCamera(42, window.innerWidth / window.innerHeight, 0.1, 1000);
    camera.up.set(0, 0, 1);
    camera.position.set(110, -130, 105);

    const renderer = new THREE.WebGLRenderer({{ antialias: true }});
    renderer.setSize(window.innerWidth, window.innerHeight);
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    document.body.appendChild(renderer.domElement);

    const controls = new OrbitControls(camera, renderer.domElement);
    controls.target.set(0, 0, 20);
    controls.enableDamping = true;

    scene.add(new THREE.AmbientLight(0xffffff, 0.65));
    const dl1 = new THREE.DirectionalLight(0xffffff, 1.0);
    dl1.position.set(90, -100, 140);
    scene.add(dl1);
    const dl2 = new THREE.DirectionalLight(0x93c5fd, 0.55);
    dl2.position.set(-90, 100, -40);
    scene.add(dl2);

    function makeMesh(obj, color, opacity = 1.0) {{
      const geo = new THREE.BufferGeometry();
      geo.setAttribute('position', new THREE.Float32BufferAttribute(obj.vertices, 3));
      geo.setIndex(obj.faces);
      geo.computeVertexNormals();
      const mat = new THREE.MeshStandardMaterial({{
        color, roughness: 0.42, metalness: 0.1,
        transparent: opacity < 1.0, opacity
      }});
      return new THREE.Mesh(geo, mat);
    }}

    const baseMesh = makeMesh(DATA.base, 0x334155);
    const shelfGroup = new THREE.Group();
    const shelfMesh = makeMesh(DATA.shelf, 0x64748b);
    shelfGroup.add(shelfMesh);

    const lidGroup = new THREE.Group();
    const lidMesh = makeMesh(DATA.lid, 0x1e293b);
    const inlayMesh = makeMesh(DATA.inlay, 0x22c55e);
    lidGroup.add(lidMesh, inlayMesh);
    lidGroup.position.z = cfg.base_h;

    scene.add(baseMesh, shelfGroup, lidGroup);

    // 5000mAh Battery Mockup (82.5 x 50.0 x 10.0 mm)
    const battGroup = new THREE.Group();
    const battMesh = new THREE.Mesh(
      new THREE.BoxGeometry(cfg.batt_w, cfg.batt_l, cfg.batt_h),
      new THREE.MeshStandardMaterial({{ color: 0xf97316, roughness: 0.35, metalness: 0.2 }})
    );
    battMesh.position.set(0, 0, cfg.floor + cfg.batt_h / 2.0);
    battGroup.add(battMesh);
    scene.add(battGroup);

    // Upper-Story Electronics + 3x 12mm PBS-33B Screw-In Buttons Mockup
    const elecGroup = new THREE.Group();
    const perfZ = cfg.deck_z + cfg.esp_standoff_h;
    const perf = new THREE.Mesh(
      new THREE.BoxGeometry(30.0, 70.0, 1.6),
      new THREE.MeshStandardMaterial({{ color: 0x15803d }})
    );
    perf.position.set(meta.perf_center[0], meta.perf_center[1], perfZ + 0.8);
    elecGroup.add(perf);

    const esp = new THREE.Mesh(
      new THREE.BoxGeometry(28.0, 54.5, 1.6),
      new THREE.MeshStandardMaterial({{ color: 0x0284c7 }})
    );
    esp.position.set(meta.esp_center[0], meta.esp_center[1], perfZ + 1.6 + cfg.esp_header_h + 0.8);
    elecGroup.add(esp);

    const v713 = new THREE.Mesh(
      new THREE.BoxGeometry(21.0, 25.0, 1.6),
      new THREE.MeshStandardMaterial({{ color: 0x0ea5e9 }})
    );
    v713.position.set(meta.chg_center[0], meta.chg_center[1], meta.chg_z + 0.8);
    elecGroup.add(v713);

    const btnWallX = cfg.outer_w / 2.0 - cfg.btn_wall_inset;
    const btnColors = [0xef4444, 0xfacc15, 0x3b82f6];
    meta.alcove_centers_y.forEach((ay, idx) => {{
      // Outer 17.5mm bezel flange
      const bezel = new THREE.Mesh(
        new THREE.CylinderGeometry(8.75, 8.75, 2.5, 32),
        new THREE.MeshStandardMaterial({{ color: 0x1e293b, roughness: 0.35 }})
      );
      bezel.rotation.z = Math.PI / 2;
      bezel.position.set(btnWallX + 1.25, ay, cfg.btn_z_center);
      // Button plunger cap
      const cap = new THREE.Mesh(
        new THREE.CylinderGeometry(5.5, 5.5, 4.5, 32),
        new THREE.MeshStandardMaterial({{ color: btnColors[idx % 3], roughness: 0.3 }})
      );
      cap.rotation.z = Math.PI / 2;
      cap.position.set(btnWallX + 4.75, ay, cfg.btn_z_center);
      // Rear 12mm threaded barrel + body (18.0mm deep behind mounting face -> reaches X=+5.5mm, clear of perfboard!)
      const barrel = new THREE.Mesh(
        new THREE.CylinderGeometry(6.0, 6.0, 18.0, 28),
        new THREE.MeshStandardMaterial({{ color: 0x475569, roughness: 0.5 }})
      );
      barrel.rotation.z = Math.PI / 2;
      barrel.position.set(btnWallX - 9.0, ay, cfg.btn_z_center);
      // M12 hex nut on inside of wall
      const nut = new THREE.Mesh(
        new THREE.CylinderGeometry(8.2, 8.2, 3.0, 6),
        new THREE.MeshStandardMaterial({{ color: 0x94a3b8, metalness: 0.6, roughness: 0.3 }})
      );
      nut.rotation.z = Math.PI / 2;
      nut.position.set(btnWallX - cfg.wall - 1.5, ay, cfg.btn_z_center);
      elecGroup.add(bezel, cap, barrel, nut);
    }});
    shelfGroup.add(elecGroup);

    let exploded = false;
    let xray = false;
    document.getElementById('toggleExplode').onclick = () => {{
      exploded = !exploded;
      shelfGroup.position.z = exploded ? 28 : 0;
      lidGroup.position.z = cfg.base_h + (exploded ? 56 : 0);
    }};
    document.getElementById('toggleLidVis').onclick = () => {{ lidGroup.visible = !lidGroup.visible; }};
    document.getElementById('toggleShelfVis').onclick = () => {{ shelfGroup.visible = !shelfGroup.visible; }};
    document.getElementById('toggleElec').onclick = () => {{
      const v = !elecGroup.visible;
      elecGroup.visible = v;
      battGroup.visible = v;
    }};
    document.getElementById('toggleXray').onclick = () => {{
      xray = !xray;
      baseMesh.material.transparent = xray;
      baseMesh.material.opacity = xray ? 0.32 : 1.0;
      baseMesh.material.needsUpdate = true;
    }};
    document.getElementById('resetCam').onclick = () => {{
      camera.position.set(110, -130, 105);
      controls.target.set(0, 0, 20);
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
    preview_path = out_dir / "v7_round_buttons_preview.html"
    preview_path.write_text(html, encoding="utf-8")
    return preview_path


def main() -> None:
    out_dir = Path("3d_panels/controller_box")
    out_dir.mkdir(parents=True, exist_ok=True)

    base_m, meta = build_base(CFG)
    shelf_m = build_shelf(CFG, meta)
    lid_m = build_lid(CFG, meta)
    inlay_m = build_artwork_inlay(Path("assets/petes_dragon_transparent.png"), 32.0, 0.6, CFG["lid_h"])
    lid_etched_m = lid_m - inlay_m

    base_tm = manifold_to_trimesh(base_m)
    shelf_assy_tm = manifold_to_trimesh(shelf_m)
    lid_assy_tm = manifold_to_trimesh(lid_etched_m)
    inlay_assy_tm = manifold_to_trimesh(inlay_m)

    shelf_print_tm = manifold_to_trimesh(shelf_m.translate([0, 0, -CFG["shelf_z"]]))
    lid_print_tm = manifold_to_trimesh(rot_x_180(lid_etched_m).translate([0, 0, CFG["lid_h"]]))
    inlay_print_tm = manifold_to_trimesh(rot_x_180(inlay_m).translate([0, 0, CFG["lid_h"]]))

    base_tm.export(out_dir / "v7_round_buttons_base.stl")
    shelf_print_tm.export(out_dir / "v7_round_buttons_shelf.stl")
    lid_print_tm.export(out_dir / "v7_round_buttons_lid.stl")
    inlay_print_tm.export(out_dir / "v7_round_buttons_dragon_inlay.stl")

    plate_3mf = out_dir / "v7_round_buttons_plate.3mf"
    export_grouped_3mf(plate_3mf, base_tm, shelf_print_tm, lid_print_tm, inlay_print_tm)

    preview_path = write_preview_html(out_dir, base_tm, shelf_assy_tm, lid_assy_tm, inlay_assy_tm, CFG, meta)

    print(f"V7 Round Base   watertight: {base_tm.is_watertight} | Z min: {base_tm.bounds[0][2]:.4f} | Bounds: {np.round(base_tm.extents, 2)}")
    print(f"V7 Round Shelf  watertight: {shelf_print_tm.is_watertight} | Z min: {shelf_print_tm.bounds[0][2]:.4f} | Bounds: {np.round(shelf_print_tm.extents, 2)}")
    print(f"V7 Round Lid    watertight: {lid_print_tm.is_watertight} | Z min: {lid_print_tm.bounds[0][2]:.4f} | Bounds: {np.round(lid_print_tm.extents, 2)}")
    print(f"V7 Round Inlay  watertight: {inlay_print_tm.is_watertight} | Z min: {inlay_print_tm.bounds[0][2]:.4f} | Bounds: {np.round(inlay_print_tm.extents, 2)}")
    print(f"3MF Plate: {plate_3mf} ({plate_3mf.stat().st_size / 1024:.1f} KB)")
    print(f"Preview:   {preview_path}")


if __name__ == "__main__":
    main()
