# Viewport flicker and PIE lag: diagnosis, fixes and step cost audit (2026-11-28)

Owner report (11-27 night): the whole viewport flickers in game, checked frame by frame with the color picker. It does not show in
Windows recordings, other UE projects and stock GASP do not do it, and it starts when the game "starts lagging".

## 1. The flicker is the monitor, the trigger is our frame rate

- A 4 s lossless desktop capture (ffmpeg ddagrab, 223 frames) of the owner playing showed **no frame-to-frame brightness or colour
  alternation**: the editor UI outside the viewport had zero variance, the viewport only changed with the camera. The image Unreal hands
  to Windows is stable, so the flicker happens after composition.
- Main monitor: OMEN 27u 4K **144 Hz with HDR on**. The PIE viewport was updating at **~22 fps, irregular (16-100 ms)**. A VRR/HDR panel
  shifts brightness when the frame interval swings like that; it never reaches a capture. The owner confirmed (11-28): HDR is the cause, no flicker with HDR off.
- Why only this project: the others run fast. So the real fix is the frame rate, below.

Rendering settings vs stock GASP: ours are **lighter** (no Lumen GI or reflections, no VSM, no Nanite); scalability, VSync, max fps, screen
percentage and throttling are the same; PIE net mode is listen server instead of standalone. Rendering is not the cause.

## 2. The lag: the game thread, in the ability system's state copies

Profiled with Unreal Insights on the desktop (Ryzen 9, RTX 4080), PIE in the foreground on `L_Test_Hub` with its 10 dummies (11 pawns),
`np.MaxFixedStepsPerFrame 0`, 3 minutes. The render thread waited on the game thread; GC, Python, shaders, Niagara, AI and net were all
under 0.3 ms per frame.

- The fixed step (62.5 Hz) cost **8.1 ms with 11 pawns** and **grew ~90 us per second** for the first ~90 s. Past ~16 ms of game thread the
  next frame runs 2 steps, which makes it slower again: irregular frames, the HDR flicker trigger.
- Mover and combat were already cheap (0.07 and 0.03 ms per pawn per step). Nearly all of the cost and all of the drift was the
  ability system model **copying state nobody read**:
  - `SimulationTick` copied the whole input sync state into a local and copied the rebuilt one into the output (two full copies);
  - `FillSyncState` rebuilt every ability element, synced variable and task block, and walked each ability class by reflection
    (`GetSyncedVars`, with a `FindFunctionByName` per variable) every step;
  - smoothing copied the full state 4 times per step, while the driver presents only the montage.
  The counts (abilities 26-34, effects 1, tags 0) never changed: the drift was the per-step allocations getting slower, not more data.

| PIE hub, 11 pawns, 3 min | before | after |
|---|---|---|
| mean frame / fps | 19.1 ms / 52 (22 the night before, with the editor maximised on 4K) | **9.5 ms / 106** |
| frame p95 / frames over 20 ms | 25.8 ms / 2357 | **12.2 ms / 7** |
| fixed step, start -> 3 min | 6.7 -> 8.1 ms | **2.1 -> 2.2 ms** (no drift) |
| per pawn per step (tick services) | 0.51 ms | **0.17 ms** (Mover 0.075, GAS 0.057, combat 0.035) |
| ability system smoothing per step | 2.1 ms | 0.003 ms |

Network harness (`L_Test_Combat`, listen 3 players, fresh PIE per scenario, 0 % and 2 % loss: `scenario_abilities`,
`scenario_forced_rollback`, `scenario_combat_spike`): no regression against the same run on the code before the fixes; the 1-3
unexpected `History` / `Different Effects` reconciles after `combat_spike` are the same on both; none on abilities, synced variables,
tasks or montages. Patches and where they live: `Plugins/GASNPP/PATCHES.md` section 6.

## 3. Owner rule (11-28) and the step cap

Rendering may drop to 30 fps; simulation ticks stay smooth and unchanged. So the fix is making the step fit, never dropping steps.
`np.MaxFixedStepsPerFrame` exists (upstream had a `ToDo` for it) but defaults to **0 = off**: past the cap the game would run slower than
real time. Keep it for min-spec experiments only.

## 4. Slow machines

