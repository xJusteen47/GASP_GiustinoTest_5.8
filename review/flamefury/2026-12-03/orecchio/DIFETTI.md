# Ears: measurement and fix (copy `template_v1_occhi_script.blend`)

File: `C:\DateALive_Arte\CharacterCreator\10_Personaggi\FlameFury\03_generato\testa_template\template_v1\template_v1_occhi_script.blend`. Backup before this pass: `template_v1_occhi_script_prev2.blend`. `template_v1_occhi_owner.blend` not touched.
Ear zone = verts within 75 mm of each ear centre (1,258 verts, 1,170 faces). Model units.

## Numbers, before → after
| Measure | Before | After |
|---|---|---|
| Self-intersecting faces in the ear zone | 0 | **0** |
| Flipped faces (vs the template ear) | 0 | 0 |
| Folds (adjacent faces > 120°) | 4 | **0** |
| Creases > 60° between adjacent faces | 14 | **4** |
| Creases > 90° | 4 | **0** |
| Squashed faces (< 0.35x the template ear's area) | 34 (min 0.05x) | **12** (min 0.25x) |
| Shortest edge | 0.73 mm | 0.84 mm (median 6.7) |
| Ear mirror | exact | exact (0.0 mm) |
| Head | 13,336 quads | 13,336 quads (topology unchanged) |

Method: free verts = squashed faces, creases and folds grown 2 rings (292 verts). They're rebuilt with a Laplacian solve from the template's pre-ICP ear shape, then tangentially relaxed (25 iterations). Locked: the outer rim/silhouette (80 verts, the outermost 15% of the ear) and the zone border. Exact mirror. Max movement 3.4 mm; nothing outside the free verts moved.

The intersection test found no overlap in the ear zone, before or after. What the owner saw is **compression + creases**: the squashed faces sit on the head side of the front-lower join (x 0.04-0.07, z -0.08 to -0.13), along the ridge between ear and head.

## Visible defects per image
- `prima_orecchio_lato.jpg`: concha loops bunched in the lower part (toward the canal); hard edge at the front-lower join; small specks at the lobe tip.
- `dopo_orecchio_lato.jpg`: concha loops a bit more even, softer join. **Still there:** loops still dense at the bottom of the concha (template topology, not a fold); the specks at the lobe tip (the canal/lobe interior shows through a small gap, same as before, not investigated); 12 squashed faces at the front-lower join (min 0.25x).
- `prima_orecchio_tre_quarti_retro.jpg`: crease along the back of the join, dense rings at the back of the concha, specks at the lobe.
- `dopo_orecchio_tre_quarti_retro.jpg`: back join continuous, no overlap. **Still there:** 4 creases > 60° along the join (soft, < 90°), the lobe specks, and the ear stays the template's (big) shape: the rim is locked by request.
- `prima_dopo_affiancati.jpg`: side view top, 3/4 back view bottom; left before, right after.
