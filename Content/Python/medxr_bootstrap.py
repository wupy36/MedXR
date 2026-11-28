"""
MedXR project bootstrap (UE editor Python). Creates every binary asset the C++ expects, so the repo stays text.

Usage (editor):  Tools > MedXR > Bootstrap Project Assets
Usage (python):  import medxr_bootstrap; medxr_bootstrap.run()
Headless:        UnrealEditor-Cmd.exe MedXRSuite.uproject -run=pythonscript -script="medxr_bootstrap.py"

Creates (skipping anything that already exists, so it is safe to re-run):
  /Game/MedXR/Input      IA_SelectLeft/Right, IA_GripLeft/Right, IMC_MedXRHands
  /Game/MedXR/Materials  MPC_ClipPlane, M_Ghost (unlit translucent fresnel), M_AnatomyPart (masked, clip plane)
  /Game/MedXR/Data       DA_DemoBlocks (placeholder anatomy from engine shapes), DA_ComplianceDrop (vent scenario)
  /Game/MedXR/Maps       Hub, Anatomy, Ventilator
"""
import unreal

ROOT = "/Game/MedXR"
INPUT = f"{ROOT}/Input"
MATS = f"{ROOT}/Materials"
DATA_ANAT = f"{ROOT}/Data/Anatomy"
DATA_SCEN = f"{ROOT}/Data/Scenarios"
MAPS = f"{ROOT}/Maps"

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log(f"[MedXR bootstrap] {msg}")


def exists(path):
    return eal.does_asset_exist(path)


def create_data_asset(name, folder, cls):
    path = f"{folder}/{name}"
    if exists(path):
        return unreal.load_asset(path), False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return tools.create_asset(name, folder, cls, factory), True


# ---------------------------------------------------------------------------------------------------------------------
# Input

INPUT_KEYS = {
    "IA_SelectLeft":  ["OculusTouch_Left_Trigger_Axis", "ValveIndex_Left_Trigger_Axis",
                      "OculusTouch_Left_Trigger_Click", "MixedReality_Left_Trigger_Axis", "Vive_Left_Trigger_Axis"],
    "IA_SelectRight": ["OculusTouch_Right_Trigger_Axis", "ValveIndex_Right_Trigger_Axis",
                      "OculusTouch_Right_Trigger_Click", "MixedReality_Right_Trigger_Axis", "Vive_Right_Trigger_Axis"],
    "IA_GripLeft":    ["OculusTouch_Left_Grip_Axis", "ValveIndex_Left_Grip_Axis"],
    "IA_GripRight":   ["OculusTouch_Right_Grip_Axis", "ValveIndex_Right_Grip_Axis"],
    "IA_Menu":        ["OculusTouch_Left_X_Click", "OculusTouch_Left_Y_Click"],
}

# Actions that are not AXIS1D. Mapping X/Y also makes OpenXR expose those buttons.
INPUT_VALUE_TYPES = {"IA_Menu": unreal.InputActionValueType.BOOLEAN}
# Actions that must still fire while the game is paused (X/Y closes the pause menu).
INPUT_WHEN_PAUSED = {"IA_Menu"}


