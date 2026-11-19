# AlarmBanner

A ventilator alarm, following the device convention learners will meet on real ventilators:

- **High:** `signal-red` fill, filled triangle. Pulse it at about 2 Hz and play the high-priority tone. Requires action.
- **Medium:** `signal-amber` fill, outline triangle. Steady, with the medium tone.
- **Low / advisory:** `surface-200` with a `signal-cyan` info icon. No sound.

Show one banner at a time, the highest priority on top, pinned to the top of the ventilator screen. The title names the condition ("High airway pressure"). The body gives the reading and the first thing to check. Pair a high alarm with the Button `danger` "Silence" (silences for 2 min, does not clear the alarm).
