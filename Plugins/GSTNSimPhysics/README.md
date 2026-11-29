# GSTNSimPhysics

Deterministic physics for the rollback simulation: [Jolt Physics](https://github.com/jrouwe/JoltPhysics) v5.3.0 (MIT, `Source/GSTNSimPhysics/ThirdParty/JoltPhysics/LICENSE`)
compiled inside the module with `JPH_CROSS_PLATFORM_DETERMINISTIC`, plus wrappers in Unreal units. Jolt plan (project files
`fisica/jolt-piano-2026-11-28.md`): **J0** proved the library builds in the project and gives the same bits on two machines; **J1/J2**
copy a game world's static collision into Jolt and let Jolt answer the simulation's query facade (`FGSTN_SimQuery`), per world, behind
the cvar `gstn.SimQuery.Backend` (default 0: Chaos, nothing changes). Experimental, `EnabledByDefault: false`; the project enables it in
`GASP_Giustino2.uproject` so the tests run.

## What is here

| Piece | Where | What |
|---|---|---|
| Jolt sources | `Source/GSTNSimPhysics/ThirdParty/JoltPhysics/Jolt/` | Upstream v5.3.0 `Jolt/` folder unchanged, `Jolt.cmake` removed. Compiled by UBT as part of the module (no prebuilt library). |
| Build rules | `GSTNSimPhysics.Build.cs` | `JPH_CROSS_PLATFORM_DETERMINISTIC=1` (public: every unit that includes Jolt must agree), `FPSemantics Precise` (no compiler FMA contraction), no PCH, no unity. Engine modules only. |
| `FGSTN_JoltWorld` | `Public/GSTN_JoltWorld.h` | One `PhysicsSystem`, single-threaded job system, two layers (static, moving). Static boxes and triangle meshes, dynamic boxes and spheres, `Step`, ray cast, capsule and sphere sweeps, `HashState`, `SaveState`/`RestoreState` (Jolt's `StateRecorderImpl`). |
| Module | `Private/GSTNSimPhysicsModule.cpp` | Jolt's process-wide init (allocations through `FMemory`, `Trace` to `LogGSTNJolt`, factory, type registry). |
| Tests (J0) | `Private/Tests/GSTN_SimPhysicsTests.cpp` | `GSTNSimPhysics.Determinism.*`, `GSTNSimPhysics.Rollback.*`, below. |
| `FGSTN_JoltScene` (J1/J2) | `Public/GSTN_JoltScene.h` | A Jolt system of static bodies only, one object layer per collision channel, UE's filter rule and UE's result conventions (below). Unreal types only in its API. |
| Tests (J1/J2) | `Private/Tests/GSTN_JoltSceneTests.cpp` | `GSTNSimPhysics.Scene.*`: filter table, ray/sweep/overlap answers on a hand-built scene, multi order, MoveComponent math, body setup shapes, scene hash. |
| Module `GSTNSimPhysicsQuery` (J1/J2) | `Source/GSTNSimPhysicsQuery/` | The level copy of a world (`FGSTN_SimPhysicsWorldScene`), the per-world switch installed in the facade (`FGSTN_SimPhysicsBackend`), the world subsystem that builds the copy at begin play. Depends on GSTNCore and GSTNSimPhysics. |
| Tests (world) | `Source/GSTNSimPhysicsQuery/Private/Tests/` | `GSTNSimPhysics.Query.*`: the copy of a throwaway world, and Jolt against Chaos on it (ray, capsule sweep, MoveComponent). |

Two modules because every Jolt type must stay in `GSTNSimPhysics`: Jolt's classes have no export macro unless built as a shared library,
so another module (another DLL in an editor build) cannot link to them. `GSTNSimPhysics` lists engine modules only; `GSTNSimPhysicsQuery`
adds `GSTNCore` (the facade) and `GSTNSimPhysics`. Both rules are in `Tools/Modules/check_modules.py` (check 5).

Axes and units: Unreal is cm, Z up; Jolt is m, Y up. A point maps as (X, Z, Y) / 100, a rotation as (-X, -Z, -Y, W) (the axis swap is a
reflection), in one place (`Private/GSTN_JoltConvert.h`, shared by J0 and J1/J2 with J0's exact expressions). Queries collide with back
faces of triangles, because the winding flips with the reflection and is not checked yet.

## Tests and the cross-machine check

- `GSTNSimPhysics.Determinism.QueryHash`: a fixed level (floor, walls, 40 seeded boxes, a mesh ramp), 10000 seeded rays and sweeps, hash of
  every hit field. Two worlds in one run must agree; more than 3000 queries must hit.
- `GSTNSimPhysics.Determinism.SimHash`: the same level plus 30 falling boxes and spheres, 300 steps at 1/60 s; hash after 60 and 300 steps.
- `GSTNSimPhysics.Rollback.SaveRestore`: save at step 60, run 30, restore, run the same 30: same hash.

Each test logs `GSTNJOLT <name> 0x<hash>` (J1 adds `GSTNJOLT SceneHash`, from `GSTNSimPhysics.Scene.Hash`: no reference value yet). The J0 pass is the same lines in the logs of the desktop and the laptop (and of a Development
and a DebugGame build): `grep GSTNJOLT` both logs and compare.

Reference values, Development editor, 2026-11-28/29: identical in two runs on the laptop and two runs on the desktop (AMD Ryzen 9 9900X), so
J0 passed across machines:

```
GSTNJOLT QueryHash 0xd97569d4
GSTNJOLT QueryHits 6072
GSTNJOLT SimHash60 0x390eb034
GSTNJOLT SimHash300 0x77f88e7d
GSTNJOLT SaveRestore 0xc8c1d569
GSTNJOLT StateBytes 6993
GSTNJOLT SceneHash 0xc4452651   (J2 Scene.Hash test, desktop 2026-11-29)
```

## J1: the static level in Jolt

At begin play of every game world (standalone, PIE, dedicated server and clients alike), when `gstn.SimQuery.Backend` is 1 or 2,
`UGSTN_SimPhysicsSubsystem` asks `FGSTN_SimPhysicsWorldScene::Build` for a copy of the world's static collision:

- **What:** every `UPrimitiveComponent` that is registered, has query collision, is not Movable (Static and Stationary are copied) and does
  not simulate physics. From its body setup's simple collision (`AggGeom`): boxes, spheres, sphyls (Jolt capsules), convex elements (Jolt
  convex hulls from `VertexData`). One Jolt body per element; an instanced static mesh gives each instance its own bodies, with the
  instance index as `FHitResult::Item`.
- **Scale:** baked into the shapes (no Jolt `ScaledShape`), with UE's own rules for non-uniform scale: a sphere takes the smallest
  absolute scale, a box scales its extents per component axis, a sphyl takes max(X, Y) for the radius and Z for the length, convex
  points are scaled exactly. Static shapes have no convex radius (UE's boxes have sharp edges).
- **Order:** components sorted by actor path (PIE prefix removed) then component name, never iteration order; then instance, then element
  (spheres, boxes, sphyls, convexes). Body index = Jolt user data = index into a table body -> `TWeakObjectPtr` of the component and its
  actor. No pointer or id is ever hashed.
- **Hash:** logged once per world, `GSTNSimPhysics: scene <map> hash <08x> bodies <n> skipped <k>`. It covers, per body, object type,
  responses, shape type, the shape's numbers as Jolt holds them and the body's position and rotation (FNV-1a, bit exact, like J0's
  `HashState`). The same line on two machines must carry the same hash: compare it before anything else.
- **Runtime build, not the plan's editor bake.** The same cooked assets on every machine and Jolt's deterministic shape building should give
  the same bytes, and the hash proves it. If hashes ever differ between machines, the editor bake of plan section 4.3 (Jolt's binary
  serialisation saved next to the map) is the fallback.
- **Skipped** (counted in `skipped`, listed once in a warning): components whose collision is *complex as simple* (below), tapered capsules
  and level sets, convex hulls Jolt rejects. Components with *no* simple collision and the default trace flag are not counted: Chaos's
  simple queries do not see them either.
- **Triangle meshes (complex as simple): still skipped, on purpose.** Jolt would take them as a `MeshShape` (the landscape mesh mode
  already builds one), but no source of the triangles is the same on every machine that runs the simulation:
  - `UStaticMesh::GetRenderData()` LOD0 positions and indices: the CPU copy exists in the editor, in a cooked client only with
    `bAllowCPUAccess`, and a dedicated server may not load render data at all. It is also the render LOD, not the collision one
    (`LODForCollision`, sections with collision off), so it can differ from what Chaos queries hit.
  - `IInterface_CollisionDataProvider::GetPhysicsTriMeshData` (`UStaticMesh`): reads the same render data outside the editor, same limits.
  - `UBodySetup::TriMeshGeometries` (the cooked Chaos triangle meshes, present everywhere): the right data, but `Chaos::FTriangleMeshImplicitObject`
    and its particle and index buffer accessors changed between engine versions (pointer type in 5.4, accessor names), so code against it
    cannot be written blind; to try on the desktop with the 5.9 headers open. Sampling with traces, as for landscapes, does not work for
    arbitrary meshes.
  On DefaultLevel nothing is complex as simple (the J2 run skipped only the landscape), so this waits until a map needs it; the
  `skipped` warning names every such component.
- **Not in the copy yet (J3):** anything Movable: pawn capsules, minions, platforms, doors, physics bodies. With backend 1 nothing sees them
  (pawn against pawn, standing on a platform); backend 2 shows where that matters. Levels streamed in after begin play are not copied.

## J2: the Jolt backend of the facade

`GSTNSimPhysicsQuery` installs one backend in `FGSTN_SimQuery` at module startup (`SetBackend` is process-wide, and PIE runs the server and
its clients in one process). For every query it looks up the query's world:

| `gstn.SimQuery.Backend` when the world began play | Who answers |
|---|---|
| `0` (default) | Chaos (`FGSTN_SimQuery::GetChaosBackend()`), no scene is built: identical to today |
| `1` | Jolt, from the world's static copy |
| `2` (development) | Chaos answers; Jolt is asked the same query and each difference is logged with the query (`GSTNSimPhysics compare [...]`): hit vs no hit, distance over 0.5 cm, normal over 2 degrees, a different component, start penetrating or not; for moves, an end location over 0.5 cm apart. Totals at the end of the world. |

The cvar is read once per world at begin play, never per query. **TODO before matches use it:** the mode must travel with the rollback
thread's settings handshake (F1), the same on host and clients; a free cvar can split the simulation.

Rules the Jolt answers follow (`FGSTN_JoltScene`, `FGSTN_SimPhysicsWorldScene`):

- **Filters:** object layer = the body's object type. By channel, the response is the smaller of the body's response to the query channel
  and the query's response to the body's object type (Ignore < Overlap < Block), as UE's query filter. By object type, every body whose
  type is in `FCollisionObjectQueryParams` blocks (an object-type overlap reports plain overlaps, `bBlockingHit` false). Ignored
  components and actors (`GetIgnoredComponents`, `GetIgnoredSourceObjects`), `bIgnoreTouches` and `bIgnoreBlocks` are honoured;
  `IgnoreMask` is not, and `bTraceComplex` does nothing (no complex geometry in the scene).
- **Test / Single / Multi:** Test = any blocking hit. Single = the closest blocking hit (touches never). Multi = touches up to and including
  the first blocking hit, sorted by time, then body index, then sub-shape id (several blocking hits at the same time, e.g. two walls a
  shape starts inside of, are all kept). Overlaps: each component (and instance) once, in body order; returns whether one blocks.
- **FHitResult:** `bBlockingHit`, `bStartPenetrating`, `Time`, `Distance`, `Location` (the shape's centre at the hit; the impact point for a
  line), `ImpactPoint` (on the body), `Normal` (opposes the sweep: from the impact toward the shape's centre), `ImpactNormal` (the body's
  surface normal there), `PenetrationDepth`, `TraceStart`/`TraceEnd`, `Component`, `HitObjectHandle` (the owning actor), `Item` (instance
  index or `INDEX_NONE`), `PhysMaterial` (the component body's simple material, only with `bReturnPhysicalMaterial`, as UE). `FaceIndex`
  stays `INDEX_NONE`, `BoneName` none.
- **Start penetrating:** a shape that starts inside a body is always reported (whichever way it moves), with `bStartPenetrating`, `Time` 0,
  `Location` = start, `Normal` = `ImpactNormal` = the way out (Jolt's deepest-point penetration axis) and `PenetrationDepth`. A line that
  starts inside a convex reports time 0 with the normal back along the line (not checked against a Chaos reference: backend 2 will say).
  A zero-length line hits nothing, as in UE.
- **MoveComponent:** the component's `GetCollisionShape` swept from its location by `Delta` with its current rotation, its object type and
  responses, ignoring its owner, itself and its MoveIgnore lists; every hit pulled back like the engine's `PullBackHit` (10 % of the move
  clamped to 0.1..1 cm, plus 0.1 % of the move); the blocking hit chosen as `MoveComponentImpl` does (start-penetrating hits the move
  leaves are ignored, else the most opposed one, else the first hit; `MOVECOMP_IgnoreBases`, `ShouldComponentIgnoreHitResult`); moves under
  `4 * UE_KINDA_SMALL_NUMBER` stay put. Then `SetWorldLocationAndRotation` with no sweep and the caller's teleport type. **Overlap events
  are not updated** (no begin/end overlap, no `UpdateOverlaps`): the simulation does not read them, and the scene has no moving bodies yet.
  `MOVECOMP_SkipPhysicsMove` is ignored.
- `ComponentOverlapMultiByChannel` uses `GetCollisionShape` (exact for capsules, spheres, boxes; the bounds box for anything else).

## Not yet

- J3: kinematic bodies (platforms from the pose point, pawn and minion capsules) in the Jolt scene. J4: the determinism run with backend 1
  (A3 with Jolt) on desktop and laptop. J5 dynamic bodies in the rollback, J6 hitscan walls. Lag compensation never rewinds the Jolt world
  (plan section 13).
- J2's pass condition (whole harness with backend 1, backend 2 with no differences over tolerance) and the mode in the rollback handshake.
- J1 opens: triangle meshes (complex as simple, see J1), streamed levels, the Chaos-vs-Jolt validator in the editor (plan 4.3; backend
  2 is the runtime half of it).
- Jolt assertions, profiler and debug renderer are off (`JPH_ENABLE_ASSERTS`, `JPH_PROFILE_ENABLED`, `JPH_DEBUG_RENDERER` not defined).
