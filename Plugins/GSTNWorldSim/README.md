# GSTN World Sim (rollback plan F0 spike)

A world entity simulated by Network Prediction next to the pawns: no player, no owning connection, forward predicted on every client
(its driver allows only `ForwardPredict` for simulated proxies, so the project's `SimulatedProxyNetworkLOD` does not apply to it). It is
the base the rollback plan builds held objects, projectiles, KO and lives, and missions on
(`docs/architecture/tag-verbi-simulazione-rollback.md`).

The spike measures what a re-simulation of world state costs per frame. The tick does synthetic work sized by the authority:

| Console | Meaning |
|---|---|
| `gstn.WorldSim.Spawn 1` | spawn the entity on the authority at the next world begin play (off by default) |
| `gstn.WorldSim.Entities N` | fake entities updated per tick, vector math only (CPU part of a minion) |
| `gstn.WorldSim.Traces N` | line traces per tick on static geometry (level-query part of a minion) |
| `gstn.WorldSim.Report` | log ticks, re-simulated ticks, average cost of each, worst game frame, for every world sim of the process |
| `gstn.WorldSim.Parallel 1` | run the synthetic entities and traces with `ParallelFor` (results folded in index order: the accumulator must not change) |
| `gstn.WorldSim.ResetStats` | start a new measurement |
| `gstn.WorldSim.LogEverySeconds S` | log the report every S seconds (for the harness) |

The load travels in the model's input, so every machine simulates the same work; the sync state folds every result into an accumulator,
so a machine that computed anything differently is reconciled. Force corrections with `np.ForceReconcile` to measure the worst case.

Allowed edges: engine and NetworkPrediction only. Enabled in the project, inert unless `gstn.WorldSim.Spawn` is 1.

## Input-only replay (rollback plan F8)

`FGSTN_Replay` (`Replay/`) records a match as inputs and replays it, comparing a state hash of every instance and frame. It is the
Network Prediction fork's frame hook (`INetworkPredictionFrameHook`, `Plugins/GASNPP/PATCHES.md` section 3), installed only while it
records or plays: it sees every authority tick (never a re-simulation) of every model, writes the input the tick consumed with the
model's own `NetSerialize`, and an FNV-1a hash of the sync and aux state the tick produced.

| Console | Meaning |
|---|---|
| `gstn.Replay.Record <name> [players]` | record the next non-client world that ticks (server or host) to `Saved/GSTNReplay/<name>.gstnrep`; with `players`, its fixed clock waits until that many players have a pawn (the playback waits for as many), so every pawn starts at frame 1 |
| `gstn.Replay.Play <name>` | feed the recorded inputs to the next non-client world and compare every state hash |
| `gstn.Replay.Stop` | save the recording, or end the playback; the world ending does the same |
| `gstn.Replay.Info <name>` / `gstn.Replay.Status` | header and stream table of a file / what the replay is doing |
| `gstn.Replay.MaxMismatchLogs N` | mismatches logged one by one (default 10) |
| `gstn.Replay.WaitForGo 1` / `gstn.Replay.Go` | the clock also waits, after the players, for `Go` (at most `gstn.Replay.MaxHoldSeconds`): a driver gives kits and loadouts (server writes no state carries, unreplayable inside the match) before frame 1, the same way in both runs. Used by the golden replays (`Tools/CI/Run-Golden.ps1`) |

A playback ends with `GSTN Replay: RESULT OK|DIVERGED hashes=… mismatches=… first=<frame> stream=<key> …`: OK means every compared
hash matched, so the simulation computed the same state from the same inputs (on another machine: cross-machine determinism).

- Run both commands before the match starts (`-ExecCmds`) so recording and playback start at the same frame.
- Recording is bit exact: the host's own pawn consumes its input as read back from the recorded bits.
- Writes to the authority state made outside the simulation (teleports, server-only effects, test harness actions) are caught: the
  state a tick starts from is not what the previous tick produced. The recorder stores that start state (type 3, also on each stream's
  first tick) and the playback loads it before the same tick. The recording log counts them: each one is a place where the match still
  mixes simulation and outside writes. Run the playback with the same players but **no scenario actions**: a write the playback makes
  itself is counted as `liveWrites` and fails the result (a write at the frame of a recorded one is replaced by it).
  A live write the game makes on both runs (a component queueing its Mover modifiers once the simulation exists, a few frames apart)
  is counted as `matchedLiveWrites` instead when the recording kept end states of the same actor within `gstn.Replay.LiveWriteWindow`
  (60) frames: the recorded end states replace its result and the hashes still judge the frames in between.
- A change queued on the authority outside the tick and applied by a later tick (a Mover instant movement effect: the harness resets
  pawns this way) is neither input nor start state: Mover calls `UE::NetworkPrediction::NotifyExternalWrite` and the next
  `gstn.Replay.EndStateTicks` (4) ticks of that actor's streams keep their end state (type 5), loaded by the playback after the same
  ticks. Effects queued inside the tick (abilities, layered moves) are simulation and are not recorded. A loaded state goes through the driver's `RestoreFrame` (Mover moves its updated component), as on a rollback. The world values (type 4) of a frame whose end state was loaded differ by construction and are skipped (`excusedWorld`).
- A change outside the tick that lives in **no** sync or aux state (an ability granted or removed with `GiveAbility` / `ClearAbility`:
  the harness's `ServerSetMoveKit` does it) cannot be replayed from inputs and snapshots. The ability system calls
  `NotifyExternalWrite(..., NotInState)` and the recorder stores an Unreplayable marker (type 6, logged with the actor). The playback
  reports the first one as `firstUnreplayable=`: a divergence from that frame on is the recording's fault, not a determinism bug.
  Record replay scenarios with input-only actions, or grant kits before the clock starts in both runs.
- Streams match by a stable key (model, owner class, driver class and name, order of appearance). Clients join a few frames apart from
  run to run: record with a player count so both runs start the clock only once every pawn exists. Without it, the playback holds the server's fixed clock (`HoldFixedTick`, logged as `held frame N`) before a frame where recorded
  streams started until their components exist: every stream starts at its recorded frame and the simulation times in the states stay
  equal. If they never appear (`gstn.Replay.MaxHoldSeconds`, 30 s) the clock goes on and the late stream counts in `offsetStreams`. A client that joins earlier than recorded (`earlyStreams`) keeps the recorded frame numbers: it ticks on its live input until its recorded first frame, where the recorded start snapshot (type 3) puts it in the recorded state; the world values of those early frames are skipped.
- The query hash (type 4) counts only queries inside the fixed tick: the world sim opens each frame and the fork's `OnPostFixedTick`
  closes it (`FGSTN_SimQuery::EndFrame`). Before, the GASP character Blueprint's `TryFindFloor`, run once per engine frame, landed in
  whichever simulation frame ran last.
- Object references are written as paths: assets and native types resolve, actors of the recorded world read as null (v1).
- File: magic `GSRP`, version, map, step ms, start frame, stream table, then frames of records `{stream u16, type u8, bits u32, bytes}`.
  Types: 1 input, 2 state hash, 3 start state snapshot, 5 end state snapshot, 4 SimQuery frame hash (Jolt plan, world stream `0xFFFF`, through
  `FGSTN_Replay::SubmitWorldValue`). Type 4 is sent by `UGSTN_WorldSimComponent::SimulationTick` for the frame before, only with
  `gstn.SimQuery.Hash 1` and `gstn.WorldSim.Spawn 1` on both runs; a replay then also compares every collision answer of the frame.

Tests: `GSTNWorldSim.Replay.*` (archive, file, stream keys).
