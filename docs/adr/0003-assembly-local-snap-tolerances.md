# ADR 0003: Snap tolerances measured in assembly-local space

**Status:** accepted

## Context
Learners scale the anatomy model up to see detail. If placement error were measured in world space, a 3 mm tolerance
would become 1.5 mm of real anatomy at 2× scale, and metrics would not be comparable between sessions.

## Decision
- Each part's target is stored relative to the assembly root (`FAnatomyPartDef::TargetRelative`, in true cm).
- `MedXRSnapMath::Evaluate` converts the part's world transform into the root's local frame before measuring
  position (mm) and rotation (deg) error.
- Both errors are logged on every release, pass or fail, giving a placement-accuracy metric for free.

## Consequences
- Tolerances stay anatomically true at any user scale (covered by `MedXR.Core.Snap.ScaledAssemblyKeepsMillimetres`).
- Snapped parts attach under their target, so they follow the assembly when it is moved or scaled.
