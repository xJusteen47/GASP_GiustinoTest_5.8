# Project patches to the GAS-NPP fork

`Plugins/GASNPP/` is a fork of Epic's GameplayAbilities, NetworkPrediction (+ Extras, Insights) and the
AbilitySystemSimulation plugin, ported to UE 5.8. This file lists every change this project made on top of the port, why
it exists and where to look, so a future re-sync with upstream (or with a newer fork) can carry them over.

Rules for new patches: keep them small, comment the *why* in the code, add a line here, and never restyle upstream code.
Related architecture notes: [gas-npp.md](../../docs/architecture/gas-npp.md), [combat.md](../../docs/architecture/combat.md) (section 12.7 for the spike).

Paths below are relative to `Plugins/GASNPP/`. `NP` = `NetworkPrediction/Source/NetworkPrediction`,
`ASC` = `AbilitySystemSimulation/Source/AbilitySystemSimulation`.

## 1. Rollback and reconcile correctness

| Patch | Why | Where |
|---|---|---|
| Simulation views point at the restored frame on rollback (`d53dff2`) | The state view (pending frame, sim time) was only updated by `DoTick`, so a simulation sorted before an instance's resim tick read the pre-rollback frame: queued layered moves, gameplay effects and cues got wrong start times. The first resim step now sets every view to what `DoTick` would have left. | `NP/Public/Services/NetworkPredictionService_Rollback.inl` |
| Skip server states ahead of the local pending frame | Until the server consumes a client's first input the offset is 0 and the server frame maps past the local pending frame. The never-simulated slot was compared and reported 6-15 false mismatches per PIE start (`RollbackFrame N AHEAD of PendingFrame 0`, a no-op rollback). Now skipped; a simulated proxy still copies the received input to the head. | `NP/Public/Services/NetworkPredictionService_Rollback.inl` |
| Ignore the montage pause flag when no montage plays (`3520b35`) | `FMontageSimSyncState::NetSerialize` only writes `bIsPaused` with a montage, but `ShouldReconcile` compared it always: a reconcile on every compared frame after a hitstop pause without montage. | `ASC/Private/MontageSimulator/NetMontageSimulatorData.cpp` |
| No owned-tag triggered activation while a frame is restored | `RestoreTags` writes the tag counts straight into the count container, which still broadcasts the tag delegates. A tag that differs between the restored frame and the current one (typically an effect applied by the server outside the simulation) made `MonitoredTagChanged` call `InternalTryActivateAbility` (or cancel) inside `RestoreFrame`, where the restored ability state is already authoritative: a double or phantom activation on the owning client. Now `MonitoredTagChanged` returns at once while `GetIsRestoringFrame()`; the resimulation fires the trigger again from the tag changes it simulates. GameplayEvent triggers are untouched (events only come from the simulation). | `ASC/Private/Abilities/NpAbilitySystemComponent.cpp` (`MonitoredTagChanged`) |
| Harden rollbacks older than the frame history (`951c495`) | A server state older than the 64-frame ring was compared with, and rolled into, a slot already holding a newer frame. It is now ignored (rate-limited warning) and forced rollbacks are clamped to the history. Delta serialization no longer keeps every received state forever. `NpInstanceFrameBufferSize` replaces a hard-coded buffer size. | `NP/Public/Services/NetworkPredictionService_Rollback.inl`, `NetworkPredictionInstanceData.h`, `NetworkPredictionSerialization.h`; `NetworkPredictionExtras/.../MockRootMotionComponent.cpp` |
| Late correction of states older than the history (M7-15) | An ignored state (above) left a misprediction in place for good while the round trip stayed past the history (one-process PIE at 5-15 fps under 2 % loss: a predicted mount the server formed later was never corrected). When the history is full and the old state differs from the newest simulated frame, it is injected at `PendingFrame - 1` and re-simulated one frame (`NpLateCorrectionFrame`, `TClientRecvData::LateCorrectionFrame`). `np.LateCorrection 0` restores the plain drop; `np.PrintReconciles` logs each one. Test `GSTNCombat.NP.LateCorrection`. | `NP/Public/Services/NetworkPredictionService_Rollback.inl`, `NetworkPredictionInstanceData.h` |

