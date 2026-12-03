# Owner's shaping pass: review + fixes on a copy

- His file (read only, never saved): `...\template_v1\template_v1_forma_owner_modificato.blend`. Written by **Bforartists 5.3.0 portable = Blender 5.4.0 Alpha** (file version 504.6), **saved in Edit Mode**. I read and saved with a separate headless Bforartists process; his open Bforartists (PID 3732) and Blender (PID 52672) were not touched.
- Copy with fixes: `...\template_v1\template_v1_forma_owner_modificato_claude.blend`.
- Units: model mm. Face looks +X, character's left = +Y.

## A1. Diff vs `template_v1_forma_owner.blend`
- Topology **identical** (13,445 verts, 13,336 faces, all quads). Mirror **exact** (0.0 mm on all pairs).
- Bbox X/Y/Z: 546.8/562.0/784.3 → **553.1/539.0/784.3** (×1.012 / **×0.959** / ×1.000). Centre shifted 0.15 / 0 / -4.9 mm.
- Self-intersecting faces 98 → **138**. Flipped faces vs before: **34**. Creases > 60°: 452 → 465; > 120°: 72 → **90** (on the outer skin only: 268 / 12).
- Mean / max movement by region: eyes 31 / **64**, mouth 34 / 45, nose 33 / 45, ears 27 / 31, cheeks 26 / 42, forehead 22 / 54, jaw-chin 20 / 43, interior (bags) 21 / 44, back of skull 17 / 33, neck 3 / 36. 12,042 verts moved > 1 mm.
- He also moved: the sketch empty (+19.6 mm Y, +7.5 mm Z) and the hemisphere eyes (+33 mm forward, -24 mm down).

## A2. Head size
- **Not a uniform scale**: the best single factor is 0.9999 with a residual of 20.5 mm mean (p95 37.7). It's a reshape.
- Chin up and forward (z -0.310 → **-0.230**, +80 mm); skull top unchanged (0.275).
- Eye → chin **297.6 → 200.5 mm** (×0.67). Skull top → chin 584.3 → 504.6 mm (×0.86). Distance between the eyes 258.5 → 219.5 (×0.85). Openings 116 × 106 → 127 × 90 (wider, lower).
- Real scale (`misura\misure.json`: model × 0.243 = real; 19.5 cm = top of the **hair** to the chin): skull → chin **14.2 → 12.3 cm**. The 19.5 cm includes the hair, so this alone doesn't say whether the head is too small. With the chin raised by 8 cm (model) the face gets shorter; the head **wasn't rescaled** (as requested).
- (The `00_Riferimento_UEFN` folder doesn't exist at that path; I used `03_generato\misura\misure.json`.)

## A4. Sketch vs mesh (with his empty position, 1.069 mm/px, sketch minus mesh)
- Eyes: R ΔY +23.8 ΔZ **+36.6**; L ΔY +16.0 ΔZ **+31.3** → the sketch eyes are **~34 mm higher**. ΔY is skewed by the 19.6 mm shift he gave the sketch.
- Eye size: sketch 147 / 112 × 94 vs mesh 127 × 90: close in height; width in between the two (asymmetric) sketch eyes.
- Chin: ΔZ **-40.9** (sketch chin **41 mm lower**), ΔY +18.9 (the sketch shift).
- Mouth: sketch mouth **16 mm higher** than the mesh mouth line (z -0.201).
- Outline: cheeks (z -0.078) +25.8 / -25.5 (equal and opposite = the sketch is shifted ~26 mm, same width); mouth height (z -0.185) +43.7 / -6.0; chin height (z -0.239) +101 / -65 → at that height **the sketch is still jaw, the mesh is already under the chin** (sketch chin lower).
- Forehead: sketch fringe z 0.157, top of the hair 0.381 vs skull top 0.275; skull inside the hair.

## B. Fixes on the copy (all quads, exact Y mirror, topology unchanged, scale untouched)
| | Before | After |
|---|---|---|
| Self-intersecting faces | 138 | **127** |
| Creases > 60° outer skin | 268 | **240** |
| Creases > 120° outer skin | 12 | **10** |
| Skewed faces (angle > 55° off 90°) | 412 | **302** |
| Nostril-pocket verts outside the skin | 40 | **0** |
| Mirror | 0.0 | 0.0 mm |
| Deviation from his surface (outer verts) | — | **0.0 mm** (projected onto his surface; only tangential sliding, max 18 mm along the surface) |
- Outer-upper eye corner: 76 verts relaxed on the surface; opening, margin and thickness loops locked (his opening shape unchanged).
- Nostrils: 61 interior verts pulled 1 mm inside the skin + 6 alar verts relaxed. The pockets stay (interior); the internal creases go up (100 more, hidden).
- Flow: 630 verts relaxed on the surface in the worst clusters (jaw/ear join, under the ear, back of the neck).

## Visible defects per image
- `mod_fronte_schizzo_*`: sketch (red) over the mesh: sketch eyes ~3 cm above the openings, sketch chin ~4 cm below, sketch shifted to the left; the mesh lower face is shorter than the sketch's.
- `mod_lato_*`: chin forward and up; the neck base cuts at an angle with a **sawtooth bottom edge**; template ear; the open socket shows a dark gap behind the eye.
- `mod_tre_quarti_*`: lumpy forehead/temples (hand-shaping dents); gap between eye and lids at the outer corner.
- `mod_occhio_angolo_esterno_sup_L/R`: slight crease above the outer corner; dark gap between lid and eye along the bottom edge.
- `mod_naso_sotto_fronte`, `mod_naso_lato`: **small sharp flaps at the base of the alae** (nostrils poking out the side).
- `mod_flow_mascella_orecchio`: crease and sliver at the lobe/jaw join (here are 28 + 29 skewed faces).
- `mod_flow_collo_retro`: sawtooth along the bottom edge of the neck (boundary loop, locked) + skewed faces.
- `fix_*` and `fix_prima_dopo_foglio.jpg` (left his, right the copy): the **red patches mark the faces flagged bad in his version** (where I relaxed), not new problems. The alar flaps are smaller, the lobe join is softer, the eye corner is almost unchanged, **the neck sawtooth stays** (boundary).

## Open
- Neck bottom edge (sawtooth, V notch): needs the boundary loop redone, outside the "don't touch the border" limit.
- 127 self-intersecting faces remain, mostly in the interiors (bags) and the lobe/jaw join.
- Size: decide whether to scale up the head to the target height, after the shape is settled.