def make_input():
    actions = {}
    for name in INPUT_KEYS:
        ia, created = create_data_asset(name, INPUT, unreal.InputAction)
        if created:
            ia.set_editor_property("value_type", INPUT_VALUE_TYPES.get(name, unreal.InputActionValueType.AXIS1D))
            if name in INPUT_WHEN_PAUSED:
                ia.set_editor_property("trigger_when_paused", True)
            ia.set_editor_property("action_description", unreal.Text(name[3:].replace("Left", " Left").replace("Right", " Right")))  # "IA_GripLeft" -> "Grip Left"; OpenXR warns on empty/duplicate descriptions
            eal.save_loaded_asset(ia)
            log(f"created {name}")
        actions[name] = ia

    imc, created = create_data_asset("IMC_MedXRHands", INPUT, unreal.InputMappingContext)
    if created:
        imc.set_editor_property("context_description", unreal.Text("MedXR hands"))
    # Map only the (action, key) pairs that are missing, so re-runs add new keys without duplicating old ones.
    # UE 5.8: mappings live under default_key_mappings; the legacy "mappings" list is always empty.
    existing = {(m.get_editor_property("action").get_name(), m.get_editor_property("key").export_text())
                for m in imc.get_editor_property("default_key_mappings").get_editor_property("mappings")
                if m.get_editor_property("action")}
    added = 0
    for name, keys in INPUT_KEYS.items():
        for k in keys:
            if (name, k) in existing:
                continue
            key = unreal.Key()
            key.import_text(k)  # FKey's name is not exposed as a property; text import sets it
            if not unreal.InputLibrary.key_is_valid(key):
                log(f"skipped invalid key {k}")
                continue
            imc.map_key(actions[name], key)
            added += 1
    if created or added:
        eal.save_loaded_asset(imc)
        log(f"IMC_MedXRHands: {added} mapping(s) added")


# ---------------------------------------------------------------------------------------------------------------------
# Materials

def new_material(name):
    path = f"{MATS}/{name}"
    if exists(path):
        return None
    return tools.create_asset(name, MATS, unreal.Material, unreal.MaterialFactoryNew())


def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def make_mpc():
    path = f"{MATS}/MPC_ClipPlane"
    if exists(path):
        return unreal.load_asset(path)
    mpc = tools.create_asset("MPC_ClipPlane", MATS, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    params = []
    for pname in ("PlanePoint", "PlaneNormal"):
        p = unreal.CollectionVectorParameter()
        p.set_editor_property("parameter_name", pname)
        p.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))  # zero normal = no clipping
        params.append(p)
    mpc.set_editor_property("vector_parameters", params)
    eal.save_loaded_asset(mpc)
    log("created MPC_ClipPlane")
    return mpc


def make_ghost_material():
    mat = new_material("M_Ghost")
    if mat is None:
        return
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", False)

    fres = expr(mat, unreal.MaterialExpressionFresnel, -600, 0)
    fres.set_editor_property("exponent", 2.5)
    color = expr(mat, unreal.MaterialExpressionConstant3Vector, -600, -200)
    color.set_editor_property("constant", unreal.LinearColor(0.25, 0.8, 1.0, 1.0))
    emis = expr(mat, unreal.MaterialExpressionMultiply, -300, -150)
    mel.connect_material_expressions(color, "", emis, "A")
    mel.connect_material_expressions(fres, "", emis, "B")
    mel.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    op_mul = expr(mat, unreal.MaterialExpressionMultiply, -300, 100)
    op_mul.set_editor_property("const_b", 0.6)
    mel.connect_material_expressions(fres, "", op_mul, "A")
    op_add = expr(mat, unreal.MaterialExpressionAdd, -150, 100)
    op_add.set_editor_property("const_b", 0.12)
    mel.connect_material_expressions(op_mul, "", op_add, "A")
    mel.connect_material_property(op_add, "", unreal.MaterialProperty.MP_OPACITY)

    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log("created M_Ghost")


