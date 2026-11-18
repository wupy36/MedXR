"""
MedXR anatomy importer (UE editor Python).

Usage (editor):  Tools > MedXR > Import Anatomy Set...
Usage (console): MedXR.ImportAssembly <prepared_dir> [/Game/MedXR/Data/Anatomy] [DA_Name]
Usage (python):  import medxr_import; medxr_import.import_assembly(r"D:/prepared/lumbar", "/Game/MedXR/Data/Anatomy", "DA_Lumbar")

Input: a folder produced by tools/prep_parts.py, containing manifest.json and one .glb per part.
Output: static meshes (with LODs) + a UAnatomyAssemblyDefinition DataAsset. Re-running updates in place.
No code changes are needed to add a new anatomy set.
"""
import json
import os

import unreal

DEFAULT_DEST = "/Game/MedXR/Data/Anatomy"


def _find_static_mesh(paths):
    for p in paths:
        asset = unreal.load_asset(p)
        if isinstance(asset, unreal.StaticMesh):
            return asset
    return None


def _generate_lods(mesh, num_lods):
    if num_lods <= 1:
        return
    try:
        options = unreal.EditorScriptingMeshReductionOptions()
        settings = []
        for i in range(num_lods):
            s = unreal.EditorScriptingMeshReductionSettings()
            s.percent_triangles = 1.0 / (2 ** i)  # 100%, 50%, 25%
            s.screen_size = 1.0 / (2 ** i) if i else 1.0
            settings.append(s)
        options.reduction_settings = settings
        unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_lods(mesh, options)
    except Exception as exc:  # LOD generation is a nicety; never fail the import for it
        unreal.log_warning(f"[MedXR] LOD generation skipped for {mesh.get_name()}: {exc}")


def _load_or_create_definition(dest, asset_name):
    path = f"{dest}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.AnatomyAssemblyDefinition)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    return tools.create_asset(asset_name, dest, unreal.AnatomyAssemblyDefinition, factory)


def import_assembly(src_dir: str, dest: str = DEFAULT_DEST, asset_name: str = "", lods: int = 3):
    manifest_path = os.path.join(src_dir, "manifest.json")
    if not os.path.isfile(manifest_path):
        unreal.log_error(f"[MedXR] No manifest.json in {src_dir}. Run tools/prep_parts.py first.")
        return None

    with open(manifest_path, "r", encoding="utf-8") as f:
        manifest = json.load(f)
    if manifest.get("units", "cm") != "cm":
        unreal.log_error("[MedXR] manifest units must be 'cm' (UE units).")
        return None

    asset_name = asset_name or "DA_" + os.path.basename(os.path.normpath(src_dir))
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    parts = []

    with unreal.ScopedSlowTask(len(manifest["parts"]), f"Importing {asset_name}") as task:
        task.make_dialog(True)
        for p in manifest["parts"]:
            if task.should_cancel():
                return None
            task.enter_progress_frame(1, p["label"])

            t = unreal.AssetImportTask()
            t.filename = os.path.join(src_dir, p["file"])
            t.destination_path = dest + "/Meshes/" + asset_name.replace("DA_", "")
            t.automated = True
            t.replace_existing = True
            t.save = True
            tools.import_asset_tasks([t])

            mesh = _find_static_mesh(t.imported_object_paths)
            if mesh is None:
                unreal.log_error(f"[MedXR] {p['file']}: no static mesh imported")
                continue
            _generate_lods(mesh, lods)

            d = unreal.AnatomyPartDef()
            d.set_editor_property("mesh", mesh)
            d.set_editor_property("label", unreal.Text(p["label"]))
            d.set_editor_property("ontology_id", p.get("ontology_id", ""))
            d.set_editor_property("target_relative", unreal.Transform(location=unreal.Vector(*p["target_cm"])))
            d.set_editor_property("pos_tolerance_mm", float(p.get("pos_tolerance_mm", 3.0)))
            d.set_editor_property("rot_tolerance_deg", float(p.get("rot_tolerance_deg", 8.0)))
            parts.append(d)

    da = _load_or_create_definition(dest, asset_name)
    da.set_editor_property("display_name", unreal.Text(manifest.get("name", asset_name)))
    da.set_editor_property("attribution", unreal.Text(manifest.get("attribution", "")))
    da.set_editor_property("parts", parts)
    unreal.EditorAssetLibrary.save_loaded_asset(da)

    tris = da.count_triangles() if hasattr(da, "count_triangles") else -1
    unreal.log(f"[MedXR] Built {dest}/{asset_name}: {len(parts)} parts, {tris} triangles (LOD0)")
    return da
