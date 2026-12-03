# Relaxed mesh: two strengths

Source: `template_v1_forma_owner_modificato_claude.blend` (his pass + my previous fixes). New files, same folder `...\testa_template\template_v1\`:
- `template_v1_rilassato_leggero.blend` (light)
- `template_v1_rilassato_forte.blend` (strong)

Done with a separate headless Bforartists 5.3.0 (same format as his file). His files and the running apps were not touched.

## Method
- Per iteration: low-pass smoothing of the **normal** component only (Taubin λ 0.5 / μ -0.53, removes high frequencies without shrinking), then **tangential** relax (the vert slides along the surface, evens out the quads).
- Limit along the original normal: **light 1.0 mm real = 4.12 model mm**, **strong 2.5 mm real = 10.29 model mm** (scale 19.5 cm: model × 0.243 = real). Tangential slide limited to 3× that. Iterations: 30 / 60.
- Locked with a 2-ring falloff (5,152 verts): eye opening/margin/thickness loops; outer verts touching the interiors (lip line, mouth corners, nostril and alar rims, ear canals); the whole ear; the neck boundary loop; the interiors (bags, pockets).
- Exact Y mirror, same topology, all quads.

## Numbers (model mm unless noted)
| | Before | Light | Strong |
|---|---|---|---|
| Curvature noise (std of the Laplacian of the mean curvature, outer skin) | 0.0548 | **0.0208** (-62%) | **0.0191** (-65%) |
| Std of normalised mean curvature | 0.099 | 0.074 | 0.071 |
| Outer-skin creases > 60° | 214 | 172 | 164 |
| Outer-skin creases > 120° | 4 | 4 | 4 |
| Skewed faces > 55° | 242 | 144 | 136 |
| Self-intersecting faces | 127 | 131 | 131 |
| Max displacement | — | 13.0 (3.2 mm real) | 28.4 (6.9 mm real) |
| Max along the normal | — | 4.12 (1.0 real) | 10.29 (2.5 real) |
| Mean displacement (outer skin) | — | 3.1 | 5.0 |
| Max at | — | side of the neck, low (-0.013, 0.19, -0.43) | side of the neck, low (0.003, 0.178, -0.44) |
| Mirror | — | 0.0 | 0.0 |
- The max displacement is a **tangential** slide (along the surface) on the side of the neck, where the quads were the most uneven; along the normal nothing goes past the limit.
- Self-intersections +4: they're in the interiors/ear join (locked areas), not on the smoothed skin.

## Images
Each image: **left before, centre light, right strong**. Matcap `check_normal+y` (colours = normal direction: any dent or crease shows as a colour band), backface culling on. `*_solido` and `*_wire`.

## Visible defects per image
- `fronte_*`, `tre_quarti_*`, `lato_*`: the big forms (cheek, jaw V, chin, nose bridge) are unchanged across the three; the forehead/temple ripples fade; the **neck base** keeps a light band and a wavy edge (boundary locked); **dark gap under the eyeballs** in all three (eye position/size, not the mesh: not touched); ear unchanged (locked).
- `fronte_tempia_*`: the frame catches the upper temple: the before shows faint ripples, light and strong are uniform. The frame doesn't include the middle of the forehead: see `tre_quarti` for that.
- `sottocchio_guancia_*`: before: diagonal streaks from the inner corner down onto the cheek and a crease under the eye; light: reduced; strong: almost gone. **Remaining:** a streak along the nose side at the inner corner (groove from brow to nose, a big form beyond the limit) and the lid rim under the eye (locked).
- `lati_naso_*`: the grooves from the inner brow along the sides of the nose are **softer but still visible** in both (they're deep: more than 2.5 mm real); the folds near the alae are reduced; the alar rim is unchanged (locked).
- `collo_*`: creases on the sides of the neck reduced; the bottom edge stays wavy (boundary).

## Advice
- If the streaks along the nose sides bother you: they're a big form (a groove), not noise. To remove them you'd need to raise the limit locally (≈5 mm real) or flatten them by hand with proportional editing.
- The dark gap under the eyes needs the hemisphere eyes enlarged/moved down a little, or a socket lining.