Re-applying the owned-tag patch on a fork update: in `UNpAbilitySystemComponent::MonitoredTagChanged`, put `if (GetIsRestoringFrame()) { return; }` (with the comment) before `ABILITYLIST_SCOPE_LOCK()`. `bIsRestoringFrame` is true only inside `RestoreFrame` (it covers `RestoreTags`, which runs after `RestoreAbilities`) and false again before the re-simulation ticks that follow (`NetworkPredictionService_Rollback.inl`: `RestoreFrame`, then `DoTick` with `Resimulate`), so tag changes inside re-simulated ticks still trigger abilities. Check with `scenario_spike_triggers` (it fails on `CanActivateAbility` calls made while restoring); `scenario_spike_triggers(fork_patched=False)` shows what the unpatched fork does.
| Synced montage holds its start tick (combat-sync-1, 2026-11-12) | A montage started by an ability advanced in the same tick, so after frame N of the move it was at N+1 steps; only the first paused tick (a hitstop on the hit frame) pulled it back. Now it holds its start time in the start tick: after frame N it is at N steps, the pose of frame N. Simulation change (root motion, synced notifies and the end move one tick later): `UNpAbilitySystemComponent::bAdvanceSyncedMontageOnStartTick` (class default, off) brings the old behaviour back on every machine. The combat model pauses the montage on the frames its move clock stands still (from the frame after the hit) unless that legacy flag is on. Tests `GSTNCombat.NP.MontageSync.*`. | `ASC/Private/MontageSimulator/NetMontageSimulator.cpp` (`SimulationTick`, `PlayMontage`, `RestoreFrame`) |
| Montage presentation lands on the simulation time (combat-sync-1) | `FinalizeFrame` runs before the mesh's animation update, which then advanced the instance by one more render frame (plus up to 10 ms of tolerated drift): the pose drawn was about one frame ahead. `ESyncedMontagePresentation::LandOnSimTime` (default) gives the instance the rate (or start position) that lands that update on the (smoothed) simulation time; a paused mesh (hit presentation) is put on the time with rate 0. `FreeRun` is the old behaviour. Presentation only. | same file (`FinalizeMontageFrame`, `ComputeLandOnSimTimeStep`); setting `UNpAbilitySystemComponent::SyncedMontagePresentation` |
| Synced montage leaves with its own blend-out (montage-exit, 2026-11-15) | `FinalizeMontageFrame` stopped the instance with `GetBlend()`, the instance's current blend = its blend-in, so every synced montage blended out over its blend-in time (Overlord jab, blend-in 0: cut in one frame, and the GASP graph picked `Crouch_to_Stand` from the cut pose). | `AbilitySystemSimulation/.../NetMontageSimulator.{h,cpp}`: `UNetMontageSimulator::MakeMontageBlendOut` (the montage's `BlendOut`, `BlendModeOut`, `BlendProfileOut`; an explicit time replaces the time only), used by the auto blend-out and both stop paths. Test `GSTNCombat.NP.MontageSync.BlendOutIsMontages`. |
| Synced montage presentation clock and time jumps (dropkick-land, 2026-11-15) | The locally controlled montage was posed from the smoothed (interpolated) sync state, so with a 60 fps render over the 62.5 Hz sim the first rendered frames showed 0.00, then 0.18 or 1.25 ticks, changing between runs. Now the shown time is a presentation clock: the first rendered frame of a new start shows the start time, then it advances by the render delta, never ahead of the latest sim time and at most 2 ticks behind it (presentation only, no sync state). `SetMontageTime(Montage, Time, bRestart)` lets the combat model loop the dropkick's in-air section and jump to its land part; a `PlayMontage` of the montage already playing with `StartTime >= 0` is now a restart (holds its start tick and anchors the first frame) instead of a silent time change. Test `GSTNCombat.NP.MontageSync.PresentationClock`. | `AbilitySystemSimulation/.../NetMontageSimulator.{h,cpp}` (`ComputePresentedTime`, `PresentMontageTime`, `RecordPresentationAnchor`, `SetMontageTime`, `FinalizeFrame(SyncState, bSmoothedState)`), `NpAbilitySystemComponent::SetSyncedMontageTime`, `FinalizeSmoothingFrame` passes `true`. |

## 2. Input buffer and hitch recovery

