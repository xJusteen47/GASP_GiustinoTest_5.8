# GSTNSimPhysics

Deterministic physics for the rollback simulation: [Jolt Physics](https://github.com/jrouwe/JoltPhysics) v5.3.0 (MIT, `Source/GSTNSimPhysics/ThirdParty/JoltPhysics/LICENSE`)
compiled inside the module with `JPH_CROSS_PLATFORM_DETERMINISTIC`, plus a small wrapper in Unreal units. Phase **J0** of the Jolt plan
(project files `fisica/jolt-piano-2026-11-28.md`): it proves the library builds in the project and gives the same bits on two machines.
Nothing in the game uses it yet. Experimental, `EnabledByDefault: false`; the project enables it in `GASP_Giustino2.uproject` so the tests run.

## What is here

| Piece | Where | What |
|---|---|---|
| Jolt sources | `Source/GSTNSimPhysics/ThirdParty/JoltPhysics/Jolt/` | Upstream v5.3.0 `Jolt/` folder unchanged, `Jolt.cmake` removed. Compiled by UBT as part of the module (no prebuilt library). |
| Build rules | `GSTNSimPhysics.Build.cs` | `JPH_CROSS_PLATFORM_DETERMINISTIC=1` (public: every unit that includes Jolt must agree), `FPSemantics Precise` (no compiler FMA contraction), no PCH, no unity. Engine modules only. |
| `FGSTN_JoltWorld` | `Public/GSTN_JoltWorld.h` | One `PhysicsSystem`, single-threaded job system, two layers (static, moving). Static boxes and triangle meshes, dynamic boxes and spheres, `Step`, ray cast, capsule and sphere sweeps, `HashState`, `SaveState`/`RestoreState` (Jolt's `StateRecorderImpl`). |
| Module | `Private/GSTNSimPhysicsModule.cpp` | Jolt's process-wide init (allocations through `FMemory`, `Trace` to `LogGSTNJolt`, factory, type registry). |
| Tests | `Private/Tests/GSTN_SimPhysicsTests.cpp` | `GSTNSimPhysics.*`, below. |

Axes and units: Unreal is cm, Z up; Jolt is m, Y up. A point maps as (X, Z, Y) / 100, a rotation as (-X, -Z, -Y, W) (the axis swap is a
reflection). Queries collide with back faces in J0, because the winding flips with the reflection and is not checked yet.

## Tests and the cross-machine check

- `GSTNSimPhysics.Determinism.QueryHash`: a fixed level (floor, walls, 40 seeded boxes, a mesh ramp), 10000 seeded rays and sweeps, hash of
  every hit field. Two worlds in one run must agree; more than 3000 queries must hit.
- `GSTNSimPhysics.Determinism.SimHash`: the same level plus 30 falling boxes and spheres, 300 steps at 1/60 s; hash after 60 and 300 steps.
- `GSTNSimPhysics.Rollback.SaveRestore`: save at step 60, run 30, restore, run the same 30: same hash.

Each test logs `GSTNJOLT <name> 0x<hash>`. The J0 pass is the same lines in the logs of the desktop and the laptop (and of a Development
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
```

## Not yet

- Use from the simulation (J1-J4: the SimQuery backend on Jolt, the level's static colliders mirrored into Jolt), dynamic bodies in the
  rollback (J5), hitscan walls (J6). Lag compensation never rewinds the Jolt world (plan section 13).
- Jolt assertions, profiler and debug renderer are off (`JPH_ENABLE_ASSERTS`, `JPH_PROFILE_ENABLED`, `JPH_DEBUG_RENDERER` not defined).
