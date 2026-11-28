"""
MedXR UI assets (UE editor Python). Creates the binary assets the MedXRUI C++ expects, so the repo stays text.

Needs the editor built with MedXRUI (AMedXRWorldPanel, UMedXRModuleDef) and restarted once after the plugin was added.

Usage (python):  import medxr_ui_assets; medxr_ui_assets.run()
Usage (cmd):     py "<project>/Content/Python/medxr_ui_assets.py"
Headless:        UnrealEditor-Cmd.exe MedXRSuite.uproject -run=pythonscript -script="medxr_ui_assets.py"

Safe to re-run: existing assets are updated in place, never duplicated.
  /Game/MedXR/UI/Fonts   FF_* font faces (imported from Art/Fonts once; run(reimport_fonts=True) to refresh)
                         F_MedXRSans ("Regular", "Bold") and F_MedXRMono ("Regular", "SemiBold") composite fonts,
                         the paths and typeface names UMedXRUISettings / MedXRStyle::Font expect
  /Game/MedXR/Modules    DA_Module_Anatomy, DA_Module_Ventilator, DA_Module_ComingSoon (locked)
  /Game/MedXR/Maps/Hub   station portals removed; one curved AMedXRWorldPanel ("HubPanel") in front of the PlayerStart
"""
import os

import unreal

ROOT = "/Game/MedXR"
FONTS = f"{ROOT}/UI/Fonts"
MODULES = f"{ROOT}/Modules"
MAPS = f"{ROOT}/Maps"
HUB_MAP = f"{MAPS}/Hub"
DATA_ANAT = f"{ROOT}/Data/Anatomy"

ART_FONTS = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "Fonts")

# Composite font -> [(typeface name, font face asset name, source file)]. Names must match MedXRStyle::Font.
FONT_SETS = {
    "F_MedXRSans": [
        ("Regular", "FF_AtkinsonHyperlegible_Regular", "AtkinsonHyperlegible-Regular.ttf"),
        ("Bold", "FF_AtkinsonHyperlegible_Bold", "AtkinsonHyperlegible-Bold.ttf"),
    ],
    "F_MedXRMono": [
        ("Regular", "FF_IBMPlexMono_Regular", "IBMPlexMono-Regular.ttf"),
        ("SemiBold", "FF_IBMPlexMono_SemiBold", "IBMPlexMono-SemiBold.ttf"),
    ],
}

# Anatomy steps = parts to place. Used only when no assembly asset can be read (DA_DemoBlocks has 6 parts).
ANATOMY_FALLBACK_PARTS = 6
ANATOMY_PREFERRED_ASSEMBLY = "DA_DemoBlocks"  # the one medxr_bootstrap places in the Anatomy map

# Hub panel widget: the hub screen (step 5) is still being written, so try the likely names and skip if none exists.
HUB_WIDGET_CANDIDATES = (
    "/Script/MedXRUI.MedXRHubHost",
    "/Script/MedXRUI.MedXRHubScreen",
    "/Script/MedXRUI.MedXRMainMenuScreen",
)
HUB_VIEWMODEL_CLASS = "/Script/MedXRUI.MedXRHubViewModel"
HUB_PANEL_LABEL = "HubPanel"
HUB_PANEL_DISTANCE_CM = 125.0   # in front of the PlayerStart
HUB_PANEL_HEIGHT_CM = 145.0     # above the PlayerStart's floor: standing eyes (~160) minus 15
HUB_PANEL_ARC_DEG = 50.0        # 1104 px = 110 cm wide on a 125 cm radius is ~50 degrees

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

summary = {"created": [], "updated": [], "skipped": [], "todo": []}


def log(msg):
    unreal.log(f"[MedXR UI assets] {msg}")


def warn(msg):
    unreal.log_warning(f"[MedXR UI assets] {msg}")


def note(kind, what):
    summary[kind].append(what)
    (warn if kind == "todo" else log)(f"{kind}: {what}")


