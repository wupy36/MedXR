# Architecture

Everything lives in plugins; the game module is a thin shell. Dependencies run one way:
game → stations → MedXRUI → MedXRCore → engine. Core depends on nothing project-specific, the UI depends only on
Core, and no lower layer ever includes a higher one. The UI never knows a station; stations feed it through
viewmodels and interfaces such as `IMedXRWaveformSource`. Simulation code is plain C++ with no rendering, so it is
unit-tested.

```text
                    +----------------------------------+
                    |  Source/MedXRSuite (game)        |  game mode: fade-in, wrist Menu -> pause, desktop mouse
                    +----------------+-----------------+
                                     |
          +--------------------------+--------------------------+
          v                          v                          v
+-------------------+   +------------------------+   +------------------+
|  MedXRAnatomy     |   |  MedXRVentilator       |   |  MedXREditor     |  (Editor only)
|  assembly DA,     |   |  FLungModel (pure),    |   |  importer menu,  |
|  part/assembly/   |   |  controller, pending   |   |  bootstrap,      |
|  clip-plane actors|   |  settings, alarms,     |   |  Python glue     |
|  guide panel      |   |  scenarios, vent screen|   |                  |
+---------+---------+   +-----------+------------+   +--------+---------+
          |                         |                         |
          +------------+------------+                         |
                       v                                      |
            +----------------------+                          |
            |  MedXRUI             |  design-system tokens, CommonUI styles, MVVM viewmodels,
            |                      |  components, screens, world panels
            +----------+-----------+                          |
                       v                                      |
            +----------------------+ <------------------------+
            |  MedXRCore           |  IMedXRInputSource, interactor + widget pointer, interactables
            |                      |  (grab/snap/dial/poke), One Euro filter, snap math (pure), pawn,
            |                      |  session logger, training subsystem (modules, modes, progress, comfort)
            +----------+-----------+
                       v
        Engine generic XR API (OpenXR plugin), CommonUI, ModelViewViewModel. No vendor SDK in any MedXR module.
```

## UI layer (MedXRUI)

The design system in `Med XR Open Suite/` (tokens, component specs, `bundle.css` / `bundle.js`) is the source of
truth. Every size and colour in C++ comes from `Style/MedXRTokens.h`, which `tools/gen_tokens.py` generates from
`tokens.json`; no hex value is typed by hand.

```text
tokens.json --gen_tokens.py--> MedXRTokens.h --> MedXRStyle (Color, Font px*0.75, Rounded brushes)
                                              --> CommonUI styles: UMedXRTextStyle_* / UMedXRButtonStyle_* / UMedXRBorderStyle_*
Model (station controller, training subsystem)
   --(delegates / polling at 2-4 Hz)--> ViewModel (UMedXRViewModel, FieldNotify properties + commands)
   --(field notifications)--> View (UMedXRView / UMedXRScreen) --NativeRefresh--> CommonUI widgets
View --(button OnClicked)--> ViewModel command (Primary(), RequestStart(), Silence() ...) --> model
```

- **Viewmodels** (`ViewModels/`): `UMedXRViewModel : UMVVMViewModelBase`.
  - State is `FieldNotify` UPROPERTYs, set through `UE_MVVM_SET_PROPERTY_VALUE` (the `MEDXR_VM_FIELD` macro).
  - Actions are commands that broadcast native delegates for whoever owns the model. Viewmodels never reference widgets.
  - Generic viewmodels match the components: Step, Vital, Alarm, Snap, Guide and ModuleCard.
  - Screen viewmodels: Hub (loads the `MedXRModule` primary assets), Settings and Pause.
- **Views**: `UMedXRView : UCommonUserWidget` for components, `UMedXRScreen : UCommonActivatableWidget` for screens.
  - `SetViewModel` binds one delegate to every field and calls `Refresh()`, which runs `NativeRefresh()` and then the
    Blueprint *On Refresh* event. With a null viewmodel, the view must clear or hide its widgets.
  - The same instance goes to the Widget Blueprint's MVVM view (`SetViewModelByClass`), so a WBP subclass can add
    View Bindings.
  - `BuildDefaultTree()` builds the C++ default tree only when no tree was authored, so a WBP subclass can replace the
    layout.
  - `UCommonButtonBase` subclasses (`UMedXRButton`, the card face) build their tree *before* `Super::Initialize()`.
- **Primitives**:
  - `UMedXRText`: picks the text style class for its type style; Label is upper-case.
  - `UMedXRButton`: Primary, Secondary, Danger and Segment variants.
  - `UMedXRIcon`: vector icons and module art from the bundle's SVG paths, parsed by `MedXRVectorArt::ParsePath` and
    drawn by `SMedXRVectorArt`.
  - `UMedXRProgressBars`.
- **Components** (`Widgets/Components/`): StepCard, SnapStatus, VitalReadout, Waveform (with `IMedXRWaveformSource`),
  AlarmBanner, ModuleCard, SegmentedControl.
- **Screens** (`Widgets/Screens/`): Hub (MainMenu), Settings and Pause, inside a `UMedXRScreenHost`
  (`UCommonActivatableWidgetStack`). The hub gear pushes Settings.
- **World panels** (`World/`):
  - `UMedXRPanelComponent : UWidgetComponent`: scale 0.1 so 1 px = 1 mm, transparent, 30 Hz redraw, ticks while
    paused, blocks only `ECC_Visibility`.
  - `AMedXRWorldPanel`: widget class plus viewmodel class, with optional place-in-front, face-player and curved modes.
  - Hands point at panels through a `UWidgetInteractionComponent` driven by the interactor. A 3D interactable in reach
    wins over the ray.
