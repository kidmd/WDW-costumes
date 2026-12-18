"""
Parametric 3D CAD Generator — WDW 10K MSEP Controller Box (V4 Side-by-Side + 7mm Panel-Mount Buttons).

Hardware layout (V4 simplified side-by-side architecture):
  1. -X Bay: 30 x 70 mm Perfboard with 38-pin ESP32 DevKit on 8.5mm female headers,
     USB port exposed on -Y short edge ("ESP").
  2. +X, -Y Bay: 21 x 25 mm V713 USB-C 5V Boost+Charger sitting in a dedicated floor cradle
     (with side-notch pegs, solder-blob reliefs, and an integrated +Y rear backstop so it
     never slides backwards when plugging in USB-C), USB-C exposed on -Y ("CHG").
  3. +X Long Side (+Y 46mm open zone): Three (3) 7 mm mini threaded panel-mount buttons
     with hex nuts, protective collars on Buttons 2 & 3, and a captive sliding shutter door
     over Power Button 1.
  4. +Y Short Edge: 2-pin JST LiPo socket cutout (on perfboard edge) + 3-pin JST LED wire
     clamshell U-notch with internal strain-relief bollards.
  5. Tool-free Snap-Fit Lid (zero M3 screws) with 4 compliant snap-hook latches, perfboard &
     V713 USB-C hold-down posts, clear PETG 4-LED charge window, and 2-color Pete's Dragon inlay.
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
    # Overall outer envelope (62 x 80 x 27.5 mm — compact side-by-side floor layout!)
    "outer_w": 62.0,          # X width (30mm perfboard + 21mm V713 side-by-side)
    "outer_l": 80.0,          # Y length (fits 70mm perfboard + 2-pin JST + 3-pin bollards)
    "base_h": 24.5,           # Z height of base tub (clears ESP32 on 8.5mm headers + lip)
    "lid_h": 3.0,             # Z thickness of lid plate (total height = 27.5 mm)
    "wall": 2.4,              # Perimeter wall thickness
    "floor": 2.2,             # Bottom floor thickness
    "corner_r": 4.0,          # Outer corner fillet radius (FlipBelt-friendly + clears button 3)

    # Snap-fit lid lip & compliant hook latches (no screws!)
    "lip_h": 1.8,             # Inner registration lip height
    "lip_clearance": 0.25,    # XY gap between lid lip and inner wall
    "snap_overhang": 0.75,    # Snap bead protrusion into wall groove
    "snap_w": 10.0,           # Width of each snap-hook tab
    "snap_z_from_top": 3.6,   # Groove center below base rim

    # Zone A (-X Bay): 30 x 70 mm Perfboard + 38-pin ESP32 on 8.5mm female headers
    "perf_w": 30.6,           # 30mm perfboard + 0.6mm tolerance
    "perf_l": 70.8,           # 70mm perfboard + 0.8mm tolerance
    "perf_x": -12.6,          # -X bay center (spans -27.9 to +2.7mm)
    "esp_w": 28.0,            # 38-pin ESP32 width
    "esp_l": 54.5,            # 38-pin ESP32 length
    "esp_standoff_h": 3.5,    # Clearance under perfboard for solder joints
    "esp_header_h": 8.5,      # Female header socket height between perfboard & ESP32
    "esp_usb_w": 13.0,        # ESP32 USB cutout width on -Y
    "esp_usb_h": 7.6,         # Cutout height
    "esp_usb_z_center": 20.9, # Raised +2.0mm from 18.9mm per test fit

    # Zone B (+X, -Y Bay): 21 x 25 mm V713 Boost+Charger on dedicated floor cradle
    "chg_x": 16.0,            # +X bay center (spans +4.9 to +27.1mm)
    "chg_pedestal_h": 3.0,    # Raised floor pedestal (clears 1.5mm underside solder blobs)
    "chg_w": 21.7,            # 21mm V713 board + 0.7mm tolerance (tightened -0.5mm per test fit)
    "chg_l": 26.2,            # 25mm V713 board + 1.2mm tolerance
    "chg_usb_w": 11.5,        # Charger USB-C cutout width on -Y
    "chg_usb_h": 6.8,         # Cutout height
    "chg_usb_z_center": 8.6,  # 2.2 floor + 3.0 pedestal + 3.4 half-USB-C = 8.6mm

    # Zone C (+X Stepped-In Wall): 3 Equal 12.4mm-Wide Alcoves (14mm deep) for 12x12mm 4-Pin Tactile Buttons
    "btn_wall_inset": 14.0,   # Button wall stepped 14mm inward (-X) so buttons sit in 14mm deep alcoves
    "alcove_y_start": -6.5,   # Y where the +X wall steps inward (right behind V713 backstop)
    "alcove_centers_y": [-0.3, 14.3, 28.9], # Exact centers of the 3 equal 12.4mm-wide alcoves
    "btn_pin_hole_d": 2.6,    # Four 2.6mm holes per switch (4 pins + soldered wires, PETG shrink-compensated)
    "btn_pin_dy": 2.5,        # 5.0mm pin-to-pin spacing along Y (±2.5mm)
    "btn_pin_dz": 6.25,       # 12.5mm row-to-row spacing along Z (±6.25mm)
    "btn_z_center": 13.35,    # Vertical center inside the 22.3mm tall alcove (Z=2.2..24.5)

    # Zone D (+Y Short Edge): 2-pin JST Socket Cutout + 3-pin JST LED Wire U-Notch
    "jst2_w": 11.0,           # 2-pin JST-PH socket opening width
    "jst2_h": 8.0,            # 2-pin JST-PH socket opening height
    "jst2_z_center": 12.3,    # Raised +2.0mm from 10.3mm for clean JST-PH clearance
    "wire_notch_w": 5.5,      # 3-pin JST LED wire notch width
    "wire_notch_h": 3.0,      # Rectangular notch depth from top rim (3.0mm deep)
    "led_exit_x": -7.0,       # Centered on the +Y wall (-31.0 to +17.0mm -> center = -7.0mm)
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


def full_outer_rect_cs(c: dict) -> m3d.CrossSection:
    """Full outer rectangular footprint (62 x 80 mm) with straight -X wall and +X alcove roof/floor."""
    return rounded_rect_cs(c["outer_w"], c["outer_l"], c["corner_r"], 48)


def box_outer_cs(c: dict) -> m3d.CrossSection:
    """Build the 2D outer wall footprint: straight -X wall (-31mm), +X front bay (+31mm), +X rear inset."""
    ow, ol, cr = c["outer_w"], c["outer_l"], c["corner_r"]
    inset = c["btn_wall_inset"]
    y_split = c["alcove_y_start"]
    # Main body (-31.0 to +31.0 - inset)
    main_w = ow - inset
    r1 = rounded_rect_cs(main_w, ol, cr, 48).translate([-inset / 2.0, 0.0])
    # Front-right -Y bay (stays strictly on +X side so -X wall remains straight!)
    bay_w = 30.0
    bay_l = y_split - (-ol / 2.0)
    r2 = rounded_rect_cs(bay_w, bay_l, cr, 48).translate([ow / 2.0 - bay_w / 2.0, -ol / 2.0 + bay_l / 2.0])
    return r1 + r2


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


def build_snail_inlays(
    png_path: Path, target_w: float, depth: float, lid_h: float
) -> tuple[m3d.Manifold, m3d.Manifold, m3d.Manifold]:
    """Split high-res SimpleSnail into Magenta (body), Blue (outer outline + neck lines + stripes), and Green inlays."""
    arr = np.array(Image.open(png_path).convert("RGBA"))
    opaque = arr[:, :, 3] > 128
    r, g, b = arr[:, :, 0].astype(np.int16), arr[:, :, 1].astype(np.int16), arr[:, :, 2].astype(np.int16)
    gold_mask = opaque & (r > 150) & (g > 120) & (b < 130)
    # Dark neck lines + eye pupil (X < 620 in 1391px image) -> thickened slightly & mapped to Blue
    xs_grid = np.broadcast_to(np.arange(arr.shape[1])[None, :], arr.shape[:2])
    neck_marks = opaque & (~gold_mask) & (xs_grid < 620) & (r < 75) & (g < 75) & (b < 75)
    neck_marks = (cv2.dilate(neck_marks.astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5))) > 0) & opaque & (~gold_mask)
    magenta_mask = opaque & (~gold_mask) & (~neck_marks) & (r > g + 20) & (r > 80)
    green_orig = opaque & (~gold_mask) & (~magenta_mask) & (~neck_marks) & (g > r + 15) & (g > b + 15)
    black_mask = opaque & (~gold_mask) & (~magenta_mask) & (~neck_marks) & (~green_orig) & (r < 45) & (g < 45) & (b < 55)
    blue_orig = opaque & (~gold_mask) & (~magenta_mask) & (~neck_marks) & (~green_orig) & (~black_mask)

    # 1. Blue outline around the whole snail (~0.6mm wide at 45mm target width)
    k_outer = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (19, 19))
    outer_outline = (cv2.dilate(opaque.astype(np.uint8), k_outer) > 0) & (~opaque)
    # 2. Green outlines around the black (now blue) radial shell wedges
    shell_black_mask = black_mask & (xs_grid > 380)
    k_green = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (11, 11))
    radial_green_outline = (cv2.dilate(shell_black_mask.astype(np.uint8), k_green) > 0) & (~shell_black_mask) & opaque & (~gold_mask) & (~magenta_mask)

    blue_mask = outer_outline | neck_marks | blue_orig | black_mask
    green_mask = green_orig | radial_green_outline

    full_mask = opaque | outer_outline
    ys, xs = np.where(full_mask)
    min_px, max_px = float(xs.min()), float(xs.max())
    min_py, max_py = float((-ys).min()), float((-ys).max())
    scale = target_w / max(max_px - min_px, 1e-3)
    cx = (min_px + max_px) / 2.0
    cy = (min_py + max_py) / 2.0

    def mask_to_manifold(mask: np.ndarray) -> m3d.Manifold:
        cnts, _ = cv2.findContours(mask.astype(np.uint8), cv2.RETR_CCOMP, cv2.CHAIN_APPROX_SIMPLE)
        polys = []
        for cnt in cnts:
            if cv2.contourArea(cnt) < 40:
                continue
            approx = cv2.approxPolyDP(cnt, 1.5, True).reshape(-1, 2)
            if len(approx) >= 3:
                polys.append([[float(x), float(-y)] for x, y in approx])
        cs = m3d.CrossSection(polys, m3d.FillRule.EvenOdd)
        cs = cs.translate([-cx, -cy]).scale([scale, scale])
        return cs.extrude(depth).translate([-2.0, 10.0, lid_h - depth])

    magenta_m = mask_to_manifold(magenta_mask)
    green_m = mask_to_manifold(green_mask) - magenta_m
    blue_m = mask_to_manifold(blue_mask) - magenta_m - green_m
    return magenta_m, blue_m, green_m


def build_base(c: dict) -> tuple[m3d.Manifold, dict]:
    ow, ol, bh = c["outer_w"], c["outer_l"], c["base_h"]
    wall, floor, cr = c["wall"], c["floor"], c["corner_r"]
    iw, il = ow - 2 * wall, ol - 2 * wall
    ir = max(2.0, cr - wall)

    # 1. Outer walls (T-shaped) + full-width floor covering the button alcoves
    outer_cs = box_outer_cs(c)
    inner_cs = outer_cs.offset(-wall)
    outer = outer_cs.extrude(bh)
    cavity = inner_cs.extrude(bh - floor + 1.0).translate([0, 0, floor])
    full_floor = full_outer_rect_cs(c).extrude(floor)
    base = (outer - cavity) + full_floor

    # 2. Zone A (-X Bay): 30 x 70 mm Perfboard + 38-pin ESP32 on 8.5mm female headers
    perf_x = c["perf_x"]
    perf_y = -il / 2.0 + c["perf_l"] / 2.0 + 0.6
    esp_x = perf_x
    esp_y = perf_y - (c["perf_l"] - c["esp_l"]) / 2.0 + 1.0
    rail_w, rail_h, rail_l = 2.4, c["esp_standoff_h"], c["perf_l"] - 6.0
    left_rail = m3d.Manifold.cube([rail_w, rail_l, rail_h], center=True).translate(
        [perf_x - c["perf_w"] / 2.0 + 1.6, perf_y, floor + rail_h / 2.0]
    )
    right_rail = m3d.Manifold.cube([rail_w, rail_l, rail_h], center=True).translate(
        [perf_x + c["perf_w"] / 2.0 - 1.6, perf_y, floor + rail_h / 2.0]
    )
    guide_h = rail_h + 3.5
    g_left_x = perf_x - c["perf_w"] / 2.0 - 1.0
    g_left = m3d.Manifold.cube([1.8, 14.0, guide_h], center=True).translate(
        [g_left_x, perf_y + 8.0, floor + guide_h / 2.0]
    )
    g_right_x = perf_x + c["perf_w"] / 2.0 + 1.0
    guide_h_right = guide_h + 3.0
    g_right = m3d.Manifold.cube([1.8, 14.0, guide_h_right], center=True).translate(
        [g_right_x, perf_y + 8.0, floor + guide_h_right / 2.0]
    )
    # 0.3mm inward snap-lock bumps on both g_left (+X) and g_right (-X) sized for 1.75mm perfboard (Z = 7.45mm bottom chamfer, 7.75mm peak)
    perf_top_z_nom = floor + c["esp_standoff_h"] + 1.75
    gl_bump_pts = [[-0.4, -0.7], [0.3, 0.0], [0.3, 0.3], [-0.4, 1.0]]
    g_left_bump = rot_x_90(m3d.CrossSection([gl_bump_pts]).extrude(8.0)).translate(
        [g_left_x + 0.9, perf_y + 8.0 + 4.0, perf_top_z_nom + 0.30]
    )
    gr_bump_pts = [[0.4, -0.7], [-0.3, 0.0], [-0.3, 0.3], [0.4, 1.0]]
    gr_bump_pts.reverse()
    g_right_bump = rot_x_90(m3d.CrossSection([gr_bump_pts]).extrude(8.0)).translate(
        [g_right_x - 0.9, perf_y + 8.0 + 4.0, perf_top_z_nom + 0.30]
    )
    backstop = m3d.Manifold.cube([c["perf_w"] - 8.0, 2.2, guide_h], center=True).translate(
        [perf_x, perf_y + c["perf_l"] / 2.0 + 1.2, floor + guide_h / 2.0]
    )
    base = base + left_rail + right_rail + g_left + g_left_bump + g_right + g_right_bump + backstop

    # 3. Zone B (+X, -Y Bay): Dedicated Floor Cradle for 21 x 25 mm V713 Boost+Charger
    #    Molded directly into the base with an integrated +Y rear backstop so USB-C insertion NEVER pushes it back!
    cx = c["chg_x"]
    cy = -il / 2.0 + c["chg_l"] / 2.0 + 0.6
    ped_h = c["chg_pedestal_h"]
    chg_z = floor + ped_h
    rail_h_chg = 2.6

    # Floor pedestal (wide enough to fully support side rails with zero overhang!)
    ped_w = c["chg_w"] + 3.6
    ped_l = c["chg_l"] + 2.0
    pedestal = m3d.Manifold.cube([ped_w, ped_l, ped_h + 0.5], center=True).translate(
        [cx, cy + 0.6, floor - 0.5 + (ped_h + 0.5) / 2.0]
    )
    # Side retaining rails + semicircular side-notch locking pegs
    chg_r1 = m3d.Manifold.cube([1.8, c["chg_l"], rail_h_chg], center=True).translate(
        [cx - c["chg_w"] / 2.0 - 0.9, cy, chg_z + rail_h_chg / 2.0]
    )
    chg_r2 = m3d.Manifold.cube([1.8, c["chg_l"], rail_h_chg], center=True).translate(
        [cx + c["chg_w"] / 2.0 + 0.9, cy, chg_z + rail_h_chg / 2.0]
    )
    peg_h = rail_h_chg + 3.0  # 3mm taller flexible side-notch locking pins (5.6mm total)
    px_l = cx - c["chg_w"] / 2.0 + 0.3
    px_r = cx + c["chg_w"] / 2.0 - 0.3
    peg_l = make_cylinder(peg_h, 1.35, 20).translate([px_l, cy, chg_z])
    peg_r = make_cylinder(peg_h, 1.35, 20).translate([px_r, cy, chg_z])
    # 0.3mm inward snap-lock bumps 2.5mm up from cradle floor (45-deg self-supporting chamfers)
    def make_pin_bump(side: int) -> m3d.Manifold:
        pts = [[side * -0.4, -0.7], [side * 0.3, 0.0], [side * 0.3, 0.3], [side * -0.4, 1.0]]
        if side < 0:
            pts.reverse()
        return rot_x_90(m3d.CrossSection([pts]).extrude(1.8)).translate([0, cy + 0.9, chg_z + 2.5])
    bump_l = make_pin_bump(1).translate([px_l + 1.35, 0, 0])
    bump_r = make_pin_bump(-1).translate([px_r - 1.35, 0, 0])
    # Solid integrated +Y rear backstop (split left/right for bottom-edge wires) + 45-deg snap-over lips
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
    # Relief cutouts for V713 solder blobs: 3 on -X rail + 1 underside slot at +Y
    side_relief_ys = [cy - 9.0, cy - 3.8, cy + 9.5]
    side_cuts = [
        m3d.Manifold.cube([3.6, 4.2, rail_h_chg + ped_h + 1.0], center=True).translate(
            [cx - c["chg_w"] / 2.0 - 0.6, sy, floor + (ped_h + rail_h_chg) / 2.0]
        )
        for sy in side_relief_ys
    ]
    under_cut = m3d.Manifold.cube([14.0, 5.2, ped_h + 0.4], center=True).translate(
        [cx, cy + c["chg_l"] / 2.0 - 2.6, floor + ped_h / 2.0]
    )
    cradle = cradle - m3d.Manifold.compose(side_cuts + [under_cut])
    base = base + cradle

    # 4. Zone C (+X Stepped-In Wall): 3 Equal 12.4mm-Deep Alcoves + Four 2mm Pin Holes per 12x12mm Switch
    btn_wall_x = ow / 2.0 - c["btn_wall_inset"]
    alcove_ys = c["alcove_centers_y"]
    btn_z = c["btn_z_center"]
    fin_w = c["btn_wall_inset"] + 1.0
    fin_x = btn_wall_x - 1.0 + fin_w / 2.0
    fin_ys = [7.0, 21.6, 36.2]  # 3 equal 12.4mm-wide alcoves (-6.5..5.9, 8.1..20.5, 22.7..35.1)
    alcove_fins = [
        rounded_rect_cs(fin_w, 2.2, 0.9, 16).extrude(bh).translate([fin_x, fy, 0.0])
        for fy in fin_ys
    ]
    base = base + m3d.Manifold.compose(alcove_fins)

    pin_holes = []
    for ay in alcove_ys:
        for sy_off in (-c["btn_pin_dy"], c["btn_pin_dy"]):
            for sz_off in (-c["btn_pin_dz"], c["btn_pin_dz"]):
                pin_holes.append(
                    make_cylinder_x(c["btn_pin_hole_d"] / 2.0, wall + 6.0, 24).translate(
                        [btn_wall_x - wall / 2.0, ay + sy_off, btn_z + sz_off]
                    )
                )

    # 5. Zone D: +Y Short Edge — 3-pin LED U-notch centered on +Y wall (strain-relief post removed to clear perfboard)
    led_x = c["led_exit_x"]

    # 6. Subtract cutouts: -Y USBs + labels, +X 7mm button holes, +Y 2-pin JST & 3-pin U-notch, snap-fit grooves
    esp_usb_cut = rounded_slot_y_cutout(c["esp_usb_w"], c["esp_usb_h"], wall + 6.0).translate(
        [esp_x, -ol / 2.0 + wall / 2.0, c["esp_usb_z_center"]]
    ) + m3d.Manifold.cube([c["esp_usb_w"], wall + 6.0, 6.0], center=True).translate(
        [esp_x, -ol / 2.0 + wall / 2.0, bh]
    )
    chg_usb_cut = rounded_slot_y_cutout(c["chg_usb_w"], c["chg_usb_h"], wall + 6.0).translate(
        [cx, -ol / 2.0 + wall / 2.0, c["chg_usb_z_center"]]
    )
    lbl_depth = 0.6
    lbl_esp = build_wall_label("ESP", 4.2, lbl_depth + 0.5).translate([esp_x, -ol / 2.0 + lbl_depth, 10.5])
    lbl_chg = build_wall_label("CHG", 4.2, lbl_depth + 0.5).translate([cx, -ol / 2.0 + lbl_depth, 16.5])

    # +Y 2-pin JST socket cutout (3mm inward from right edge when facing +Y back wall = -X side of perfboard)
    jst2_x = perf_x - c["perf_w"] / 2.0 + 3.0 + 4.0
    jst2_cut = rounded_slot_y_cutout(c["jst2_w"], c["jst2_h"], wall + 6.0).translate(
        [jst2_x, ol / 2.0 - wall / 2.0, c["jst2_z_center"]]
    )
    # +Y 3-pin JST LED wire rectangular notch at rim (5.5mm wide x 2.0mm deep)
    nw, nh = c["wire_notch_w"], c["wire_notch_h"]
    led_notch_rect = m3d.Manifold.cube([nw, wall + 6.0, nh + 2.0], center=True).translate(
        [led_x, ol / 2.0 - wall / 2.0, bh - nh / 2.0 + 1.0]
    )

    # Snap-fit retention grooves on -X and +X inner walls (rear +X groove centered at Y=21.6 between pin holes!)
    snap_z = bh - c["snap_z_from_top"]
    snap_grooves = []
    snap_grooves.append(m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.8], center=True).translate([-iw / 2.0 - 0.3, -24.0, snap_z]))
    snap_grooves.append(m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.8], center=True).translate([-iw / 2.0 - 0.3, 24.0, snap_z]))
    snap_grooves.append(m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.8], center=True).translate([iw / 2.0 + 0.3, -26.0, snap_z]))
    snap_grooves.append(m3d.Manifold.cube([2.4, 6.4 + 0.8, 1.8], center=True).translate([btn_wall_x - wall + 0.3, 21.6, snap_z]))

    cutouts = m3d.Manifold.compose(
        pin_holes + snap_grooves + [esp_usb_cut, chg_usb_cut, lbl_chg, lbl_esp, jst2_cut, led_notch_rect]
    )
    base = base - cutouts

    meta = {
        "perf_center": [perf_x, perf_y],
        "esp_center": [esp_x, esp_y],
        "chg_center": [cx, cy],
        "chg_z": chg_z,
        "alcove_centers_y": alcove_ys,
        "jst2_x": jst2_x,
        "led_exit_x": led_x,
    }
    return base, meta


def build_lid(c: dict, meta: dict) -> m3d.Manifold:
    ow, ol, lh = c["outer_w"], c["outer_l"], c["lid_h"]
    wall, cr = c["wall"], c["corner_r"]
    iw, il = ow - 2 * wall, ol - 2 * wall

    outer_cs = box_outer_cs(c)
    lid = full_outer_rect_cs(c).extrude(lh)

    # Stepped-in inner registration lip
    clr = c["lip_clearance"]
    lip_outer = outer_cs.offset(-wall - clr).extrude(c["lip_h"])
    lip_inner = outer_cs.offset(-wall - clr - 1.6).extrude(c["lip_h"] + 1.0)
    lip = (lip_outer - lip_inner).translate([0, 0, -c["lip_h"]])
    trim_led = m3d.Manifold.cube([c["wire_notch_w"] + 1.2, 6.0, c["lip_h"] + 2.0], center=True).translate(
        [meta["led_exit_x"], il / 2.0 - 1.0, -c["lip_h"] / 2.0]
    )
    trim_esp = m3d.Manifold.cube([c["esp_usb_w"] + 1.2, 6.0, c["lip_h"] + 2.0], center=True).translate(
        [meta["esp_center"][0], -il / 2.0 + 1.0, -c["lip_h"] / 2.0]
    )
    lid = lid + (lip - trim_led - trim_esp)

    # 4 Compliant Snap-Hook Latches (-X at -24.0/+24.0mm, +X at -26.0mm full wall & +21.6mm between pin holes)
    hook_drop = c["snap_z_from_top"] + 1.5
    btn_inner_x = ow / 2.0 - c["btn_wall_inset"] - wall
    hooks = []
    hook_specs = [
        (-1, -iw / 2.0 + clr, -24.0, c["snap_w"]),
        (-1, -iw / 2.0 + clr, 24.0, c["snap_w"]),
        (1, iw / 2.0 - clr, -26.0, c["snap_w"]),
        (1, btn_inner_x - clr, 21.6, 6.4),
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
    lid = lid + m3d.Manifold.compose(hooks)

    # Open 4-LED Charge Indicator Window above V713 (no clear filament, no hold-down posts)
    cx, cy = meta["chg_center"]
    win_x = cx + 8.5
    win_y = cy + 6.5
    win_w, win_l = 4.6, 8.8
    win_cut = m3d.Manifold.cube([win_w, win_l, c["lid_h"] + 2.0], center=True).translate([win_x, win_y, c["lid_h"] / 2.0])

    return lid - win_cut


def export_grouped_3mf(
    out_path: Path,
    base_tm: trimesh.Trimesh,
    lid_tm: trimesh.Trimesh,
    magenta_tm: trimesh.Trimesh,
    blue_tm: trimesh.Trimesh,
    green_tm: trimesh.Trimesh,
) -> None:
    """
    Export a 3MF build plate where Gold Lid + Magenta Body + Blue Inlay + Green Inlay
    are grouped into ONE multi-part <components> assembly object for Snapmaker Orca.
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
        mesh_xml(1, "v6_snail_base_gold", base_tm),
        mesh_xml(2, "v6_snail_lid_gold", lid_tm),
        mesh_xml(3, "v6_snail_inlay_magenta", magenta_tm),
        mesh_xml(4, "v6_snail_inlay_blue", blue_tm),
        mesh_xml(5, "v6_snail_inlay_green", green_tm),
        '    <object id="10" name="v6_snail_lid_assembly" type="model">\n'
        '      <components>\n'
        '        <component objectid="2" />\n'
        '        <component objectid="3" />\n'
        '        <component objectid="4" />\n'
        '        <component objectid="5" />\n'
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
        '    <item objectid="1" transform="1 0 0 0 1 0 0 0 1 -46 0 0" />\n'
        '    <item objectid="10" transform="1 0 0 0 1 0 0 0 1 46 0 0" />\n'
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
    magenta_tm: trimesh.Trimesh,
    blue_tm: trimesh.Trimesh,
    green_tm: trimesh.Trimesh,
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
        "magenta": mesh_to_json(magenta_tm),
        "blue": mesh_to_json(blue_tm),
        "green": mesh_to_json(green_tm),
        "cfg": cfg,
        "meta": meta,
    }
    html = f"""<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <title>WDW 10K MSEP Controller Box V6 — Spinning Snail Edition</title>
  <style>
    * {{ box-sizing: border-box; margin: 0; padding: 0; font-family: system-ui, -apple-system, sans-serif; }}
    body {{ background: #0f172a; color: #e2e8f0; overflow: hidden; }}
    #hud {{
      position: fixed; top: 14px; left: 14px; z-index: 10;
      background: rgba(15, 23, 42, 0.88); border: 1px solid #334155;
      border-radius: 12px; padding: 14px 16px; max-width: 390px; backdrop-filter: blur(8px);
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
    <h1>🐌 MSEP Controller Box V6 — Spinning Snail (Gold Box)</h1>
    <p>62 × 80 × 27.5 mm Gold PETG enclosure for Snapmaker U1 (Gold, Magenta, Blue & Green PETG). Exact V6 hardware layout with open 4-LED charge window (no clear filament).</p>
    <div class="btns">
      <button id="toggleLid">Explode Lid</button>
      <button id="toggleLidVis">Toggle Lid</button>
      <button id="toggleElec">Toggle Electronics</button>
      <button id="resetCam">Reset Camera</button>
    </div>
    <div class="legend">
      <span><i class="dot" style="background:#f59e0b"></i>Base & Lid (Gold)</span>
      <span><i class="dot" style="background:#c026d3"></i>Body (Magenta)</span>
      <span><i class="dot" style="background:#1d4ed8"></i>Outline & Stripes (Blue)</span>
      <span><i class="dot" style="background:#16a34a"></i>Shell & Outlines (Green)</span>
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
    camera.position.set(85, -105, 85);

    const renderer = new THREE.WebGLRenderer({{ antialias: true }});
    renderer.setSize(window.innerWidth, window.innerHeight);
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    document.body.appendChild(renderer.domElement);

    const controls = new OrbitControls(camera, renderer.domElement);
    controls.target.set(0, 0, 12);
    controls.enableDamping = true;

    scene.add(new THREE.AmbientLight(0xffffff, 0.65));
    const dl1 = new THREE.DirectionalLight(0xffffff, 1.0);
    dl1.position.set(80, -90, 120);
    scene.add(dl1);
    const dl2 = new THREE.DirectionalLight(0x93c5fd, 0.55);
    dl2.position.set(-80, 90, -40);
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

    const baseMesh = makeMesh(DATA.base, 0xf59e0b);
    const lidMesh = makeMesh(DATA.lid, 0xf59e0b);
    lidMesh.position.z = cfg.base_h;
    const magentaMesh = makeMesh(DATA.magenta, 0xc026d3);
    magentaMesh.position.z = cfg.base_h;
    const blueMesh = makeMesh(DATA.blue, 0x1d4ed8);
    blueMesh.position.z = cfg.base_h;
    const greenMesh = makeMesh(DATA.green, 0x16a34a);
    greenMesh.position.z = cfg.base_h;

    const btnWallX = cfg.outer_w / 2.0 - cfg.btn_wall_inset;
    scene.add(baseMesh, lidMesh, magentaMesh, blueMesh, greenMesh);

    // Mockup internal electronics + 7mm buttons
    const elecGroup = new THREE.Group();
    const perfZ = cfg.floor + cfg.esp_standoff_h;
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
    for (const ay of meta.alcove_centers_y) {{
      const swBody = new THREE.Mesh(
        new THREE.BoxGeometry(5.0, 12.0, 12.0),
        new THREE.MeshStandardMaterial({{ color: 0x1e293b }})
      );
      swBody.position.set(btnWallX + 2.5, ay, cfg.btn_z_center);
      const swStem = new THREE.Mesh(
        new THREE.CylinderGeometry(2.0, 2.0, 4.0, 16),
        new THREE.MeshStandardMaterial({{ color: 0xfacc15 }})
      );
      swStem.rotation.z = Math.PI / 2;
      swStem.position.set(btnWallX + 7.0, ay, cfg.btn_z_center);
      elecGroup.add(swBody, swStem);
    }}
    scene.add(elecGroup);

    function makeWallSprite(text, bgColor) {{
      const cv = document.createElement('canvas');
      cv.width = 320; cv.height = 96;
      const ctx = cv.getContext('2d');
      ctx.fillStyle = bgColor;
      ctx.beginPath();
      ctx.roundRect(4, 4, 312, 88, 16);
      ctx.fill();
      ctx.strokeStyle = '#e2e8f0';
      ctx.lineWidth = 3;
      ctx.stroke();
      ctx.fillStyle = '#ffffff';
      ctx.font = 'bold 34px system-ui, sans-serif';
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.fillText(text, 160, 49);
      const tex = new THREE.CanvasTexture(cv);
      const mat = new THREE.SpriteMaterial({{ map: tex, transparent: true }});
      const sp = new THREE.Sprite(mat);
      sp.scale.set(22, 6.6, 1);
      return sp;
    }}
    const plusXLabel = makeWallSprite('+X Wall (12mm Buttons)', 'rgba(220, 38, 38, 0.88)');
    plusXLabel.position.set(btnWallX + 18.0, 17.5, 16.0);
    const minusXLabel = makeWallSprite('-X Wall (Perfboard)', 'rgba(37, 99, 235, 0.88)');
    minusXLabel.position.set(-cfg.outer_w / 2.0 - 14.0, 12.0, 16.0);
    const minusYLabel = makeWallSprite('-Y Wall (USB Ports)', 'rgba(234, 88, 12, 0.88)');
    minusYLabel.position.set(0.0, -cfg.outer_l / 2.0 - 10.0, 16.0);
    const plusYLabel = makeWallSprite('+Y Wall (JST / LED)', 'rgba(22, 163, 74, 0.88)');
    plusYLabel.position.set(0.0, cfg.outer_l / 2.0 + 10.0, 16.0);
    scene.add(plusXLabel, minusXLabel, minusYLabel, plusYLabel);

    let exploded = false;
    document.getElementById('toggleLid').onclick = () => {{
      exploded = !exploded;
      const z = cfg.base_h + (exploded ? 18 : 0);
      lidMesh.position.z = z;
      magentaMesh.position.z = z;
      blueMesh.position.z = z;
      greenMesh.position.z = z;
    }};
    document.getElementById('toggleLidVis').onclick = () => {{
      const v = !lidMesh.visible;
      lidMesh.visible = v;
      magentaMesh.visible = v;
      blueMesh.visible = v;
      greenMesh.visible = v;
    }};
    document.getElementById('toggleElec').onclick = () => {{ elecGroup.visible = !elecGroup.visible; }};
    document.getElementById('resetCam').onclick = () => {{
      camera.position.set(85, -105, 85);
      controls.target.set(0, 0, 12);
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
    preview_path = out_dir / "v6_snail_preview.html"
    preview_path.write_text(html, encoding="utf-8")
    return preview_path


def main() -> None:
    out_dir = Path("3d_panels/controller_box")
    out_dir.mkdir(parents=True, exist_ok=True)

    base_m, meta = build_base(CFG)
    lid_m = build_lid(CFG, meta)
    magenta_m, blue_m, green_m = build_snail_inlays(Path("assets/SimpleSnail.png"), 45.0, 0.6, CFG["lid_h"])
    lid_etched_m = lid_m - magenta_m - blue_m - green_m

    base_tm = manifold_to_trimesh(base_m)
    lid_assy_tm = manifold_to_trimesh(lid_etched_m)
    lid_print_tm = manifold_to_trimesh(rot_x_180(lid_etched_m).translate([0, 0, CFG["lid_h"]]))
    magenta_assy_tm = manifold_to_trimesh(magenta_m)
    magenta_print_tm = manifold_to_trimesh(rot_x_180(magenta_m).translate([0, 0, CFG["lid_h"]]))
    blue_assy_tm = manifold_to_trimesh(blue_m)
    blue_print_tm = manifold_to_trimesh(rot_x_180(blue_m).translate([0, 0, CFG["lid_h"]]))
    green_assy_tm = manifold_to_trimesh(green_m)
    green_print_tm = manifold_to_trimesh(rot_x_180(green_m).translate([0, 0, CFG["lid_h"]]))

    base_tm.export(out_dir / "v6_snail_base.stl")
    lid_print_tm.export(out_dir / "v6_snail_lid.stl")
    magenta_print_tm.export(out_dir / "v6_snail_magenta_inlay.stl")
    blue_print_tm.export(out_dir / "v6_snail_blue_inlay.stl")
    green_print_tm.export(out_dir / "v6_snail_green_inlay.stl")

    plate_3mf = out_dir / "v6_snail_plate.3mf"
    export_grouped_3mf(plate_3mf, base_tm, lid_print_tm, magenta_print_tm, blue_print_tm, green_print_tm)

    preview_path = write_preview_html(
        out_dir, base_tm, lid_assy_tm, magenta_assy_tm, blue_assy_tm, green_assy_tm, CFG, meta
    )

    print(f"Snail Base    watertight: {base_tm.is_watertight} | Z min: {base_tm.bounds[0][2]:.3f} | Bounds: {np.round(base_tm.extents, 2)}")
    print(f"Snail Lid     watertight: {lid_print_tm.is_watertight} | Z min: {lid_print_tm.bounds[0][2]:.3f} | Bounds: {np.round(lid_print_tm.extents, 2)}")
    print(f"Snail Magenta watertight: {magenta_print_tm.is_watertight} | Z min: {magenta_print_tm.bounds[0][2]:.3f} | Bounds: {np.round(magenta_print_tm.extents, 2)}")
    print(f"Snail Blue    watertight: {blue_print_tm.is_watertight} | Z min: {blue_print_tm.bounds[0][2]:.3f} | Bounds: {np.round(blue_print_tm.extents, 2)}")
    print(f"Snail Green   watertight: {green_print_tm.is_watertight} | Z min: {green_print_tm.bounds[0][2]:.3f} | Bounds: {np.round(green_print_tm.extents, 2)}")
    print(f"3MF Plate: {plate_3mf} ({plate_3mf.stat().st_size / 1024:.1f} KB)")
    print(f"Preview: {preview_path}")


if __name__ == "__main__":
    main()