def exists(path):
    return eal.does_asset_exist(path)


def try_load_class(path):
    try:
        return unreal.load_class(None, path)
    except Exception:
        return None


# ---------------------------------------------------------------------------------------------------------------------
# Fonts

def import_font_face(asset_name, source_file, reimport):
    path = f"{FONTS}/{asset_name}"
    if exists(path) and not reimport:
        note("skipped", f"{asset_name} (already imported)")
        return unreal.load_asset(path)

    src = os.path.join(ART_FONTS, source_file)
    if not os.path.isfile(src):
        unreal.log_error(f"[MedXR UI assets] missing font file {src}")
        return unreal.load_asset(path) if exists(path) else None

    had = exists(path)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", FONTS)
    task.set_editor_property("destination_name", asset_name)
    task.set_editor_property("automated", True)        # no "create a Font asset too?" prompt
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tools.import_asset_tasks([task])

    face = unreal.load_asset(path)
    if not isinstance(face, unreal.FontFace):
        unreal.log_error(f"[MedXR UI assets] importing {source_file} did not produce a FontFace at {path}")
        return None
    note("updated" if had else "created", asset_name)
    return face


def composite_font_text(entries):
    """FCompositeFont import text. FTypefaceEntry/FFontData fields are not script-visible, so text import is the way in."""
    fonts = ",".join(
        f'(Name="{name}",Font=(FontFaceAsset="{face.get_path_name()}",Hinting=Default,LoadingPolicy=LazyLoad,SubFaceIndex=0))'
        for name, face in entries)
    return f"(DefaultTypeface=(Fonts=({fonts})))"


def composite_font_matches(font, entries):
    text = font.get_editor_property("composite_font").export_text()
    return all(f'"{name}"' in text or f"Name={name}" in text for name, _ in entries) and \
        all(face.get_path_name() in text for _, face in entries)


def set_composite_font(font, entries):
    composite = font.get_editor_property("composite_font")
    if composite.import_text(composite_font_text(entries)):
        font.set_editor_property("composite_font", composite)
    if composite_font_matches(font, entries):
        return True

    # Fallback: the Toolsets plugin (present when the editor MCP is enabled) sets properties from JSON.
    toolset = getattr(unreal, "ToolsetLibrary", None)
    if toolset is not None:
        fonts = [{"name": name, "font": {"fontFilename": "", "hinting": "Default", "loadingPolicy": "LazyLoad",
                                         "subFaceIndex": 0, "fontFaceAsset": {"refPath": face.get_path_name()}}}
                 for name, face in entries]
        import json
        toolset.set_object_properties(font, json.dumps({"CompositeFont": {"defaultTypeface": {"fonts": fonts}}}))
    return composite_font_matches(font, entries)


def make_fonts(reimport):
    eal.make_directory(FONTS)
    for font_name, faces in FONT_SETS.items():
        entries = []
        for typeface, face_name, source in faces:
            face = import_font_face(face_name, source, reimport)
            if face is None:
                note("todo", f"{font_name}: font face {face_name} missing, composite font not built")
                break
            entries.append((typeface, face))
        else:
            path = f"{FONTS}/{font_name}"
            had = exists(path)
            font = unreal.load_asset(path) if had else tools.create_asset(font_name, FONTS, unreal.Font, unreal.FontFactory())
            # Never touch a font that is already right: editing a live font's CompositeFont leaves Slate's composite
            # font cache pointing at the freed typeface array, and the next text measured with it crashes the editor.
            changed = False
            if font.get_editor_property("font_cache_type") != unreal.FontCacheType.RUNTIME:
                font.set_editor_property("font_cache_type", unreal.FontCacheType.RUNTIME)
                changed = True
            if str(font.get_editor_property("legacy_font_name")) != "Regular":
                font.set_editor_property("legacy_font_name", "Regular")
                changed = True
            if not composite_font_matches(font, entries):
                if not set_composite_font(font, entries):
                    note("todo", f"{font_name}: could not set typefaces; open it and add {[n for n, _ in entries]} by hand")
                    continue
                changed = True
            if not changed:
                continue
            eal.save_loaded_asset(font)
            note("updated" if had else "created", f"{font_name} ({', '.join(n for n, _ in entries)})")
            if had:
                note("todo", f"{font_name} changed in a running editor: restart the editor before opening any map "
                             "(Slate's font cache now points at freed memory)")


