"""
Parametric 3D CAD Generator — WDW 10K MSEP External 5000mAh Safe LiPo Battery Enclosure (for V6 Controller Boxes).

LiPo Safety & Mechanical Design (sized for 82.5 x 50.0 x 10.0 mm 5000mAh pack + BMS):
  1. ZERO Metal Screws / Sharp Internal Edges:
     - Tool-free 4-latch compliant snap-fit lid (zero screws that could ever puncture a LiPo pouch).
     - Smooth flat floor & lid ceiling with R=3.0mm rounded interior walls.
     - Generous 1.5mm horizontal clearance past the snap-hook arms (iw = 55.2mm -> 51.5mm clear between
       hooks > 50.0mm battery!) so latches can NEVER pinch or dent the pouch cell.
     - 2.4mm vertical headroom (12.4mm cavity for 10.0mm battery) allowing thin EVA foam padding or
       minor thermal/age pouch expansion without compression.
  2. Isolated Strain-Relief Vestibule (+Y End):
     - A smooth 1.8mm protective bulkhead separates the 84.6mm-long armored battery chamber from an
       8.8mm dedicated cable strain-relief vestibule at the +Y end.
     - The external 2-pin JST cable passes through a smooth 12mm bulkhead U-slot, routes around two
       smooth Ø 4.0mm cylindrical bollards, and exits through a rounded 4.8mm U-notch on the +Y wall.
     - Pulling on the external cable is 100% absorbed by the bollards — ZERO tug reaches the BMS tabs!
  3. Rigid Crush-Resistant PETG Shell & Passive Venting:
     - 2.4mm perimeter walls, 2.2mm floor, 2.6mm lid (60.0 x 100.0 x 17.2 mm — narrower than V6!).
     - Subtle 1.8mm passive thermal / pressure-relief vent slots on the lid (too narrow for debris/keys).
     - Both base and lid print flat at Z = 0.0000 with ZERO supports!
"""

from __future__ import annotations

import json
from pathlib import Path
import zipfile

import cv2
import manifold3d as m3d
import numpy as np
import trimesh


