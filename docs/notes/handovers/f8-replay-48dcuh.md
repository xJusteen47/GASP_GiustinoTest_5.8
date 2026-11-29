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

## Next (for the coordinator / owner)
1. SimQuery should fold only queries made inside the NP fixed tick (scope set by the frame hook), or the BP's TryFindFloor must not go
   through the hook.
2. Join timing: the playback needs the clients' streams at the recorded frame (wait to start the replay until the recorded join, or
   hold the server tick until both clients are in) before comparing pawn streams.
