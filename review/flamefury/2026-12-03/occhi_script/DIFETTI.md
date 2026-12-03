# Eye openings by script + nose fix (copy `template_v1_occhi_script.blend`)

File: `C:\DateALive_Arte\CharacterCreator\10_Personaggi\FlameFury\03_generato\testa_template\template_v1\template_v1_occhi_script.blend`. Report: `occhi_script_report.json`, nose: `scratchpad nose_fix.json` (numbers below).
The owner's `template_v1_occhi_owner.blend` was not touched. Its saved state is identical to my last version (12,472 faces, 12,581 verts, two 72-vert borders, saved by my script at 01:24). **His lower-edge edit isn't saved**; it exists only in his open Blender. The copy starts from the saved state.

## What I did
- Cleaned FlameFury outline (`FF_contorno_occhi_pulito`, green): opening/closing on a 2D mask (removes the tooth, the 2 upper-left tails, the lower-left tail and the outer-top spike) + Fourier low-pass, inner corner rounded. Lash flicks saved as `FF_ciglia_ali` (magenta, 3 pieces per eye). Debug: `contorno_pulito_debug.jpg` (orange original, green cleaned, magenta tails, blue the 72 points, grey the hole border).
- Opening: 72 verts like the border, corners matched (outer/top/inner/bottom). **29 points per eye pulled inside** (at most 80% of the way from the centre to the border on their spoke): where the outline reached or crossed the border (outer-top corner), the rings folded. So the opening doesn't follow the outline there (front residual mean 5.6, max 23 model mm); elsewhere it's on the outline. Per the reduced scope, the owner stretches it with proportional editing.
- 3 concentric rings between border and opening (on the reference surface, relaxed grid), then margin (1.5 mm inset), lid thickness (3 mm back), lash ledge (upper lid: opening + margin pushed back 1.2 mm, 38 verts per loop). Exact mirror to the other eye. Groups: `occhio_bordo`, `occhio_anello_1..3`, `occhio_apertura`, `occhio_margine`, `occhio_spessore`, `lash_ledge`.
- Hemisphere eyes: on the opening axis, front pole 1.5 mm behind the margin, radii = margin extent (68 × 55 mm in the plane, 41 mm deep), 0 verts outside the skin.
- Nose: nostril pockets and folded verts rebuilt with a Laplacian solve from the template's pre-ICP shape (856 verts); the outer nose surface is fixed (moved 0.0 mm), exact symmetry.

## QA
- Head: 13,336 faces, **all quads**, 0 non-manifold, 0 zero-area faces. Boundary: 72 + 72 (socket bottoms) + 76 (neck).
- Eye symmetry: 0.0 mm. **Self-intersections in the eye band: 0.** Spacing between loops 4.0-16.8 mm (mean 8.9).
- Nose zone (1,647 verts): self-intersecting faces **120 → 0**, flipped 44 → 10, folds 50 → 8.
- Total self-intersections left on the head: 272 pairs (196 faces), **next to the mouth** (y ±0.08, z -0.15). Not in the nose or eyes; that's the mouth bag/lips area from the ICP, not handled here.

## Visible defects per image
- `occhi_fronte_solido_con_occhi.jpg`: the eyes don't fill the openings. Black gap at the outer side and below (open socket, no lining behind; eye kept inside the skin). The opening stays inside the green outline at the outer-top corner (clamped).
- `occhio_sx_tre_quarti_solido.jpg`: same gap. Small kink at the inner-top corner (where the cleaned outline turns). The lash ledge doesn't read at this zoom. The lid thickness shows as a thin inner band.
- `occhi_fronte_wire.jpg`, `occhio_sx_tre_quarti_wire.jpg`: even rings around the openings, wider at the top (border far from the opening) and tight at the outer corner. Quads only.
- `naso_prima_dopo.jpg` (left before, right after; top from below-front at the side, bottom front): before, the nostrils were slits with spiky folds; after, small clean pockets and a regular alar line. The nostrils are still small/shallow compared with a real pocket (fixed outer surface). There's a light pinch at the nostril line seen from below.
- Not fixed (outside this scope): the mouth corners (intersections beside the mouth), the neck bump, the ears.