# ---------------------------------------------------------------------------------------------------------------------
# Module data assets

def anatomy_part_count():
    """Parts in the anatomy assembly the station uses: DA_DemoBlocks unless it is the only other one found."""
    found = {}
    if eal.does_directory_exist(DATA_ANAT):
        for path in eal.list_assets(DATA_ANAT, recursive=True, include_folder=False):
            name = path.rsplit("/", 1)[-1].split(".")[0]
            if not name.startswith("DA_"):
                continue  # skip meshes without loading them
            asset = unreal.load_asset(path)
            if isinstance(asset, unreal.AnatomyAssemblyDefinition):
                found[name] = len(asset.get_editor_property("parts"))
    if ANATOMY_PREFERRED_ASSEMBLY in found:
        name = ANATOMY_PREFERRED_ASSEMBLY
    elif len(found) == 1:
        name = next(iter(found))
    else:
        log(f"no single anatomy assembly found ({sorted(found)}); using {ANATOMY_FALLBACK_PARTS} steps")
        return ANATOMY_FALLBACK_PARTS
    log(f"anatomy steps from {name}: {found[name]} parts")
    return max(1, found[name])


def module_defs():
    return [
        dict(name="DA_Module_Anatomy",
             display_name="Anatomy Assembly",
             description="Rebuild the lumbar spine: place each vertebra on its target.",
             level=f"{MAPS}/TrainingWard", est_minutes=10, step_count=anatomy_part_count(),
             art=unreal.MedXRModuleArt.ANATOMY, locked=False, sort_order=0),
        dict(name="DA_Module_Ventilator",
             display_name="Ventilator Setup",
             description="Power on, choose a mode, set the parameters and respond to an alarm.",
             level=f"{MAPS}/TrainingWard", est_minutes=15, step_count=6,  # handoff step 7: six guide steps
             art=unreal.MedXRModuleArt.VENTILATOR, locked=False, sort_order=1),
        dict(name="DA_Module_ComingSoon",
             display_name="More Modules",
             description="New skills are on the way.",
             level=None, est_minutes=15, step_count=1,
             art=unreal.MedXRModuleArt.NONE, locked=True, sort_order=99),
    ]


def make_modules():
    eal.make_directory(MODULES)
    for d in module_defs():
        path = f"{MODULES}/{d['name']}"
        had = exists(path)
        if had:
            da = unreal.load_asset(path)
        else:
            factory = unreal.DataAssetFactory()
            factory.set_editor_property("data_asset_class", unreal.MedXRModuleDef)
            da = tools.create_asset(d["name"], MODULES, unreal.MedXRModuleDef, factory)

        level = None
        if d["level"]:
            level = unreal.load_asset(d["level"]) if exists(d["level"]) else None
            if level is None:
                note("todo", f"{d['name']}: level {d['level']} not found (run medxr_bootstrap first)")

        da.set_editor_property("display_name", unreal.Text(d["display_name"]))
        da.set_editor_property("description", unreal.Text(d["description"]))
        da.set_editor_property("level", level)
        da.set_editor_property("est_minutes", d["est_minutes"])
        da.set_editor_property("step_count", d["step_count"])
        da.set_editor_property("art", d["art"])
        da.set_editor_property("locked", d["locked"])
        da.set_editor_property("sort_order", d["sort_order"])
        eal.save_loaded_asset(da)
        note("updated" if had else "created", d["name"])


# ---------------------------------------------------------------------------------------------------------------------
# Hub map