| Patch | Why | Where |
|---|---|---|
| Hitch-safe input buffer (`5a5fbcd`) | A 300 ms hitch caused three input-offset reconciles and ~80 "Gap in input stream" faults. The server now holds the last frame when starved (instead of rewinding and replaying consumed inputs) and skips only when the client is further ahead than the 64-frame ring. The client sends one RPC per engine frame, new frames only when the connection is ready, redundant copies only without backlog. | `NP/Private/NetworkPredictionWorldManager.cpp`, `NetworkPredictionPlayerControllerComponent.cpp`, `Services/NetworkPredictionService_Input.inl` |
| `InputType::PrepareRepeatedInput()` hook (`5a5fbcd`) | When the fork repeats an input (held tick, gap fill) edge-triggered data must not act twice. Optional on the input type; `FAbilitySimInputCmd` implements it. | `NP/Public/NetworkPredictionDriver.h`; `ASC/Public/DataTypes/AbilitySimulationDataTypes.h` |
| Mover and combat input implement the hook (`3ff9286`, `282fd92`) | A repeated `FCharacterDefaultInputs` kept `bIsJumpJustPressed` and the suggested mode and could jump twice. | `Plugins/EngineOverrides/Mover` (`FMoverInputCmdContext::PrepareRepeatedInput`, marked "GAS-NPP fork"); input: `FGSTN_InputCmd` in `Plugins/GSTNInputNP/Source/GSTNInputNP/Public/Simulation/GSTN_InputSimTypes.h` |
| Late input frames cannot repair gaps | Built and measured (0 repairs in 30 hitches), reverted. Recorded so it is not retried. | commit `4d9ceef` |

## 3. Hook for other simulations

| Patch | Why | Where |
|---|---|---|
| `UNpAbilitySystemComponent::OnSimulationPreTick` (`d6039e2`) | The ASC sync state is closed and its tick is not virtual. The delegate fires at the start of every (re)simulated tick, after the time step is cached and before input events and abilities, so an earlier-sorted simulation (the combat model, priority 47) can issue its frame's activations, cancels and montage changes inside the ASC tick. | `ASC/Public/Abilities/NpAbilitySystemComponent.h`, `ASC/Private/Abilities/NpAbilitySystemComponent.cpp` |
| `UNetworkPredictionWorldManager::OnPostFixedTick(ServerFrame, EndTimeMS, bResimulating)` (M8 G1) | No delegate fires per fixed sim frame (`FixedFinalize` runs once per engine frame). A batch simulation outside NP (M8 minions, platform poses) needs a point after every model ticked frame F and the lag-comp history captured it, in the forward loop and for every re-simulated frame. `EndTimeMS = FrameToMS(F)` (section 6), the stamp `RewindActors` reads. Inert when unbound. Spike: `docs/notes/m8-spike-report.md` (spike 2). | `NP/Public/NetworkPredictionWorldManager.h`, `NP/Private/NetworkPredictionWorldManager.cpp` |

## 4. Spike S-FP: forward prediction of simulated proxies (inert)

Kept in the fork as recorded in combat.md 12.7 (`bdfa7e8`). **Every cvar defaults to 0, so behaviour is unchanged.** The
spike measured that forward prediction is not worth enabling yet; the report is the reference if it is revisited.

| Cvar (default 0) | Effect when 1 | Where |
|---|---|---|
| `np.Spike.SPPrepareRepeatedInput` | Forward-predicted proxies call `PrepareRepeatedInput` on the input they repeat. | `NP/Public/Services/NetworkPredictionService_Ticking.inl` |
| `np.Spike.SPPredictActivation` | A forward-predicted proxy may activate abilities / apply effects to itself, only inside its own simulation tick. | `ASC/Private/Abilities/NpAbilitySystemComponent.cpp`, `NpGameplayAbility.cpp` |
| `np.Spike.SPSendAttributeBase` | Also send attribute base values to simulated proxies. **Changes the wire format** (same value needed on both ends); a production version would make it unconditional. | `ASC/Private/DataTypes/EffectsDataTypes.cpp` |
| `np.FixedTickInterpolationBufferedMSOverride` (default -1 = off) | FP G0 test knob: worlds initialized after it is set use this interpolation buffer instead of the project setting (a sweep cannot override the settings struct per run otherwise). A measurement tool, not a design change: it does not pre-empt the owner's FP decisions. | `NP/Private/NetworkPredictionWorldManager.cpp` (`SyncNetworkPredictionSettings`) |
| `np.FixedTickDesiredBufferedInputCountOverride` (default -1 = off) | FP G0c test knob: the server input buffer depth per run, for the hop-1 sweep. Measurement only, same rule as the line above. | `NP/Private/NetworkPredictionWorldManager.cpp` (`SyncNetworkPredictionSettings`) |
| `np.Spike.LogResimCost` | On clients, log re-simulation wall time and frame count every 5 s. | `NP/Private/NetworkPredictionWorldManager.cpp` |

