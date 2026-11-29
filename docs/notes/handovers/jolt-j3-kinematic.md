# Handover jolt-j3-kinematic: landscapes, kinematic bodies and the trimesh decision (2026-11-29)

Branch `claude/project-thread-m49hnv` (on top of 1f0845cb, PR #78; these commits are local and wait for #78 to merge before the push).
Thread "Integrare Jolt per fisica deterministica". Plan: project files `fisica/jolt-piano-2026-11-28.md` §9 J1 (opens) and J3. Previous
handover: `jolt-j1j2-backend.md`. Written on a machine with no Unreal: **not built, not run**.

## What
- d3f2c053 Landscapes: each `ULandscapeHeightfieldCollisionComponent` (by class name, no Landscape dependency) becomes a Jolt
  `HeightFieldShape` (or a `MeshShape` of the same triangles with `gstn.SimPhysics.LandscapeMesh 1`). Heights sampled with one vertical
  `LineTraceComponent` per collision grid vertex against the component's own Chaos body (runtime-safe: PIE, cooked, dedicated server),
  rounded to 1/128 local unit; grid size and scale (`CollisionSizeQuads`, `CollisionScale`) by reflection, bounds as fallback. Row-major
  samples, hash covers every sample. Test `GSTNSimPhysics.Scene.HeightField` (downward ray on a turned ramp: height and normal, both modes;
  a hole; hash).
- 483bf831 Complex-as-simple triangle meshes stay skipped: no triangle source is the same in PIE, cooked clients and a dedicated server
  (render data needs CPU access and is the render LOD; `TriMeshGeometries` is the right data but its Chaos accessors changed between
  versions and cannot be written blind). README J1 lists the options.
- 639c30c5 J3 kinematic bodies: Movable, registered, query-collision, non-simulating, non-skinned components (pawn and minion capsules,
  platforms, doors) get kinematic Jolt bodies. `FGSTN_JoltScene` gains add/move/reshape/refilter/remove, `GetKinematicHash`; indices never
  reused. GSTNCore: `FGSTN_SimQuery::OnBeginFrame()` delegate broadcast from `BeginFrame` (nothing else changes for backend 0). Sync at
  BeginFrame, right after MoveComponent, lazily before each query (exact transform compare). New actors through `OnActorSpawned`, gone
  components dropped at the next refresh. Tests `GSTNSimPhysics.Scene.Kinematic` and `GSTNSimPhysics.Query.Kinematic`; LevelCopy checks
  that the test's Movable ball is now kinematic.
- Docs: plugin README (landscape bullet, trimesh bullet, J3 section, cvars, Not yet), `Plugins/README.md` row (J0-J3).

## Decisions
- Landscape heights from traces, not from `CollisionHeightData` (editor-only) or Chaos's height field (internal type): what Jolt holds is
  what Chaos hits. Default height field (compact, about 0.4 cm per unit of slope at 1 m spacing), mesh as the precise fallback.
- Holes approximate: only vertices whose every cell is a hole lose collision (Jolt drops the triangles that use them).
- Kinematic detection by component properties only (no GSTNPlatform, no Mover). Body order = discovery order (sorted per refresh);
  deterministic across machines for the level's movers, for spawned actors only if spawn order matches (J4 check).
- Static scene hash unchanged for the old shape types (same bytes); kinematic bodies have their own per-frame hash.
- `using namespace` removed from file scope in `GSTN_SimPhysicsBackend.cpp` (unity build).

## Engine APIs not verified against the 5.9 headers
- The UPROPERTY names `CollisionSizeQuads` and `CollisionScale` on the landscape collision component (the code warns and falls back to
  the bounds if they are missing).
- `UPrimitiveComponent::LineTraceComponent` on a landscape collision component in a dedicated server and cooked build (should work: the
  body exists for queries).
- `UWorld::AddOnActorSpawnedHandler` called through a `const_cast` of the world the scene was built from.
- `UShapeComponent::GetBodySetup()` refreshing the body setup after a capsule resize (the shape extent is compared too, so a stale setup
  is still caught).
- `TWeakObjectPtr::Get` on components during world teardown; reading `Mobility` directly (public member in 5.x).
- That Chaos splits landscape cells along the same diagonal as Jolt ((x,y)-(x+1,y+1)): backend 2 on a sloped landscape will say.

## Open (J4 and after)
- Build, `GSTNSimPhysics.*` (the six J0 values and `SceneHash 0xc4452651` must not move), PIE hit_basic with backend 2 on DefaultLevel
  (the 64 landscape pieces should now be in the copy: `skipped 0`, `landscapes 64 as heightfield`).
- J4: determinism run with backend 1 on desktop and laptop; kinematic hash in the per-frame hash; body order of spawned actors across
  machines; ties after the broadphase rebuild; landscape precision in compare mode; the backend mode in the rollback handshake (F1).
- Partial landscape holes, landscape layer materials, skinned meshes, complex-as-simple meshes, streamed levels.

ESITO: written, not built (landscape height fields, J3 kinematic bodies, trimesh decision; 3 code commits + docs)
SUBAGENTI: 0
COSTO: ~10 $ (estimate) | 0 min desktop | 0
