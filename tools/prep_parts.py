# Usage: blender -b -P tools/prep_parts.py -- <stl_dir> <out_dir> <tri_budget_per_part> [--name "Lumbar spine"] [--attribution "..."] [--no-flip-y]
"""
Headless Blender step of the MedXR patient-model pipeline.

segmented STLs (one scan, shared frame, mm)  ->  decimated, re-origined .glb per part  +  manifest.json

Segmentations from one scan share a frame, so each part's assembled position is a pure translation:
we move each part's origin to its bounds centre and record where that centre was (= its snap target).

Coordinates: Blender is Z-up right-handed metres; UE is Z-up left-handed centimetres. The conventional
mapping is UE(x, y, z) = Blender(x, -y, z) * 100, applied to the targets here. Verify ONCE on a known
asymmetric pair (left vs right ilium) before trusting a new dataset; if mirrored, pass --no-flip-y and
fix it here, never by hand in the editor.

Only use open datasets (BodyParts3D, Z-Anatomy, TotalSegmentator on a public CT) and record the licence in
--attribution; CC BY-SA requires credit in the README.
"""
import json
import os
import sys

import bpy


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(argv) < 3:
        print(__doc__)
        sys.exit(2)
    opts = {"stl_dir": argv[0], "out_dir": argv[1], "budget": int(argv[2]), "name": "", "attribution": "", "flip_y": True}
    rest = argv[3:]
    i = 0
    while i < len(rest):
        if rest[i] == "--name":
            opts["name"] = rest[i + 1]; i += 2
        elif rest[i] == "--attribution":
            opts["attribution"] = rest[i + 1]; i += 2
        elif rest[i] == "--no-flip-y":
            opts["flip_y"] = False; i += 1
        else:
            print(f"unknown argument {rest[i]}"); sys.exit(2)
    return opts


def import_stl(path):
    # Blender 4.1+ has the fast C++ importer; older versions only have the Python add-on.
    if hasattr(bpy.ops.wm, "stl_import"):
        bpy.ops.wm.stl_import(filepath=path, global_scale=0.001)  # mm -> m
    else:
        bpy.ops.import_mesh.stl(filepath=path, global_scale=0.001)


def main():
    o = parse_args()
    os.makedirs(o["out_dir"], exist_ok=True)
    manifest = {
        "units": "cm",
        "name": o["name"] or os.path.basename(os.path.normpath(o["stl_dir"])),
        "attribution": o["attribution"],
        "parts": [],
    }

    for f in sorted(os.listdir(o["stl_dir"])):
        if not f.lower().endswith(".stl"):
            continue
        bpy.ops.wm.read_factory_settings(use_empty=True)
        import_stl(os.path.join(o["stl_dir"], f))
        ob = bpy.context.selected_objects[0]
        bpy.context.view_layer.objects.active = ob

        tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
        if tris > o["budget"]:
            m = ob.modifiers.new("dec", "DECIMATE")
            m.ratio = o["budget"] / tris
            bpy.ops.object.modifier_apply(modifier=m.name)
        tris_out = sum(len(p.vertices) - 2 for p in ob.data.polygons)

        bpy.ops.object.origin_set(type="ORIGIN_GEOMETRY", center="BOUNDS")
        x, y, z = ob.location
        target_cm = [x * 100.0, (-y if o["flip_y"] else y) * 100.0, z * 100.0]
        ob.location = (0.0, 0.0, 0.0)

        name = os.path.splitext(f)[0]
        bpy.ops.export_scene.gltf(filepath=os.path.join(o["out_dir"], name + ".glb"), export_format="GLB", use_selection=False)
        manifest["parts"].append({
            "file": name + ".glb",
            "label": name.replace("_", " "),
            "target_cm": [round(v, 4) for v in target_cm],
            "triangles": tris_out,
            "pos_tolerance_mm": 3.0,
            "rot_tolerance_deg": 8.0,
        })
        print(f"[prep_parts] {f}: {tris} -> {tris_out} tris, target {target_cm}")

    with open(os.path.join(o["out_dir"], "manifest.json"), "w", encoding="utf-8") as fp:
        json.dump(manifest, fp, indent=2)
    total = sum(p["triangles"] for p in manifest["parts"])
    print(f"[prep_parts] wrote {len(manifest['parts'])} parts, {total} triangles total")


if __name__ == "__main__":
    main()