def make_part_material(mpc):
    mat = new_material("M_AnatomyPart")
    if mat is None:
        return
    # Masked costs more on tile GPUs: this material is for anatomy parts only, never the room.
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)  # see the inside of a cut part

    base = expr(mat, unreal.MaterialExpressionConstant3Vector, -400, -300)
    base.set_editor_property("constant", unreal.LinearColor(0.86, 0.8, 0.68, 1.0))
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(mat, unreal.MaterialExpressionConstant, -400, -150)
    rough.set_editor_property("r", 0.65)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # mask = saturate(dot(WorldPos - P, N) * 1000 + 0.5); N = 0 -> 0.5 -> visible (clip value 0.333)
    wpos = expr(mat, unreal.MaterialExpressionWorldPosition, -1100, 100)

    def collection_rgb(pname, y):
        cp = expr(mat, unreal.MaterialExpressionCollectionParameter, -1100, y)
        cp.set_editor_property("collection", mpc)
        cp.set_editor_property("parameter_name", pname)
        mask = expr(mat, unreal.MaterialExpressionComponentMask, -900, y)
        mask.set_editor_property("r", True)
        mask.set_editor_property("g", True)
        mask.set_editor_property("b", True)
        mask.set_editor_property("a", False)
        mel.connect_material_expressions(cp, "", mask, "")
        return mask

    p = collection_rgb("PlanePoint", 250)
    n = collection_rgb("PlaneNormal", 400)

    sub = expr(mat, unreal.MaterialExpressionSubtract, -700, 150)
    mel.connect_material_expressions(wpos, "", sub, "A")
    mel.connect_material_expressions(p, "", sub, "B")
    dot = expr(mat, unreal.MaterialExpressionDotProduct, -550, 250)
    mel.connect_material_expressions(sub, "", dot, "A")
    mel.connect_material_expressions(n, "", dot, "B")
    mul = expr(mat, unreal.MaterialExpressionMultiply, -400, 250)
    mul.set_editor_property("const_b", 1000.0)
    mel.connect_material_expressions(dot, "", mul, "A")
    add = expr(mat, unreal.MaterialExpressionAdd, -250, 250)
    add.set_editor_property("const_b", 0.5)
    mel.connect_material_expressions(mul, "", add, "A")
    sat = expr(mat, unreal.MaterialExpressionSaturate, -100, 250)
    mel.connect_material_expressions(add, "", sat, "")
    mel.connect_material_property(sat, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log("created M_AnatomyPart")


# ---------------------------------------------------------------------------------------------------------------------
# Data

def make_demo_assembly():
    """Placeholder 'spine' of engine shapes so the station runs before real segmented data is imported."""
    da, created = create_data_asset("DA_DemoBlocks", DATA_ANAT, unreal.AnatomyAssemblyDefinition)
    if not created:
        return da
    cyl = unreal.load_asset("/Engine/BasicShapes/Cylinder")
    cone = unreal.load_asset("/Engine/BasicShapes/Cone")
    parts = []
    for i in range(5):
        d = unreal.AnatomyPartDef()
        d.set_editor_property("mesh", cyl)
        d.set_editor_property("label", unreal.Text(f"Block L{5 - i}"))
        d.set_editor_property("target_relative", unreal.Transform(
            location=unreal.Vector(0, 0, 8 + i * 4.2), rotation=unreal.Rotator(0, 0, 0), scale=unreal.Vector(0.07, 0.07, 0.035)))
        parts.append(d)
    s = unreal.AnatomyPartDef()
    s.set_editor_property("mesh", cone)
    s.set_editor_property("label", unreal.Text("Block S (sacrum)"))
    s.set_editor_property("target_relative", unreal.Transform(
        location=unreal.Vector(0, 0, 3), rotation=unreal.Rotator(180, 0, 0), scale=unreal.Vector(0.09, 0.09, 0.06)))
    parts.append(s)
    da.set_editor_property("display_name", unreal.Text("Demo blocks (placeholder)"))
    da.set_editor_property("attribution", unreal.Text("Engine basic shapes. Replace with an open dataset via the importer."))
    da.set_editor_property("parts", parts)
    eal.save_loaded_asset(da)
    log("created DA_DemoBlocks")
    return da


def make_scenario():
    da, created = create_data_asset("DA_ComplianceDrop", DATA_SCEN, unreal.VentScenarioDefinition)
    if not created:
        return da
    da.set_editor_property("title", unreal.Text("Compliance drop, then circuit disconnect"))
    da.set_editor_property("briefing", unreal.Text(
        "Adult patient, volume control. At 20 s compliance falls sharply. Respond to the alarm. "
        "Later the circuit disconnects; find and fix it."))

    e1 = unreal.VentScenarioEvent()
    e1.set_editor_property("time_seconds", 20.0)
    e1.set_editor_property("type", unreal.VentScenarioEventType.SET_COMPLIANCE)
    e1.set_editor_property("value", 12.0)
    e1.set_editor_property("description", unreal.Text("Compliance 50 -> 12 mL/cmH2O"))
    e1.set_editor_property("acceptable_responses", [
        unreal.VentLearnerAction.DECREASE_TIDAL_VOLUME,
        unreal.VentLearnerAction.INCREASE_INSP_PRESSURE,
        unreal.VentLearnerAction.SWITCH_MODE])
    e1.set_editor_property("response_window_seconds", 45.0)

    e2 = unreal.VentScenarioEvent()
    e2.set_editor_property("time_seconds", 90.0)
    e2.set_editor_property("type", unreal.VentScenarioEventType.DISCONNECT_CIRCUIT)
    e2.set_editor_property("value", 0.0)
    e2.set_editor_property("description", unreal.Text("Breathing circuit disconnects"))
    e2.set_editor_property("acceptable_responses", [unreal.VentLearnerAction.RECONNECT_CIRCUIT])
    e2.set_editor_property("response_window_seconds", 20.0)

    da.set_editor_property("events", [e1, e2])
    eal.save_loaded_asset(da)
    log("created DA_ComplianceDrop")
    return da


# ---------------------------------------------------------------------------------------------------------------------
# Maps

def _spawn(cls, loc, yaw=0.0):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    return actors.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))