## 5. Engine overrides that go with the fork

`Plugins/EngineOverrides/` holds engine plugins copied into the project so they build against the forked plugins (Mover,
ChaosMover, SmartObjects). Mover's NPP liaison forwards the re-simulation flag to Mover, and Mover implements the
`PrepareRepeatedInput` hook above. Every Mover edit is marked "GAS-NPP fork"; the full list, with the engine files they
touch, is in [Mover's README](../EngineOverrides/Mover/README.md).

| Patch | Why | Where |
|---|---|---|
| `DidGenerateMove` blackboard entry kept for 64 frames (`84e4893`) | With 2 slots any rollback deeper than one frame invalidated it and smooth walking reset its spring on the first re-simulated frame (reconcile chains after dashes). | `Mover/Private/DefaultMovementSet/Modes/SimpleWalkingMode.cpp` |
| Smooth walking spring tolerances and `ToString` (`84e4893`) | Tolerances in line with the default sync state; `ToString` passed a `TCHAR*` to an ANSI builder. | `Mover/Private/DefaultMovementSet/Modes/SmoothWalkingState.cpp` |
| `FLayeredMoveFinishVelocitySettings::NetSerialize` writes its settings (`84e4893`) | The flag was never written when saving, so replicated moves ended with ClampVelocity/SetVelocity on the server only. | `Mover/Private/LayeredMove.cpp` |
| Re-simulation flag forwarded to Mover (`53c8716`) | Mover's own queries need to know they run inside a re-simulation. | `Mover/Private/Backends/MoverNetworkPredictionLiaison.cpp` |
| NP send byte counter (netcode lever 1, 2026-11-09) | To see which model and part fill the players' traffic. `np.Debug.NetBytes 1` counts every server AP/SP send per Model\|Target\|Part (input, sync, aux, cues, total); `np.Debug.NetBytes.Dump <label>` appends the window to `Saved/Logs/NPNetBytes.txt`. Off by default, wire unchanged. | `NetworkPredictionNetBytes.h/.cpp`, `TCommonReplicator_AP/SP::NetSend` and the fixed AP/SP `NetSend` in `NetworkPredictionSerialization.h` |
| Proxy send dividers (netcode step 3, 2026-11-09) | Cut the host upload without touching the 62.5 Hz simulation or the client input rate. `gstn.Net.SimProxySendEveryNTicks N` (console/ini, default 1) makes the host resend NP state to SIMULATED proxies only once the pending frame advanced N ticks; `gstn.Net.AutoProxySendEveryNTicks` is the same for the owning client (experiment, default 1). Listen+2 per client: SP N=2 idle 25.1->18.7 KB/s, moving 34.7->28.9; AP N=2 idle ->21.4, moving ->32.5. N=2 never looked at in a rendered client (proxy pop unverified). | `FReplicationProxy::OnPreReplication` in `NetworkPredictionReplicationProxy.cpp` (holds `CachedPendingFrame`, so `Identical()` skips the send) |

## 6. Step cost (flicker/lag thread, 2026-11-28)

PIE on the test hub (11 pawns) ran at ~22 irregular fps on a Ryzen 9 + RTX 4080 and the step cost grew for ~90 s: nearly all of it was
the ability system model copying state nobody read. Measured with the Insights scopes below (52 -> 99 fps, step 8.1 -> 3.1 ms).
Owner rule: rendering may drop, simulation ticks never change, so no patch here drops or slows simulation time by default.

| Patch | Why | Where |
|---|---|---|
| Insights scopes on the fixed step | One scope per model in the tick and smoothing services, plus `FixedTickServices`, `LagCompCapture`, `PostFixedTickBroadcast`, and `NpASC_*` inside the ability system step and `FillSyncState`. Without them ~6 ms per step was one unnamed block. | `NP/Private/NetworkPredictionWorldManager.cpp`, `NP/Public/Services/NetworkPredictionService_Ticking.inl`, `..._Smooth.inl`, `ASC/Private/Abilities/NpAbilitySystemComponent.cpp` |
| `np.MaxFixedStepsPerFrame` (default 0 = off) | The fixed loop had no cap (upstream `ToDo`): an overloaded machine spirals. Past the cap the leftover wall time is dropped. Off by default (owner rule above); a last-resort guard for min-spec experiments. | `NP/Private/NetworkPredictionWorldManager.cpp` |
| Ability system step on NP's buffers | `SimulationTick` copied the whole input sync state into a local and copied the rebuilt state into the output: two full copies per pawn per step. It now reads the input and writes the output slot in place; every output field is still written. | `ASC/Private/Abilities/NpAbilitySystemComponent.cpp` (`InternalSimulationTick` overload) |
| Smoothing copies only what the driver presents | `TFixedSmoothingService` copied the full sync state four times per instance per step. A model may declare `ModelDef::CopySmoothedSync(From, To)`; the ability system copies only `MontageSimulatorData`, the one field `FinalizeSmoothingFrame` reads. | `NP/Public/Services/NetworkPredictionService_Smooth.inl`, `FAbilitySystemModelDef` |
| Synced variable list cached per ability instance | `GetSyncedVars` walked every property of the class and looked up `PreRollback<Name>` by string, for every ability, every step. `GetSyncedVarsCached` computes it once per instance (a recompiled class gets new instances). | `ASC/Public/Abilities/NpGameplayAbility.h`, `ASC/Private/Abilities/NpGameplayAbility.cpp` |
| Ability sync state written in place | `FillAbilitiesCollectionDataFromSpecContainer` rebuilt every ability element, synced variable and task block each step (and grew slower as the heap fragmented). Elements are overwritten in handle order (no sort) and a synced variable block is reused when the slot owns it alone (`IsUnique`) and the type matches. | `ASC/Private/Library/AbilitySimulationLibrary.cpp` |
| Attribute list cached per set class | `FAttributeSetSyncData` and the modified-attribute types walked the set class by reflection (`GetAttributesFromSetClass`) for every set, every step and every serialize. A locked per-class cache of shared immutable lists, weak-keyed so an unloaded or recompiled class drops its entry. | `ASC/Private/DataTypes/EffectsDataTypes.cpp` |
| `np.ASC.Stats` | Logs per ability system the counts its sync state scales with (specs, instances, effects, tags, cues, attribute sets). | `ASC/Private/Abilities/NpAbilitySystemComponent.cpp` |

## 7. Exact fixed tick rate: the frame is the clock (2026-11-28, owner decision A)

The fork counted fixed tick time in whole ms (`FixedStepMS = (int32)(1000 / Rate)`, sim time `Frame * FixedStepMS`), so the project ran at 62.5 Hz, the nearest rate with a whole ms step. At 60 Hz that would have told every simulation 16 ms per 16.67 ms tick (4% slow motion, timers and lag comp off). Now every fixed tick time is derived from the frame number, never accumulated, so any rate is exact and identical on every machine. 62.5 Hz gives bit for bit the old stamps (tested).

| Patch | Why | Where |
|---|---|---|
| `FNetworkPredictionSimClock` | `TimeUS(F) = floor(F * 1e9 / RateMilliHz)`, `TimeMS(F) = floor(TimeUS / 1000)`, whole ms step = difference of two stamps (16, 17, 17 at 60 Hz, sums telescope), `StepSeconds = 1000 / RateMilliHz`. Rate in milli-Hz so 62.5 stays exact. | `NP/Public/NetworkPredictionSimClock.h` (new) |
| `FFixedTickState`: `FixedTickRateMilliHz`, `FixedStepSeconds`, `FrameToMS/FrameToUS/MSToFrames`; `FixedStepRealTimeMS`, `UnspentTimeMS`, interpolation accumulator and dilated step in double | All stamps (`GetTotalSimTimeMS`, service end time, interpolation time, buffered ms, lag comp current time, trace) go through the clock. `FixedStepMS` is now only the rounded nominal step for logs and heuristics: never multiply it by a frame. | `NP/Public/NetworkPredictionTickState.h`, `NP/Private/NetworkPredictionWorldManager.cpp`, `NP/Public/NetworkPredictionWorldManager.h` (`GetSyncStateAtTime`) |
| `FNetSimTimeStep`: `StepSeconds`, `StepMSExact`, `TotalSimulationTimeUS`, `RateMilliHz`, `MakeFixed` | The whole ms `StepMS` / `TotalSimulationTime` stay (stamps, cues, history) but anything that integrates uses `StepSeconds` / `StepMSExact`. Independent tick fills them from its whole ms step. | `NP/Public/NetworkPredictionTickState.h` |
| Services | Rollback view restore takes the previous stamp from the clock (the step is not constant in ms); fixed interpolation fraction in frames; smoothing alpha over the exact step; trace stamps from the clock. | `NP/Public/Services/NetworkPredictionService_{Rollback,Interpolate,Smooth,Input}.inl`, `NP/Public/NetworkPredictionSerialization.h` |
| ASC | `FAbilitySystemTimeStep::StepMs` exact, new `StepMsWhole` for effect periods (no more flooring 16.67 to 16); `GetFixedStepMs` and projectile `GetFixedStepMS` return the exact step. | `ASC/Public/DataTypes/AbilitySimulationDataTypes.h`, `ASC/Private/Abilities/NpAbilitySystemComponent.cpp`, `ASC/Private/ProjectilesSimulator/SyncedProjectileBase.cpp` |
| Mover liaison | `FMoverTimeStep::StepMs` = exact step (Mover integrates with it), `BaseSimTimeMs` = NP stamp. | `Plugins/EngineOverrides/Mover/.../MoverNetworkPredictionLiaison.cpp` |
| Default rate 60 | `FixedTickFrameRate` default and `Config/DefaultNetworkPrediction.ini` at 60. Project code without a time step reads `FGSTN_SimRate` (`Plugins/GSTNCore/.../Sim/GSTN_SimRate.h`). | `NP/Public/NetworkPredictionSettings.h` |

Nothing changes on the wire (the replicated sim time is still the whole ms stamp of the frame). Tests: `GSTNCombat.NP.SimClock.*`, `GSTNCombat.NP.Hits.LagComp.TimeRoundTrip`.

## 8. Render decoupling (render thread "Interpolare la grafica tra i tick", 2026-11-28)

Owner rule: graphics fully decoupled from gameplay. At 105 fps against the fixed tick (62.5 Hz then) the synced montage pose stood still on ~30-40 % of
the rendered frames. Everything a character shows now sits at the same time: the last two ticks blended by the leftover time.

| Patch | Why | Where |
|---|---|---|
| Synced montage shows NP's presentation state | `PresentMontageTime` ran a render-speed clock clamped to the latest tick. The latest tick is never ahead of real time, so the clock always sat on it and the pose moved only on frames that ran a tick (and was a tick ahead of the smoothed root). With a smoothed state (and now a proxy's interpolated one, `FinalizeInterpolatedProxyFrame`) `ComputePresentedTime` returns the interpolated time (`bInterpolated`): anchors as before, never back while the simulation goes forward (a forward restart holds until the blend reaches it). The old clock stays for a raw state (smoothing off). | `ASC/Private/MontageSimulator/NetMontageSimulator.cpp/.h`, `ASC/Private/Abilities/NpAbilitySystemComponent.cpp` |
| Montage blend never plays backwards | `FMontageSimSyncState::Interpolate` lerped any two times of the same montage: a loop wrap, a section jump or a restart into itself played the clip backwards for a tick. Only a forward step is blended. | `ASC/Private/MontageSimulator/NetMontageSimulatorData.cpp` |
| `FFixedTickState::GetPresentationAlpha()` | The smoothing alpha divided the accumulator by the int `FixedStepMS`; the tick loop consumes the dilated real-time step, so with time dilation the blend did not reach 1 (or clamped early). One helper, used by the smoothing service and by projectiles. | `NP/Public/NetworkPredictionTickState.h`, `NP/Public/Services/NetworkPredictionService_Smooth.inl` |

## Verifying a change to the fork

Run the PIE harness (`Tools/GASNPPTest/gasnpp_test.py`, dedicated server + 2 clients, `m.net(60, 15, 2)`) with scenarios
`abilities`, `forced_rollback`, `server_dash` and `combat_spike`: every `CMP` line must be `OK`. See
[testing.md](../../docs/architecture/testing.md).
