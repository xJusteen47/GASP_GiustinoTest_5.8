# Handover diag-reconcile-burst: Mover reconcile bursts and first-PIE reconciles in combat_spike (2026-11-29)

Branch `claude/diag-reconcile-burst` from main 4f6185bb. Diagnosis thread (rule 2) after the A/B main vs PR #71
(`_scratch/render-interp/AB_main_vs_71.txt`): combat_spike on L_Test_Combat, listen 3 players, 0 % loss, PASS 4/10 on both builds,
Mover bursts of 66-69 unexplained reconciles with the hitstop check failing (3/10), every first PIE failing on 8-13 combat/asc reconciles.

## Root causes (two, neither in the netcode)
1. **Mover bursts = two pawns on one PlayerStart.** `BP_GASNPP_TestCharacter`'s capsule is a Blueprint component: the class default object has
   no root (probe in PIE: `cdo root None`), so `AGameModeBase::ChoosePlayerStart`'s `EncroachingBlockingGeometry` test has nothing to test and
   every start looks free. Starts are picked at random among the 3 of L_Test_Combat ((0, ±300), (-300, 0)); two or three pawns often land on
   one, pushed ~24 cm apart and still interpenetrating. Every burst run in the A/B logs shows it: the walker (client 1) behind the other pawn on
   the same start pushes it along the whole walk (server Loc of the idle pawn creeps +1 cm/frame with Vel 0); its owner cannot predict the push
   (it sees the pusher interpolated in the past) and reconciles every few frames, and the pushed walker moves 7-12 cm inside the hitstop window.
   The A/B driver calls the scenarios directly, without the lane reset that `run_suite` does, so it inherited the random spawn.
2. **First-PIE combat/asc reconciles = offset changes the log hid.** `ReconcileFromInputOffset` is logged through `UE_NP_LOG_THROTTLED`
   (89249740): one line per second per call site, shared by every client world of the process. A startup hitch moves the offset of both
   clients within 1 s (37->38->39->40 in A1), the second line is dropped, and `report_reconciles` cannot explain its mismatches.
   Lead 1 of the rollback thread (MaxFixedStepsPerFrame / offset settling) is not it: the drivers set `np.MaxFixedStepsPerFrame 0`, and the
   offset changes are the expected one-per-hitch resyncs (testing.md). No bisect was needed.

## Fix (commits on the branch)
- Fork, `NetworkPredictionWorldManager.cpp`: with `np.PrintReconciles` on, every offset change is logged (throttled otherwise, as before).
  No sim tick is altered.
- Harness: `pawn_overlaps()`, combat_spike check "pawns start apart", warning in abilities / forced_rollback, `reset_starts()` (each pawn on
  its own PlayerStart, for direct calls). `reset_lanes()` is not the answer for a random spawn: lane 1 from (-300, 0) is (-1800, 0) and the
  walk falls there (3 of 5 second PIEs). testing.md updated.

## Verification (desktop, worktree 3dyy2t at cdbb6fa8 built, driver `_scratch/render-interp/ab3_driver.py`, `run_ab3.ps1`, tags V_*)
- V_R0 (no reset): probe `starts [(0,-300),(0,300),(-300,0)]`, `cdo root None`, all 3 pawns spawned on (-300, 0); run 1 = burst (67 Mover,
  spread 9.5 cm) and the new check fails with the reason; run 2 (pawns apart) PASS, 0 unexplained.
- V_S1..S5 (reset_lanes, 10 runs): **first PIE 5/5 PASS, 0 combat/asc unexplained** (was 0/5); no burst over 13. The 3 bad second PIEs are the
  lane-1 fall above (Falling on both copies, remote pawns out of relevancy, one hitstop spread 18 cm), which led to `reset_starts`.
- `reset_starts` itself is not run in PIE yet (written after the lock was released): next desktop slot, 5 sessions x 2 combat_spike with
  `m.reset_starts()` + `lanes_settled` before the scenario (ab3 driver, swap the reset call). Pass = 10/10 PASS, 0 unexplained ours.

## Open (owner decision)
- The game spawn bug is real for multiplayer, not only for the test: with a Blueprint-root pawn ChoosePlayerStart never sees a start as
  occupied. Options: a GSTN GameMode base overriding ChoosePlayerStart (test the capsule from the pawn's component template, or the other
  pawns' distance), or a native capsule root on the pawn base class. Not done: GameMode / pawn base are architecture.

ESITO: PARZIALE root cause found and verified on the desktop (spawn on one PlayerStart; throttled offset log), fix on the branch, reset_starts still to run in PIE
SUBAGENTI: 0
COSTO: ~12 $ (estimate) | ~15 min desktop editor, ~1 min build | 0
