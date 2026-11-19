# VitalReadout

One ventilator parameter (VT, RR, PEEP, FiO2, Ppeak, MV) as a large tabular-figure number with its label, unit and optional setpoint. States:

- `normal`
- `changed`: dialled but not confirmed. `signal-amber` ring and "SET?".
- `confirmed`: `brand-teal` check, shown for about 2 s after Confirm, then back to `normal`.
- `alarm`: `signal-red` ring and alert icon, the value turns red. It stays until the cause clears.

Value text is `vital` (IBM Plex Mono 40px). Update at 2–4 Hz, not every frame, so the digits stay readable.

**In Unreal:** a `UUserWidget` with a `UTextBlock` that has `bIsVariable` set. Push updates from the sim, don't bind:

```cpp
void UVitalReadout::SetValue(float V, int32 Decimals)
{
    ValueText->SetText(FText::AsNumber(V, &FNumberFormattingOptions().SetMaximumFractionalDigits(Decimals)));
}
```
