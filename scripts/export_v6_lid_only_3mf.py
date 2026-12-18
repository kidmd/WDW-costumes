"""
Export lid-only 3MF plates (with internal board hold-down posts removed) for:
  - Pirate Ship  (v6_pirate_lid_only.3mf)
  - Title Drum   (v6_drum_lid_only.3mf)
  - Casey Jr. Train (v6_train_lid_only.3mf)
"""

from __future__ import annotations

from pathlib import Path
import zipfile

import manifold3d as m3d
import numpy as np
import trimesh

import build_controller_box_v6_drum as drum_mod
import build_controller_box_v6_pirate as pirate_mod
import build_controller_box_v6_train as train_mod


def build_lid_no_posts(c: dict, meta: dict) -> m3d.Manifold:
    """Build V6 lid with registration lip, 4 snap-hook latches, and open 4-LED window (no hold-down posts)."""
    ow, ol, lh = c["outer_w"], c["outer_l"], c["lid_h"]
    wall = c["wall"]
    iw, il = ow - 2 * wall, ol - 2 * wall

    outer_cs = pirate_mod.box_outer_cs(c)
    lid = pirate_mod.full_outer_rect_cs(c).extrude(lh)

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
        bead = pirate_mod.rot_x_90(bead_cs.extrude(sw)).translate(
            [x_edge - side * 0.1, sy + sw / 2.0, -c["snap_z_from_top"]]
        )
        hooks.append(arm + bead)
    lid = lid + m3d.Manifold.compose(hooks)

    cx, cy = meta["chg_center"]
    win_x, win_y = cx + 8.5, cy + 6.5
    win_cut = m3d.Manifold.cube([4.6, 8.8, lh + 2.0], center=True).translate([win_x, win_y, lh / 2.0])
    return lid - win_cut


def export_lid_only_3mf(out_path: Path, assy_name: str, parts: list[tuple[str, trimesh.Trimesh]]) -> None:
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

    obj_xmls = [mesh_xml(i + 1, name, tm) for i, (name, tm) in enumerate(parts)]
    comp_refs = "\n".join(f'        <component objectid="{i + 1}" />' for i in range(len(parts)))
    obj_xmls.append(
        f'    <object id="10" name="{assy_name}" type="model">\n'
        f'      <components>\n{comp_refs}\n      </components>\n'
        f'    </object>'
    )

    model_xml = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">\n'
        '  <resources>\n'
        + "\n".join(obj_xmls) + "\n"
        '  </resources>\n'
        '  <build>\n'
        '    <item objectid="10" transform="1 0 0 0 1 0 0 0 1 0 0 0" />\n'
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


def main() -> None:
    out_dir = Path("3d_panels/controller_box")
    cfg = pirate_mod.CFG
    _, meta = pirate_mod.build_base(cfg)
    lid_m = build_lid_no_posts(cfg, meta)
    lh = cfg["lid_h"]

    jobs = [
        (
            "v6_pirate_lid_only.3mf",
            "v6_pirate_lid_assembly",
            [
                ("v6_pirate_lid_black", None),
                ("v6_pirate_inlay_green", None),
                ("v6_pirate_inlay_red", None),
                ("v6_pirate_inlay_gold", None),
            ],
            pirate_mod.build_pirate_inlays(Path("assets/pirate_ship.png"), 48.0, 0.6, lh),
        ),
        (
            "v6_drum_lid_only.3mf",
            "v6_drum_lid_assembly",
            [
                ("v6_drum_lid_black", None),
                ("v6_drum_inlay_red", None),
                ("v6_drum_inlay_yellow", None),
                ("v6_drum_inlay_green", None),
            ],
            drum_mod.build_drum_inlays(Path("assets/title_drum.png"), 48.0, 0.6, lh),
        ),
        (
            "v6_train_lid_only.3mf",
            "v6_train_lid_assembly",
            [
                ("v6_train_lid_black", None),
                ("v6_train_inlay_red", None),
                ("v6_train_inlay_gold", None),
                ("v6_train_inlay_yellow", None),
            ],
            train_mod.build_train_inlays(Path("assets/train.png"), 48.0, 0.6, lh),
        ),
    ]

    for fname, assy_name, part_specs, inlays in jobs:
        lid_etched = lid_m - inlays[0] - inlays[1] - inlays[2]
        meshes = [lid_etched, inlays[0], inlays[1], inlays[2]]
        parts = []
        for (pname, _), m in zip(part_specs, meshes):
            tm = pirate_mod.manifold_to_trimesh(pirate_mod.rot_x_180(m).translate([0, 0, lh]))
            assert tm.is_watertight, f"{pname} not watertight!"
            parts.append((pname, tm))
        out_path = out_dir / fname
        export_lid_only_3mf(out_path, assy_name, parts)
        print(f"{fname}: {out_path.stat().st_size / 1024:.1f} KB | Lid bounds: {np.round(parts[0][1].extents, 2)} | All watertight: True")


if __name__ == "__main__":
    main()
