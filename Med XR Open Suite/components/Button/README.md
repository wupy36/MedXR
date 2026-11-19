# Button

A world-space push or ray button, never smaller than `xr-target-min` (64px). Use **primary** (`brand-teal`) once per panel, for the action that moves the step forward. **danger** (`signal-red`) only for alarm actions such as Silence. Ray hover draws a 3px `ink` outline. Hover is not a colour change, so it never looks like a state.

Labels: one or two words, verb first, caps with 0.04em tracking (`label` style).

**In Unreal:** a `UButton` in a `UWidgetComponent` (draw size 1 px = 1 mm). Fire a light haptic on hover and a firm one on press:

```cpp
void UMedXRButton::NativeOnHovered() { PC->PlayHapticEffect(HoverHaptic, Hand, 0.3f); }
void UMedXRButton::NativeOnClicked() { PC->PlayHapticEffect(PressHaptic, Hand, 1.0f); OnPressed.Broadcast(); }
```
