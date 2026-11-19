# SegmentedControl

Picks one of 2–4 options. On the hub it sets the training mode for whichever module is started next:

| Mode | Behaviour |
| --- | --- |
| **Learn** | StepCard guidance, ghost targets visible, hints on |
| **Practice** | No ghost targets, Hint button available |
| **Assess** | No hints, timed, scored, results at the end |

Each segment is at least 64px tall. The selected one is filled `brand-teal` with `surface-000` text. Each option has a one-line hint, so the mode is clear without a tutorial.
