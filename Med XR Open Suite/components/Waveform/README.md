# Waveform

A scrolling ventilator trace on a `surface-000` well. **Pressure** (Paw, cmH2O) is drawn in `bone`. **Flow** (L/min) is drawn in `signal-cyan` around a zero line. The dashed baseline marks PEEP for pressure and zero for flow. Trace is 3px, with three faint grid lines in `surface-200`. Show pressure above flow, both the same width, so breaths line up.

The preview uses a synthetic volume-control breath. In the app, feed it from the ventilator sim.

**In Unreal:** paint it in `NativePaint` from a ring buffer. Don't spawn widgets per sample:

```cpp
int32 UWaveformWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Clip,
    FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& S, bool bParentEnabled) const
{
    TArray<FVector2D> Pts; Pts.Reserve(Samples.Num());
    const FVector2D Size = G.GetLocalSize();
    for (int32 i = 0; i < Samples.Num(); ++i)
        Pts.Emplace(Size.X * i / (Samples.Num() - 1), Size.Y * (1.f - (Samples[(Head + i) % Samples.Num()] - Min) / (Max - Min)));
    FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), Pts, ESlateDrawEffect::None, TraceColor, true, 3.f);
    return Layer + 1;
}
```
