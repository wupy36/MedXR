# MedXR Training Suite

**One UE5 OpenXR app for Quest 3 (also PCVR) with a hub and two training stations — anatomy assembly and a
live-model ventilator — sharing one vendor-agnostic C++ interaction and data layer.**

> GIF + demo video link go here (≤ 3 min).

> **Disclaimer:** this is a training-simulation prototype, not a medical device. The lung model is a simplified
> single-compartment model and must not be used for clinical decisions.

## Features

| Area | Tier 0 (must ship) | Tier 1 | Tier 2 |
| --- | --- | --- | --- |
| Platform | ☐ Quest 3 APK via OpenXR, 72 Hz | ☐ 90 Hz; ☐ PCVR build | ☐ Pico build |
| Input | ☑ Controllers behind `IMedXRInputSource` | ☑ Hand-tracking source (pinch) *(code in, needs device tuning)* | ☐ HID source |
| Interaction | ☑ Grab, release, socket snap, haptics, poke UI | ☑ Two-hand rotate/scale; ☑ One Euro precision mode | ☐ Ray grab |
| Anatomy | ☑ Data-driven assembly, mm/deg tolerance, ghosts, clip plane | ☐ Metadata panel; ☑ placement-error scoring | ☐ Runtime JSON set |
| Ventilator | ☑ Lung model (VC + PC), live waveforms, 3 dials, circuit connect, alarms | ☑ Compliance-drop scenario | ☑ Lung params from DataAsset |
| Data | ☑ DataAssets for assemblies and scenarios | ☑ Python importer from manifest | ☐ Runtime JSON |
| Telemetry | ☑ Session JSON | ☑ CSV export; ☐ results panel | ☐ Upload endpoint |
| UI | ☑ Design-system CommonUI styles, MVVM viewmodels, components, hub / settings / pause screens, world panels, ray pointer *(not yet run in editor)* | ☐ Vent screen and anatomy guide on the new components *(in progress)* | ☐ Results panel |
| Docs | ☑ README, architecture; ☐ video | ☑ ADRs; ☐ perf captures | ☐ CI |

☑ = implemented in code, ☐ = not started / needs device work. Nothing here has been verified on a headset yet.

## Architecture

See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

All systems live in plugins; the game module only holds the game mode. Dependencies run one way:
game → stations → `MedXRUI` → `MedXRCore`.
- `MedXRCore` owns input, interaction, snapping, haptics, telemetry and the training subsystem (modules, modes,
  progress, comfort). It depends on nothing project-specific.
- `MedXRUI` is the Med XR Open Suite design system: tokens, CommonUI styles, MVVM viewmodels, components, screens
  and world-space panels. It depends on Core only and never on a station.
- The station plugins depend on Core and the UI, and drive their panels through viewmodels. Simulation code (`FLungModel`,
`FVentAlarmTracker`, snap math, One Euro filters) is plain C++ with no UObject or rendering includes, so it is covered
by automation tests. Hardware sits behind `IMedXRInputSource`: adding a headset or a custom device is one class.

```
Plugins/
  MedXRCore/        (Runtime)  input abstraction, interaction + widget pointer, snap, haptics, telemetry, training subsystem
  MedXRUI/          (Runtime)  design-system tokens + CommonUI styles, MVVM viewmodels, components, screens, world panels
  MedXRAnatomy/     (Runtime)  assembly DataAsset + validator, part/assembly/clip-plane actors
  MedXRVentilator/  (Runtime)  lung model, controller + state machine, alarms, scenarios, Slate screen
  MedXREditor/      (Editor)   importer + bootstrap menu entries, Python glue
Source/MedXRSuite/  game mode (fade-in, wrist Menu pause, desktop mouse)
Content/Python/     medxr_bootstrap.py (creates binary assets), medxr_import.py (anatomy importer),
                    medxr_ui_assets.py (UI fonts, module data assets, hub panel)
Med XR Open Suite/  the UI design system (tokens, component specs, reference bundle), source of truth for MedXRUI
Art/Fonts/          Atkinson Hyperlegible + IBM Plex Mono (OFL), imported by medxr_ui_assets.py
tools/              Blender prep script, deploy / test / telemetry-pull scripts, gen_tokens.py (tokens.json -> MedXRTokens.h)
docs/               ARCHITECTURE, PERFORMANCE, ADRs
```

