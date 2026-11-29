# Handover jolt-a1a2-lagcomp-4a: query facade complete (A1, A2), view delay in the input (4A), rewind caps (2026-11-28)

Branch `claude/project-thread-m49hnv`, started on `claude/project-thread-n7diie` 3de78292, main merged in at 21dd4495 (after PR #69).
Thread "Integrare Jolt per fisica deterministica". Plan: project files `fisica/jolt-piano-2026-11-28.md` (owner choices 1A 2B; §13 lag
compensation 4A; rewind cap 5A, raised to 350 ms after measuring). Desktop worktree `GASP_jolt` (never `_ue59`).

## What
- A1 (b9c5d7ab): `IGSTN_SimQueryBackend` behind `FGSTN_SimQuery` (Chaos by default, `SetBackend` for Jolt), plus
  `SweepTestByObjectType`, `ComponentOverlapMultiByChannel`, `MoveComponent`, all in the per-frame hash. Link grab spin wall mask routed.
- A2 (b9c5d7ab): Mover scene query hook `UE::Mover::IMoverSceneQueryHook` (`Plugins/EngineOverrides/Mover`, marked GAS-NPP fork, README
  table row); move sweep, floor checks, step sweeps, encroachment overlaps call it. GSTNCombatNP installs `FGSTN_MoverSimQueryHook` ->
  `FGSTN_SimQuery`. Not routed: AsyncNavWalkingMode, `FBodyInstance::OverlapTest` in the MTD.
- 4A (59c078ad): `FGSTN_InputViewContext` (ms of view delay, context of the command, not device input) in `FGSTN_InputCmd`;
  `bRemoteView` in the input profile loadout extension (PayloadVersion 2, v1 readable) replaces the network role check; rewind time =
  step time - command delay.
- Caps (b87b7de8, 30f7333b): fighters `MaxRewindMsPvP` 350 ms, minions (provider entities) `MaxRewindMs` 400 ms, per entity in
  `BuildOverlay`.

## Results (desktop, RC session, logs in `GASP_jolt/Saved/Logs/ci/`, reports in `GASP_jolt/Saved/R31/`)
- b9c5d7ab: build OK; GSTNInput+GSTNCombat 880/880 (`test.log`, Check-TestLog); SUITE_DEFAULT 38/50, same reds as base 3de78292
  (`report-jolt_default.txt`, `report-base_default.txt`); with `gstn.SimQuery.Hash 1` Mover queries enter the per-frame count.
- 59c078ad: build OK first try; 884/884 (`test_lc.log`); suite no new reds (`report-lc_default.txt`).
- 21dd4495: build OK; GSTNInput+GSTNCombat+GSTNMinion 998/998 (`test_r3.log`); hit_lagcomp applied 309 ms, cap 350; hit_basic 15/15,
  hit_host 10/10; suite 36/50: 10 known reds + flaky hit_on_wall_hit + dodge_feet, which fails the same on pure main e286af53
  (`report-main_dodge.txt`), so it is from main.

## Open
- minion_lagcomp is flaky before 4A too: base b9c5d7ab 4/5, 21dd4495 3/5 (`b9_minion1-5.log`, `r3_minion1-5.log`). Cancelled flashes come
  (a) from view delays of 403-414 ms clipped at the 400 ms ring and (b) on dead-reckoned puppets (tier 1-2) where the client's view is an
  extrapolation. Options for a later thread: tolerate <= 2-3 cancelled out of ~20-30 predicted, or rewind minions to what the puppet showed.
- The fork logs "Desired Lag Compensation Rewind Exceeded Supported ping" at 60/15: view delay swings 290-415 ms, near the 400 ms ring.
- Expected-delay cap (host's estimate + margin) not done: needs the connection's ping outside the tick (TODO in `GSTN_LagCompensation.h`).
- Pose source still the fork's actor rewind; §13.3 point 4 wants the combat ring only.
- Next phases: A3 per-frame state hash + cross-machine compare (with F8 of the rollback thread), then J0 Jolt spike.

ESITO: PASS A1, A2, 4A built and tested on the desktop, no new reds; minion_lagcomp flaky also before 4A
SUBAGENTI: 3, plan and lag comp study and 4A code, Opus
COSTO: ~25 $ (estimate) | ~150 min desktop | 0
