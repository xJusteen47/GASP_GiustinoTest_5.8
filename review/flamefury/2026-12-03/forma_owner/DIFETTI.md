# Owner's shaping file

**File:** `C:\DateALive_Arte\CharacterCreator\10_Personaggi\FlameFury\03_generato\testa_template\template_v1\template_v1_forma_owner.blend` (new; it comes from `template_v1_occhi_script.blend` after the fixes below).
Backup before the fixes: `template_v1_occhi_script_prev4.blend`.

## Initial checks
- `template_v1_occhi_script.blend` (02:40) was the latest: eyes, nose, ears, RIF_SKETCH.
- `template_v1_occhi_owner.blend` **unchanged** (01:24:34, same faces/verts as before): the owner's lower-eye edit is still **not saved**. Not merged.
- A `blender` process (PID 52672, since 02/12 20:42) is open: it may hold that unsaved edit. I didn't touch it or query it, and **I didn't open the file in Bforartists**, because the condition was "no instance with unsaved work". I also didn't find Bforartists under `C:\Program Files`.
- `_ue59/IN-USO.txt`: LIBERO (free).

## Quick fixes (on `template_v1_occhi_script.blend`, then copied into the new file)
| | Before | After |
|---|---|---|
| Self-intersecting pairs, mouth area | 96 | **0** |
| Mouth-bag verts outside the skin | 18 | 8 (inside the corners, not visible) |
| Total self-intersecting pairs on the head | 272 | 166 |
| Neck back: max deviation from neighbours | 8.3 mm | 6.4 mm (p99 5.7 → 6.0) |
- Mouth: bag shrunk toward its centre and relaxed (2,351 interior verts). The inner rim of the lips and 1 ring locked, so **the outer lips don't change**. Exact mirror. The bag no longer comes out between the lips (`bocca_collo_prima_dopo.jpg`, middle row).
- Neck: Laplacian smoothing (353 verts, 15 iterations) with the boundary loop + 1 ring locked, mirror. **Partial**: the side bump is softer, but the **V notch on the back of the neck bottom** sits right on the locked boundary loop and stays (top row).
- The remaining 166 intersections aren't at the mouth: they're two mirrored clusters under the ear, at the jaw angle / ear lobe (around y ±0.18, z -0.15/-0.18). The lobe tip enters the skin there (bottom row: small fragments under the lobe). Not handled (not in this round's quick fixes).
- Head: 13,336 faces, all quads; mirror exact (0.0 mm, 13,445/13,445 pairs).

## What's set in the file
- `Template_Testa_v1` selected and active, Object Mode.
- **Mirror symmetry on Y** (`use_mirror_y`). The head is mirrored left/right across Y (character's left = +Y), so mesh X symmetry would be wrong. Correction: in the earlier `template_v1_occhi_owner.blend` I had set X; there it should be Y.
- Proportional Editing on, Connected Only off, falloff Smooth, size 0.094 (≈ 1/6 of the head width 0.562). Snap off.
- Every 3D view: orthographic, X-ray off, backface culling on. The main view looks at the face (numpad 3 = Right, the face looks +X), centred on the head; the second 3D view of the layout (where there is one) from the side. Cameras `CAM_fronte` (active) and `CAM_lato` (ortho, side) for numpad 0 / setting the camera.
- Visible: the head, the hemisphere eyes (collection `OCCHI`, not selectable), the cleaned eye outline `FF_contorno_occhi_pulito`, the sketch `Schizzo_fronte` (`RIF_SKETCH`, 0.4, behind, ortho only). Hidden: other curves, the note, hair, blush (NASCOSTI); `RIFERIMENTO_SNAP` and `RIF_SKETCH_BACKUP_TURNAROUND` excluded.

## Visible defects per image
- `fronte_solido.jpg` (mesh 55% over the sketch): the sketch jaw (V) cuts across the lower cheeks; the sketch chin is below the mesh chin; the sketch eyes are higher and closer to the middle than the openings; the hemisphere eyes don't fill the openings (gap at the outer side and below).
- `fronte_wire.jpg`: the wire also shows the inside of the mouth bag (render without culling: ignore).
- `lato_solido.jpg` / `lato_wire.jpg`: in profile the eye opening shows a dark wedge (open socket with no lining, eye behind); the V notch at the back neck base; neck base cut at an angle; template ear (big).
- `tre_quarti_solido.jpg` / `tre_quarti_wire.jpg`: gap between eye and lids at the outer corner; the opening at the outer-top corner stops before the FlameFury outline; small fragments under the ear lobe; even rings around the eyes.
- `bocca_collo_prima_dopo.jpg`: left before, right after (back neck, mouth from below, jaw under the ear).
