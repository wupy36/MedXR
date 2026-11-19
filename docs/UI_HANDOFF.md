# UI build: status and handoff

Status as of 2026-11-19. The task: "Using ViewModel and CommonUI, build all of the UI for the game from the
design system in `Med XR Open Suite/`", plus "make the CommonButtonStyle, CommonTextStyle, etc. from the design docs".
Several Claude sessions work in parallel, coordinated by one session, and each owns separate files. Nothing is committed.

**Verification state:** the game target (`MedXRSuite Win64 Development`) builds. Nothing has run in the editor yet,
and the automation tests are written but not run: the editor must be closed to build the editor target and run them.

## Open user decision

- **Anatomy miss rule.** A miss now counts only when a part is released *within the near radius*
  (3 × xr-snap-radius, 9 cm) but outside tolerance. Releasing a part far from any target is not a miss.
  The user should confirm this rule, or say if every failed release should count.

## Step status

| # | Step | State |
| --- | --- | --- |
| 1 | Viewmodels | Done |
| 2 | Widget bases (`UMedXRView`, `UMedXRScreen`) | Done |
| 3 | Primitives (vector art, icon, text, button, progress bars) | Done |
| 4 | Components | Done |
| 5 | Screens (host, hub, settings, pause) | In progress |
| 6 | World panels | Done |
| 7 | Ventilator | Controller done; vent screen UI in progress |
| 8 | Anatomy | Actor work done; guide panel UI in progress |
| 9 | Game module | Partial |
| 10 | Config | Done |
| 11 | Assets | Script written, not run |
| 12 | Tests and docs | Tests written, not run; ARCHITECTURE and README updated |

## Done

**Design system inputs** (read fully): `Med XR Open Suite/README.md`, `tokens.json`, `components/*/README.md`,
`components/bundle.js` (exact icon SVG paths, layouts, states), `components/bundle.css` (sizes and colours per component).

**Tokens and fonts**
- `tools/gen_tokens.py` generates `Plugins/MedXRUI/Source/MedXRUI/Public/Style/MedXRTokens.h` from `tokens.json`.
  Run it with `F:\Engines\UE_5.8\Engine\Binaries\ThirdParty\Python3\Win64\python.exe -I tools/gen_tokens.py`.
  There is no system Python on this machine.
- `Art/Fonts/` holds Atkinson Hyperlegible (Regular and Bold) and IBM Plex Mono (Regular and SemiBold), with their OFL
  licences. They are imported by `medxr_ui_assets.py` (step 11); until it runs, text falls back to the engine font.

**Core (`Plugins/MedXRCore`)**
- Training:
  - `MedXRTrainingTypes.h`: modes, module art, comfort settings, module progress.
  - `UMedXRModuleDef`: primary asset, type `MedXRModule`.
  - `UMedXRTrainingSubsystem`: current module and mode, Resume, progress saved to the `MedXRProgress` slot, comfort
    settings, and faded travel (`StartModule`, `RestartCurrentModule`, `ReturnToHub`, `FadeIn`).
- Settings: UI haptics, pointer distance, pitch and thickness, seated offset, fade time and colour, `HubLevel`.
- Interactor: widget pointer ray; a 3D interactable in reach wins over the ray; hover and press haptics scaled by
  comfort; ticks while paused (only the UI pointer works then).
- Pawn: a `UWidgetInteractionComponent` and a ray per hand. The wrist **Menu** button broadcasts `OnMenuRequested`.
  Also `ApplyComfort` (seated offset, menu on the off hand) and guides on/off.

