"""
Parametric 3D CAD Generator for the WDW 10K MSEP Controller Box.

Generates watertight, 3D-printable STL files (base + lid + assembly preview)
using manifold3d, plus an interactive Three.js HTML viewer.

Hardware housed inside:
  1. 38-pin ESP32 DevKit (~54 x 28 mm, male header pins intact) + exposed USB port
  2. Generic USB-C 5V 2A Boost+Charger module (~25 x 17 mm) + exposed USB-C port
  3. Two 12mm panel-mount momentary pushbuttons on top (+Y) edge with
     anti-accidental-press protective collars (for FlipBelt / running belt)
  4. U-shaped clamshell wire-exit notches at lid seam with internal strain-relief
     posts for 2-pin JST (external LiPo) and 3-pin JST (LED panels)
  5. Four M3 corner screw bosses for a race-proof bolted lid
"""

from __future__ import annotations

import json
import os
from pathlib import Path

import cv2
import manifold3d as m3d
import numpy as np
from PIL import Image
import trimesh


# ==============================================================================
# PARAMETRIC DIMENSIONS (all units in millimeters)
# Tweak these if your calipers show slightly different board sizes!
# ==============================================================================
CFG = {
    # Overall outer envelope (Compact 2-Story Stacked FlipBelt Edition: 58 x 88 x 32 mm)
    "outer_w": 58.0,          # X width (fits ~35mm trimmed perfboard + 2x 12mm button nuts!)
    "outer_l": 88.0,          # Y length (fits ~64mm perfboard + button terminals behind +Y wall)
    "base_h": 29.0,           # Z height of base tub (2-story stack: ESP32 + Shelf + Charger)
    "lid_h": 3.0,             # Z thickness of lid plate (total height = base_h + lid_h)
    "wall": 2.4,              # Perimeter wall thickness
    "floor": 2.2,             # Bottom floor thickness
    "corner_r": 8.0,          # Outer corner fillet radius (FlipBelt-friendly)

    # Lid interlocking step lip & M3 corner screws
    "lip_h": 1.6,             # Height of lid inner alignment lip
    "lip_clearance": 0.25,    # XY gap between lid lip and inner wall
    "boss_od": 8.0,           # Corner screw boss outer diameter
    "screw_pilot_d": 2.8,     # M3 self-tapping pilot hole in base
    "screw_clear_d": 3.4,     # M3 clearance hole in lid
    "screw_cbore_d": 6.2,     # M3 socket/button head counterbore in lid
    "screw_cbore_depth": 1.6, # Counterbore depth

    # Zone A: Compact Perfboard (~35x64mm, just larger than 38-pin ESP32, USB facing -Y)
    "perf_w": 35.0,           # Compact perfboard width + tolerance
    "perf_l": 64.0,           # Compact perfboard length + tolerance
    "esp_w": 28.0,            # 38-pin ESP32 width (for preview mockup & USB alignment)
    "esp_l": 54.5,            # 38-pin ESP32 length
    "esp_standoff_h": 3.5,    # Clearance under perfboard for solder joints & wires
    "esp_usb_w": 13.0,        # Micro-USB / USB-C cable boot cutout width
    "esp_usb_h": 8.0,         # Cutout height
    "esp_usb_z_center": 13.5, # Z center of ESP32 USB port from Z=0

    # Zone B: 2nd-Story Insulating Bridge Shelf + USB-C Boost+Charger (Over USB end ONLY, clear of antenna!)
    "shelf_z": 19.5,          # Z bottom of removable insulating shelf
    "shelf_thick": 1.6,       # Thickness of insulating bridge shelf
    "shelf_len": 28.0,        # Y length of shelf (covers USB end only, leaves ESP32 antenna open!)
    "chg_w": 18.2,            # ~17mm board + 1.2mm tolerance
    "chg_l": 26.5,            # ~25mm board + 1.5mm tolerance
    "chg_usb_w": 11.5,        # USB-C cable boot cutout width
    "chg_usb_h": 6.8,         # Cutout height
    "chg_usb_z_center": 23.8, # Z center of upper-deck charger USB-C port from Z=0

    # Zone C: Two 12mm Panel-Mount Pushbuttons on Top (+Y) wall
    "btn_hole_d": 12.4,       # 12mm threaded shaft clearance
    "btn_spacing": 22.0,      # Center-to-center spacing along X (clears corner bosses)
    "btn_z_center": 16.5,     # Z center on +Y wall (16.5 + 9.75 = 26.25mm < 29mm base_h)
    "btn_guard_od": 19.5,     # Protective collar outer diameter
    "btn_guard_id": 15.8,     # Finger clearance inner diameter
    "btn_guard_protrude": 3.5,# How far collar sticks out from +Y wall

    # Zone D: Clamshell Wire Exits (2-pin JST on +X right, 3-pin JST on -X left)
    "wire_notch_w": 5.2,      # Width of U-notch along Y
    "wire_notch_h": 4.5,      # Depth of U-notch down from base rim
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
    """Rotate +90 degrees around X axis (maps +Z -> -Y, +Y -> +Z)."""
    return m.transform(np.array([[1, 0, 0, 0], [0, 0, -1, 0], [0, 1, 0, 0]], dtype=np.float64))


def rot_y_90(m: m3d.Manifold) -> m3d.Manifold:
    """Rotate +90 degrees around Y axis (maps +Z -> +X, +X -> -Z)."""
    return m.transform(np.array([[0, 0, 1, 0], [0, 1, 0, 0], [-1, 0, 0, 0]], dtype=np.float64))


def rot_x_180(m: m3d.Manifold) -> m3d.Manifold:
    """Rotate 180 degrees around X axis (flips Y and Z)."""
    return m.transform(np.array([[1, 0, 0, 0], [0, -1, 0, 0], [0, 0, -1, 0]], dtype=np.float64))


def make_cylinder(height: float, radius: float, circular_segments: int = 32, center: bool = False) -> m3d.Manifold:
    """
    Create a pure circular cylinder via CrossSection.circle().extrude().
    Avoids m3d.Manifold.cylinder(), which injects a stray [-R, -R] corner vertex
    in this manifold3d build.
    """
    cyl = m3d.CrossSection.circle(radius, circular_segments).extrude(height)
    if center:
        cyl = cyl.translate([0, 0, -height / 2.0])
    return cyl


def make_cylinder_y(radius: float, length: float, segments: int = 40) -> m3d.Manifold:
    """Cylinder aligned along the Y axis, centered at origin."""
    return rot_x_90(make_cylinder(length, radius, circular_segments=segments, center=True))


def make_cylinder_x(radius: float, length: float, segments: int = 40) -> m3d.Manifold:
    """Cylinder aligned along the X axis, centered at origin."""
    return rot_y_90(make_cylinder(length, radius, circular_segments=segments, center=True))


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
    # Extrude along +Z, then rotate +90 deg around X so text reads upright on -Y face
    m = cs.extrude(depth)
    return rot_x_90(m)


def rounded_slot_y_cutout(w: float, h: float, depth: float) -> m3d.Manifold:
    """Horizontal slot along Y (for USB ports on -Y wall), rounded ends in X-Z."""
    r = min(w, h) / 2.0 * 0.45
    cs = rounded_rect_cs(w, h, r, segments=24)
    return rot_x_90(cs.extrude(depth, n_divisions=1).translate([0, 0, -depth / 2.0]))


def build_base(c: dict) -> tuple[m3d.Manifold, dict]:
    """Build the controller box base tub and return (manifold, layout_meta)."""
    ow, ol, bh = c["outer_w"], c["outer_l"], c["base_h"]
    wall, floor, cr = c["wall"], c["floor"], c["corner_r"]
    iw, il = ow - 2 * wall, ol - 2 * wall
    ir = max(2.0, cr - wall)

    # 1. Outer shell minus inner cavity
    outer = rounded_rect_cs(ow, ol, cr, 48).extrude(bh)
    cavity = rounded_rect_cs(iw, il, ir, 48).extrude(bh - floor + 1.0).translate([0, 0, floor])
    base = outer - cavity

    # 2. Four M3 corner screw bosses
    boss_r = c["boss_od"] / 2.0
    # Place bosses tucked neatly into the four rounded corners
    bx = iw / 2.0 - boss_r + 0.6
    by = il / 2.0 - boss_r + 0.6
    boss_positions = [(-bx, -by), (bx, -by), (-bx, by), (bx, by)]

    boss_add = []
    boss_holes = []
    for x, y in boss_positions:
        # Full-height boss inside the tub
        b = make_cylinder(bh - floor, boss_r, circular_segments=32).translate([x, y, floor])
        # Fillet/gusset bridge to wall so it's rock solid
        boss_add.append(b)
        hole = make_cylinder(bh - floor + 2.0, c["screw_pilot_d"] / 2.0, circular_segments=24).translate([x, y, floor + 2.0])
        boss_holes.append(hole)

    base = base + m3d.Manifold.compose(boss_add)

    # 3. Zone A: Perfboard (50x70mm) + 38-pin ESP32 bay (Centered X, clearing bosses)
    perf_x = 0.0
    perf_y = -il / 2.0 + c["perf_l"] / 2.0 + 0.6
    esp_x = 0.0
    esp_y = perf_y - (c["perf_l"] - c["esp_l"]) / 2.0 + 1.0
    # Two longitudinal cradle rails under the perfboard edges + XY pocket guides/backstop
    rail_w = 2.6
    rail_h = c["esp_standoff_h"]
    rail_l = c["perf_l"] - 6.0
    left_rail = m3d.Manifold.cube([rail_w, rail_l, rail_h], center=True).translate([perf_x - c["perf_w"] / 2.0 + 2.0, perf_y, floor + rail_h / 2.0])
    right_rail = m3d.Manifold.cube([rail_w, rail_l, rail_h], center=True).translate([perf_x + c["perf_w"] / 2.0 - 2.0, perf_y, floor + rail_h / 2.0])
    # XY pocket: side guide ribs + rear (+Y) backstop so perfboard cannot slide
    guide_h = rail_h + 3.5
    guide_l = 14.0
    g_left = m3d.Manifold.cube([2.0, guide_l, guide_h], center=True).translate([perf_x - c["perf_w"] / 2.0 - 1.1, perf_y + 10.0, floor + guide_h / 2.0])
    g_right = m3d.Manifold.cube([2.0, guide_l, guide_h], center=True).translate([perf_x + c["perf_w"] / 2.0 + 1.1, perf_y + 10.0, floor + guide_h / 2.0])
    backstop = m3d.Manifold.cube([c["perf_w"] - 6.0, 2.2, guide_h], center=True).translate([perf_x, perf_y + c["perf_l"] / 2.0 + 1.2, floor + guide_h / 2.0])
    base = base + left_rail + right_rail + g_left + g_right + backstop

    # 4. Zone B: Side Support Ledges for the 2nd-Story Insulating Bridge Shelf (45-deg chamfered underneath = zero supports!)
    shelf_y = -il / 2.0 + c["shelf_len"] / 2.0 + 0.6
    shelf_z = c["shelf_z"]
    ledge_w = 3.0
    ledge_h = 3.0
    ledge_l = c["shelf_len"] - 8.0
    ledge_y = shelf_y + 3.0  # Clear of bottom corner bosses
    # Right-triangle cross-section in X-Z extruded along Y
    ledge_cs_l = m3d.CrossSection([[[0, -ledge_h], [ledge_w, 0], [0, 0]]])
    ledge_left = rot_x_90(ledge_cs_l.extrude(ledge_l)).translate([-iw / 2.0, ledge_y + ledge_l / 2.0, shelf_z])
    ledge_cs_r = m3d.CrossSection([[[0, -ledge_h], [0, 0], [-ledge_w, 0]]])
    ledge_right = rot_x_90(ledge_cs_r.extrude(ledge_l)).translate([iw / 2.0, ledge_y + ledge_l / 2.0, shelf_z])
    base = base + ledge_left + ledge_right
    chg_x = 0.0
    chg_y = -il / 2.0 + c["chg_l"] / 2.0 + 0.6

    # 5. Zone C: Two 12mm Button Protective Collars on Top (+Y) Wall
    btn_xs = [-c["btn_spacing"] / 2.0, c["btn_spacing"] / 2.0]
    btn_z = c["btn_z_center"]
    guard_add = []
    btn_holes = []
    for bx_pos in btn_xs:
        # Outer cylindrical guard protruding from +Y wall
        guard_len = c["btn_guard_protrude"] + 1.0  # +1mm overlap into wall
        guard_outer = make_cylinder_y(c["btn_guard_od"] / 2.0, guard_len, 40).translate(
            [bx_pos, ol / 2.0 + c["btn_guard_protrude"] / 2.0 - 0.5, btn_z]
        )
        # 45-degree under-chamfer gusset so the 3.5mm collar prints with ZERO supports
        prot = c["btn_guard_protrude"]
        gusset_cs = m3d.CrossSection([[[-0.5, -prot - 1.0], [prot, 0.0], [prot, 2.5], [-0.5, 2.5]]])
        gusset_w = 13.0
        gusset = rot_y_90(gusset_cs.extrude(gusset_w)).translate(
            [bx_pos - gusset_w / 2.0, ol / 2.0, btn_z - c["btn_guard_od"] / 2.0 + 0.5]
        )
        # Rotate gusset around Z? Wait: rot_y_90 maps Z->X, X->-Z, Y->Y. Let's map CrossSection(Y, Z) -> X extrusion cleanly:
        # Actually, simpler: build 45-deg wedge directly via rot_y_90: cs in (X_cs, Y_cs) -> (Z_out, Y_out, -X_out)
        # Wait: let's verify orientation! Above, rot_y_90 maps +Z->+X, +Y->+Y, +X->-Z.
        # So to get (Y_out, Z_out), X_cs maps to -Z_out and Y_cs maps to +Y_out!
        # Let's use a simpler exact transform: extrude in Z, then swap (X,Y,Z) -> (Z_extrude, X_cs, Y_cs) via transform!
        gusset_raw = gusset_cs.extrude(gusset_w)
        # Map (x_cs -> +Y, y_cs -> +Z, z_ext -> +X)
        gusset = gusset_raw.transform(np.array([[0, 0, 1, 0], [1, 0, 0, 0], [0, 1, 0, 0]], dtype=np.float64)).translate(
            [bx_pos - gusset_w / 2.0, ol / 2.0, btn_z - c["btn_guard_od"] / 2.0 + 0.5]
        )

        guard_inner = make_cylinder_y(c["btn_guard_id"] / 2.0, guard_len + 2.0, 40).translate(
            [bx_pos, ol / 2.0 + c["btn_guard_protrude"] / 2.0, btn_z]
        )
        guard_add.append((guard_outer + gusset) - guard_inner)

        # 12.4mm through-hole in +Y wall
        hole = make_cylinder_y(c["btn_hole_d"] / 2.0, wall + 6.0, 36).translate(
            [bx_pos, ol / 2.0 - wall / 2.0, btn_z]
        )
        btn_holes.append(hole)

    base = base + m3d.Manifold.compose(guard_add)

    # 6. Zone D: Internal Strain-Relief Bollards near the +/-X wire exits
    # 3-pin JST (LEDs) exits on -X wall at Y = +18mm; 2-pin JST (LiPo) exits on +X wall at Y = +12mm
    led_exit_y = 18.0
    lipo_exit_y = 12.0
    sr_r = c["strain_post_r"]
    sr_h = bh - floor - 2.0
    post_led_1 = make_cylinder(sr_h, sr_r, circular_segments=24).translate([-iw / 2.0 + 4.5, led_exit_y - 4.5, floor])
    post_led_2 = make_cylinder(sr_h, sr_r, circular_segments=24).translate([-iw / 2.0 + 4.5, led_exit_y + 4.5, floor])
    post_lipo_1 = make_cylinder(sr_h, sr_r, circular_segments=24).translate([iw / 2.0 - 4.5, lipo_exit_y - 4.5, floor])
    post_lipo_2 = make_cylinder(sr_h, sr_r, circular_segments=24).translate([iw / 2.0 - 4.5, lipo_exit_y + 4.5, floor])
    base = base + post_led_1 + post_led_2 + post_lipo_1 + post_lipo_2

    # 7. Subtract all cutouts (screw pilot holes, USB ports, button holes, U-notches)
    # Bottom (-Y) USB cutouts + engraved port labels ("CHG" for Charger USB-C, "ESP" for ESP32 Flash)
    esp_usb_cut = rounded_slot_y_cutout(c["esp_usb_w"], c["esp_usb_h"], wall + 6.0).translate(
        [esp_x, -ol / 2.0 + wall / 2.0, c["esp_usb_z_center"]]
    )
    chg_usb_cut = rounded_slot_y_cutout(c["chg_usb_w"], c["chg_usb_h"], wall + 6.0).translate(
        [chg_x, -ol / 2.0 + wall / 2.0, c["chg_usb_z_center"]]
    )
    lbl_depth = 0.6
    lbl_chg = build_wall_label("CHG", 4.8, lbl_depth + 0.5).translate(
        [-13.5, -ol / 2.0 + lbl_depth, c["chg_usb_z_center"]]
    )
    lbl_esp = build_wall_label("ESP", 4.8, lbl_depth + 0.5).translate(
        [-13.5, -ol / 2.0 + lbl_depth, c["esp_usb_z_center"]]
    )

    # U-shaped clamshell wire-exit notches at the top rim (Z = bh - wire_notch_h to bh)
    nw, nh = c["wire_notch_w"], c["wire_notch_h"]
    # Rounded bottom of U-notch
    led_notch_cyl = make_cylinder_x(nw / 2.0, wall + 6.0, 24).translate([-ow / 2.0 + wall / 2.0, led_exit_y, bh - nh + nw / 2.0])
    led_notch_rect = m3d.Manifold.cube([wall + 6.0, nw, nh], center=True).translate([-ow / 2.0 + wall / 2.0, led_exit_y, bh - nh / 2.0 + nw / 4.0])

    lipo_notch_cyl = make_cylinder_x(nw / 2.0, wall + 6.0, 24).translate([ow / 2.0 - wall / 2.0, lipo_exit_y, bh - nh + nw / 2.0])
    lipo_notch_rect = m3d.Manifold.cube([wall + 6.0, nw, nh], center=True).translate([ow / 2.0 - wall / 2.0, lipo_exit_y, bh - nh / 2.0 + nw / 4.0])

    cutouts = m3d.Manifold.compose(
        boss_holes + btn_holes + [esp_usb_cut, chg_usb_cut, lbl_chg, lbl_esp, led_notch_cyl, led_notch_rect, lipo_notch_cyl, lipo_notch_rect]
    )
    base = base - cutouts

    meta = {
        "boss_positions": boss_positions,
        "perf_center": [perf_x, perf_y],
        "esp_center": [esp_x, esp_y],
        "chg_center": [chg_x, chg_y],
        "btn_xs": btn_xs,
        "led_exit_y": led_exit_y,
        "lipo_exit_y": lipo_exit_y,
    }
    return base, meta


def build_v2_daughterboard_parts(c_v2: dict, meta_v2: dict) -> tuple[m3d.Manifold, m3d.Manifold]:
    """
    Build the internal 90-degree vertical perfboard slot supports for Version B
    and a 3D-printable flanged button plunger cap.
    """
    ow, ol, wall, floor = c_v2["outer_w"], c_v2["outer_l"], c_v2["wall"], c_v2["floor"]
    il = ol - 2 * wall
    db_w = c_v2["db_w"]   # e.g. 38.0mm wide
    db_h = c_v2["db_h"]   # e.g. 16.0mm tall
    db_t = 2.0            # 1.6mm perfboard + 0.4mm slip-fit clearance
    # Daughterboard sits 7.5mm behind the +Y inner wall (room for tactile switch + plunger)
    db_y = il / 2.0 - 7.5
    slot_h = db_h + 1.0

    # Two slotted side pillars + solid rear backing rib so pressing the button braces against plastic
    pillar_w = 4.0
    pillar_d = 6.5
    p_left = m3d.Manifold.cube([pillar_w, pillar_d, slot_h], center=True).translate([-db_w / 2.0 - pillar_w / 2.0 + 1.2, db_y, floor + slot_h / 2.0])
    p_right = m3d.Manifold.cube([pillar_w, pillar_d, slot_h], center=True).translate([db_w / 2.0 + pillar_w / 2.0 - 1.2, db_y, floor + slot_h / 2.0])
    # Cut the 2.0mm vertical card slot into the two side pillars
    slot_cut = m3d.Manifold.cube([db_w + 2.0, db_t, slot_h + 1.0], center=True).translate([0, db_y, floor + slot_h / 2.0 + 1.0])
    # Solid rear backing rib behind the daughterboard (clears solder pins in the middle via two vertical ribs)
    back_l = m3d.Manifold.cube([6.0, 2.4, slot_h], center=True).translate([-c_v2["btn_spacing"] / 2.0, db_y - db_t / 2.0 - 1.2 - 1.5, floor + slot_h / 2.0])
    back_r = m3d.Manifold.cube([6.0, 2.4, slot_h], center=True).translate([c_v2["btn_spacing"] / 2.0, db_y - db_t / 2.0 - 1.2 - 1.5, floor + slot_h / 2.0])

    slot_supports = (p_left + p_right - slot_cut) + back_l + back_r

    # Printable flanged button plunger cap (prints flat on its 14.2mm flange!)
    flange = make_cylinder(1.6, 7.1, circular_segments=32)
    shaft = make_cylinder(6.2, 5.4, circular_segments=32).translate([0, 0, 1.6])
    plunger = flange + shaft
    return slot_supports, plunger


def build_shelf(c: dict, meta: dict) -> m3d.Manifold:
    """Build the 2nd-story insulating bridge shelf for the USB-C boost+charger board."""
    ow, ol, wall = c["outer_w"], c["outer_l"], c["wall"]
    iw, il = ow - 2 * wall, ol - 2 * wall
    clr = 0.4
    sw = iw - 2 * clr
    sl = c["shelf_len"]
    st = c["shelf_thick"]
    shelf_y = -il / 2.0 + sl / 2.0 + 0.6

    # Main insulating plate
    plate = m3d.Manifold.cube([sw, sl, st], center=True).translate([0, shelf_y, st / 2.0])

    # Notch out the bottom-left and bottom-right corners so it drops cleanly past the M3 bosses
    boss_clear_r = c["boss_od"] / 2.0 + 0.8
    boss_cuts = []
    for x, y in meta["boss_positions"]:
        if y < 0:
            boss_cuts.append(
                make_cylinder(st + 2.0, boss_clear_r, circular_segments=24).translate([x, y, -1.0])
            )
    plate = plate - m3d.Manifold.compose(boss_cuts)

    # Raised retaining rails + backstop on top of the shelf for the 25x17mm boost+charger board
    cx, cy = meta["chg_center"]
    rail_h = 2.6
    r1 = m3d.Manifold.cube([1.8, c["chg_l"], rail_h], center=True).translate([cx - c["chg_w"] / 2.0 - 0.9, cy, st + rail_h / 2.0])
    r2 = m3d.Manifold.cube([1.8, c["chg_l"], rail_h], center=True).translate([cx + c["chg_w"] / 2.0 + 0.9, cy, st + rail_h / 2.0])
    back = m3d.Manifold.cube([c["chg_w"] + 3.6, 1.8, rail_h], center=True).translate([cx, cy + c["chg_l"] / 2.0 + 0.9, st + rail_h / 2.0])
    return plate + r1 + r2 + back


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
            # Flip Y so image top (+Y in box) points toward the button edge
            pts = [[float(x), float(-y)] for x, y in approx]
            polys.append(pts)
    cs = m3d.CrossSection(polys, m3d.FillRule.EvenOdd)
    min_x, min_y, max_x, max_y = cs.bounds()
    w, h = max_x - min_x, max_y - min_y
    scale = target_w / max(w, 1e-3)
    cx, cy = (min_x + max_x) / 2.0, (min_y + max_y) / 2.0
    cs = cs.translate([-cx, -cy]).scale([scale, scale])
    return cs.extrude(depth).translate([0, -2.0, lid_h - depth])


def build_lid(c: dict, meta: dict) -> m3d.Manifold:
    """Build the bolted lid with inner registration lip and M3 counterbored holes."""
    ow, ol, lh = c["outer_w"], c["outer_l"], c["lid_h"]
    wall, cr = c["wall"], c["corner_r"]
    iw, il = ow - 2 * wall, ol - 2 * wall
    ir = max(2.0, cr - wall)

    # 1. Top plate
    lid = rounded_rect_cs(ow, ol, cr, 48).extrude(lh)

    # 2. Inner alignment lip (inset by wall + clearance, carved out inside to save weight/space)
    clr = c["lip_clearance"]
    lip_outer = rounded_rect_cs(iw - 2 * clr, il - 2 * clr, max(1.5, ir - clr), 48).extrude(c["lip_h"])
    lip_inner = rounded_rect_cs(iw - 2 * clr - 3.2, il - 2 * clr - 3.2, max(1.0, ir - clr - 1.6), 48).extrude(c["lip_h"] + 1.0)
    lip = (lip_outer - lip_inner).translate([0, 0, -c["lip_h"]])

    # Trim the alignment lip at the four corner bosses & wire exits so it doesn't collide
    boss_clear_r = c["boss_od"] / 2.0 + 0.5
    trim_solids = []
    for x, y in meta["boss_positions"]:
        trim_solids.append(
            make_cylinder(c["lip_h"] + 2.0, boss_clear_r, circular_segments=24).translate([x, y, -c["lip_h"] - 0.5])
        )
    # Trim lip over wire exits
    trim_solids.append(m3d.Manifold.cube([6.0, c["wire_notch_w"] + 1.0, c["lip_h"] + 2.0], center=True).translate([-iw / 2.0 + 1.0, meta["led_exit_y"], -c["lip_h"] / 2.0]))
    trim_solids.append(m3d.Manifold.cube([6.0, c["wire_notch_w"] + 1.0, c["lip_h"] + 2.0], center=True).translate([iw / 2.0 - 1.0, meta["lipo_exit_y"], -c["lip_h"] / 2.0]))

    lip = lip - m3d.Manifold.compose(trim_solids)
    lid = lid + lip

    # 3. M3 clearance holes + counterbores
    screw_cuts = []
    for x, y in meta["boss_positions"]:
        clear_h = make_cylinder(lh + c["lip_h"] + 4.0, c["screw_clear_d"] / 2.0, circular_segments=24).translate([x, y, -c["lip_h"] - 2.0])
        cbore = make_cylinder(c["screw_cbore_depth"] + 1.0, c["screw_cbore_d"] / 2.0, circular_segments=24).translate([x, y, lh - c["screw_cbore_depth"]])
        screw_cuts.extend([clear_h, cbore])

    # 4. Subtle engraved button labels ("1" & "2" indicators near +Y edge)
    # Engraved 0.6mm deep so the lid prints 100% flat upside-down at Z=0!
    b1_x, b2_x = meta["btn_xs"]
    bar_y = ol / 2.0 - 5.5
    ind1 = m3d.Manifold.cube([6.0, 1.6, 0.8], center=True).translate([b1_x, bar_y, lh - 0.3])
    ind2_a = m3d.Manifold.cube([2.4, 1.6, 0.8], center=True).translate([b2_x - 2.0, bar_y, lh - 0.3])
    ind2_b = m3d.Manifold.cube([2.4, 1.6, 0.8], center=True).translate([b2_x + 2.0, bar_y, lh - 0.3])

    # 5. Four Perfboard Hold-Down Clamping Posts on underside of lid (zero supports when printed upside-down!)
    # Positioned on the perfboard outer margins (clear of ESP32 & orange shelf)
    perf_top_z = c["floor"] + c["esp_standoff_h"] + 1.6 + 0.3  # 0.3mm tolerance
    post_len = c["base_h"] - perf_top_z
    px_off = c["perf_w"] / 2.0 - 1.7
    py_front = meta["perf_center"][1] + 2.0   # Just past the 28mm shelf
    py_rear = meta["perf_center"][1] + c["perf_l"] / 2.0 - 4.0
    hold_posts = []
    for px in [-px_off, px_off]:
        for py in [py_front, py_rear]:
            hold_posts.append(
                make_cylinder(post_len, 1.8, circular_segments=20).translate([px, py, -post_len])
            )

    lid = lid - m3d.Manifold.compose(screw_cuts + [ind1, ind2_a, ind2_b]) + m3d.Manifold.compose(hold_posts)
    return lid


def manifold_to_trimesh(m: m3d.Manifold) -> trimesh.Trimesh:
    """Convert a manifold3d Manifold to a Trimesh and verify watertightness."""
    mesh = m.to_mesh()
    verts = np.asarray(mesh.vert_properties[:, :3], dtype=np.float64)
    faces = np.asarray(mesh.tri_verts, dtype=np.int64)
    tm = trimesh.Trimesh(vertices=verts, faces=faces, process=True)
    return tm


def write_preview_html(
    out_dir: Path,
    base_tm: trimesh.Trimesh,
    lid_tm: trimesh.Trimesh,
    shelf_tm: trimesh.Trimesh,
    cfg: dict,
    meta: dict,
    v2_base_tm: trimesh.Trimesh,
    v2_lid_tm: trimesh.Trimesh,
    v2_shelf_tm: trimesh.Trimesh,
    v2_plunger_tm: trimesh.Trimesh,
    v2_inlay_tm: trimesh.Trimesh,
    cfg_v2: dict,
    meta_v2: dict,
) -> Path:
    """Write a self-contained Three.js interactive 3D comparison preview HTML file."""
    def mesh_to_json(tm: trimesh.Trimesh) -> dict:
        return {
            "vertices": np.round(tm.vertices, 3).flatten().tolist(),
            "faces": tm.faces.flatten().tolist(),
        }

    data = {
        "base": mesh_to_json(base_tm),
        "lid": mesh_to_json(lid_tm),
        "shelf": mesh_to_json(shelf_tm),
        "cfg": cfg,
        "meta": meta,
        "v2_base": mesh_to_json(v2_base_tm),
        "v2_lid": mesh_to_json(v2_lid_tm),
        "v2_shelf": mesh_to_json(v2_shelf_tm),
        "v2_plunger": mesh_to_json(v2_plunger_tm),
        "v2_inlay": mesh_to_json(v2_inlay_tm),
        "cfg_v2": cfg_v2,
        "meta_v2": meta_v2,
    }
    html = f"""<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <title>WDW 10K MSEP Controller Box — 3D Preview</title>
  <style>
    body {{ margin: 0; background: #0d1117; color: #e6edf3; font-family: system-ui, sans-serif; overflow: hidden; }}
    #hud {{ position: fixed; top: 14px; left: 14px; background: rgba(22,27,34,0.88); border: 1px solid #30363d; border-radius: 10px; padding: 12px 16px; max-width: 350px; backdrop-filter: blur(8px); }}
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
    <h1>WDW 10K Box Comparison</h1>
    <p><b>Left:</b> Poker Deck (63.5×88.9×17.5mm)</p>
    <p><b>Center (V1):</b> 12mm Buttons (<b>{cfg['outer_w']}×{cfg['outer_l']}×{cfg['base_h'] + cfg['lid_h']}mm</b>)</p>
    <p><b>Right (V2):</b> 90° Button Perfboard (<b>{cfg_v2['outer_w']}×{cfg_v2['outer_l']}×{cfg_v2['base_h'] + cfg_v2['lid_h']}mm</b>) — <i>12mm shorter!</i></p>
    <div class="legend">
      <span><i class="dot" style="background:#2ea043"></i>Perfboard</span>
      <span><i class="dot" style="background:#30363d"></i>38-pin ESP32</span>
      <span><i class="dot" style="background:#f97316"></i>Bridge Shelf</span>
      <span><i class="dot" style="background:#1f6feb"></i>Boost+Charger</span>
      <span><i class="dot" style="background:#d29922"></i>Buttons/Plungers</span>
      <span><i class="dot" style="background:#e6edf3"></i>Poker Deck</span>
    </div>
    <div class="controls">
      <button id="toggleLid">Toggle Lids</button>
      <button id="explodeLid">Explode Lids</button>
      <button id="toggleShelf">Toggle Shelves</button>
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
    const cfg2 = DATA.cfg_v2;
    const meta2 = DATA.meta_v2;
    const scene = new THREE.Scene();
    scene.background = new THREE.Color(0x0d1117);

    const camera = new THREE.PerspectiveCamera(45, window.innerWidth / window.innerHeight, 0.1, 1000);
    camera.position.set(10, -165, 130);
    camera.up.set(0, 0, 1);

    const renderer = new THREE.WebGLRenderer({{ antialias: true }});
    renderer.setSize(window.innerWidth, window.innerHeight);
    renderer.setPixelRatio(window.devicePixelRatio);
    document.body.appendChild(renderer.domElement);

    const controls = new OrbitControls(camera, renderer.domElement);
    controls.enableDamping = true;
    controls.target.set(10, 0, 14);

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
    const lidMesh = makeMesh(DATA.lid, 0x3b82f6, 0.35);
    lidMesh.position.z = cfg.base_h + 18;
    scene.add(baseMesh);
    scene.add(shelfMesh);
    scene.add(lidMesh);

    // Ghost reference electronics group (for visual fit verification)
    const elecGroup = new THREE.Group();
    const box = (w, l, h, color, x, y, z) => {{
      const m = new THREE.Mesh(
        new THREE.BoxGeometry(w, l, h),
        new THREE.MeshStandardMaterial({{ color, roughness: 0.4, metalness: 0.2 }})
      );
      m.position.set(x, y, z);
      return m;
    }};

    // 1. Perfboard (approx size from CFG)
    const perfZ = cfg.floor + cfg.esp_standoff_h + 0.8;
    elecGroup.add(box(cfg.perf_w - 0.6, cfg.perf_l - 0.8, 1.6, 0x238636, meta.perf_center[0], meta.perf_center[1], perfZ));

    // 2. 38-pin ESP32 DevKit on perfboard (pins + PCB + RF shield + USB)
    const espPcbZ = perfZ + 0.8 + 4.0 + 0.8; // 4mm pin standoffs
    elecGroup.add(box(28.0, 54.5, 1.6, 0x161b22, meta.esp_center[0], meta.esp_center[1], espPcbZ));
    elecGroup.add(box(18.0, 16.0, 3.2, 0xc9d1d9, meta.esp_center[0], meta.esp_center[1] + 15.0, espPcbZ + 2.4)); // RF shield
    elecGroup.add(box(8.0, 6.0, 3.0, 0x8b949e, meta.esp_center[0], meta.esp_center[1] - 25.5, espPcbZ + 2.3)); // USB port

    // 3. Boost+Charger Board (25 x 17 x 1.6 mm) sitting ON TOP of the 2nd-story bridge shelf!
    const chgZ = cfg.shelf_z + cfg.shelf_thick + 0.8;
    elecGroup.add(box(17.0, 25.0, 1.6, 0x1f6feb, meta.chg_center[0], meta.chg_center[1], chgZ));
    elecGroup.add(box(9.0, 7.2, 3.2, 0xc9d1d9, meta.chg_center[0], meta.chg_center[1] - 10.0, chgZ + 2.4)); // USB-C

    // 4. Two 12mm Panel-Mount Pushbuttons on +Y wall
    meta.btn_xs.forEach(bx => {{
      const cyl = new THREE.Mesh(
        new THREE.CylinderGeometry(6.0, 6.0, 20.0, 24),
        new THREE.MeshStandardMaterial({{ color: 0xd29922, roughness: 0.35, metalness: 0.4 }})
      );
      cyl.position.set(bx, cfg.outer_l / 2.0 - 8.0, cfg.btn_z_center);
      elecGroup.add(cyl);
    }});

    // 5. Wire Exit Mockups: 2-pin JST LiPo (+X right) & 3-pin JST LED (-X left)
    const wireZ = cfg.base_h - 2.2;
    // 2-pin JST (LiPo) exiting +X wall
    elecGroup.add(box(18.0, 3.6, 2.2, 0xf85149, cfg.outer_w / 2.0 + 7.0, meta.lipo_exit_y, wireZ)); // Red/Black cable
    elecGroup.add(box(6.5, 6.0, 4.5, 0xf0f6fc, cfg.outer_w / 2.0 + 18.0, meta.lipo_exit_y, wireZ)); // White 2-pin JST plug
    // 3-pin JST (LEDs) exiting -X wall
    elecGroup.add(box(18.0, 4.2, 2.2, 0x3fb950, -cfg.outer_w / 2.0 - 7.0, meta.led_exit_y, wireZ)); // 3-wire LED cable
    elecGroup.add(box(8.0, 8.5, 5.0, 0xf0f6fc, -cfg.outer_w / 2.0 - 19.0, meta.led_exit_y, wireZ)); // White 3-pin JST plug

    scene.add(elecGroup);

    // 6. Standard Poker Deck of Cards (63.5 x 88.9 x 17.5 mm) placed on LEFT (X = -82)
    const deckGroup = new THREE.Group();
    const deckBox = box(63.5, 88.9, 17.5, 0xf0f6fc, -82.0, 0, 8.75);
    const deckStripe = box(57.0, 82.0, 17.7, 0xd1242f, -82.0, 0, 8.75);
    deckGroup.add(deckBox);
    deckGroup.add(deckStripe);
    scene.add(deckGroup);

    // 7. Version B (90-degree Vertical Button Perfboard + Plungers) placed on RIGHT (X = +82)
    const v2OffX = 82.0;
    const v2Group = new THREE.Group();
    v2Group.position.x = v2OffX;
    const v2BaseMesh = makeMesh(DATA.v2_base, 0x2b313a);
    const v2ShelfMesh = makeMesh(DATA.v2_shelf, 0xf97316, 0.92);
    v2ShelfMesh.position.z = cfg2.shelf_z;
    const v2LidMesh = makeMesh(DATA.v2_lid, 0x1b1f24, 0.92);
    v2LidMesh.position.z = cfg2.base_h + 18;
    const v2InlayMesh = makeMesh(DATA.v2_inlay, 0x22c55e, 1.0);
    v2InlayMesh.position.z = cfg2.base_h + 18;
    v2Group.add(v2BaseMesh);
    v2Group.add(v2ShelfMesh);
    v2Group.add(v2LidMesh);
    v2Group.add(v2InlayMesh);

    const v2Elec = new THREE.Group();
    const perfZ2 = cfg2.floor + cfg2.esp_standoff_h + 0.8;
    v2Elec.add(box(cfg2.perf_w - 0.6, cfg2.perf_l - 0.8, 1.6, 0x238636, meta2.perf_center[0], meta2.perf_center[1], perfZ2));
    const espPcbZ2 = perfZ2 + 0.8 + 4.0 + 0.8;
    v2Elec.add(box(28.0, 54.5, 1.6, 0x161b22, meta2.esp_center[0], meta2.esp_center[1], espPcbZ2));
    v2Elec.add(box(18.0, 16.0, 3.2, 0xc9d1d9, meta2.esp_center[0], meta2.esp_center[1] + 15.0, espPcbZ2 + 2.4));
    v2Elec.add(box(8.0, 6.0, 3.0, 0x8b949e, meta2.esp_center[0], meta2.esp_center[1] - 25.5, espPcbZ2 + 2.3));
    const chgZ2 = cfg2.shelf_z + cfg2.shelf_thick + 0.8;
    v2Elec.add(box(17.0, 25.0, 1.6, 0x1f6feb, meta2.chg_center[0], meta2.chg_center[1], chgZ2));
    v2Elec.add(box(9.0, 7.2, 3.2, 0xc9d1d9, meta2.chg_center[0], meta2.chg_center[1] - 10.0, chgZ2 + 2.4));
    // 90-degree vertical button perfboard + tactile switches + 3D-printed plungers
    const dbY = (cfg2.outer_l - 2 * cfg2.wall) / 2.0 - 7.5;
    v2Elec.add(box(cfg2.db_w, 1.6, cfg2.db_h, 0x238636, 0, dbY, cfg2.floor + cfg2.db_h / 2.0));
    meta2.btn_xs.forEach(bx => {{
      v2Elec.add(box(6.0, 3.5, 6.0, 0x8b949e, bx, dbY + 2.5, cfg2.btn_z_center)); // Tactile switch
      const pl = makeMesh(DATA.v2_plunger, 0xd29922);
      pl.rotation.x = -Math.PI / 2;
      pl.position.set(bx, cfg2.outer_l / 2.0 - cfg2.wall - 1.6, cfg2.btn_z_center);
      v2Elec.add(pl);
    }});
    v2Elec.add(box(18.0, 3.6, 2.2, 0xf85149, cfg2.outer_w / 2.0 + 7.0, meta2.lipo_exit_y, cfg2.base_h - 2.2));
    v2Elec.add(box(6.5, 6.0, 4.5, 0xf0f6fc, cfg2.outer_w / 2.0 + 18.0, meta2.lipo_exit_y, cfg2.base_h - 2.2));
    v2Elec.add(box(18.0, 4.2, 2.2, 0x3fb950, -cfg2.outer_w / 2.0 - 7.0, meta2.led_exit_y, cfg2.base_h - 2.2));
    v2Elec.add(box(8.0, 8.5, 5.0, 0xf0f6fc, -cfg2.outer_w / 2.0 - 19.0, meta2.led_exit_y, cfg2.base_h - 2.2));
    v2Group.add(v2Elec);
    scene.add(v2Group);

    const grid = new THREE.GridHelper(280, 28, 0x30363d, 0x21262d);
    grid.rotation.x = Math.PI / 2;
    scene.add(grid);

    let exploded = true;
    document.getElementById('toggleLid').onclick = () => {{
      lidMesh.visible = !lidMesh.visible;
      v2LidMesh.visible = lidMesh.visible;
      v2InlayMesh.visible = lidMesh.visible;
    }};
    document.getElementById('explodeLid').onclick = () => {{
      exploded = !exploded;
      lidMesh.position.z = cfg.base_h + (exploded ? 18 : 0);
      v2LidMesh.position.z = cfg2.base_h + (exploded ? 18 : 0);
      v2InlayMesh.position.z = cfg2.base_h + (exploded ? 18 : 0);
    }};
    document.getElementById('toggleShelf').onclick = () => {{
      shelfMesh.visible = !shelfMesh.visible;
      v2ShelfMesh.visible = shelfMesh.visible;
    }};
    document.getElementById('toggleElec').onclick = () => {{
      elecGroup.visible = !elecGroup.visible;
      v2Elec.visible = elecGroup.visible;
    }};
    document.getElementById('toggleDeck').onclick = () => {{ deckGroup.visible = !deckGroup.visible; }};
    document.getElementById('resetCam').onclick = () => {{
      camera.position.set(10, -165, 130);
      controls.target.set(10, 0, 14);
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
    preview_path = out_dir / "controller_box_preview.html"
    preview_path.write_text(html, encoding="utf-8")
    return preview_path


def main() -> None:
    out_dir = Path("3d_panels/controller_box")
    out_dir.mkdir(parents=True, exist_ok=True)

    base_m, meta = build_base(CFG)
    shelf_m = build_shelf(CFG, meta)
    lid_m = build_lid(CFG, meta)

    base_tm = manifold_to_trimesh(base_m)
    shelf_tm = manifold_to_trimesh(shelf_m)
    lid_print_m = rot_x_180(lid_m).translate([0, 0, CFG["lid_h"]])
    lid_print_tm = manifold_to_trimesh(lid_print_m)
    lid_assy_tm = manifold_to_trimesh(lid_m)

    # Combined assembly (exploded +15mm for inspection)
    assy_m = base_m + shelf_m.translate([0, 0, CFG["shelf_z"]]) + lid_m.translate([0, 0, CFG["base_h"] + 15.0])
    assy_tm = manifold_to_trimesh(assy_m)

    base_stl = out_dir / "controller_box_base.stl"
    shelf_stl = out_dir / "controller_box_shelf.stl"
    lid_stl = out_dir / "controller_box_lid.stl"
    assy_stl = out_dir / "controller_box_assembly.stl"

    base_tm.export(base_stl)
    shelf_tm.export(shelf_stl)
    lid_print_tm.export(lid_stl)
    assy_tm.export(assy_stl)
    # Version B: 90-degree Vertical Button Daughterboard + Plungers (82mm long: clears 64mm perfboard + 7mm shorter than card deck!)
    cfg_v2 = dict(CFG)
    cfg_v2["outer_l"] = 82.0
    cfg_v2["db_w"] = 38.0
    cfg_v2["db_h"] = 18.0
    v2_base_m, meta_v2 = build_base(cfg_v2)
    slot_supports_m, plunger_m = build_v2_daughterboard_parts(cfg_v2, meta_v2)
    v2_base_m = v2_base_m + slot_supports_m
    v2_shelf_m = build_shelf(cfg_v2, meta_v2)
    v2_lid_m = build_lid(cfg_v2, meta_v2)
    dragon_png = Path("assets/petes_dragon_transparent.png")
    dragon_inlay_m = build_artwork_inlay(dragon_png, 36.0, 0.6, cfg_v2["lid_h"])
    v2_lid_m = v2_lid_m - dragon_inlay_m

    v2_base_tm = manifold_to_trimesh(v2_base_m)
    v2_shelf_tm = manifold_to_trimesh(v2_shelf_m)
    v2_lid_assy_tm = manifold_to_trimesh(v2_lid_m)
    v2_lid_print_tm = manifold_to_trimesh(rot_x_180(v2_lid_m).translate([0, 0, cfg_v2["lid_h"]]))
    v2_inlay_assy_tm = manifold_to_trimesh(dragon_inlay_m)
    v2_inlay_print_tm = manifold_to_trimesh(rot_x_180(dragon_inlay_m).translate([0, 0, cfg_v2["lid_h"]]))
    v2_plunger_tm = manifold_to_trimesh(plunger_m)

    v2_base_tm.export(out_dir / "v2_controller_box_base.stl")
    v2_shelf_tm.export(out_dir / "v2_controller_box_shelf.stl")
    v2_lid_print_tm.export(out_dir / "v2_controller_box_lid.stl")
    v2_inlay_print_tm.export(out_dir / "v2_lid_dragon_inlay.stl")
    v2_plunger_tm.export(out_dir / "v2_button_plunger.stl")

    preview_path = write_preview_html(
        out_dir, base_tm, lid_assy_tm, shelf_tm, CFG, meta,
        v2_base_tm, v2_lid_assy_tm, v2_shelf_tm, v2_plunger_tm, v2_inlay_assy_tm, cfg_v2, meta_v2
    )

    print(f"Base  watertight: {base_tm.is_watertight} | Z min: {base_tm.bounds[0][2]:.3f} | Bounds: {np.round(base_tm.extents, 2)}")
    print(f"Shelf watertight: {shelf_tm.is_watertight} | Z min: {shelf_tm.bounds[0][2]:.3f} | Bounds: {np.round(shelf_tm.extents, 2)}")
    print(f"Lid   watertight: {lid_print_tm.is_watertight} | Z min: {lid_print_tm.bounds[0][2]:.3f} | Bounds: {np.round(lid_print_tm.extents, 2)}")
    print(f"V2 Base    watertight: {v2_base_tm.is_watertight} | Bounds: {np.round(v2_base_tm.extents, 2)}")
    print(f"V2 Dragon  watertight: {v2_inlay_print_tm.is_watertight} | Bounds: {np.round(v2_inlay_print_tm.extents, 2)}")
    print(f"V2 Plunger watertight: {v2_plunger_tm.is_watertight} | Bounds: {np.round(v2_plunger_tm.extents, 2)}")
    print(f"Exported V1 + V2 STLs and {preview_path}")


if __name__ == "__main__":
    main()
