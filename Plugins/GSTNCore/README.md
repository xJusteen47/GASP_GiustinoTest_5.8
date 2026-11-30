# GSTNCore

Shared helpers of the GSTN plugins: code that two or more plugins need, kept in one place instead of duplicated
([modularity-and-tags.md](../../docs/architecture/modularity-and-tags.md) §3.6, layer L2). Pure: no GAS, no Network
Prediction, no Mover, and no edge to any other GSTN plugin, so every plugin may depend on it without a cycle.

Status: **experimental (0.1)**, `EnabledByDefault: true` (a plugin that needs it also lists it in its `.uplugin`). Created by M8 G2
([m8-minion.md](../../docs/architecture/plans/m8-minion.md), decision Q7 of 2026-11-03).

## Modules

| Module | State | What it is |
|---|---|---|
| `GSTNCore` | exists (Runtime, Default) | `Net/GSTN_PoseHistory.h`: `FGSTN_PoseSample`, `FGSTN_PoseHistory` (ring of the last 24 end-of-frame poses by simulation frame, re-simulation overwrites, velocity at a point from two consecutive frames). Covered by `GSTNCore.Net.*`. `GameRules/GSTN_GameRules.h` (GR-1): `UGSTN_GameRules` (data asset, one per mode or level, a piece per plugin), `UGSTN_GameRulesPiece` (base of a plugin's piece; its class defaults are that plugin's rules when no asset is active), `FGSTN_ActiveGameRules::GetPiece<T>()`, `UGSTN_GameRulesSubsystem` (server picks: URL `GameRules=<path>`, else an asset listing the level, else one listing the game mode, else defaults) and `AGSTN_GameRulesInfo` (replicates the choice, always relevant). First piece: `UGSTN_HeldRules` (GSTNHeld). |

`Sim/GSTN_SimQuery.h` (rollback plan, physics research 1A): `FGSTN_SimQuery`, the single entry point of the collision queries a
simulation tick makes (line traces, sweeps, overlaps; UWorld's signatures with the world first). Today it forwards to Chaos unchanged; it
is where a deterministic backend would answer if Chaos queries diverge between machines. `gstn.SimQuery.Hash 1` folds every query (inputs
and answer, bit for bit, summed so order does not matter) into a per-frame hash opened by `BeginFrame` (the world sim of `GSTNWorldSim`
calls it, first in each frame, and closes it after every model ticked the frame, so queries made outside the fixed tick count in no frame); `gstn.SimQuery.Dump [N]` logs the last N frames per world, to compare two machines; `gstn.SimQuery.LogFrame F` logs every query of frame F (all hashed values, hit component, engine frame, thread) as `SimQueryLog` lines, to diff two runs query by query. Simulation code calls
it; presentation, camera, animation, debug and editor code keep calling UWorld. Mover's own sweeps (`Plugins/EngineOverrides/Mover`, an
engine plugin that cannot list GSTNCore) reach it through Mover's scene query hook, installed by GSTNCombatNP (`FGSTN_MoverSimQueryHook`),
including the move of the updated component (`FGSTN_SimQuery::MoveComponent`). Who answers is an `IGSTN_SimQueryBackend`
(`FGSTN_SimQuery::SetBackend`; none set = the Chaos scene, also reachable as `GetChaosBackend()` for a backend that answers only some
worlds). The Jolt backend is in the GSTNSimPhysics plugin (module GSTNSimPhysicsQuery, cvar `gstn.SimQuery.Backend`, default Chaos).

Planned in `Net/` (M8 G2 and later, only when a second user exists): the quantizer and net item codec helpers, frame-stamp
reconstruction, the tier rate scheduler (many-enemies-replication.md §3.5).

## Dependencies

- Plugins: none.
- `GSTNCore` (`Build.cs`): Core, CoreUObject, Engine, AssetRegistry (GR-1, for the game rules). `Tools/Modules/check_modules.py` fails if it lists a GSTN module, the project module,
  GameplayAbilities, AbilitySystemSimulation, NetworkPrediction, Mover or UnrealEd.
- Used by: `GSTNPlatform` (`GSTNPlatformCore`, which keeps a redirect header `GSTN_PoseHistory.h`), `GSTNMinion` (from M8 G2), `GSTNHeld` (game rules piece, GR-1); `FGSTN_SimQuery` by `GSTNCombatNP`, `GSTNLinkNP`, `GSTNMinionRuntime`, `GSTNSpinDrillNP`, `GSTNWorldSim` and the project module.

## Gameplay tags

None.

## Extending and reuse

A plugin adds its gameplay factors to the game rules by deriving a `UGSTN_GameRulesPiece` (`config = <Plugin>` so the defaults stay in its own ini, not in Project Settings) with a static `Get()` that returns `FGSTN_ActiveGameRules::GetPiece<T>()`. Per-kit or per-object exceptions stay in the kit or object.

Add a helper here only when a second plugin needs it; until then it stays in the plugin that owns it. Include as
`"Net/GSTN_PoseHistory.h"`. To reuse in another project, copy the plugin folder: it needs nothing else.

## Tests

`GSTNHeld.Core.GameRules`: no asset = defaults, an asset's piece wins, an asset without the piece = defaults.

`GSTNCore.Net.PoseHistory.ResimOverwritesAndReset` (no world). The original `GSTNPlatform.Core.PoseHistory.*` tests stay in the
platform plugin and must keep passing: they prove the move changed nothing.
