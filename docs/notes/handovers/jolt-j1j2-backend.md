# Handover jolt-j1j2-backend: the static level in Jolt and the Jolt backend of the query facade (2026-11-29)

Branch `claude/project-thread-m49hnv` (main + J0 at 4f6185bb). Thread "Integrare Jolt per fisica deterministica". Plan: project files
`fisica/jolt-piano-2026-11-28.md` §4.1, §4.3, §9 J1 and J2. Previous handover: `jolt-j0-spike.md`. Written on a machine with no Unreal:
**not built, not run**.

## What
- `GSTNSimPhysics` (Jolt module, still engine-only): `FGSTN_JoltScene` (`Public/GSTN_JoltScene.h`), a Jolt system of static bodies with
  one object layer per collision channel; UE's filter rule (min of the two responses, ignore lists, `bIgnoreTouches`/`bIgnoreBlocks`,
  object-type bitfield); Test/Single/Multi traces and sweeps and overlaps with UE's `FHitResult` conventions (start penetrating from Jolt's
  deepest point, Normal opposing the sweep, ImpactNormal the surface); multi results sorted by time, body index, sub-shape; scene hash;
  the body setup -> shapes conversion with UE's non-uniform scale rules; MoveComponent's pull-back and blocking-hit choice as pure
  functions. The unit conversions moved to `Private/GSTN_JoltConvert.h`, J0's exact expressions (J0 hashes must not move).
- New module `GSTNSimPhysicsQuery` (same plugin, GSTNCore + GSTNSimPhysics): `FGSTN_SimPhysicsWorldScene` (level copy of a world, stable
  order, body table to `TWeakObjectPtr` components, every `IGSTN_SimQueryBackend` method on Jolt incl. MoveComponent), the per-world
  switch `FGSTN_SimPhysicsBackend` installed once at module startup, cvar `gstn.SimQuery.Backend` 0/1/2 read at world begin play
  (`UGSTN_SimPhysicsSubsystem`), compare mode logging differences over 0.5 cm / 2 degrees / component / hit.
- `GSTNCore`: one accessor, `FGSTN_SimQuery::GetChaosBackend()`, so the switch forwards mode-0 worlds to the unchanged Chaos backend.
- `Tools/Modules/check_modules.py` check 5: GSTNSimPhysics lists no GSTN module, GSTNSimPhysicsQuery only GSTNCore and GSTNSimPhysics
  (still 24 old failures elsewhere, none new).
- Tests: `GSTNSimPhysics.Scene.*` (6, no world) and `GSTNSimPhysics.Query.*` (2, throwaway world, Jolt against Chaos).
- Docs: plugin README (J1/J2 sections, what is skipped), `Plugins/README.md` row.

## Decisions
- Runtime build of the scene instead of the editor bake (same cooked assets + deterministic shape building = same bytes; the logged
  hash proves it; the bake stays the fallback).
- One Jolt body per collision element (no compound shapes): hits map to a body index without decoding sub-shape ids.
- Triangle meshes (complex as simple) and landscapes are skipped with a warning listing them: no reliable runtime triangle source
  for PIE and cooked was found without an internal Chaos type.
- Overlap events are not updated by the Jolt MoveComponent (the simulation never reads them).

## To check at the build (engine APIs not verifiable here)
`FKShapeElem::GetCollisionEnabled`, `UBodySetup::GetCollisionTraceFlag`, `UPrimitiveComponent::GetMoveIgnoreComponents`,
`FCollisionQueryParams::GetIgnoredSourceObjects` element type (uint32), `FHitResult(FVector, FVector)` constructor,
`TestEqual` with `FString`-free messages. Jolt: `JPH::ConvexHullShapeSettings(Array<Vec3>, 0.f)`, zero convex radius boxes.

## Open
- Build on the desktop; run `GSTNSimPhysics.` (J0 values must be unchanged, new `GSTNJOLT SceneHash` value to record on both machines).
- PIE with `gstn.SimQuery.Backend 2` on `L_Test_Combat` and the main map: read the compare log; then the harness with backend 1 (J2 pass).
- The mode must come from the rollback handshake (F1) before matches; TODO in `GSTN_SimPhysicsBackend.h`.
- J3 kinematic bodies (pawns, minions, platforms), landscapes, triangle meshes, streamed levels.

ESITO: written, not built (no Unreal on this machine)
SUBAGENTI: 0
COSTO: ~6 $ (estimate) | ~60 min | 0
