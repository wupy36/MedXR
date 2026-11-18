# Performance

Target: 72 Hz locked on Quest 3 (13.9 ms) with ≥ 1.5 ms headroom, then try 90 Hz (11.1 ms).
These budgets are this project's own conservative targets, not Meta limits. Measure on device and adjust.

| Metric | Budget | How it is checked | Measured (before) | Measured (after) |
| --- | --- | --- | --- | --- |
| Frame time | < 13.9 ms at 72 Hz, 1.5 ms headroom | OVR Metrics Tool overlay; `stat unit` | _TBD_ | _TBD_ |
| Draw calls (per eye, multiview) | ≤ 150 | `stat rhi`; RenderDoc (Meta fork) | _TBD_ | _TBD_ |
| Visible triangles | ≤ 500k scene; anatomy ≤ 300k | `stat engine`; DataAsset validator | _TBD_ | _TBD_ |
| Translucent coverage | Ghost overlay only, 1 layer | Shader complexity (PC); GPU timing on device | _TBD_ | _TBD_ |
| Game thread (sim + interaction) | < 2 ms | Unreal Insights over network (`-tracehost=<pc ip>`) | _TBD_ | _TBD_ |

## Settings that matter (see `Config/DefaultEngine.ini`)

- Mobile multiview (single-pass stereo), Vulkan only, MSAA 4x, mobile HDR off, forward shading on PC.
- No Nanite, no Lumen, no virtual shadow maps, no distance fields. One directional light, shadows off.
- Masked clip-plane material on anatomy parts only; ghosts are one unlit translucent material.
- Ventilator screen: one `UWidgetComponent`, opaque, redrawn at 30 Hz (`ScreenRedrawHz`), three `MakeLines` calls.
- Lung model at 100 Hz fixed step costs well under 0.1 ms (≈ 1–2 steps per frame).

## Captures

Record each pass here: what was measured, the top cost found, what was changed, and what it bought.

| Date | Capture | Top cost | Change | Result |
| --- | --- | --- | --- | --- |
| | | | | |
