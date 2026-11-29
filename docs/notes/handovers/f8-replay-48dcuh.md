# F8 input-only replay: first record and play on the laptop (2026-11-29)

Branch `claude/project-thread-48dcuh`, on top of `claude/project-thread-n7diie` 195878ff. Laptop, UE 5.9, worktree
`GASP_Giustino2_n7diie` (sample content via junctions to the main folder).

ESITO: replay works (liveWrites=0) but DIVERGED, for two causes outside the simulation's arithmetic: a query run once per engine frame (hypothesis c) and the client join offset.
SUBAGENTI: none.
COSTO: not measured (one thread, about 1 h of work plus 2 h waiting for the lock).

## Done
- Build OK (2069 s, first build of this worktree, no errors in F8/SimQuery files). Tests `GSTNWorldSim.Replay+GSTNCore`: PASS 5/5.
- `replay_f8_driver.py`: `REPLAY_MODE=play` starts the same PIE (DefaultLevel, listen host + 2 clients, begin play after 5 s, same
  readiness wait, net 60/15/0) with no scenario actions, stays in game for (last frame + 1) x step + `REPLAY_MARGIN` (15 s), frame count
  read from the file. `REPLAY_LOGFRAME` / `REPLAY_LOGFRAMES` set the SimQuery log.
- `gstn.SimQuery.LogFrames N` (GSTN_SimQuery.cpp): logs frames F..F+N-1, because the divergent frame moves from run to run.

## Results
- Record f8c (dash, hit_basic, REPLAY_WORLD=1): 10 streams, 1763 frames, 1 outside write: `GSTN_CombatSim#1` (client pawn) before
  frame 844 (f8d: 969, f8e: 842), i.e. during hit_basic. hit_basic itself FAILs in all recordings ("the move ran and nothing was hit").
- Play f8c: `RESULT DIVERGED hashes=19248 mismatches=13873 first=17 stream=world inputs=17486 missing=0 readErrors=0 events=11
  liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=6`; every stream ~1700 mismatches.
- Until frame ~90 the replayed world and host pawn hashes equal the recorded ones 6 frames earlier: the clients joined 6 frames
  later in the playback (offsetStreams=6; f8e: 4 frames), and everything depending on their pawns is shifted.
- f8e, queries of frames 1-40 logged in both runs: frames 1-18 identical. All queries on the game thread (no "worker"). Many sim
  frames run inside one engine frame (startup catch-up: record 7-18 in engine frame 176, 20-40 in 180). The world hash "B" frames are
  the last sim frame of each engine-frame batch: one extra Mover flat-base floor sweep (box rotated 45 deg,
  `FloorQueryUtils.cpp:256-261`) issued once per ENGINE frame, folded into whatever sim frame is current. Record frame 19 had it
  (engine frame 179 = frame 19 alone), play had it at 23 (engine frame 183 = 19..23): first divergence. Caller: the GASP Blueprint
  `SandboxCharacter_Mover` calls `TryFindFloor` (game-thread tick, outside the fixed tick).
- Hypotheses: (c) confirmed (engine frame, not worker); (a) and (b) not seen in frames 1-40.

## Round 2 (d68dc68e: HoldFixedTick, SimQuery EndFrame on OnPostFixedTick), 2026-11-29

ESITO: both round-1 causes fixed (frames 1-91 identical, offsetStreams=0); new cause: harness resets through Mover queued instant effects are not recorded.
SUBAGENTI: none.
COSTO: not measured (incremental build 487 s, 1 test run, 1 record + 1 play).

- Incremental build OK, no fixes needed. Tests `GSTNWorldSim.Replay+GSTNCore` PASS 5/5.
- Record f8f (dash, hit_basic, REPLAY_WORLD=1, queries of every frame logged): 10 streams, 1779 frames, 1 outside write
  (`GSTN_CombatSim#1` before frame 854); hit_basic still FAILs ("nothing was hit").
- Play f8f: `held frame 20 for 0.76 s until its recorded instances existed`, then
  `RESULT DIVERGED hashes=19448 mismatches=11122 first=91 stream=...BackendLiaisonComponent#0 inputs=17670 missing=0 readErrors=0 events=11
  liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 heldFrames=1`. First mismatch per stream: Mover#0, #1, #2 and
  world at 91 together, NpAbilitySystem#1 at 170, CombatSim#1 at 301.
- Query diff (server frames 1-91 identical, so the engine-frame sweep and the join offset are gone). Server frame 92: the record has 3
  extra flat-base floor sweeps at the three pawns' new places (-800,0), (-2300,0), (-800,-1500), standing on LevelBlock; from 93 the
  record's pawns stand there, the play's pawns are still lined up at their spawns (x -863/-815/-767, y 0). That is the harness's
  reset_lanes: `UGSTN_GASNPPTestComponent::ServerResetTestState/ServerResetToSpawn` queue an FTeleportEffect + FApplyVelocityEffect
  with `Mover->QueueInstantMovementEffect`. The effect is consumed inside the authority tick, so the start state is unchanged (no
  "outside write") and it is not part of the input: the recording never sees it.
- A second play was not run (lock handed to locomotion-ereditarieta); it would not change this cause.

## Round 3 (93fafece: end states after changes queued outside the simulation, main merged), 2026-11-29

