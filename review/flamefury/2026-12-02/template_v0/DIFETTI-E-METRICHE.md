# Template head v0 (FlameFury): stopped for owner review

Base: Human Base Meshes v1.2 `GEO-head_stylized` (CC0). Steps: open the neck (20-tri fan removed), 1x Catmull-Clark, tangential relax, exact X symmetry, similarity + thin-plate warp on 6 landmarks, two wrap passes onto `FlameFury_viso_noblush`, then push the skull inside hair v2.
Files on the PC: `03_generato\testa_template\template_v0\` (`template_v0.blend`, `metrics.json`, `render\`, `script\`). Originals untouched.
The 3/4 camera is the same as `texture_dopo_tre_quarti` (ortho 0.62, target (0.15, 0, -0.12), direction (0.8, 0.6, 0.1)).

## Metrics
- Faces 16,440: 16,440 quads, 0 tris, 0 ngons (target ~10-15k: **10% over**). Verts 16,464.
- X symmetry: exact (max deviation 0.0 mm, 100% of verts paired).
- Edge length: median 7.5 mm (model units), p95/p5 **6.54** (base 5.9; subdivided and relaxed 5.9, so fit and wrap added non-uniformity).
- Similarity, residual in model mm (real-scale mm): eye L 62 (15), eye R 60 (15), nose tip 13 (3), chin 48 (12), ear L 32 (8), ear R 33 (8). RMS 45 model mm, so above 5 mm and the thin-plate pre-warp was used.
- After thin-plate (same landmark definitions): nose 0.5, chin 1.3, ear L 4.0, ear R 9.5, eye L 21, eye R 17 model mm. Eyes stay off because the warp is non-linear across the socket ring, and probably also because "eye" in the Tripo landmarks is not the opening centre.
- Distance template to cleaned Tripo face (4,793 outer verts with a valid hit, away from target borders): mean **4.4**, p95 **29.7**, max **49.7** model mm.
- Wrap pass 2: 3,812 verts projected. Not projected: 4,982 interior (mouth bag, sockets, nostrils, canals), 2,720 masked (lids, brow seats, ears, nose, neck opening), 3,871 with no target within 12 mm (skull and back under the hair), 909 near target borders, 145 opposite normal, 25 on blush.
- Faces flipped vs base: **154**. Area ratio vs base: p1 0.41, p99 2.16; 14 faces over 4x, 38 under 0.25x.
- Self-intersecting face pairs: **150**.
- Asset QA: 0 non-manifold edges, 48 boundary edges (the neck opening only), 0 loose verts, 0 zero-area faces, 0 poles over 5 edges.
- Skull inside hair v2: 7 verts outside before the push, **2** after (3 mm margin).

## Visible defects, per image
- `tpl_fronte`, `tpl_tre_quarti`: **stair-step shading** on the cheek sides, jaw angle and sides of the neck, where projected verts border filled ones along the target's jagged edges. Two **darker patches on the cheeks**.
- `tpl_fronte`, `blush_shell_fronte`: **slivers at the mouth corners** (lip interior folded out, like small fangs); the mouth reads slightly open.
- `tpl_lato_sx/dx`, `tpl_retro`: **neck opening flared and rippled** (the target neck is longer; the last rings are masked but still pulled by the fill).
- `deviazione_*`: cheeks **red (>15 mm)** where the blush was. The template cheek is puffed outside the target there, and the front of the neck is >15 mm off. Grey = not measured (masked, interior or no target).
- `blush_shell_fronte/tre_quarti`: the magenta blush shells are **hidden inside the template cheeks**, which confirms the cheeks are too far out.
- `tpl_*`, `capelli_*`: **ears too big and sticking out** (the template's own ear shape, landmark fit only; the FlameFury ears are hidden by the hair). The bottom of the ear lobe has a small pinch.
- `close_occhi_orbite`, `close_occhio_sx_tre_quarti`: the eye openings are the **template's oval**, not the FlameFury almond (the lids are masked by design, sockets kept for hemisphere eyes). Lids: ~6-8 loops after subdivision, the socket cup is closed, and there is **no real lash ledge step**. Only the vertex group `lash_ledge` exists (pink band in `close_ciglia_sopracciglia_zone`).
- `close_ciglia_sopracciglia_zone`: **brow seat misplaced**. The `brow_seat` group (dark blue) sits inside the upper eye band, not under the brow.
- `zone_*`: zones are **provisional**, because the F0 contract (Library `character-creator-f0-contratto.md` sec. 7) can't be read from this PC. Borders are jagged (face steps, not edge loops). The **nose zone is only a strip under the tip** because the left nostril pocket wasn't detected. The jaw zone is small; the ear zone is a blob behind the ear. Zone groups present: `zone_*` (7), `zone_blend_2loops`, `.sculpt_face_set`, and the `zone_seam` edge attribute plus UV seams on the borders.
- `close_orecchio_sx/dx`: the ears themselves are clean (rim 2 loops, concha 4-5 loops, closed canal).
- `overlay_target_*` (blue = template, salmon = target): the face fits on the forehead, nose bridge, lips and chin. The template sits outside the target on the cheeks and jaw sides.

## Other requests
- **Line on the cheek (viso_noblush)**: it was the custom split normals, not the geometry. Smoothing up to 40 iterations in a 9 mm band didn't remove it; clearing the custom normals does. New file `03_generato\FlameFury_tripo_v1_viso_noblush_v2.blend` (custom normals removed, geometry unchanged, original untouched). Before/after: `viso_noblush_v2_guancia_prima_dopo.jpg` (right cheek, left cheek, 3/4).
- **Blue spot in hair v2 front view**: in those renders, blue = quad surface where the high-poly has none, i.e. the quad overshoots. Measured: 78 quad verts are >5 mm from the high-poly. The cluster at the bottom of the front view is the lower back-left tips (y 0.21-0.27, z -0.288) at **7.5-8 mm**. The worst is 10.7 mm on the left side (-0.217, 0.294, -0.074). Not fixed. The fix would be to project those verts onto the high-poly.
