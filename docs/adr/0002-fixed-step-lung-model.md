# ADR 0002: Equation-driven lung model on a fixed 100 Hz step

**Status:** accepted

## Context
A button-driven state machine would show canned waveforms. A live model makes every dial change visible in the
waveforms and lets alarms emerge from physiology instead of scripts.

## Decision
- Single-compartment equation of motion: `Paw = PEEP + V/C + R·Flow` (C in mL/cmH2O, R in cmH2O/(L/s)).
- Volume control uses square flow; pressure control is an ideal pressure source (decelerating flow); expiration is passive.
- `FLungModel` is a plain struct with no UObject dependency; `UVentilatorController` steps it at `SimHz` (100 Hz) on an
  accumulator clamped to 0.25 s, independent of the 72/90 Hz render rate.
- Alarms are evaluated once per breath from peak pressure and exhaled Vt, like a real ventilator.

## Consequences
- With R·C = 0.5 s, explicit Euler at 100 Hz (dt/τ = 0.02) is stable and accurate; tests check it against the analytic
  PC plateau (C·Pinsp) and VC peak (PEEP + Vt/C + R·Flow).
- Auto-PEEP emerges on its own when expiratory time < ~3·R·C (covered by a test).
- Limits: linear C and R, one compartment, no patient effort or triggering. Next: two-compartment model, triggering,
  and alarm tuning with a respiratory therapist.