**MedXRUI plugin** (enabled in `.uproject`, along with `ModelViewViewModel`)
- Style:
  - `MedXRStyle`: colours, fonts at px × 0.75, rounded brushes, `UMedXRUISettings`.
  - **CommonUI styles** (the user's explicit request):
    - `UCommonTextStyle`: Display, Title, Heading, Body, BodyMuted, Label, LabelOnAccent, LabelMuted, Caption,
      CaptionStrong, Vital, VitalSmall.
    - `UCommonButtonStyle`: Primary, Secondary, Danger, Segment, CardFace.
    - `UCommonBorderStyle`: Panel, PanelPlain, Raised, Well, ArtWell, Chip.
- Step 1, viewmodels (`ViewModels/`): base `UMedXRViewModel` with the `MEDXR_VM_FIELD` accessor macro.
  - Component viewmodels: Step, Vital, Alarm, Snap, Guide.
  - Screen viewmodels:
    - ModuleCard: includes `bCompleted`.
    - Hub: loads `MedXRModule` assets; a module launches only from Start on the selected card.
    - Settings: writes through to the training subsystem.
    - Pause: `bInHub` is set from the current module or map.
- Step 2, widget bases: `UMedXRView`, `UMedXRScreen` and the shared binding in `Private/Widgets/MedXRViewModelBinding.h`.
  See the header comments for the viewmodel and tree contract.
- Step 3, primitives:
  - `MedXRVectorArt`: SVG path parser, icons, bone shapes, module art, demo breath.
  - `SMedXRVectorArt`: vector painter.
  - Widgets:
    - `UMedXRIcon`
    - `UMedXRText`: caps and typeface overrides.
    - `UMedXRButton`: Primary, Secondary, Danger, Segment.
    - `UMedXRProgressBars`
- Step 4, components (`Widgets/Components/`): StepCard, SnapStatus, VitalReadout, Waveform, AlarmBanner, ModuleCard,
  SegmentedControl.
  - The Waveform's data interface `IMedXRWaveformSource` lives in MedXRUI, and stations implement it.
  - SegmentedControl has a dynamic and a native selection delegate, plus `SelectOptionFromUser`.
- Step 6, world panels (`World/`):
  - `UMedXRPanelComponent`: 1 px = 1 mm, transparent, 30 Hz redraw, ticks while paused, blocks only Visibility.
  - `AMedXRWorldPanel`: widget and viewmodel; place in front of the player, face the player, curved.
- Step 10, config:
  - `DefaultEngine.ini`: `CommonGameViewportClient`.
  - `DefaultGame.ini`: `MedXRModule` asset type scanned in `/Game/MedXR/Modules`; `/Game/MedXR/UI` and
    `/Game/MedXR/Modules` always cooked.
  - `DefaultEditor.ini`: CommonUI template text, button and border styles set to the MedXR ones.
- Step 12 tests (`Private/Tests/`):
  - `MedXRVectorArtTests.cpp`: path parser.
  - `MedXRHubViewModelTests.cpp`: sorting, selection, Start gating.
  - `MedXRComponentTests.cpp`:
    - null viewmodel collapses each component
    - StepCard buttons and `bPrimaryEnabled`
    - AlarmBanner Silence and "Silenced"
    - SegmentedControl broadcast rules
    - Waveform demo data and source checks
  - Component tests create widgets owned by a transient widget tree, with no world. If that fails at run time, move
    them to a world-backed test.

**Stations and game module** (other sessions' work, so check their files before changing them)
- Ventilator controller:
  - Pending settings: `Propose*`, `ConfirmPending`, `CancelPending`, `OnPendingChanged`.
  - Alarm silence: `SilenceAlarms`.
- Anatomy actor:
  - Part grabbed, released, placed and missed delegates.
  - Getters for count, label, distance, misses and elapsed time.
  - The miss rule is listed under *Open user decision*.
- Anatomy now depends on MedXRUI.
- Game module: fade-in on StartPlay; the wrist Menu toggles pause; desktop mouse cursor. MedXRUI, UMG and CommonUI are
  in its build rules.
- Step 11 script: `Content/Python/medxr_ui_assets.py` is written. It imports the fonts into `F_MedXRSans` and
  `F_MedXRMono`, creates `DA_Module_Anatomy`, `DA_Module_Ventilator` and `DA_Module_ComingSoon` (locked), and in the
  Hub map removes the portals and places a curved `HubPanel` world panel.

## Remaining plan

1. **Step 5, screens:** finish the host, hub, settings and pause screens (`Widgets/Screens/`). Built so far: the host
   (`UMedXRHubHost`, `UMedXRPauseHost`) and the hub screen with the settings push.
2. **Step 7, ventilator UI:**
   - Vent-screen viewmodel implementing `IMedXRWaveformSource`. It feeds:
     - vitals: Ppeak, PEEP, VT with setpoint, RR, MV, Pinsp
     - the alarm banner with Silence
     - Cancel/Confirm for pending settings
   - Alarm mapping:
     - high: Disconnect and HighPressure
     - medium: LowVt and LowPressure
     - low advisory: standby
     - Confirmed shows for about 2 s.
   - Replace `SVentScreen` with a 1040 px world panel behind the device. The ventilator module must then depend on
     MedXRUI (it doesn't yet).
   - Six-step guide viewmodel:
     - Learn shows the full card.
     - Practice puts the body behind Hint.
     - Assess shows results at the end.
     - Progress is saved on each step.
3. **Step 8, anatomy UI:**
   - Guide panel to the side, with StepCard and SnapStatus. Snap states: near within 9 cm; wrong for 1.5 s after a miss.
   - Remove the `StatusText` text render.
   - Resume pre-places saved parts.
   - Modes: Learn shows ghosts; Practice has a Hint that shows ghosts for 4 s; Assess has no ghosts and shows results.
4. **Step 9, game module:**
   - Wire the pause world panel (`UMedXRPauseHost` plus `UMedXRPauseViewModel` commands) to the pause toggle.
   - Delete `MedXRStationPortal` once the hub panel replaces the portals.
5. **Step 11:** close the editor, build `MedXRSuiteEditor`, reopen it, then run `medxr_ui_assets.run()` and check the
   Hub map. Running it through MCP also works.
6. **Step 12:**
   - Run all `MedXR.*` tests with `tools\run_tests.bat`, with the editor closed.
   - Add vent-screen viewmodel tests (pending, confirm, alarm states) once that viewmodel exists.
   - Check every panel in the editor against `bundle.css` at 1 px = 1 mm.

## How-to notes for the next session

- **Compile without closing the editor:** build the **game** target, `Build.bat MedXRSuite Win64 Development -Project=...`.
  Pass `-WaitMutex` when other sessions may build at the same time. Building the editor target needs the editor closed,
  and a new plugin needs an editor restart anyway.
- **Engine source:** the launcher install ships headers only, without engine `.cpp` files. Check signatures in the
  headers under `F:\Engines\UE_5.8`.
- **Shell:** in the Bash tool, a heredoc that contains backticks or many quotes can fail to parse. For multi-line edit
  scripts, write the script to the scratchpad and run it with the engine's Python (`-I`).
- **Unreal MCP:** the open editor serves MCP at `http://127.0.0.1:8000/mcp`. Its tools are `list_toolsets`,
  `describe_toolset` and `call_tool`.
  - `UMGToolSet` can build Widget Blueprints but cannot author MVVM bindings, which is why the bindings live in C++.
  - If the `unreal-mcp` tools aren't available in a session, register the server with
    `claude mcp add --transport http unreal http://127.0.0.1:8000/mcp`.
