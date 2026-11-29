# Step cost round 2 (2026-11-29 night, laptop via Remote Control, worktree GASP_Giustino2_r70)

Branch `claude/project-thread-1xhodw` (second PR of the thread, after #70). Audit: `docs/notes/perf-step-audit-2026-11-28.md` §7.

- Owner asked to proceed with the audit's optimizations overnight. Both machines were queued all night (desktop reserved for other
  threads), so the measurements are on the laptop (i7-10870H, 16 GB), main 4f6185bb vs branch, hub, 11 pawns, 2 min, ~7300 steps each.
- Kept: combat history as a real ring (audit item 3). Combat model 0.694 -> 0.611 ms per step (-12 %, steady in every 30 s window).
  New test `GSTNCombat.NP.SnapshotExt.HistoryRingWrapsAndResimulates` (class renamed: the first name clashed with a GSTNInputCore test and
  never registered).
- Dropped: tag map Reset (item 5): -0.002 ms per step, not worth a fork change while the harness was unclear.
- Not done: task data reuse (item 4, small, needs an audit of every task type's write), skip unchanged ability state (item 1, needs a dirty
  flag on every ASC write path or a copy-on-write sync layout: too risky unattended), Mover Blueprint producers (item 2, GASP Blueprint
  and locomotion is the owner's work today), hub dummies on demand (item 7, changes playtest content).
- Found: the two ProduceInput / GenerateWalkMove calls per pawn per step are not a double run: the Mover input producers are the
  character Blueprint plus `UGSTN_CombatSimComponent` (~0.001 ms), and GenerateWalkMove is the Blueprint override plus its Parent call.
- Found: `GSTN_RunPresentation` component tick costs ~3.3 ms per frame on the laptop (0.29 ms per pawn per frame), half of the
  simulation: the next thing to look at, with the locomotion work.
- Laptop as the slow machine: 0.33 ms per pawn per step (desktop 0.17 at the audit, Mover ~2.5x), 38 fps in PIE, 2 steps of 11 pawns 8.7 ms.
- Tests on the branch: 38/39 PASS (SnapshotExt, Hits.LagComp, Snapshot/Clock/Tick/Victim/Requests, System.AbilitySystem, input ring);
  `Test_GameplayCues` fails the same on main (pre-existing).
- Harness (`L_Test_Combat`, listen 3, wrapper because batch_driver times out on abilities and forced_rollback): combat_spike passes its
  11 checks; CMP 5/6 (cm) and hitstop reds on both builds; the branch run (then with the tag change) had 3-6 unexplained `asc`
  reconciles in 3 of 5 runs vs 0 in 2 main runs. The branch now has no ability system change; worth 5+ runs per side on the desktop
  with `_scratch/flicker/fase8_laptop/f8_harness.py`. `Effect.PeriodTimeMS` reconciles 400-500 times per scenario on main too: separate issue.
- Laptop: r70 left detached on be5e32c2 (built), PlayNetMode back to Standalone, lock released at 05:46Z with the queue lines kept.
  Traces, logs, scripts, RIASSUNTO.md: `Documents/Unreal Projects/_scratch/flicker/fase8_laptop/`.

ESITO: PASS ring della storia combat (-12 % combat per step), resto dell'audit rimandato con motivo; harness da ripetere sul fisso
SUBAGENTI: 0
COSTO: ~8 $ | ~100 min laptop | 0
