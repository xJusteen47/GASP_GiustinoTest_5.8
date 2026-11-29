# Handover jolt-j0-spike: Jolt 5.3.0 in the GSTNSimPhysics plugin, J0 tests (2026-11-28)

Branch `claude/project-thread-m49hnv`, after PR #74 merged (main at d195c6eb). Thread "Integrare Jolt per fisica deterministica". Plan:
project files `fisica/jolt-piano-2026-11-28.md` §9 J0. Previous handover: `jolt-a1a2-lagcomp-4a.md`.

## What
- `Plugins/GSTNSimPhysics` (optional, enabled in the .uproject): Jolt v5.3.0 sources (MIT) compiled inside the module with
  `JPH_CROSS_PLATFORM_DETERMINISTIC` and `FPSemantics Precise`; `FGSTN_JoltWorld` wrapper in Unreal units (static boxes/meshes, dynamic
  boxes/spheres, step, ray and capsule/sphere sweeps, state hash, save/restore); tests `GSTNSimPhysics.*` logging `GSTNJOLT` lines.
- A3 and `gstn.SimQuery.LogFrame` went to the rollback thread's branch `claude/project-thread-n7diie` as patches (7bedab15, 195878ff),
  because F8 lives there. That thread saw the world stream (type 4) diverge at frames 54-57 on the same PC: under investigation there.

## Results (laptop, RC, worktree `GASP_jolt` at 0ff26bf3 + the comment fix, logs in `GASP_jolt/Saved/Logs/ci/`)
- Jolt itself compiled with no errors; the only error was a `*/` in a header comment (fixed). Incremental build 50 s.
- `GSTNSimPhysics` 3/3 PASS in two separate processes, `GSTNJOLT` lines identical (values in the plugin README).

- Desktop (RC, worktree `GASP_jolt` at 9cb3541a, Ryzen 9 9900X): build OK in 200 s (Build.cs change included), 3/3 PASS in two
  processes, all six `GSTNJOLT` values identical to the laptop. J0 pass condition met.
- The rollback thread found why the type-4 world hash diverged: the GASP Blueprint calls TryFindFloor once per engine frame outside the
  fixed tick; `FGSTN_SimQuery::EndFrame` (n7diie d68dc68e) now keeps such queries out of every frame.

## Open
- J1-J4 next (SimQuery backend on Jolt, static level mirrored), then J5 dynamic bodies, J6 hitscan walls.

ESITO: PASS J0 built and tested on laptop and desktop, the same hashes bit for bit
SUBAGENTI: 0
COSTO: ~8 $ (estimate) | ~55 min laptop, ~5 min desktop | 0