CFG = {
    # Overall outer envelope (60.0 x 100.0 x 17.2 mm — narrower than V6's 62mm, ultra-slim for FlipBelt!)
    "outer_w": 60.0,           # X width (iw = 55.2mm -> 51.5mm clear between snap hooks > 50.0mm battery!)
    "outer_l": 100.0,          # Y length (il = 95.2mm = 84.6mm battery chamber + 1.8mm bulkhead + 8.8mm strain vestibule)
    "base_h": 14.6,            # Z height of base tub (2.2mm floor + 12.4mm cavity for 10.0mm battery + 2.4mm foam/swell room)
    "lid_h": 2.6,              # Z thickness of lid plate (total assembled height = 17.2 mm)
    "wall": 2.4,               # Tough crush-resistant PETG perimeter wall thickness
    "floor": 2.2,              # Solid bottom floor thickness
    "corner_r": 4.0,           # FlipBelt-friendly outer corner radius

    # Nominal 5000mAh LiPo Battery (including packaging & top BMS PCB)
    "batt_w": 50.0,
    "batt_l": 82.5,
    "batt_h": 10.0,

    # Protective Bulkhead & +Y Strain-Relief Vestibule
    "bulkhead_y": 37.9,        # Center Y of 1.8mm bulkhead (battery chamber = -47.6..+37.0 = 84.6mm; vestibule = +38.8..+47.6 = 8.8mm)
    "bulkhead_thick": 1.8,     # Smooth protective divider wall isolating battery from strain bollards
    "bulkhead_slot_w": 12.0,   # Smooth wire pass-through U-slot width in bulkhead
    "bulkhead_slot_z": 5.5,    # Bottom Z of bulkhead wire slot
    "bollard_r": 2.0,          # Smooth cylindrical strain-relief bollard radius (Ø 4.0mm)
    "bollard_x": 4.8,          # ±X positions of twin strain-relief bollards in vestibule
    "wire_notch_w": 4.8,       # Rounded +Y external 2-pin JST cable exit notch width
    "wire_notch_h": 4.6,       # Rounded U-notch depth from top rim

    # Tool-free Snap-Fit Lid (zero metal screws!)
    "lip_h": 1.6,              # Inner registration lip height
    "lip_clearance": 0.25,     # XY gap between lid lip and inner wall
    "snap_overhang": 0.70,     # Snap bead protrusion into wall groove
    "snap_w": 10.0,            # Width of each snap-hook tab
    "snap_z_from_top": 3.0,    # Groove center below base rim
    "snap_ys": [-24.0, 20.0],  # Symmetric snap-hook Y positions on ±X walls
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


def rot_x_180(m: m3d.Manifold) -> m3d.Manifold:
    return m.transform(np.array([[1, 0, 0, 0], [0, -1, 0, 0], [0, 0, -1, 0]], dtype=np.float64))


def make_cylinder(height: float, radius: float, circular_segments: int = 32, center: bool = False) -> m3d.Manifold:
    cyl = m3d.CrossSection.circle(radius, circular_segments).extrude(height)
    if center:
        cyl = cyl.translate([0, 0, -height / 2.0])
    return cyl


def build_flat_label(text: str, target_h: float, depth: float) -> m3d.Manifold:
    """Render bold block text into a 3D Manifold lying flat in the XY plane (for lid top engraving)."""
    canvas = np.zeros((160, 1200), dtype=np.uint8)
    cv2.putText(canvas, text, (16, 125), cv2.FONT_HERSHEY_SIMPLEX, 3.4, 255, 13, cv2.LINE_AA)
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
    return cs.extrude(depth)


def build_base(c: dict) -> tuple[m3d.Manifold, dict]:
    """
    Build the Safe 5000mAh Battery Base Tub:
      - Smooth 60 x 100 x 14.6 mm PETG shell with zero sharp internal features.
      - Armored battery chamber (-47.6..+37.0mm) separated by a 1.8mm bulkhead from the
        +Y strain-relief vestibule (+38.8..+47.6mm).
      - Twin smooth Ø 4.0mm strain-relief bollards + rounded +Y U-notch for the external 2-pin JST lead.
    """
    ow, ol, bh = c["outer_w"], c["outer_l"], c["base_h"]
    wall, floor = c["wall"], c["floor"]
    iw, il = ow - 2 * wall, ol - 2 * wall

    # 1. Outer shell & smooth rounded interior cavity
    outer_cs = rounded_rect_cs(ow, ol, c["corner_r"], 48)
    inner_cs = outer_cs.offset(-wall)
    base = outer_cs.extrude(bh) - inner_cs.extrude(bh - floor + 1.0).translate([0, 0, floor])

    # 2. Protective Bulkhead separating the LiPo battery from the +Y strain-relief vestibule
    #    Stops 2.0mm below the lid rim (Z = bh - 2.0) so the lid's inner lip never collides,
    #    while cleanly containing the 10.0mm battery (Z = 2.2..12.2mm)!
    bk_h = (bh - 2.0) - floor
    bk_y = c["bulkhead_y"]
    bk_t = c["bulkhead_thick"]
    bulkhead = m3d.Manifold.cube([iw + 1.0, bk_t, bk_h], center=True).translate(
        [0.0, bk_y, floor + bk_h / 2.0]
    )
    # Smooth U-slot in bulkhead for battery wires to pass into the strain-relief vestibule
    slot_w = c["bulkhead_slot_w"]
    slot_z = c["bulkhead_slot_z"]
    slot_h = bh - slot_z + 2.0
    bk_slot = (
        m3d.Manifold.cube([slot_w, bk_t + 4.0, slot_h], center=True).translate([0.0, bk_y, slot_z + slot_h / 2.0])
        + rot_x_90(make_cylinder(bk_t + 4.0, slot_w / 2.0, 28, center=True)).translate([0.0, bk_y, slot_z + slot_w / 2.0])
    )
    # Use a clean rounded-bottom slot
    bk_slot = m3d.Manifold.cube([slot_w, bk_t + 4.0, slot_h], center=True).translate(
        [0.0, bk_y, slot_z + 2.0 + slot_h / 2.0]
    ) + rot_x_90(rounded_rect_cs(slot_w, 6.0, 2.5, 24).extrude(bk_t + 4.0).translate([0, 0, -(bk_t + 4.0) / 2.0])).translate(
        [0.0, bk_y, slot_z + 3.0]
    )
    bulkhead = bulkhead - bk_slot
    base = base + bulkhead

    # 3. Twin smooth cylindrical strain-relief bollards in the +Y vestibule (Y = +38.8..+47.6)
    bollard_y = (bk_y + bk_t / 2.0 + il / 2.0) / 2.0  # +43.2 mm
    bollard_h = (bh - 2.2) - floor
    b_left = make_cylinder(bollard_h, c["bollard_r"], 32).translate([-c["bollard_x"], bollard_y, floor])
    b_right = make_cylinder(bollard_h, c["bollard_r"], 32).translate([c["bollard_x"], bollard_y, floor])
    base = base + b_left + b_right

    # 4. Rounded +Y external 2-pin JST cable exit U-notch (zero sharp edges to abrade insulation!)
    nw, nh = c["wire_notch_w"], c["wire_notch_h"]
    r_bot = nw / 2.0
    notch_rect = m3d.Manifold.cube([nw, wall + 6.0, nh - r_bot + 2.0], center=True).translate(
        [0.0, ol / 2.0 - wall / 2.0, bh - (nh - r_bot) / 2.0 + 1.0]
    )
    notch_bot = rot_x_90(make_cylinder(wall + 6.0, r_bot, 32, center=True)).translate(
        [0.0, ol / 2.0 - wall / 2.0, bh - nh + r_bot]
    )
    cable_notch = notch_rect + notch_bot

    # 5. Four snap-fit retention grooves on ±X inner walls
    snap_z = bh - c["snap_z_from_top"]
    snap_grooves = []
    for side in (-1, 1):
        for sy in c["snap_ys"]:
            snap_grooves.append(
                m3d.Manifold.cube([2.4, c["snap_w"] + 0.8, 1.7], center=True).translate(
                    [side * (iw / 2.0 + 0.3), sy, snap_z]
                )
            )

    base = base - m3d.Manifold.compose(snap_grooves + [cable_notch])

    batt_center_y = (-il / 2.0 + (bk_y - bk_t / 2.0)) / 2.0  # (-47.6 + 37.0) / 2 = -5.3 mm
    meta = {
        "batt_center": [0.0, batt_center_y],
        "bollard_y": bollard_y,
    }
    return base, meta


def build_lid(c: dict) -> m3d.Manifold:
    """
    Build the Safe Tool-Free Snap-Fit Lid:
      - Smooth 60 x 100 x 2.6 mm PETG plate with inner registration lip and 4 compliant snap-hook latches.
      - Subtle 1.8mm passive thermal / pressure-relief vent slots (safe against foreign objects).
      - Crisp recessed top label ("5000mAh LiPo" + "MSEP V6 POWER") so it's unmistakable on race day!
    """
    ow, ol, lh = c["outer_w"], c["outer_l"], c["lid_h"]
    wall = c["wall"]
    iw, il = ow - 2 * wall, ol - 2 * wall

    outer_cs = rounded_rect_cs(ow, ol, c["corner_r"], 48)
    lid = outer_cs.extrude(lh)

    # Inner registration lip (trimmed cleanly over the +Y cable exit notch)
    clr = c["lip_clearance"]
    lip_outer = outer_cs.offset(-wall - clr).extrude(c["lip_h"])
    lip_inner = outer_cs.offset(-wall - clr - 1.5).extrude(c["lip_h"] + 1.0)
    lip = (lip_outer - lip_inner).translate([0, 0, -c["lip_h"]])
    trim_wire = m3d.Manifold.cube([c["wire_notch_w"] + 2.0, 6.0, c["lip_h"] + 2.0], center=True).translate(
        [0.0, il / 2.0 - 1.0, -c["lip_h"] / 2.0]
    )
    lid = lid + (lip - trim_wire)

    # 4 Compliant Snap-Hook Latches (51.5mm clear between inner faces -> 1.5mm clear of 50.0mm LiPo!)
    hook_drop = c["snap_z_from_top"] + 1.3
    hooks = []
    for side in (-1, 1):
        x_edge = side * (iw / 2.0 - clr)
        for sy in c["snap_ys"]:
            arm = m3d.Manifold.cube([1.5, c["snap_w"], hook_drop], center=True).translate(
                [x_edge - side * 0.75, sy, -hook_drop / 2.0]
            )
            pts = [[0.0, -1.1], [side * c["snap_overhang"], 0.0], [0.0, 0.9]]
            if side < 0:
                pts.reverse()
            bead = rot_x_90(m3d.CrossSection([pts]).extrude(c["snap_w"])).translate(
                [x_edge - side * 0.1, sy + c["snap_w"] / 2.0, -c["snap_z_from_top"]]
            )
            hooks.append(arm + bead)
    lid = lid + m3d.Manifold.compose(hooks)

    # Subtle 1.8mm passive thermal / pressure-relief vent slots (2 near -Y, 2 near +Y, clear of label!)
    vent_cuts = []
    for vy in (-34.0, -28.0, 22.0, 28.0):
        vent_cuts.append(
            rounded_rect_cs(26.0, 1.8, 0.85, 16).extrude(lh + 2.0).translate([0.0, vy, -1.0])
        )

    # Crisp recessed top labels (0.5mm deep into top surface)
    lbl1 = build_flat_label("5000mAh LiPo", 5.2, 1.0).translate([0.0, 2.5, lh - 0.5])
    lbl2 = build_flat_label("MSEP V6 POWER", 3.6, 1.0).translate([0.0, -7.5, lh - 0.5])

    return lid - m3d.Manifold.compose(vent_cuts + [lbl1, lbl2])


def export_plate_3mf(out_path: Path, base_tm: trimesh.Trimesh, lid_tm: trimesh.Trimesh) -> None:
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
        mesh_xml(1, "battery_box_5000mah_base", base_tm),
        mesh_xml(2, "battery_box_5000mah_lid", lid_tm),
    ])
    model_xml = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">\n'
        '  <resources>\n'
        f'{objs}\n'
        '  </resources>\n'
        '  <build>\n'
        '    <item objectid="1" transform="1 0 0 0 1 0 0 0 1 -36 0 0" />\n'
        '    <item objectid="2" transform="1 0 0 0 1 0 0 0 1 36 0 0" />\n'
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
    cfg: dict,
    meta: dict,
) -> Path:
    def mesh_to_json(tm: trimesh.Trimesh) -> dict:
        return {
            "vertices": np.round(tm.vertices, 3).flatten().tolist(),
            "faces": tm.faces.flatten().tolist(),
        }

    data = {"base": mesh_to_json(base_tm), "lid": mesh_to_json(lid_tm), "cfg": cfg, "meta": meta}
    html = f"""<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <title>WDW 10K MSEP — Safe 5000mAh External Battery Box (for V6)</title>
  <style>
    * {{ box-sizing: border-box; margin: 0; padding: 0; font-family: system-ui, -apple-system, sans-serif; }}
    body {{ background: #0f172a; color: #e2e8f0; overflow: hidden; }}
    #hud {{
      position: fixed; top: 14px; left: 14px; z-index: 10;
      background: rgba(15, 23, 42, 0.90); border: 1px solid #334155;
      border-radius: 12px; padding: 14px 16px; max-width: 410px; backdrop-filter: blur(8px);
    }}
    h1 {{ font-size: 15px; font-weight: 700; color: #f97316; margin-bottom: 6px; }}
    p {{ font-size: 12px; color: #cbd5e1; line-height: 1.45; margin-bottom: 10px; }}
    .btns {{ display: flex; flex-wrap: wrap; gap: 6px; }}
    button {{
      background: #1e293b; color: #f8fafc; border: 1px solid #475569;
      border-radius: 7px; padding: 6px 10px; font-size: 12px; cursor: pointer;
    }}
    button:hover {{ background: #334155; border-color: #f97316; }}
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
    <h1>🔋 Safe 5000mAh External Battery Box (for V6)</h1>
    <p>60 × 100 × 17.2 mm crush-resistant PETG shell (zero screws, zero supports!). Features a smooth armored chamber for the 82.5 × 50 × 10 mm LiPo pack, protective bulkhead + twin strain-relief bollards for the 2-pin JST cable, and passive thermal vent slots.</p>
    <div class="btns">
      <button id="toggleExplode">Explode Lid</button>
      <button id="toggleLidVis">Toggle Lid</button>
      <button id="toggleBatt">Toggle Battery</button>
      <button id="toggleXray">X-Ray Base</button>
      <button id="resetCam">Reset Camera</button>
    </div>
    <div class="legend">
      <span><i class="dot" style="background:#334155"></i>Base Tub</span>
      <span><i class="dot" style="background:#1e293b"></i>Snap-Fit Lid</span>
      <span><i class="dot" style="background:#f97316"></i>5000mAh LiPo Pack</span>
      <span><i class="dot" style="background:#ef4444"></i>2-Pin JST Strain-Relieved Lead</span>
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
    camera.position.set(95, -110, 85);

    const renderer = new THREE.WebGLRenderer({{ antialias: true }});
    renderer.setSize(window.innerWidth, window.innerHeight);
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    document.body.appendChild(renderer.domElement);

    const controls = new OrbitControls(camera, renderer.domElement);
    controls.target.set(0, 0, 8);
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

    const baseMesh = makeMesh(DATA.base, 0x334155);
    const lidMesh = makeMesh(DATA.lid, 0x1e293b);
    lidMesh.position.z = cfg.base_h;
    scene.add(baseMesh, lidMesh);

    // 5000mAh Battery + Routed 2-Pin JST Cable Mockup
    const battGroup = new THREE.Group();
    const battMesh = new THREE.Mesh(
      new THREE.BoxGeometry(cfg.batt_w, cfg.batt_l, cfg.batt_h),
      new THREE.MeshStandardMaterial({{ color: 0xf97316, roughness: 0.35, metalness: 0.2 }})
    );
    battMesh.position.set(meta.batt_center[0], meta.batt_center[1], cfg.floor + cfg.batt_h / 2.0);
    battGroup.add(battMesh);

    const curve = new THREE.CatmullRomCurve3([
      new THREE.Vector3(0, meta.batt_center[1] + cfg.batt_l / 2.0, cfg.floor + 7.5),
      new THREE.Vector3(0, cfg.bulkhead_y, cfg.floor + 7.5),
      new THREE.Vector3(1.5, meta.bollard_y - 1.5, cfg.floor + 8.5),
      new THREE.Vector3(0, cfg.outer_l / 2.0 + 10.0, cfg.base_h - 2.2),
    ]);
    const cableMesh = new THREE.Mesh(
      new THREE.TubeGeometry(curve, 32, 1.3, 12, false),
      new THREE.MeshStandardMaterial({{ color: 0xef4444, roughness: 0.4 }})
    );
    battGroup.add(cableMesh);
    scene.add(battGroup);

    let exploded = false;
    let xray = false;
    document.getElementById('toggleExplode').onclick = () => {{
      exploded = !exploded;
      lidMesh.position.z = cfg.base_h + (exploded ? 22 : 0);
    }};
    document.getElementById('toggleLidVis').onclick = () => {{ lidMesh.visible = !lidMesh.visible; }};
    document.getElementById('toggleBatt').onclick = () => {{ battGroup.visible = !battGroup.visible; }};
    document.getElementById('toggleXray').onclick = () => {{
      xray = !xray;
      baseMesh.material.transparent = xray;
      baseMesh.material.opacity = xray ? 0.32 : 1.0;
      baseMesh.material.needsUpdate = true;
    }};
    document.getElementById('resetCam').onclick = () => {{
      camera.position.set(95, -110, 85);
      controls.target.set(0, 0, 8);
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
    preview_path = out_dir / "battery_box_5000mah_preview.html"
    preview_path.write_text(html, encoding="utf-8")
    return preview_path


def main() -> None:
    out_dir = Path("3d_panels/controller_box")
    out_dir.mkdir(parents=True, exist_ok=True)

    base_m, meta = build_base(CFG)
    lid_m = build_lid(CFG)

    base_tm = manifold_to_trimesh(base_m)
    lid_assy_tm = manifold_to_trimesh(lid_m)
    lid_print_tm = manifold_to_trimesh(rot_x_180(lid_m).translate([0, 0, CFG["lid_h"]]))

    base_tm.export(out_dir / "battery_box_5000mah_base.stl")
    lid_print_tm.export(out_dir / "battery_box_5000mah_lid.stl")

    plate_3mf = out_dir / "battery_box_5000mah_plate.3mf"
    export_plate_3mf(plate_3mf, base_tm, lid_print_tm)

    preview_path = write_preview_html(out_dir, base_tm, lid_assy_tm, CFG, meta)

    print(f"5000mAh Base watertight: {base_tm.is_watertight} | Z min: {base_tm.bounds[0][2]:.4f} | Bounds: {np.round(base_tm.extents, 2)}")
    print(f"5000mAh Lid  watertight: {lid_print_tm.is_watertight} | Z min: {lid_print_tm.bounds[0][2]:.4f} | Bounds: {np.round(lid_print_tm.extents, 2)}")
    print(f"3MF Plate: {plate_3mf} ({plate_3mf.stat().st_size / 1024:.1f} KB)")
    print(f"Preview:   {preview_path}")


if __name__ == "__main__":
    main()