## Build and deploy

**Engine:** Unreal Engine 5.8 (`EngineAssociation: "5.8"`). Install the Android SDK / NDK / JDK versions listed in
*that engine version's* release notes (Project Settings > Platforms > Android SDK) — mismatches are the #1 day-1 risk.

1. Right-click `MedXRSuite.uproject` > *Generate Visual Studio project files*, build `MedXRSuiteEditor | Win64`.
2. Open the project. Run **Tools > MedXR > Bootstrap Project Assets** once. It creates the input assets, materials,
   clip-plane parameter collection, a placeholder anatomy set, a ventilator scenario and the Hub / Anatomy /
   Ventilator maps. **Restart the editor** so OpenXR picks up the input mapping context.
   Then run `Content/Python/medxr_ui_assets.py` once (Output Log, Python: `import medxr_ui_assets; medxr_ui_assets.run()`).
   It imports the UI fonts, creates the hub's module data assets in `/Game/MedXR/Modules` and places the hub panel in
   the Hub map. It is safe to re-run. Until it has run, text uses the engine font and the hub shows no cards.
3. Commit the generated `Content/` (tracked by Git LFS, see `.gitattributes`).
4. Deploy to a Quest in developer mode (USB, `adb devices` shows it):
   ```
   tools\deploy_quest.bat "C:\Path\To\UE_5.8"
   ```
5. Tests (headless): `tools\run_tests.bat "C:\Path\To\UE_5.8"`, or Session Frontend > Automation > filter `MedXR`.

Controls: grip or trigger grabs; grip + trigger together = precision mode (0.25× motion, One Euro filtered); second
hand on the anatomy base = two-hand rotate/scale; poke buttons with the other hand's tip. Point at a panel
and pull the trigger to press it (or poke it); a 3D object in reach takes priority over the ray. On the hub, the first
press selects a module card and Start / Resume launches it. Left-wrist **Menu** pauses and opens Resume, Restart,
Show/Hide guides and Return to hub. Comfort settings (standing/seated, turning, main hand, haptics) are behind the hub's
gear and are saved.

## Performance

Budgets and captures: [`docs/PERFORMANCE.md`](docs/PERFORMANCE.md). Target 72 Hz locked on Quest 3 with ≥ 1.5 ms headroom.

## Patient-model data pipeline

```
segmented STLs ──► Blender headless (decimate, re-origin, record target) ──► manifest.json + .glb
               ──► UE Python importer ──► static meshes (3 LODs) + UAnatomyAssemblyDefinition ──► validator
```

```
blender -b -P tools/prep_parts.py -- D:\data\lumbar_stl D:\data\lumbar_prepared 20000 ^
        --name "Lumbar spine" --attribution "BodyParts3D, (c) DBCLS, CC BY-SA 2.1 JP"
```
Then in the editor: **Tools > MedXR > Import Anatomy Set...** and pick `D:\data\lumbar_prepared`
(or console: `MedXR.ImportAssembly D:\data\lumbar_prepared`). Assign the new DataAsset to the
`AnatomyAssemblyActor` in the Anatomy map. No code changes are needed.

Verify the Blender→UE axis flip once on a known left/right pair (e.g. left vs right ilium) before trusting a new dataset.

**Data and licences.** Use open datasets only (BodyParts3D, Z-Anatomy, TotalSegmentator on a public CT) and credit
them here. No Mayo- or patient-derived data is included or may be added without written approval.

| Dataset | Licence | Used for |
| --- | --- | --- |
| _(none yet — placeholder shapes)_ | | |

## Known limitations and next steps

- Not yet run on a headset; device tuning (One Euro parameters, pinch thresholds, poke depth) is still to do.
- Placeholder geometry (engine basic shapes) for the ventilator, hands and demo anatomy.
- Lung model: single compartment, linear C and R, no patient effort/triggering. Next: two-compartment, triggering,
  and alarm logic reviewed with a respiratory therapist.
- Two-hand manipulation ignores roll about the hand-to-hand axis.
- No in-headset results panel yet (session JSON/CSV only: `tools\pull_sessions.bat`).
- The new UI compiles but has not been run in the editor or on a headset yet. The UI tests are written but not run
  (they need the editor closed). The camera fade may not show on Quest with Mobile HDR off.
