# Head base measurement (2026-12-02)

Read-only measurement. Head+neck = whole head mesh for standalone heads. For bodies it is everything above the clavicle line: the MPFB2 `joint-l-clavicle` z, and on the Blender Studio bodies a width rule (neck minimum, then down to 2.5x neck width).
Uniformity = edge length median and p95/p5 ratio over the head+neck edges. Symmetry = share of vertices with a mirror vertex within 1e-4 of head height.
Loop counts were read **by eye from the close-up and cut renders** in this folder. Two automatic loop counters (distance rings, edge-loop walker) gave contradictory numbers and were dropped.

| Base | Head+neck faces (quads/tris/ngons) | X symmetry | Edge median (rel. height) | p95/p5 | Topology id |
|---|---|---|---|---|---|
| MPFB2 base.obj `body` (above clavicle, includes trapezius) | 4548 (4548/0/0) | 100% exact | 0.0121 | 18.5 | 7966792d54 |
| HBM `GEO-head_stylized` (base A) | 4134 (4098/36/0) | 100% exact | 0.0198 | **5.9** | 4d00b7bffc |
| Blender Studio "Stylized Head" | 4134 (4098/36/0) | 99.5% (max dev 0.09%) | 0.0198 | 5.9 | 4d00b7bffc (same mesh as HBM) |
| Blender Studio "Stylized Male" head | 13266 (13010/256/0) | 97.4% | 0.0089 | 13.2 | 835831cd20 |
| Blender Studio "Stylized Female" head | 13262 (13006/256/0) | 97.6% | 0.0097 | 11.9 | acadb4173e |
| HBM `GEO-head_animation_realistic` (Multires cage) | 3234 (3206/18/10) | ~0% (sculpted asymmetric, max 0.5%) | 0.0148 | 10.9 | 6513147901 |
| HBM `GEO-head_sculpting_realistic` (Multires cage) | 3300 (3268/20/12) | 0% (max 0.5%) | 0.0153 | 12.0 | ece94515fe |

## Features (visual, from the renders)

**HBM stylized head (base A)**, files `hbm_head_stylized_*`:
- Eye: open almond with a **closed socket cup** behind it (eye-plane cut). About 3-4 tight lid loops at the margin, then about 3 orbital loops before the cheek/brow grid takes over. No dedicated lash ledge.
- Mouth: **mouth bag present**, a long bag plus a throat-like tube (sagittal cut). About 3 loops per lip and about 2 more outer rings, so about 5 rings around the mouth.
- Ears: helix rim about 2 loops thick, concha with about 4-5 loops running into a closed canal.
- Nostrils modelled as closed pockets. The neck bottom is capped with a triangle fan (the 36 tris).
- The separate pieces in the bundle are `Eye - Stylized` (1504 faces) and `Jaw - Stylized` (6308 faces, teeth/gums). The head itself has no eyeballs or teeth.
- The most uniform mesh of the set (p95/p5 5.9). The grid is coarse: about 4.1k faces, so ~10-15k needs one subdivision.

**MPFB2**: closed spherical eye sockets, a box-shaped mouth bag, and small ears with few loops. Dense, tight loops around the eyes and mouth. Eyes, teeth and tongue are separate helper groups (eyes 70 faces each, teeth 48+48, tongue 224). Uniformity is poor (18.5) because the face is dense and the skull/shoulders are coarse.

**Blender Studio stylized bodies**: same face design as the head, but the eyeballs, teeth and lash/brow pieces are inside the body mesh (many small closed parts around the eyes and mouth). That causes the 256 tris and the lower symmetry. Not usable as a clean template without separating those parts first.

**HBM realistic heads**: closed spherical sockets and a box mouth bag, realistic proportions, not X-symmetric (sculpted), with a few ngons. Base level of a Multires stack.

## Files
- `*_front_side.jpg`: orthographic front and right side, wireframe.
- `*_cuts_sagittal_eyeplane.jpg`: the half mesh cut at the midline (mouth bag, nasal) and at the left eye centre (socket), seen from +X.
- `hbm_head_stylized_closeup_{eye,mouth,ear}.jpg`: close-ups for counting loops. The eye close-up is framed slightly low and nasal, but the left eye is visible top right.