def _room():
    floor = _spawn(unreal.StaticMeshActor, (0, 0, -1))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.set_actor_scale3d(unreal.Vector(6, 6, 0.02))
    floor.set_actor_label("Floor")

    light = _spawn(unreal.DirectionalLight, (0, 0, 400))
    light.set_actor_rotation(unreal.Rotator(0, -50, 30), False)
    lc = light.get_component_by_class(unreal.DirectionalLightComponent)
    lc.set_editor_property("cast_shadows", False)  # Quest budget: no dynamic shadows
    lc.set_editor_property("intensity", 4.0)

    sky = _spawn(unreal.SkyLight, (0, 0, 300))
    sky.get_component_by_class(unreal.SkyLightComponent).set_editor_property("cast_shadows", False)

    _spawn(unreal.PlayerStart, (0, 0, 2))


def _new_map(name, populate):
    path = f"{MAPS}/{name}"
    if exists(path):
        log(f"map {name} exists, skipping")
        return
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    les.new_level(path)
    _room()
    populate()
    les.save_current_level()
    log(f"created map {name}")


def make_maps(demo_assembly, scenario):
    def anatomy():
        asm = _spawn(unreal.AnatomyAssemblyActor, (55, 0, 95), 180)
        asm.set_editor_property("definition", demo_assembly)
        _spawn(unreal.AnatomyClipPlaneActor, (45, -35, 100))
        pedestal = _spawn(unreal.StaticMeshActor, (55, 0, 45))
        pedestal.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        pedestal.set_actor_scale3d(unreal.Vector(0.5, 1.2, 0.9))

    def ventilator():
        vent = _spawn(unreal.VentilatorActor, (60, 0, 75), 180)
        vent.set_editor_property("scenario", scenario)
        cart = _spawn(unreal.StaticMeshActor, (60, 0, 37))
        cart.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        cart.set_actor_scale3d(unreal.Vector(0.5, 0.6, 0.75))

    _new_map("Anatomy", anatomy)
    _new_map("Ventilator", ventilator)

    def hub():
        for y, label, level in ((-40, "Anatomy Assembly", "Anatomy"), (40, "Ventilator", "Ventilator")):
            portal = _spawn(unreal.MedXRStationPortal, (80, y, 0), 180)
            portal.set_editor_property("display_name", unreal.Text(label))
            portal.set_editor_property("station_level", unreal.load_asset(f"{MAPS}/{level}"))

    _new_map("Hub", hub)


def run():
    for folder in (INPUT, MATS, DATA_ANAT, DATA_SCEN, MAPS):
        eal.make_directory(folder)
    make_input()
    mpc = make_mpc()
    make_ghost_material()
    make_part_material(mpc)
    demo = make_demo_assembly()
    scenario = make_scenario()
    make_maps(demo, scenario)
    log("done. Restart the editor once so OpenXR picks up IMC_MedXRHands.")


if __name__ == "__main__":
    run()