- Budget at 30 fps render: 2 fixed steps per frame must fit with the rest of the game thread. Today 11 pawns cost 2.2 ms per step on the
  desktop; a CPU 3-4x slower (handheld class) pays ~7-9 ms for two steps with 11 pawns, ~1.5-2 ms with the 1v1's 2 pawns. Fine for 1v1;
  many full pawns (not M8 minions, which have their own batch simulation) are the risk.
- With no cap, a machine that cannot fit the steps does not degrade gently: each slow frame adds steps to the next (spiral). Mitigation is
  keeping the step cost well under budget, plus the opt-in cap for tests.
- PIE is a worst case, not the target: the editor's Slate costs ~7-8 ms per frame and ticks a second world. The same level standalone
  (`-game`, listen, 1 pawn) ran 6.9 ms per frame. Judge performance standalone or in a new window, not the docked viewport.
- HDR + VRR monitors show any irregular frame pacing as brightness flicker: a stable frame time matters as much as a high one.

## 5. Room for improvement (prioritised, not done)

Target from the owner's benchmark (many players at 120 Hz on weak hardware): under 0.05 ms per pawn per step. Today 0.17.

1. **Skip unchanged ability state (owner idea, adapted).** Most steps change nothing in a pawn's ability system. A dirty flag (ability
   activated or ended, effect added or removed or ticked, tag count changed, attribute changed, synced variable or task written) would let
   `FillSyncState` copy the previous slot, or better share it copy-on-write, instead of filling it. An idle pawn would then cost ~0.
   Needs care: every write path into the ASC has to set the flag, and a missed one is a silent desync, so it wants a debug cross-check
   (fill anyway and compare) behind a cvar. Biggest remaining win for GAS (0.057 per pawn).
2. **Mover's Blueprint input producers in C++.** `Get_Gait`, `Get_MoveInput`, `Get_OrientationIntent`, `Get_RotationMode`,
   `Get_MovementDirectionAndOffset`, `Get_AimingRotation` and the data collection calls are Blueprint VM calls every step (~0.015 ms per
   pawn); `GenerateWalkMove` runs twice per pawn per step. GASP stock content: any change goes in `gasp-divergenze.md` first.
3. **Combat history ring.** `UGSTN_CombatWorldSubsystem::RecordHistory` keeps each entity's history in a `TArray` and trims it with
   `RemoveAt(0, ...)` (a memmove of the whole ring every step) and copies `ExtraHurtboxes` / `HurtPose` per record. A real ring buffer
   (head index, fixed capacity) removes the memmove; small today (combat is 0.035 per pawn), grows with the rewind window and entities.
4. **Task data blocks.** Active prediction tasks still allocate a fresh data block per step (`WriteToSyncedData` may rely on defaults).
   Reusing them needs each task type's write to cover every field.
5. **Tag map rebuild.** `FSyncedGameplayTagCount::FillFromGameplayTagCountContainer` empties, refills and shrinks a map every step
   (cheap now with 0 tags, grows with gameplay tags in use). Reset instead of Empty + Shrink.
6. **Lag compensation captures and post fixed tick listeners** measured flat and negligible (0.01-0.02 ms per step): nothing to do.
7. **Test hub.** The 10 full test dummies cost as much as 10 players. For playtests that do not need them, spawn them on demand.

## 6. Tools left in place

- Insights scopes: one per model in the tick and smoothing services, `NetworkPrediction::FixedTickServices`, `LagCompCapture`,
  `PostFixedTickBroadcast`, `NpASC_*` inside the ability system step.
- `np.ASC.Stats` (console): per ability system, the counts its sync state scales with.
- Measurement files of every round: desktop `Documents/Unreal Projects/_scratch/flicker/` (fase1..fase7, traces and CSVs).

## 7. Round 2 (2026-11-29 night, laptop)

Combat history ring done (combat -12 % per step). Tag map Reset measured at -0.002 ms per step and dropped. The two Mover calls per pawn
per step are one Blueprint producer plus the combat C++ producer, and the Blueprint GenerateWalkMove plus its Parent call: no double run.
New: `GSTN_RunPresentation` ticks for ~0.29 ms per pawn per frame on the laptop, half the simulation cost. Details and numbers:
`docs/notes/handovers/flicker-lag-2.md`.
