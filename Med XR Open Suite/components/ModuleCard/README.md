# ModuleCard

One training module on the hub. It shows art, a title, a one-line description, estimated time and step progress. States:

- `default`
- `hover`: the ray or hand is over it. The card moves 2 cm toward the user (8px in UMG), gets a 3px `ink` ring and a light haptic.
- `selected`: `brand-teal` ring, and it shows **Start**, or **Resume** + **Restart** if there's saved progress. Only one card is selected at a time.
- `locked`: `ink-muted` text, lock icon, dashed art well. Use it to show the suite will grow.

Selecting a card never launches the module straight away. The second press, on Start, does, so a stray trigger pull in the hub doesn't drop someone into a scene.

Art is a shape, not a screenshot: the bone silhouette for Anatomy, a pressure trace for Ventilator. Drawn in `bone` on `surface-000`, so it stays legible and on-brand.