- **Assets**: `Content/Python/medxr_ui_assets.py` creates the binary assets (fonts, module data assets, the hub panel)
  and is safe to re-run, so the UI source stays text-only.

## Data flow (ventilator)

```text
Dial / Button / Socket components --(OnValueChanged / OnPressed / OnSnapEvaluated)--> AVentilatorActor
AVentilatorActor --(SetPEEP, SetTidalVolume, SetCircuitConnected ...)--> UVentilatorController
UVentilatorController --(100 Hz fixed step on an accumulator)--> FLungModel::Step (pure C++)
FLungModel --> fixed ring of FVentSample (6 s) --> screen (reads, never writes; 30 Hz redraw)
              (SVentScreen today; being replaced by a vent-screen viewmodel that implements IMedXRWaveformSource
               and feeds the MedXRUI VitalReadout / AlarmBanner / Waveform components)
Dials --(Propose*)--> pending settings --(ConfirmPending)--> applied (Set* still applies at once for scenarios/tests)
FLungModel --> FVentAlarmTracker (per-breath peak Paw, exhaled Vt) --> EvaluateAlarms --> state machine
UVentilatorController --(state / alarm / setting / scenario events)--> UMedXRSessionLogger --> Saved/Sessions/*.json|csv
```

## Data flow (input → interaction)

```text
FMedXRControllerInputSource  ┐
FMedXRHandTrackingInputSource├─ Poll(hand) -> FMedXRHandState {Pose, PokeTip, Select, Grip, bTracked}
(future: HID / Pico / tracker)┘
        v  (per hand, per frame: hands if tracked, else controller)
UMedXRInteractorComponent  — the only ticking interaction piece
   hover: sphere overlap -> IMedXRInteractable (priority, then distance)
   select: max(Select, Grip) with hysteresis -> OnSelect / OnHeldUpdate / OnRelease
   poke:   tip overlap -> OnPokeUpdate (buttons on the same hand are ignored)
        v
Grabbable (one-hand, precision = scale 0.25 + One Euro, two-hand rotate/scale, snap on release)
Dial (twist about local axis, detents, ratchet) · PokeButton (depth + hysteresis + arm-from-front)
```

## Key classes

| Class | Kind | Responsibility |
| --- | --- | --- |
| `IMedXRInputSource` | C++ interface | Produces `FMedXRHandState` per hand; controller and hand-tracking sources implement it |
| `UMedXRInteractorComponent` | Scene component on each hand | Source selection, hover, select/release, poke, haptics |
| `IMedXRInteractable` | UInterface | Hover/select/held/release/poke hooks; no tick |
| `UMedXRGrabbableComponent` | Actor component | Follow, precision mode, two-hand scale, snap on release |
| `UMedXRSnapTargetComponent` | Scene component | Tolerance, assembly-local evaluation, commit |
| `UMedXRDialComponent` | Static mesh component | Axis-constrained knob, detents, value mapping |
| `UMedXRPokeButtonComponent` | Static mesh component | Fingertip press with hysteresis |
| `UMedXRSessionLogger` | Game instance subsystem | Typed events → JSON + CSV |
| `UAnatomyAssemblyDefinition` | Primary data asset | Parts, targets, tolerances, triangle budget, validator |
| `AAnatomyAssemblyActor` | Actor | Spawns targets/ghosts/parts, scoring |
| `FLungModel` | Plain struct | Single-compartment equation of motion |
| `FVentAlarmTracker` | Plain struct | Per-breath alarm evaluation |
| `UVentilatorController` | Actor component | Fixed step, state machine, alarms, scenarios, ring buffer |
| `UVentScenarioDefinition` | Primary data asset | Timed events and acceptable learner responses |
| `UMedXRTrainingSubsystem` | Game instance subsystem | Current module and mode, saved progress, comfort settings, faded level travel |
| `UMedXRModuleDef` | Primary data asset (`MedXRModule`) | A hub module: name, description, level, minutes, steps, art, locked |
| `UMedXRViewModel` | MVVM viewmodel base | FieldNotify view state and commands; never references widgets |
| `UMedXRView` / `UMedXRScreen` | CommonUI user / activatable widget | Bind one viewmodel, refresh on change, C++ default tree |
| `AMedXRWorldPanel` | Actor | A world-space panel: widget, viewmodel, placement |

## Rules

- Components talk through delegates and interfaces, never `Cast<>` to concrete station classes.
  (Stations may reference Core and UI types, e.g. `AMedXRPawn`, because they depend on them.)
- UI: viewmodels hold view state and commands; widgets only read viewmodels and call their commands. MedXRUI never
  includes a station header. Sizes and colours come from `MedXRTokens.h` / `MedXRStyle`, never literals.
- No Tick on interactables. Only the interactor ticks; dials and grabbables update while held.
  The clip-plane actor ticks only while held.
- Every tunable lives in a DataAsset or a `UDeveloperSettings` (`UMedXRSettings`, `UMedXRUISettings`, `UMedXRVentSettings`,
  `UMedXRAnatomySettings`), not a Blueprint default.
- `FLungModel`, `FVentAlarmTracker`, `MedXRSnapMath` and the One Euro filters include only `CoreMinimal.h`.
