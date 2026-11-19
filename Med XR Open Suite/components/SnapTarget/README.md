# SnapTarget

The five feedback states of an anatomy piece in the Assembly module, from translucent target ghost to locked in place. Every state pairs its colour with an icon and status word. In the headset it also gets a haptic, so it reads without colour vision:

| State | Look | Haptic / audio |
| --- | --- | --- |
| `ghost` | target silhouette, `ink-muted` at 30% | none |
| `held` | piece in `bone` | light tick on grab |
| `near` | `signal-amber` outline, distance and angle hint | pulse that speeds up as the piece gets closer |
| `placed` | `brand-teal` fill and check | firm pulse and click |
| `wrong` | `signal-red` outline and cross | double buzz, then the piece drifts back to the tray |

"Near" starts at 3× `xr-snap-radius`. The piece snaps when **both** distance ≤ `xr-snap-radius` and angle ≤ `xr-snap-angle`.

**In Unreal:**

```cpp
UENUM(BlueprintType)
enum class ESnapState : uint8 { Ghost, Held, Near, Placed, Wrong };

ESnapState UBoneSnapComponent::Evaluate(const FTransform& Piece, const FTransform& Target) const
{
    const float Dist  = FVector::Dist(Piece.GetLocation(), Target.GetLocation());        // cm
    const float Angle = FMath::RadiansToDegrees(Piece.GetRotation().AngularDistance(Target.GetRotation()));
    if (Dist <= SnapRadiusCm && Angle <= SnapAngleDeg) return ESnapState::Placed;
    if (Dist <= SnapRadiusCm * 3.f)                    return ESnapState::Near;
    return ESnapState::Held;
}
// Wrong: the piece entered a socket whose BoneId != Piece.BoneId.
```

Drive the outline with a dynamic material parameter (`OutlineColor` from `UMedXRStyle`) on a custom-depth/stencil post-process outline, not a second mesh.