def make_hub_panel():
    if not exists(HUB_MAP):
        note("todo", f"{HUB_MAP} not found (run medxr_bootstrap first)")
        return

    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.load_level(HUB_MAP):
        unreal.log_error(f"[MedXR UI assets] could not load {HUB_MAP}")
        return

    level_actors = actors.get_all_level_actors()

    portal_class = getattr(unreal, "MedXRStationPortal", None)
    portals = [a for a in level_actors if portal_class and isinstance(a, portal_class)]
    for portal in portals:
        actors.destroy_actor(portal)
    if portals:
        note("updated", f"Hub: removed {len(portals)} station portal(s)")
    else:
        note("skipped", "Hub: no station portals left")

    start = next((a for a in level_actors if isinstance(a, unreal.PlayerStart)), None)
    origin = start.get_actor_location() if start else unreal.Vector(0, 0, 0)
    yaw = start.get_actor_rotation().yaw if start else 0.0
    if start is None:
        warn("Hub: no PlayerStart, placing the panel relative to the world origin")
    forward = unreal.Rotator(0, 0, yaw).get_forward_vector()  # Rotator(roll, pitch, yaw)
    location = origin + forward * HUB_PANEL_DISTANCE_CM + unreal.Vector(0, 0, HUB_PANEL_HEIGHT_CM)
    rotation = unreal.Rotator(0, 0, yaw + 180.0)  # the widget's front (+X) faces back at the player

    panel = next((a for a in level_actors
                  if isinstance(a, unreal.MedXRWorldPanel) and a.get_actor_label() == HUB_PANEL_LABEL), None)
    had = panel is not None
    if panel is None:
        panel = actors.spawn_actor_from_class(unreal.MedXRWorldPanel, location, rotation)
        panel.set_actor_label(HUB_PANEL_LABEL)
    else:
        panel.set_actor_location_and_rotation(location, rotation, False, False)

    panel.set_editor_property("curved", True)
    panel.set_editor_property("curve_arc_angle", HUB_PANEL_ARC_DEG)
    panel.set_editor_property("place_in_front_of_player", False)  # fixed in the room; the player starts facing it
    panel.set_editor_property("face_player", False)

    widget_class = next((c for c in (try_load_class(p) for p in HUB_WIDGET_CANDIDATES) if c), None)
    if widget_class:
        panel.set_editor_property("widget_class", widget_class)
        log(f"Hub panel widget: {widget_class.get_path_name()}")
    else:
        note("todo", f"Hub panel WidgetClass unset: none of {HUB_WIDGET_CANDIDATES} exists yet. Re-run after step 5.")

    viewmodel_class = try_load_class(HUB_VIEWMODEL_CLASS)
    if viewmodel_class:
        panel.set_editor_property("view_model_class", viewmodel_class)
    else:
        note("todo", f"Hub panel ViewModelClass unset: {HUB_VIEWMODEL_CLASS} not found")

    # set_editor_property already notifies PostEditChangeProperty, which reruns OnConstruction (widget class, curve).
    les.save_current_level()
    note("updated" if had else "created", f"Hub: {HUB_PANEL_LABEL} at {location}")


# ---------------------------------------------------------------------------------------------------------------------

def run(reimport_fonts=False):
    for key in summary:
        summary[key].clear()

    make_fonts(reimport_fonts)  # engine classes only: works on old binaries too

    missing = [n for n in ("MedXRWorldPanel", "MedXRModuleDef", "MedXRModuleArt") if not hasattr(unreal, n)]
    if missing:
        unreal.log_error(f"[MedXR UI assets] {missing} not found: build MedXRSuiteEditor and restart the editor first.")
        return summary

    make_modules()
    make_hub_panel()

    log("summary:")
    for kind in ("created", "updated", "skipped", "todo"):
        for item in summary[kind]:
            log(f"  {kind:8} {item}")
    return summary


if __name__ == "__main__":
    run()
