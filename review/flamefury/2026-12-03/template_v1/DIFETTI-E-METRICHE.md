# Template head v1 (FlameFury, option A): stopped, partial

Files on the PC: `03_generato\testa_template\template_v1\` (`template_v1.blend`, `v1_metrics*.json`, `render\`, `script\`). v0 untouched. Hair: `03_generato\FlameFury_tripo_v1_capelli_quad_v3.blend` (new). Cleaned face: `..._viso_noblush_v2.blend`.
Pipeline: HBM stylized head, 1x Catmull-Clark, relax, similarity + thin-plate, then **non-rigid ICP** onto the face with its holes filled. The ICP solves (W + a·LᵀL)d = W(c - x) on the displacement, with stiffness 60 → 25 → 10 → 4 → 1.5 → 0.6 and 3 point-to-plane iterations per step. Correspondences are rejected for normals >60°, target borders and eye/nose fills. Interior parts (mouth bag, nostrils, canals) follow the nearest surface in 3D. Exact X symmetry after each step.

## Metrics (model units, mm)
- Faces 14,650 (all quads, 0 tris/ngons), verts 14,882 (socket cups deleted = open sockets). Within the 10-15k target.
- Distance to the cleaned face (5,575 projected verts): **mean 0.23, p95 0.54, max 5.8** (v0: 4.4 / 29.7 / 49.7).
- Blush shells above the skin: p5 0.50, **median 0.68**, p95 1.26. 98 of 8,945 shell verts are below the skin, at the shell edges.
- Skull inside hair v2: **0 verts out** (3 mm margin).
- Eye openings vs the FlameFury eye outline: mean 1.2 / 1.4 (L/R, smoothed outline), p95 3.0 / 3.7, max 3.5 / 4.6. **Over 3 mm at the max.** Floor: the template is exactly symmetric and the two FlameFury eyes are not (L vs mirrored R differ by mean 1.9, max 8.9).
- Outer-surface edges: median 8.3, p95/p5 6.86.
- Faces flipped vs the pre-ICP shape: 658 (lids 278, mouth bag + lips 196, other interior 268, neck 12, ears 2).
- Self-intersecting face pairs: **1,358** (about 2/3 in the eye area).
- QA: 0 non-manifold edges, 0 zero-area faces, 0 poles over 5 edges. Boundary edges 472 (neck opening + 2 sockets).
- Groups: `brow_seat` (190 verts, eye centre +0.8 to +1.15 E), `lash_ledge` (46 verts, upper margin recessed 3 mm), `eye_ring_L/R`, `neck_ring`, `interior_mouthbag_nostrils_canals`. Hemisphere eyes `Occhio_emisfero_L/R` (radii 46 / 84 / 56 mm).
- Hair v3: 78 tips projected onto the high-poly; **22 still over 5 mm**, worst 8.3 (was 10.7).

## Visible defects, per image
- `close_occhio_sx_tre_quarti`, `close_occhi_orbite`, `tpl_*`: **eye rim not clean**. There are folded strips and fragments of the lid underside along the opening, and gaps where you see into the head. The lash ledge isn't readable as a step. **This is the main open defect.**
- `tpl_fronte`, `tpl_tre_quarti`: the **hemisphere eyes sit too low and too far back**. Only the lower part shows in the opening.
- `tpl_lato_sx/dx`: **bump on the back of the neck** near the base (neck ring held planar, the fill above it compressed).
- `tpl_*`, `close_orecchio_*`: ears still have the template shape (landmark fit only, under the hair); clean loops.
- `deviazione_*`: green (<1 mm) across the whole face. Grey on the skull (no target under the hair), eyes and ears (not projected). Yellow/orange spots in the nostrils and at the neck base.
- `blush_shell_*`: the magenta shells sit just outside the cheek (correct). Thin edges dip under the skin in places.
- `capelli_*`: no skull pokes through the hair; the ears stick out below the strands at the sides.
- Mouth: the corner slivers from v0 are gone (the inner lip is no longer projected).

## Not done
- **F0 zones on clean edge loops and ring vertex counts**: not started. The eye rim has to be settled first, because the eye band ring depends on it.

## What was tried on the eye rim (all three failed, stopped per rule 2)
1. Constrain the BFS ring 1 of the socket onto the FlameFury outline: openings sized correctly (mean 1.2 mm), but there are folds and strips of lid underside.
2. Constrain the true margin (outer verts next to the deleted interior): the ring isn't a closed loop, and the residual got worse (max 8.8).
3. Cut the faces inside the FlameFury outline and snap the border: boxy openings with leftover fragments.

Excluded: the problem isn't the ICP weight (100 vs 30 changes nothing) or the radial interpolation of the lids (more folds: 462). The template's eye topology (a small lid with a closed cup) doesn't stretch into an anime eye this large without rebuilding the loops around it.