ESITO: the harness reset is now in the recording (Mover#0 no mismatch), but DIVERGED first=87 (ASC + world): end states loaded after the tick leave the collision queries of the window and the pawn's place after it different; ASC outside writes jump from 1 to 38.
SUBAGENTI: none.
COSTO: not measured (build 1326 s, 1 test run, 1 record + 1 play, offline diff).

- Build OK (Mover + NP + main, 22 min), no fixes. Tests `GSTNWorldSim.Replay+GSTNCore` PASS 5/5. Step is now 17 ms (60 Hz clock).
- Record f8g: 10 streams, 1689 frames, 48 state snapshots (38 outside writes, the rest first ticks), 15 queued outside changes
  (108 end states), 15 "change queued on BP_GASNPP_TestCharacter_C outside the simulation: the next 4 ticks of its 3 streams keep their
  end state" lines. The outside writes are now on NpAbilitySystem#0/#1/#2 before frames 88, 89, 90, 91 and 639-642 (the 4 ticks after
  each reset window), plus CombatSim#1 before 809 and NpAbilitySystem#2 before 952. f8f had 1.
- Play f8g: `held frame 20 for 0.66 s`; `RESULT DIVERGED hashes=18458 mismatches=7476 first=87 stream=...NpAbilitySystem#0
  inputs=16770 missing=0 readErrors=0 events=48 endStates=108 liveWrites=1 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0
  heldFrames=1`. liveWrites: "the playback itself wrote ...NpAbilitySystem#2 outside the simulation before frame 1164".
- Mismatch frames (first 2000 logged): NpAbilitySystem#0 and #2 only 87-90 (then equal); NpAbilitySystem#1 87-90 and 155-538; world
  87-537; Mover#1 91-538, Mover#2 91-537; CombatSim#1 281-538; Mover#0 none.
