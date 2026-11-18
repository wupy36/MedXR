# Architecture

Everything lives in plugins; the game module is a thin shell. Dependencies run one way: stations depend on Core, and
Core depends on nothing project-specific. Simulation code is plain C++ with no rendering, so it is unit-tested.

```text
                    +---------------------------+
                    |  Source/MedXRSuite (game) |  hub level, game mode, station portals only
                    +-------------+-------------+
                                  |
          +-----------------------+------------------------+
          v                       v                        v
+-------------------+   +-----------------------+   +------------------+
|  MedXRAnatomy     |   |  MedXRVentilator      |   |  MedXREditor     |  (Editor only)
|  assembly DA,     |   |  FLungModel (pure),   |   |  importer menu,  |
|  part/assembly/   |   |  controller, alarms,  |   |  bootstrap,      |
|  clip-plane actors|   |  scenarios, SVentScreen| |  Python glue     |
+---------+---------+   +-----------+-----------+   +--------+---------+
          |                         |                        |
          +------------+------------+------------------------+
                       v
            +----------------------+
            |  MedXRCore           |  IMedXRInputSource, interactor, interactables (grab/snap/dial/poke),
            |                      |  One Euro filter, snap math (pure), pawn, session logger
            +----------+-----------+
                       v
        Engine generic XR API (OpenXR plugin) — no vendor SDK in any MedXR module
```

## Data flow (ventilator)

```text
Dial / Button / Socket components --(OnValueChanged / OnPressed / OnSnapEvaluated)--> AVentilatorActor
AVentilatorActor --(SetPEEP, SetTidalVolume, SetCircuitConnected ...)--> UVentilatorController
UVentilatorController --(100 Hz fixed step on an accumulator)--> FLungModel::Step (pure C++)
FLungModel --> fixed ring of FVentSample (6 s) --> SVentScreen::OnPaint (reads, never writes; 30 Hz redraw)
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

## Rules

- Components talk through delegates and interfaces, never `Cast<>` to concrete station classes.
  (Stations may reference Core types, e.g. `AMedXRPawn`, because they depend on Core.)
- No Tick on interactables. Only the interactor ticks; dials and grabbables update while held.
  The clip-plane actor ticks only while held.
- Every tunable lives in a DataAsset or a `UDeveloperSettings` (`UMedXRSettings`, `UMedXRVentSettings`,
  `UMedXRAnatomySettings`), not a Blueprint default.
- `FLungModel`, `FVentAlarmTracker`, `MedXRSnapMath` and the One Euro filters include only `CoreMinimal.h`.
