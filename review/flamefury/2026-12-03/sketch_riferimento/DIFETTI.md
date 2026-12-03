# Hand sketch as a reference (copy `template_v1_occhi_script.blend`)

File: `C:\DateALive_Arte\CharacterCreator\10_Personaggi\FlameFury\03_generato\testa_template\template_v1\template_v1_occhi_script.blend` (backup before: `template_v1_occhi_script_prev3.blend`). `template_v1_occhi_owner.blend` not touched.

## Images found
- **Pencil sketch (used):** `FlameFury\input\flamefury_fronte_originale.jpeg`, the phone photo of the drawing on paper, front view only. Same as the project file `fogli-stampa-flamefury/flamefury_fronte_originale.jpeg`.
- Same drawing cleaned up: `input\flamefury_fronte_pulito.png` (not used).
- AI turnaround: `input\turnaround\FF_fronte/FF_profilo/FF_retro.png`, `FF_turnaround_owner.png`, `turn_pulito_full.png`; red versions in `comfy_04\FF_*_rosso.png`. Only `FF_fronte.png` went into a **hidden** backup collection.

## Prepared copy (original untouched)
`03_generato\sketch_rif\flamefury_schizzo_fronte_rif.png`: rotated 90° (in the photo the top of the head is on the left), cropped to head + hair (970×780), paper lighting flattened, contrast raised, paper transparent (alpha = pencil darkness). Preview: `schizzo_preparato.jpg`.

## In Blender
- Collection **`RIF_SKETCH`**: empty `Schizzo_fronte` (Image). Front view (the face looks +X, so numpad 3 = Right). Opacity 0.4, depth Back, orthographic only, axis-aligned only, not selectable.
- Collection **`RIF_SKETCH_BACKUP_TURNAROUND`**: `Turnaround_AI_fronte`, collection **excluded** from the view layer.
- To toggle: tick the `RIF_SKETCH` collection on/off in the Outliner (or hide `Schizzo_fronte`). Enable the backup with the collection's checkbox.

## Alignment
Least-squares fit (scale + offset, no rotation) on the 2 eye centres and the chin point. Scale 1.069 model mm per sketch pixel. The top of the head is hidden by the hair, so it isn't used. Sketch points read by eye from the crop (± 5 px ≈ ± 5 mm).

Residuals, **sketch minus mesh**, model mm (+Y = character's left, +Z = up):
| Point | ΔY | ΔZ | Meaning |
|---|---|---|---|
| Eye R | +23.7 | +11.6 | sketch eye closer to the middle and higher |
| Eye L | -23.0 | +6.3 | sketch eye closer to the middle and higher |
| Chin | -0.7 | **-17.9** | sketch chin 18 mm lower (longer, pointier face) |

Comparisons at the same height (sketch outline vs mesh front silhouette, ears excluded):
- At the cheeks (z -0.086): the sketch outline is narrower: **27 mm** inside on the character's right, **66 mm** on the left. The drawing is asymmetric: the left half is 160 px, the right 195 px. Careful: the mesh silhouette there is the side of the head, and in the sketch it's covered by hair.
- At the jaw (z -0.193): the sketch is **33 mm narrower per side**. The sketch jaw is a straighter V toward a point; the mesh jaw is round and wide.
- Eyes: sketch eye width 147 mm (image left) / 112 mm (image right) vs the mesh opening at 116; sketch eye height 96 vs 106. The sketch eyes are rounder, and asymmetric between the two.
- Forehead: sketch fringe edge at z 0.149, top of the hair outline at z 0.374, **99 mm** above the mesh skull top (0.275). The skull stays inside the drawn hair; from the front there's no sign the forehead should rise. Deflating it is a judgement call on the profile, which the sketch doesn't have.

## Visible problems per image
- `fronte_solido.jpg` (mesh 50% over the sketch): the sketch jaw line cuts across the lower cheeks of the mesh; the sketch chin is below the mesh chin; the sketch eyes are higher and closer to the middle; the blush ovals and the nose line up roughly; the sketch's side hair wings extend well beyond the skull (expected).
- `fronte_wire.jpg`: same as above. The wire shows the mouth bag and interior (rendered without culling); ignore it.
- `fronte_viso_solido.jpg` / `fronte_viso_wire.jpg`: face close-up. The mismatch at the eyes is clear: the sketch iris sits inside the upper-inner part of the mesh opening. The sketch mouth is a little lower than the mesh lips.
- General: the sketch is a quick freehand, asymmetric drawing. The numbers say which way to push (narrower, more pointed jaw, longer chin, eyes higher and closer together), not exact targets.