- Query diff: server frames 1-87 identical. 88-90: the record's queries are at the lane places, the play's at the old places (the
  play runs the tick at the old place and loads the end state after it, so the window's queries differ by construction). From 91
  the play's pawns are at the lanes but not on the recorded spot: z 87.13 (teleport target) with floor distance 0.5025 vs the
  record's 87.125 / 0.5, x off by up to 3.9 (lane 1: -2291.06 vs -2294.93). Mover#0's hash still matches: the capsule the queries
  use is not where the loaded sync state says (suspect: the end state is loaded into the sync state but the updated component is
  moved from an earlier/later one, or not finalized).
- Suspect for the 38 outside writes: in record the end state is read back like the input (bit exact) and the next tick's start hash
  is compared against the hash taken before that read-back, so ASC (lossy serialize) shows a write on each of the 4 following ticks.
- Second play not run (it diverged).

## Round 4 (55fb9caa: loaded states through RestoreFrame, end-state hash after read-back, excusedWorld), 2026-11-29

ESITO: round-3 causes fixed (outside writes back to 1, liveWrites=0 twice, ASC write at 952/1164 gone); DIVERGED because the clients joined EARLIER than recorded (-2 and -1 frames), which the server hold cannot correct.
SUBAGENTI: none.
COSTO: not measured (incremental build 459 s, 1 test run, 1 record + 2 plays).

- Build OK, no fixes. Tests PASS 5/5.
- Record f8h: 10 streams, 1692 frames, 11 snapshots (1 outside write: CombatSim#1 before 807), 15 queued outside changes (108 end
  states). Client streams start at frame 23 (f8f/f8g: 19-20).
- Play 1: no "held frame"; 6 client streams "start -2 frames off". `RESULT DIVERGED hashes=18453 mismatches=6412 first=21
  stream=...BackendLiaisonComponent#0 inputs=16782 missing=0 readErrors=0 events=11 endStates=108 excusedWorld=20 liveWrites=0
  unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=6 heldFrames=0`. First frames: Mover#0 21-80 (then equal), world 21-80, 85,
  279-512, CombatSim#1/#2 23-80 and 85-515, Mover#1 47-80 and 279-514, Mover#2 47-80, NpAbilitySystem#1 152-514.
- Play 2: "start -1 frames off", `RESULT DIVERGED ... first=22 ... excusedWorld=20 liveWrites=0 offsetStreams=6 heldFrames=0`, mismatch
  counts within 3 of play 1 (Combat#1 1661, #2 1649, world 924, Mover#0 59, #1 410, #2 222, ASC#1 1370, #2 114).
- The ASC#2 write seen in round 3 (record 952, play 1164) did not come back: it was the end-state read-back bug.

## Round 5 (65fa29b1: early streams keep the recorded frame numbers, start from the recorded snapshot), 2026-11-29

ESITO: playback now repeatable (two plays identical to the last digit) but DIVERGED first=21: the early client pawns exist in the world 2 frames before the recording and push the host pawn; restoring their state at the recorded frame does not undo that.
SUBAGENTI: none.
COSTO: not measured (2 incremental builds, 2 test runs, 2 valid plays; 2 plays on the stale binary discarded).

- 65fa29b1 did not compile: the RESULT line had 17 UE_LOGFMT arguments (limit 16). Fix ae72c25d: offsetStreams/earlyStreams/
  heldFrames go in as one preformatted field, same text. Then build OK (34 s), tests PASS 5/5. (Two plays run before the fix used the
  round-4 binary: discarded.)
- Play f8h ×2 (identical): 6 lines "joined 2 frames before its recorded start: it starts from the recorded snapshot at frame 23";
  `RESULT DIVERGED hashes=18451 mismatches=4729 first=21 stream=...BackendLiaisonComponent#0 inputs=16782 missing=0 readErrors=0
  events=11 endStates=108 excusedWorld=22 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=6
  heldFrames=0`. Per stream: Mover#0 60 (21-80), world 911 (23-80, 279-636...), Mover#1 412 (45-80, 279-636), Mover#2 224 (45-80),
  NpAbilitySystem#1 1370 (152-636, 807-931...), CombatSim#1 1243 (279-636, 807-932), CombatSim#2 395, NpAbilitySystem#2 114.
- Query diff: the client pawns spawn at (-800, 0, 90), on the host pawn (x -800). In the record they appear at server frame 24 and
  push the host to -812, -821...; in the play they appear at 22 and the host is pushed 2 frames earlier (-812 at 23, -827.75 at 25
  vs -812). The snapshot at 23 puts the clients back to their recorded state, not the host, and the restore frame itself shows two
  extra sweeps at the clients' live place (rotated yaw -90, z 89.18). Everything realigns at the harness reset (~87); then
  NpAbilitySystem#1 diverges alone at 152 (no movement difference) and world/Mover#1/CombatSim#1 at 279: suspect ASC#1 state the
  snapshot does not cover, left over from the 2 live frames.
- f8i not recorded (the play is not OK yet).

## Round 6 (bc15f128: clock waits for every player's pawn, file v2), 2026-11-29

ESITO: join aligned (offset/early 0), two plays identical, DIVERGED first=221 on NpAbilitySystem#1: the harness grants abilities on the server outside the tick (ServerSetMoveKit -> GiveAbility), not in the recording.
- Build OK, tests 5/5. Record f8j: "3 of 3 players present, clock starts at frame 1 after 5.47 s", 1760 frames, 1 outside write.
- The driver did not read the v2 header (players field): its first two plays raised in read_header and timed out. Fix 0605216c.
- Plays: RESULT DIVERGED hashes=19339 mismatches=4564 first=221 stream=...NpAbilitySystem#1 ... offsetStreams=0 earlyStreams=0
  heldFrames=0, identical twice. ASC#1 221-702 and 874-1078, Combat#1/Mover#1/world from 334: dash scenario's `_kit` at T=0.3 s
  grants GA_Dash etc. on the server (GSTN_GASNPPTestComponent.cpp:766-796); without it the dash at T=2.0 does not run in the play.

## Round 7 (72d15af0: ASC grants outside the tick recorded as unreplayable, type 6), 2026-11-29

ESITO: first OK playback (play 2: 0 mismatches in 25613 hashes); play 1 of the same file DIVERGED at 297 on Mover#1 only (realigned at 556): a non-repeatable divergence, Mover's floor cache state.
SUBAGENTI: none.
COSTO: not measured (build 485 s, 1 record, 2 plays, offline diff).

- Scenarios with only input actions (static check of gasnpp_test.py for _kit/server_*/grant calls, then the recording's own count):
  `combat_main_inputs,combat_activation,timeline_cancel,hitstop`. Without the loadout the pawns have no attack abilities, so all four
  FAIL their checks (no Attacking state): the recording covers movement, crouch, the buttons and the suite's resets, not abilities.
- Record f8k: "3 of 3 players present, clock starts at frame 1 after 7.51 s"; 10 streams, 2330 frames, 10 snapshots (0 outside
  writes), 24 queued outside changes (144 end states), **0 unreplayable writes**.
- Play 1: `RESULT DIVERGED hashes=25613 mismatches=518 first=297 stream=MoverActor|...|BackendLiaisonComponent#1 inputs=23300
  missing=0 readErrors=0 events=10 endStates=144 excusedWorld=16 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0
  earlyStreams=0 heldFrames=0 firstUnreplayable=-1`; only Mover#1 (259, frames 297-555) and world (259, 297-555).
- Play 2: `RESULT OK hashes=25613 mismatches=0 first=-1 stream=- inputs=23300 missing=0 readErrors=0 events=10 endStates=144
  excusedWorld=16 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=0 heldFrames=0 firstUnreplayable=-1`.
- Play 1 query diff, server frame 298 (recorded 297), pawn #1 crouch-walking at x -1927.03 (same start in both): the record's tick
  runs Move (delta x 6.5881) then the flat-base floor sweep; play 1 runs a floor sweep FIRST (WalkingMode.cpp:173-176: the
  blackboard had no LastFloorResult) then Move with delta 6.5092. The Mover sync hash matched at 296, so the difference comes from state
  outside the hash: the sim blackboard's floor cache was invalid in play 1 and valid in the record (and in play 2). Engine-frame
  batching does not explain it alone (play 2 also splits 297|298 and is OK).
- Next diagnostic: log (temporary) every LastFloorResult Set/Invalidate on the authority for pawn #1 with frame and callstack around
  frames 290-298 in two plays; candidates: something outside the tick invalidating the blackboard (rollback-reason invalidation,
  a client RPC on the server copy), or the blackboard not saved/restored with RestoreFrame end states.

## Round 8 (e9148175: temporary mover.Debug.TraceFloorCache), 2026-11-29

ESITO: three traced plays of f8k all DIVERGED at 298 on Mover#1; in all three the server cache of every pawn is set on every tick around 293-300 (no invalidation, no "no cache"). The missing cache is on the RECORDING side this time (extra floor sweep before Move at server frame 299), and the recording was not traced: the invalidator cannot be named from these runs.
SUBAGENTI: none.
COSTO: not measured (build 388 s, 3 plays, offline analysis).

- Driver: REPLAY_CMDS="cmd;cmd" runs extra console commands before PIE (206637c7); used for `mover.Debug.TraceFloorCache 1`.
- RESULT ×3 (identical but for the clock start 6.27/5.71/5.67 s): `RESULT DIVERGED hashes=25613 mismatches=516 first=298
  stream=MoverActor|BP_GASNPP_TestCharacter_C|MoverNetworkPredictionLiaisonComponent|BackendLiaisonComponent#1 inputs=23300 missing=0
  readErrors=0 events=10 endStates=144 excusedWorld=16 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0
  earlyStreams=0 heldFrames=0 firstUnreplayable=-1`; Mover#1 258 and world 258 mismatches.
- Query diff at server frame 299 (recorded 298), pawn at x -1920.44 crouch-walking, same start in both: the RECORD sweeps the floor
  first, then Move (delta 6.4492); the play Moves with the cached floor (delta 6.4781), then sweeps. Record batching: 296-298 in engine
  frame 271, 299 in 272 (first frame of an engine frame); play: 293-300 in engine frame 239-240.
- Trace of the play (server, UEDPIE_0), all events other than "walking set": NP frames 2-6 spawn (invalidate all, invalidate from
  UFallingMode::SimulationTick, first walking tick without cache); then only the end-state windows, 4 ticks each:
  50-54, 558-562, 1166-1170, 1734-1738 ("invalidate all" from the RestoreFrame of a loaded end state, then "walking tick found no
  cache") and 2666 (end). Nothing near 298.
- Combined with round 7 (play 1 of f8k lost the cache at 298 in the PLAY, play 2 kept it): the loss is sporadic, on either side,
  and in both cases at the first sim frame of an engine frame; it is not in the sync state, so the replay cannot carry it.
- Next: record a new recording with the trace on (and play it with the trace) so the side that loses the cache is traced; or make
  the walking tick not depend on the cache (always sweep, or carry LastFloorResult in the sync/aux state).

## Round 9 (850c1f85: walking GenerateMove sweeps the floor fresh each tick, mover.Walking.FreshFloorEachTick 1), 2026-11-29

ESITO: new recording f8l (traced) and 3 traced plays: all three DIVERGED at 367 on Mover#1, identical to each other. Trace of both sides: in the RECORD the walking mode is re-entered inside the tick (UWalkingMode::Activate -> Invalidate LastFloorResult, WalkingMode.cpp:43-46, from UMovementModeStateMachine::AdvanceToNextMode, MovementModeStateMachine.cpp:517) and the rest of that tick's walking SimulationTick finds no cache and sweeps first; the play has no re-entry there. Harness smoke: no regression (A/B with the cvar off is the same).
SUBAGENTI: none.
COSTO: not measured (build, 1 record + 3 plays, 3 smoke runs).

- Record f8l (combat_main_inputs, combat_activation, timeline_cancel, hitstop; REPLAY_PLAYERS 3; trace on): "3 of 3 players present,
  clock starts at frame 1 after 5.96 s", 10 streams, 2364 frames, 10 snapshots (0 outside writes), 24 queued outside changes (144 end
  states), 0 unreplayable writes. The four scenarios FAIL their checks as in round 7 (no loadout).
- Plays ×3 (trace on), identical but for the clock start (5.64/5.68/5.65 s): `RESULT DIVERGED hashes=25987 mismatches=470 first=367
  stream=MoverActor|BP_GASNPP_TestCharacter_C|MoverNetworkPredictionLiaisonComponent|BackendLiaisonComponent#1 inputs=23640 missing=0
  readErrors=0 events=10 endStates=144 excusedWorld=16 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0
  earlyStreams=0 heldFrames=0 firstUnreplayable=-1`; Mover#1 235, world 235.
- Query diff, server frame 368, pawn #1 crouch-walking from x -1926.80 in both: record = floor sweep, Move (delta 6.4492), sweep;
  play = Move (delta 6.4781), sweep. Record batching: 367 in engine frame 282, 368 starts 283.
- Record trace (server): besides spawn and the 4 reset windows (73, 604, 1212, 1775, all three pawns), "invalidate" only on C_1 at
  NP 369 and 392, each followed by "walking tick found no cache". Stack of 369: UMoverBlackboard::Invalidate (MoverBlackboard.cpp:46)
  <- UWalkingMode::Activate (WalkingMode.cpp:47) <- UMovementModeStateMachine::AdvanceToNextMode (MovementModeStateMachine.cpp:891)
  <- OnSimulationTick (:518) <- UKinematicActorSimulation::AdvanceSimulation (KinematicActorSimulation.cpp:402) <- DoSimulationTick
  <- UMoverNetworkPredictionLiaisonComponent::SimulationTick <- NP BeginNewSimulationFrame. No queued outside change near it (the
  recorder's "change queued" lines are only at the 4 resets). The play trace has no invalidation outside spawn and the restore windows.
- So the fresh sweep in GenerateMove does not cover a mode re-entry inside the tick: AdvanceToNextMode (exit/enter on the same mode
  is allowed) re-activates walking after GenerateMove, Activate drops the cache, the remaining substep sweeps. What made the record
  re-enter walking at 368 while the play did not (same sync state and input up to 367) is not in the trace: next step is to trace
  QueueNextMode/transitions for that pawn with stacks, or make Activate not drop a cache GenerateMove just refreshed.
- Smoke (normal harness, timeline scenarios, listen host + 2 clients, net 60/15/0, np.PrintReconciles 1; temporary driver
  %TEMP%/smoke9drv.py, not committed; the first smoke attempt through the suite runner timed out because these are timeline
  scenarios, and a run without np.PrintReconciles counted 0 of everything, forced included, so it was discarded):

  | Scenario | FreshFloorEachTick 1 | FreshFloorEachTick 0 |
  |---|---|---|
  | abilities | CMP 6/6 OK; 35 mismatches (mover 35), ours 0, burst 16 | CMP 6/6 OK; 34 (mover 33, asc 1), ours 1, burst 21 |
  | forced_rollback | CMP 6/6 OK; forced 3, 2 mismatches (mover 2), ours 0 | CMP 6/6 OK; forced 3, 1 (mover 1), ours 0 |
  | server_dash | CMP 6/6 OK; 8 (mover 6, asc 2), ours 2 | CMP 6/6 OK; 7 (mover 5, asc 2), ours 2 |

  No earlier runs of these three on this branch to compare with; the A/B shows no regression from the fresh sweep.

## Round 10 (dfa00c29: outside-queue notify for Mover queues, mode/transition trace), 2026-11-29

ESITO: source found: the Blueprint transition BP_MovementTransition_ToSlide (Walking -> Sliding) reads the crouch tag through UMoverComponent::HasGameplayTag, which reads the component's double-buffered readable sync state (MoverComponent.cpp:711-718), updated once per engine frame, not the state of the tick being simulated. With several sim frames in one engine frame the condition sees a stale state, so whether the slide fires at a given frame depends on engine-frame batching. The record slid at NP 385, the plays did not.
SUBAGENTI: none.
COSTO: not measured (build, 1 record + 2 plays, offline analysis).

- Record f8m (same 4 input-only scenarios, REPLAY_PLAYERS 3, trace on): "3 of 3 players present, clock starts at frame 1 after
  6.63 s"; 10 streams, 2398 frames, 10 snapshots (0 outside writes), 28 queued outside changes (168 end states), 0 unreplayable.
- Every "outside queue" line in the record (server): 6, all `movement modifier` from
  UGSTN_CombatSimComponent::TryQueueStatsModifier (GSTN_CombatSimComponent.cpp:2319 and :2323) <- UGSTN_CombatSimComponent::
  TickComponent (:2232) -> UMoverComponent::QueueMovementModifier (MoverComponent.cpp:1798): BP_GASNPP_TestCharacter_C_0 at NP frame
  1 (×2), C_1 and C_2 at NP frame 25 (×2 each): the stats modifiers queued from TickComponent when each pawn starts. No QueueNextMode
  from outside the tick.
- Plays ×2 (identical): `RESULT DIVERGED hashes=26357 mismatches=474 first=383 stream=MoverActor|BP_GASNPP_TestCharacter_C|
  MoverNetworkPredictionLiaisonComponent|BackendLiaisonComponent#1 inputs=23980 missing=0 readErrors=0 events=10 endStates=168
  excusedWorld=20 liveWrites=4 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=0 heldFrames=0
  firstUnreplayable=-1`; Mover#1 237, world 237. liveWrites=4: the play makes the same TryQueueStatsModifier calls live at spawn (same
  6 "outside queue" lines in the play log).
- Advance/transition lines, server, pawn C_1, NP 378-388: record has `transition Walking -> Sliding by
  BP_MovementTransition_ToSlide_C_0`, `advance mode Walking -> Sliding reenter 0 rollback 0`, then `invalidate` and `walking tick found no
  cache`, all at NP 385, engine frame 283; play 1 has no advance or transition line there (only "walking set").
- BP_MovementTransition_ToSlide (Content/Blueprints/MovementModes) Evaluate: HasGameplayTag(Mover.Stance.IsCrouching) AND
  VSizeXY(ProposedMove.LinearVelocity) > threshold -> Sliding. HasGameplayTag -> HasGameplayTagInState(MoverSyncStateDoubleBuffer.
  GetReadable()) (plus ExternalGameplayTags), the last finalized state, not the tick's StartState. Engine batching at 378-388:
  record frames in engine 280-284 (a new engine frame at 384), play 1 all of 383-388 in engine 294.
- Round 9's "walking re-entry" at the same point of the same scenario is the same mechanism seen from the floor cache.

## Round 11 (048ebf89: Mover cached state refreshed to each tick's start state, matchedLiveWrites), 2026-11-29

ESITO: 3 of 4 plays of f8n OK (two of them traced); play 1 DIVERGED at 441 on Mover#1 (127 mismatches), not reproduced with the trace on. Smoke A/B: no regression; with mover.NP.CachedStateEachTick 1 the slide fires on server and client alike, with 0 the client slid and the server did not.
SUBAGENTI: none.
COSTO: not measured (build, 1 record, 4 plays, 4 smoke runs).

- Record f8n (4 input-only scenarios, REPLAY_PLAYERS 3, trace off): "3 of 3 players present, clock starts at frame 1 after 6.31 s",
  10 streams, 2338 frames, 10 snapshots (0 outside writes), 28 queued outside changes (168 end states), 0 unreplayable.
- Play 1: `RESULT DIVERGED hashes=25697 mismatches=254 first=441 stream=MoverActor|BP_GASNPP_TestCharacter_C|
  MoverNetworkPredictionLiaisonComponent|BackendLiaisonComponent#1 inputs=23380 missing=0 readErrors=0 events=10 endStates=168
  excusedWorld=20 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=0 heldFrames=0
  firstUnreplayable=-1 matchedLiveWrites=4`; Mover#1 127, world 127.
- Play 2 and traced plays 3 and 4: `RESULT OK hashes=25697 mismatches=0 first=-1 stream=- inputs=23380 missing=0 readErrors=0
  events=10 endStates=168 excusedWorld=20 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=0
  heldFrames=0 firstUnreplayable=-1 matchedLiveWrites=4`.
- Play 1 query diff, server frame 442, pawn #1 walking from x -1613.55 in both: same queries, same order; only the Move delta
  differs: record 2.7500, play 2.7871 (= the record's delta of frame 443), so the play accelerated one frame earlier. Engine
  batching: record 436-446 in engine frames 328-329 (437-446 one engine frame); play 1 has a new engine frame at 442 (348/349/350).
  Still an engine-frame dependence, now in the walking acceleration (something the walking move reads that is refreshed per engine
  frame, not per tick: a candidate is any other UMoverComponent cached value read by the Blueprint modes or transitions, e.g. the
  last input command or time step).
- Smoke (listen host + 2 clients, net 60/15/0, np.PrintReconciles 1; timeline scenarios through %TEMP%/smoke11drv.py, slide_jump
  through m3_suite_driver with -DPCVars; trace on for slide_jump to count transitions):

  | | CachedStateEachTick 1 | CachedStateEachTick 0 |
  |---|---|---|
  | abilities | CMP 6/6 OK; 35 mismatches (mover 35), ours 0 | CMP 6/6 OK; 33 (mover 33), ours 0 |
  | forced_rollback | CMP 6/6 OK; forced 3, 0 mismatches | CMP 6/6 OK; forced 3, 0 mismatches |
  | server_dash | CMP 6/6 OK; 7 (mover 5, asc 2), ours 2 | CMP 6/6 OK; 8 (mover 6, asc 2), ours 2 |
  | slide_jump | PASS; 0 mismatches, 14 offset changes; Walking->Sliding server 1, client 1 | PASS; 0 mismatches, 17 offset changes; Walking->Sliding server 0, client 1 |

  In both slide_jump runs only the first of the 10 repeats slides; the others end in WallSlidingV2 (Falling -> WallSlidingV2 by
  GSTN_AbilityWallSurfaceModeTransition: 3 on the server, 8 on the client), so the pawn reaches the wall: a scenario layout issue,
  not this change.

## Round 12 (4e92b303: "walking move" trace in UWalkingMode::GenerateMove), 2026-11-29

ESITO: f8o plays 1-4 OK, play 5 DIVERGED at 562 on Mover#1. The "walking move" trace never prints (0 lines in record and plays): the pawns walk with the Blueprint mode BP_MovementMode_Walking, whose GenerateMove does not run UWalkingMode::GenerateMove, so that trace and round 9's fresh floor sweep (also in UWalkingMode::GenerateMove) never execute. Same signature as round 11: at the first moving frame the play applies the next frame's acceleration, with a new engine frame starting there.
SUBAGENTI: none.
COSTO: not measured (build, 1 record, 5 plays, static search).

- Record f8o (4 scenarios, REPLAY_PLAYERS 3, trace on): "3 of 3 players present, clock starts at frame 1 after 6.00 s", 10 streams,
  2457 frames, 10 snapshots (0 outside writes), 28 queued outside changes (168 end states), 0 unreplayable.
- Plays 1-4: `RESULT OK hashes=27006 mismatches=0 first=-1 stream=- inputs=24570 missing=0 readErrors=0 events=10 endStates=168
  excusedWorld=20 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=0 heldFrames=0 firstUnreplayable=-1
  matchedLiveWrites=4`.
- Play 5: same but `RESULT DIVERGED mismatches=242 first=562 stream=...BackendLiaisonComponent#1`; Mover#1 121, world 121.
- Query diff at server frame 563, pawn #1 starting to walk from x -1626.80 in both: Move delta record 2.7500 (then 2.7871 at 564),
  play 2.7871 (then 2.9071): the play is one acceleration step ahead. Engine batching 557-567: record 557-564 in one engine frame
  (380), play 5 starts a new engine frame at 563 (277/278/279), play 4 (OK) has 557-564 in one engine frame. Round 11 play 1 had the
  same numbers (2.7500 vs 2.7871) on another frame, also at a new engine frame.
- Trace kinds in the record: walking set 12797, walking tick 108, invalidate all 103, invalidate 44, advance mode 14, outside queue 6,
  transitions 4; "walking move" 0.
- Static search, writers of movement settings (no Blueprint edited, editor not open, so no graph export):
  - C++: GSTN_RunStageSyncState.cpp:133-135 (Shared->MaxSpeed = TopSpeed), :212, :266 (Shared->TurningRate), :273 (Shared->MaxSpeed)
    and GSTN_StatsMovementModifier.cpp:60, through MoverComp.FindSharedSettings_Mutable<UCommonLegacyMovementSettings>().
  - Blueprints: SandboxCharacter_Mover.uasset has a K2Node_SetFieldsInStruct on CommonLegacyMovementSettings next to MaxSpeed,
    TurningRate, Acceleration, BrakingDeceleration, ReceiveTick (Event Tick), ProduceInput, Update_SmoothedAnalogInputAmount,
    FInterpTo_Constant, GetWorldDeltaSeconds, and the comment "This is because Mover can update at a different tick rate than the
    pawn"; SandboxCharacter_Mover_Ragdoll and BP_MovementMode_Slide also reference CommonLegacyMovementSettings. BP_MovementMode_Walking
    reads RunSpeed/SprintSpeed/CrouchSpeed, RunAcceleration/SprintAcceleration, StoppingDeceleration, GaitChangeDeceleration,
    MaxSpeedOverride, Gait, HasGameplayTag, IsCrouching, TryGetFloorCheckHitResult, GetMovementModeName on the component.
  - The graph/function holding the SetFieldsInStruct node needs an editor export (unreal-mcp / Rider ue_export_blueprint_nodes) of
    SandboxCharacter_Mover: suspect a per-engine-frame write (Event Tick) of the shared settings from the smoothed analog input.

## Round 13 (3aab7692: C++ fresh floor sweep reverted), 2026-11-29: read-only Blueprint export

ESITO: no Blueprint writes CommonLegacyMovementSettings outside the tick; the walking settings are member variables of BP_MovementMode_Walking written in GenerateWalkMove each tick, and one input of them, JustLanded, is driven by a 0.2 s RetriggerableDelay in K2_OnActivated (world time, engine frames): prime suspect for the remaining divergences right after harness resets.
SUBAGENTI: none.
COSTO: not measured (incremental build 46 s, one editor session, MCP reads).

Details and the exports (DSL per graph, Set-members nodes, Event Tick subgraphs): `docs/notes/handovers/f8-bp-export-r13/README.md`.
Editor opened with Tools/AnimPipeline/editor_session.py and closed through its quit file; no asset changed (`git status` clean but the
export folder).

## Round 15 (3b1f2ec5: main merged, PR #73 FGSTN_LandingSyncState drives the walking Blueprint's JustLanded), final check, 2026-11-29

ESITO: 6 of 8 plays OK (3 of 5 untraced, 3 of 3 traced); the 2 divergent plays fail at the same frame with the same one-step-early walk start, and in all 9 runs (record + 8 plays) a play diverges exactly when the walk-start frame 436 opens a new engine frame and the record's does not: one more value refreshed per engine frame and read by the walking move on the first tick of a batch. Tests PASS 5/5.
SUBAGENTI: none.
COSTO: not measured (build, 1 test run, 1 record, 8 plays, offline analysis).

- Build OK. Tests `GSTNWorldSim.Replay+GSTNCore`: PASS ok=5 fail=0.
- Record f8p (4 input-only scenarios, REPLAY_PLAYERS 3, trace off): "3 of 3 players present, clock starts at frame 1 after 6.90 s",
  10 streams, 2332 frames, 10 snapshots (0 outside writes), 28 queued outside changes (168 end states), 0 unreplayable.
- Plays 1, 2, 4 and traced plays 1-3: `RESULT OK hashes=25631 mismatches=0 first=-1 stream=- inputs=23320 missing=0 readErrors=0
  events=10 endStates=168 excusedWorld=20 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=0
  heldFrames=0 firstUnreplayable=-1 matchedLiveWrites=4`.
- Plays 3 and 5: same fields but `RESULT DIVERGED mismatches=250 first=435 stream=...BackendLiaisonComponent#1`; Mover#1 125,
  world 125.
- Query diff (play 3), server frame 436, pawn #1 starting to walk from x -1611.20: Move delta record 2.7500 then 2.7871; play 2.7871
  then 2.9071 (one acceleration step early, the same numbers as rounds 11 and 12).
- Engine frame of 435 / 436 in each run: record 341/341, play 1 339/339, play 2 348/348, play 3 335/336, play 4 322/322, play 5
  337/338, traced 276/276, 275/275, 262/262. Divergent exactly when 436 is the first sim frame of an engine frame.
- So JustLanded in the sync state (PR #73) is in, but another input of the walk start is refreshed once per engine frame. Not
  found in this round: the traced plays did not hit the boundary. Next: trace the values BP_MovementMode_Walking hands to the C++
  parent GenerateWalkMove (MaxSpeedOverride, Acceleration, Deceleration, TurningStrength, desired and in/out velocity) from the
  C++ side (the parent mode), and run plays until one hits the boundary; candidates are the component getters the Blueprint calls
  (IsCrouching, HasGameplayTag) and the smooth-walking spring state in the blackboard.

## Round 16 (46012e36: GSTN_SWL smooth-walk log with frame and engine frame), 2026-11-29

ESITO: walk-start divergence explained. The first differing field is `desired` (the desired velocity, 165 -> 400 on a Walk -> Run gait change) one frame early in the play. Desired is built from the mode's MaxSpeedOverride (SimpleWalkingMode.cpp:67-68) before BP_MovementMode_Walking.GenerateWalkMove rewrites it for the tick, and the same GenerateWalkMove also runs outside the simulation once per engine frame through Mover's trajectory prediction (UMoverComponent::GetPredictedTrajectory, MoverComponent.cpp:2409/2507, used by MoverPoseSearchTrajectoryPredictor.cpp:26 for motion matching), which writes MaxSpeedOverride from the latest input. So the first tick of an engine frame sees the new gait's speed one tick early. The step cap run reproduced a different, earlier divergence (spawn placement), not this one.
SUBAGENTI: none.
COSTO: not measured (build, 1 record, 3 plays, offline analysis).

- Record f8q (4 input-only scenarios, REPLAY_PLAYERS 3, mover.Debug.SmoothWalkLog 1): "3 of 3 players present, clock starts at
  frame 1 after 5.51 s", 10 streams, 2425 frames, 10 snapshots (0 outside writes), 28 queued outside changes (168 end states),
  0 unreplayable.
- Plays with `np.MaxFixedStepsPerFrame 1;mover.Debug.SmoothWalkLog 1`, twice, identical: `RESULT DIVERGED hashes=14404 / 14173
  mismatches=321 first=1 stream=...BackendLiaisonComponent#1 ... endStates=132 excusedWorld=16 liveWrites=0 ... matchedLiveWrites=4`;
  Mover#1 149, Mover#2 23, world 149. The capped sim runs slower than real time, so both stopped at ~55 % of the recording (inputs
  13110 / 12900 of 24250). First difference: server frame 2, the client pawns start at x -788 instead of -800 (spawn placement before
  the clock, a different issue); first GSTN_SWL difference for pawn C_1 at frame 5 (decel), downstream of it.
- Play without the cap: `RESULT DIVERGED hashes=26654 mismatches=252 first=530 stream=...BackendLiaisonComponent#1 ... endStates=168
  excusedWorld=20 liveWrites=0 ... matchedLiveWrites=4`; Mover#1 126, world 126 (another walk-start case, not an OK run).
- GSTN_SWL, pawn C_1, role=3, server frames 527-533, record vs play: identical until 530 (vel 165, desired 165, accel 3000, decel
  500, turn 20, dt 0.0167); at 531 the play has `desired=V(X=400.00)` (record still 165); the record reaches desired 400 at 532; from
  532 vel/intVelIn/springVelIn differ (play 167.22/215 at 532, record the same values at 533). Engine frames: record 527-533 all in
  393; play 529-530 in 381, 531 opens 382.
- Fix options (to decide): have GenerateWalkMove not keep per-tick values on the mode object (compute MaxSpeedOverride from the
  input before the desired velocity, e.g. in the C++ parent from the tick's input, or reset it at the start of every sim tick), or
  give the trajectory prediction its own copy of the mode state.

## Round 17 (a28e436f: GetPredictedTrajectory saves and restores the movement mode, mover.PredictTrajectory.RestoreModeState 1), 2026-11-29

ESITO: fix verified: 6 of 6 plays of f8r OK, two of them (p5, p6) on the case that used to diverge (a movement change at frame 388 that opens an engine frame in the play but not in the record); tests PASS 5/5; smoke without regressions (CMP 6/6, slide on server and client); walk/run motion matching looks normal in PIE.
SUBAGENTI: none.
COSTO: not measured (build, 1 test run, 1 record, 6 plays, 4 smoke runs, 2 PIE looks).

- Build OK, no compile error. Tests `GSTNWorldSim.Replay+GSTNCore`: PASS ok=5 fail=0.
- Record f8r (4 input-only scenarios, REPLAY_PLAYERS 3, no extra cvars): "3 of 3 players present, clock starts at frame 1 after
  5.84 s", 10 streams, 2425 frames, 10 snapshots (0 outside writes), 28 queued outside changes (168 end states), 0 unreplayable.
- Plays 1-6 (no cvars): all `RESULT OK hashes=26654 mismatches=0 first=-1 stream=- inputs=24250 missing=0 readErrors=0 events=10
  endStates=168 excusedWorld=20 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=0 heldFrames=0
  firstUnreplayable=-1 matchedLiveWrites=4`.
- Coverage check (query logs): the record has 2 movement change points (a Move delta changing after two equal frames) that sit inside
  an engine frame; in p5 and p6 the one at frame 388 opens an engine frame (the old trigger), and both are OK.
- Smoke (listen host + 2 clients, net 60/15/0, np.PrintReconciles 1):

  | | RestoreModeState 1 | RestoreModeState 0 |
  |---|---|---|
  | abilities | CMP 6/6 OK; 30 mismatches (mover 30), ours 0 | CMP 6/6 OK; 33 (mover 32, asc 1), ours 1 |
  | server_dash | CMP 6/6 OK; 6 (mover 4, asc 2), ours 2 | CMP 6/6 OK; 7 (mover 5, asc 2), ours 2 |
  | slide_jump | PASS; Walking->Sliding server 1, client 1 | PASS; server 3, client 3 |

- PIE look (listen, host pawn moving sideways, then sprint): walk speed ~401 cm/s, sprint ~800 cm/s, run and sprint poses normal;
  screenshots in `docs/notes/handovers/f8-look-r17/` (a first try walked into the client pawns at the shared spawn: discarded).

## Round 18 (4c8d2b09: temporary Mover traces removed), final build, 2026-11-29

- Build OK, no compile error. Tests `GSTNWorldSim.Replay+GSTNCore`: PASS ok=5 fail=0.
- f8r played twice, no cvars: both `RESULT OK hashes=26654 mismatches=0 first=-1 stream=- inputs=24250 missing=0 readErrors=0
  events=10 endStates=168 excusedWorld=20 liveWrites=0 unmatchedRecorded=0 unmatchedReplay=0 offsetStreams=0 earlyStreams=0
  heldFrames=0 firstUnreplayable=-1 matchedLiveWrites=4`.

## Whole F8 laptop thread (rounds 1-18, 2026-11-28/29)

ESITO: input-only replay of a 3-player listen match (DefaultLevel, 4 input-only scenarios) is bit-exact on the laptop: 8 of 8 plays OK on the final code (rounds 17-18), including frames where the old engine-frame-boundary bug triggered; tests PASS 5/5. Causes found and fixed along the way: queries outside the fixed tick (engine-frame sweep), client join offset (early and late), harness resets through Mover queued effects, end-state read-back hash, state restore through RestoreFrame, ASC grants outside the tick (unreplayable marker), BP slide transition reading the double-buffered component state, the walking Blueprint's JustLanded timer (PR #73) and the trajectory prediction writing the walking mode's MaxSpeedOverride. Open: scenarios that need server-side kits/loadouts are not replayable yet (unreplayable grants); the 1-step cap shows a separate spawn-placement difference; hit_basic and the four input-only scenarios fail their own harness checks without a loadout.
SUBAGENTI: none.
COSTO: not measured (one thread; about 18 builds, ~25 recordings, ~60 plays, ~10 smoke runs, one read-only editor session; long waits for the laptop lock).

## Next (for the coordinator / owner)
000. (round 5) Early join: the pawn must not exist before its recorded frame (delay the client's spawn/possession on the server to the
   recorded first frame), or start record and play after the full join. Then check ASC#1 at 152 again.
00. (round 4) An early join cannot be fixed by holding the server. Either delay the client pawn's spawn/possession on the server until
   the recorded first frame of its streams (together with the hold for a late join), or start the record and the play only once
   every player's streams exist (start frame = full join).
0. (round 2) Record Mover queued instant effects: e.g. the recorder stores the state a tick produced when the Mover consumed instant
   effects in it (an "end state" event the playback loads after the same tick), or the harness resets go through a path the hook sees.
1. SimQuery should fold only queries made inside the NP fixed tick (scope set by the frame hook), or the BP's TryFindFloor must not go
   through the hook.
2. Join timing: the playback needs the clients' streams at the recorded frame (wait to start the replay until the recorded join, or
   hold the server tick until both clients are in) before comparing pawn streams.
