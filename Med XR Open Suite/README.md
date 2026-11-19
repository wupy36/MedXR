# Med XR Open Suite

Hands-on clinical training in VR. Learners rebuild the body piece by piece and operate real-world equipment in a safe, repeatable space.

This is a starter design system: one headset (dark) theme, a hyperlegible type scale, spacing, radii and the spatial rules Unreal needs. It has no logo yet; the name is set in plain type until a mark exists.

## Modules

| Module | What the learner does | Key colours |
| --- | --- | --- |
| **Anatomy Assembly** | Grabs bones (and later organs) from a tray and places each one where it belongs. A ghost outline shows the target; the piece snaps when it is close enough. | `bone` for the grabbed piece, `signal-amber` near target, `brand-teal` placed, `signal-red` wrong slot |
| **Ventilator** | Sets mode, VT, RR, PEEP and FiO2 on a virtual ventilator, reads waveforms and responds to alarms. | `signal-cyan` flow, `signal-amber` medium alarm, `signal-red` high alarm, `brand-teal` confirmed setting |

## Principles

1. **Comfort first.** Dark panels, no pure black (`surface-000` is the floor) and no pure white (`ink` is the ceiling). Pure values smear or bloom in OLED/LCD headsets.
2. **Never colour alone.** Every state also gets a shape (outline weight, icon) plus a haptic or sound. Snap feedback: amber outline + light haptic pulse near target; teal fill + click + firm pulse on snap.
3. **Clinically honest.** Alarm colours follow the device convention learners will meet on the ward: red for high priority, yellow/amber for medium, cyan for low or advisory. Do not reuse `signal-red` for anything decorative.
4. **Readable at arm's length.** `body` (20px) is the floor for any instruction. Hit targets never go below `xr-target-min`.

## Colour

- Panels sit on `surface-100`; raised controls on `surface-200`; scene backdrop on `surface-000`.
- Text is `ink`; units and secondary text are `ink-muted`.
- Text on `brand-teal` or `signal-amber` fills uses `surface-000`.
- `brand-teal` and `signal-cyan` differ in lightness, so they can share a panel (setting confirmed vs. live data).

## Type

- **Atkinson Hyperlegible** (Google Fonts) for all UI text: designed for low-vision legibility, which also holds up through headset lenses. Import the TTFs into Unreal as a Font Face and Composite Font.
- **IBM Plex Mono** for ventilator numerics only (`vital`), so values don't jitter as they update.
- Sizes are UMG px with a WidgetComponent scaled to 1 px = 1 mm, at `xr-panel-distance`.

## Spatial rules (XR)

- Panels: `xr-panel-distance` from the HMD, slightly below eye line, `radius-lg` corners, `space-6` padding.
- Snap: the socket must be within `xr-snap-radius` **and** `xr-snap-angle` of the target.

## Components

Live references for the UMG widgets. Each one's guidelines include the Unreal implementation.

| Component | Module | Use |
| --- | --- | --- |
| `Button` | all | 64px+ push/ray button: primary, secondary, danger |
| `StepCard` | all | Step-by-step instruction panel with progress |
| `SnapTarget` | Anatomy Assembly | ghost → held → near → placed / wrong feedback for a bone |
| `VitalReadout` | Ventilator | One parameter: value, unit, setpoint; changed / confirmed / alarm |
| `Waveform` | Ventilator | Pressure (`bone`) and flow (`signal-cyan`) traces |
| `AlarmBanner` | Ventilator | High / medium / low alarm per device convention |
| `ModuleCard` | Hub | One module: art, time, progress, Start/Resume |
| `SegmentedControl` | Hub | Learn / Practice / Assess mode picker |
| `MainMenu` | Hub | The full hub screen; its guide holds the data-driven module loading in C++ |

## Hub and module selection

The suite opens in a hub. Learners pick a **mode** (Learn, Practice, Assess), then a **module card**. The first trigger selects the card, a second press on Start fades to `surface-000` and loads the module's level. Every module has a wrist **Return to hub** button. Modules are `UMedXRModuleDef` data assets, so adding a third skill means adding an asset and a level, with no menu code. See `MainMenu`.

## Iconography

A small built-in set (`MedXR.Icon`): check, cross, alert, alertFilled, info, hand, target. They are 24px line icons with a 2px stroke, drawn in the colour of their context. Alarm and snap icons always appear with their colour and a status word.

## Using the tokens in Unreal

Tokens are sRGB hex. Convert them to linear for UMG and materials:

```cpp
// MedXRStyle.h
UCLASS(BlueprintType)
class UMedXRStyle : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FLinearColor Surface100 = Hex(TEXT("16202a"));
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FLinearColor Ink        = Hex(TEXT("e6edf2"));
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FLinearColor BrandTeal  = Hex(TEXT("2fc6b4"));
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FLinearColor Amber      = Hex(TEXT("f2b33d"));
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FLinearColor Red        = Hex(TEXT("ff5a52"));

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) float SnapRadiusCm  = 3.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) float SnapAngleDeg  = 15.f;

private:
    static FLinearColor Hex(const TCHAR* H) { return FLinearColor::FromSRGBColor(FColor::FromHex(H)); }
};
```
