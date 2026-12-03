# modificato2: measurement, fixes, strong relax

Folder `...\testa_template\template_v1\`. Base (read only, never saved): **`template_v1_forma_owner_modificato2.blend`** (21:26, the only file with "modificato" + "2"). Headless Bforartists 5.3.0; running apps not touched.
- Step file (fixes): `template_v1_modificato2_claude.blend` + `_claude_fix_report.json`
- Final: **`template_v1_modificato2_rilassato.blend`** + `_rilassato_relax_report.json`
- Model units; real = model × 0.243 (19.5 cm).

## 1. Diff vs `template_v1_forma_owner_modificato.blend` (`diff_vs_modificato.json`)
- Same topology (13,445 / 13,336), all quads.
- Bbox 553.1/539.0/784.3 → 553.7/539.0/**803.2** (height +2.4%: **skull top +19 mm**). Uniform fit 1.006 with 3.1 mm mean residual → a light reshape.
- Eye→chin 200.5 → 194.6; skull top→chin 504.6 → 519.7 (12.3 → 12.6 cm real); eye distance 219.5 → 222.9; opening 127×90 → 125×93.
- Mean/max movement: nose 8.0/17.6, forehead 6.1/20.2, eyes 4.3/26.1, mouth 4.2/7.3, jaw 4.0/14.5, back of skull 3.3/21.5, cheeks 1.7/6.5, neck 0.7/18.3, ears 0.3/3.4.
- **Mirror broken on 21 verts** (max 10.4 mm) at the base/tip of the nose (0.30-0.31, ±0.01, -0.13): edited without the mirror. In my files they're mirrored back (average).
- Self-intersections 138 → 138; flipped vs before 44; creases > 60° 465 → 598, > 120° 90 → 137 (outer skin only: 222 / 8).

## 2-4. Steps (outer-skin metrics)
| | His (modificato2) | After fixes | Final (strong relax) |
|---|---|---|---|
| Curvature noise (std Laplacian of mean curvature) | 0.0558 | 0.0558 | **0.0206** (-63%) |
| Ear curvature noise | 0.0187 | 0.0197 | 0.0201 |
| Creases > 60° | 222 | 212 | **164** |
| Creases > 120° | 8 | 8 | 8 |
| Skewed faces > 55° | 292 | 262 | **142** |
| Self-intersecting faces | 138 | 140 | 148 |
| Nostril verts outside the skin | 12 | **0** | **0** |
| Max displacement | — | 26.1 (6.3 real) at (0.163, 0.07, -0.124): **inside** the pockets | 28.4 (6.9 real) at (0.003, 0.178, -0.442): tangential slide on the side of the neck |
| Mean displacement outer skin | — | 0.20 | 5.04 |
| Mirror | 10.4 mm (21 verts) | 0.0 | 0.0 |
- Fixes: nostril interiors pushed 1.5 mm under the skin (130 + final pass 52), pockets smoothed with the rim fixed; 24 alar verts relaxed (creased only, above z -0.15); ears: 1,028 verts relaxed (concha + lobe/jaw join, outer rims locked); outer-upper eye corner: 146 verts. All on his surface.
- Strong relax: same method as `rilassato_forte` (60 iterations, normal limit 2.5 mm real = 10.29 model, tangential 3×). Locks: eye loops, lip line/mouth corners, nostril and alar rims, **ear rims only** (the rest of the ear at weight 0.4), neck loop; 2-ring falloff.
- **Brow → nose-side groove area** (498-510 verts, |y| 0.025-0.08, z -0.10…0.08, nose bridge excluded): limit raised to **4.5 mm real (18.5 model)** + 80 extra bilaplacian iterations. It actually moved: **max 1.0 mm real** (4.1 model), mean 0.17 real. The groove is softened, not removed: it's a broad form, and the low-pass filter only takes off the fine detail.
- Self-intersections went up 138 → 148: they're in the interiors (pockets pushed in, the mouth bag) and the lobe join; on the smoothed skin there are none new.

## Images (left his, centre after fixes, right final; normal matcap `check_normal+y`; `_solido` and `_wire`)
- `fronte_*`, `tre_quarti_*`, `lato_*`: big forms unchanged (cheeks, jaw V, chin, bridge, his raised forehead). Final: ripples on forehead/temples gone. **Remaining:** dark gap under the eyeballs (eye position), wavy neck base (boundary), template ear.
- `fronte_schizzo.jpg` (his / final + red sketch): the sketch eyes are still higher than the openings and the sketch chin lower (as in the previous measurement: about 3 cm and 4 cm); the shape at the sketch's scale didn't change with the relax.
- `fronte_tempia_*`: uniform in the final.
- `sottocchio_guancia_*`: diagonal streaks under the eye/on the cheek almost gone in the final; the lower lid rim stays (locked).
- `lati_naso_*`: the brow→nose-side grooves are much softer in the final but **still visible as a soft band**.
- `naso_sotto_fronte_*`, `naso_lato_*`: the nostrils, which in his version poked out flush with the skin, are now **open pockets**. From below-front they show as a **thin slit/double line** under the nose base: that's the nostril opening, not a crease (checked: with the mirror only and no nose fix it isn't there). **The nostril shape is slit-like, not round**: refine by hand if you want them rounder. The flaps at the alar base are reduced.
- `orecchio_lato_*`, `orecchio_tre_quarti_retro_*`: concha more even; **the sliver/specks at the bottom of the lobe (lobe-jaw join) stay** in all three: there the lobe tip goes into the skin. It needs a hand fix or a reshaped lobe.
- `collo_*`: creases on the sides of the neck reduced; the bottom edge stays wavy (boundary loop).
