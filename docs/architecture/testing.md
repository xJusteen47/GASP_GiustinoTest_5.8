# Testing the GAS + NPP + Mover integration

Two layers: Automation tests for the pure input and combat logic (`GSTNInputCore`, `GSTNCombatCore`), and a PIE network harness for everything simulated.

## Automation tests (`GSTNInput.Core.*`, `GSTNCombat.Core.*`)

Pure, deterministic tests. `GSTNInput.Core.*` (input history, classifier, matcher, slots, resolver) live in `Plugins/GSTNInput/Source/GSTNInputCore/Private/Tests/`; `GSTNCombat.Core.*` (the standard command set, the combat tags and the project's combat settings) in `Plugins/GSTNCombat/Source/GSTNCombatCore`. 94 tests today across `GSTNInput.Core`, `GSTNInput.NP` and `GSTNCombat.Core`. Run them in the editor (Session Frontend > Automation, filter `GSTNInput` or `GSTNCombat`) or headless with the editor closed (the command runs both prefixes; a second `RunTests` in the same `-ExecCmds` may be dropped, so use `+`):

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<project>\GASP_Giustino2.uproject" -ExecCmds="Automation RunTests GSTNInput+GSTNCombat;Quit" -unattended -nullrhi -nopause -log
```

The result is in `Saved/Logs/GASP_Giustino2.log` (search `Test Completed`). Test names are `GSTNInput.Core.Input.<Area>.<Case>` and `GSTNCombat.Core.<Area>.<Case>`; sources are in `Private/Tests/`. `GSTNCombatNP` (plugin `GSTNCombatNP`) has no Automation tests; the combat model is covered by the PIE harness below.

`GSTNInput.NP.*` (in `Plugins/GSTNInputNP/Source/GSTNInputNP/Private/Tests/`; the module moved from the `GSTNInput` plugin to the new `GSTNInputNP` plugin, test names and the `RunTests GSTNInput+GSTNCombat` filter are unchanged) tests the input simulator against a mock host, without a world: `Simulator.*` (requests, buffer, forced commands, unbound commands, `Locks.Global`, `Locks.Root`, `CommandExecutedEvent`), `Bindings.Table`, `Context.ActivationContext`, `Component.Standalone` (the standalone component's defaults and its sync state round trip). Added in S2c-S2e: `GSTNInput.Core.Input.Locks.*` (lock tag mapping, roots, global lock), `GSTNInput.Core.Input.Events.*` (outbox, query, dispatcher, reentrancy, subsystem) and `GSTNCombat.Core.Locks.NativeRoots`. The `GSTNInput.NP` and `GSTNCombat` prefixes run with the same `RunTests GSTNInput+GSTNCombat` command. Added with the independence work: `GSTNInput.Core.Input.Blueprint.*` (the Blueprint wrappers of conditions, priority criteria and reset rules, against native stand-in classes), `GSTNInput.Core.Input.Settings.Contributions`, `GSTNInput.NP.Context.BlueprintProvider` and `GSTNCombat.Core.OwnSettings` (the combat plugin's own config file and its contribution to the input settings).

## C++ side (`GASNPPTest/`)

- `UGSTN_GASNPPTestComponent` (on `BP_GASNPP_TestCharacter`): registers the test mapping context on the local pawn, counts Mover rollbacks and simulation ticks (and how many were re-simulations), injects input (`StartHoldingInput`, `StopHoldingInput`, single-frame press) and exposes `GetStateSnapshot()`: a JSON of role, counters, transform/velocity/mode, attributes, tags, active effects, cooldowns. Server and client copies of the same pawn are compared through it.
- `GSTN_TestAbilities`, `GSTN_TestAttributeSet`, `GSTN_TestEffects` (Dash, Buff, stamina regen): throwaway content that exercises prediction, cost, cooldown, attribute modification.
- Game mode `GM_GASNPPTest`, input `IMC_GASNPP_Test`, `IA_GASNPP_Dash`, `IA_GASNPP_Buff`.

## Python side (`Tools/GASNPPTest/gasnpp_test.py`, run in the editor Python console)

**Primary configuration: listen server.** One player hosts and plays, the others are clients; "Run Under One Process". World 0 is the host (its pawn is authority **and** locally controlled), worlds 1..N are clients. The dedicated server (world 0 with no local player, clients 1..N) stays as a secondary check.

```python
import sys; sys.path.insert(0, r"<project>/Tools/GASNPPTest"); import gasnpp_test as m
m.setup_editor(True)          # before Play: test GameMode + PIE settings = listen, host + 2 clients (not saved), no CPU throttling
                              # secondary check: m.setup_editor(True, 'dedicated', 2)
m.net(60, 15, 2)              # lag ms, jitter ms, packet loss %
m.check_topology()            # after Play: (mode, problems); [] = roles are what the mode promises
m.reset_all(); m.scenario_abilities()   # every player, the host included; or scenario_forced_rollback / scenario_server_correction / scenario_accounting
print(m.report())             # counters + authoritative copy vs every other world's copy of each pawn
m.setup_editor(False)         # after Stop: restore GM_Sandbox, throttling and the PIE settings
```

- `LevelEditorPlaySettings` is **not exposed to Python** in 5.8 (checked live), so `setup_editor` only does the GameMode and throttling part and returns what to start PIE with. Start PIE with the play tool (Rider MCP `ue_play`: `netMode=listen, players=3, runUnderOneProcess=true`; dedicated: `netMode=client, dedicatedServer=true, players=2`) or by hand in Play > Advanced settings (listen: players = host + clients). `ue_play` persists these into the editor's PIE settings; restore them afterwards (ConfigSettingsToolset, section `LevelEditor/PlayIn`: `PlayNetMode`, `PlayNumberOfClients`, `RunUnderOneProcess`, `bLaunchSeparateServer`). Do not `time.sleep` inside an editor Python call: it blocks the game thread and the scenario timeline with it. Start the scenario, let the call return, wait ~15 s, then call `report()`: a report taken while the scenario runs shows transient position/stamina differences.
- Input injection is the same path for every player: `hold` / `release` / `press(index, action)` go through the Enhanced Input subsystem of the world's local player. In listen `index 0` drives the host's own pawn; on a dedicated server it raises (no local player). `force_reconcile*` refuse index 0 (the authority never reconciles). Scenarios take a world `index`; targets (`server_apply`, `server_correction`, `accounting`, `server_dash`) default to the pawn key of that world's player (`key_of_player`), since player ids depend on join order.
- What each `CMP` line compares (the authoritative copy is always the one in world 0; position, mode, attributes, tags, combat history as before):
  - `host-local(w0) vs simulated(wN)`: the host's own pawn against a client's view of it (listen only).
  - `server-copy(w0) vs autonomous(wN)`: a client's own pawn against its authoritative copy on the host/server.
  - `server-copy(w0) vs simulated(wM)`: a client's pawn as another client sees it.
  - `CMP RESULT: k/n OK` closes the report; `report(pos_tol, proxy_pos_tol)` can loosen the position tolerance for simulated (interpolated) copies. The first line of `report()` carries the `check_topology()` problems, if any.

- `force_reconcile_on_mode`: forces a reconcile while the client pawn is in a given mode (e.g. on the wall with `GA_WallSlide` active). `np.ForceReconcile` is one global cvar under "Run Under One Process", so it is set again every frame until the target client's rollback counter increases.
- With network emulation on, packet loss (`m.net(60, 15, 2)`) alone causes a few Sync/Aux mismatch reconciles around dashes (seen live in listen: 3 in one `scenario_abilities` run, none at `m.net(60, 15, 0)`), so `unexplained` can be non-zero at 2% loss; judge the code at 0% loss. A clean run = host/server and client snapshots equal after the scenario and **no reconciles that were not forced**, with one known exception (below). Unexpected reconciles almost always mean simulation reads state that is not rolled back (see the rules in gas-npp.md).
- **Known exception (frame-offset resyncs).** Network Prediction re-maps the client's frames to the server's (log: `ReconcileFromInputOffset Old Offset X, New Offset Y`) whenever the server simulated ticks without that client's input, and the client's simulation time jumps with it. Expected causes: turning network emulation on (the added round trip), packet loss, and a hitch. In PIE "Run Under One Process" a hitch stalls server and clients together and costs one offset change per client. With nothing of that kind going on, the offset stays put: 0 changes in 60 s idle at lag 0. Keep the editor's Project Settings tab closed during tests: its image pickers stall the whole process for ~300 ms after editor Python calls. An offset change can make an idle pawn mismatch on the period timer of a periodic effect (`GSTN_GE_StaminaRegen`: "Current period Time MS"), a moving one on Mover. So judge by `mark_log()` before the scenario and `report_reconciles(mark)` after it: `unexplained` (state-mismatch reconciles **not** on the frame of an offset change) must be 0, `forced` counts the `np.ForceReconcile` ones, `max_burst` is the most mismatches in one wall-clock second. The log read is the log of **the editor process the script runs in**, not "the" project log: with two editors open (Development and DebugGame) the second one writes `<Game>_2.log`. `_log_path()` takes `-ABSLOG`/`-LOG` from the command line if present, else writes a unique token (pid + uuid) with `unreal.log`, flushes and picks the `<Game>*.log` that contains it (cached; costs up to ~1 s once). `mark_log` / `report_reconciles` flush first (`unreal.log_flush` if exposed) and wait until the file size is stable (max ~0.5 s) so buffered lines are not missed; a half-written last line is dropped. How the fork recovers from a hitch: `UNetworkPredictionPlayerControllerComponent::AdvanceLastConsumedFrame` and `UNetworkPredictionWorldManager::SendFixedTickInputsToServer`. A client input lost in transit can only be recovered by a redundant copy sent before the server consumes that frame (the gap is filled with the previous input, logged as `Gap in input stream`). Accepting late frames does not help: UE drops reordered packets, and time dilation keeps the server's buffer shallower than the one-way latency, so a late copy always arrives after the frame was consumed (tried and measured, 0 repairs in 30 hitches).

## Safety net: Validate preset and golden replays (roadmap #139 P1)

- `Tools\CI\Run-Timed.ps1 -Preset Validate -Log Saved\Logs\ci\validate.log`: Data Validation (the GSTN validators included) of every asset under
  `/Game/GSTN/Characters`, headless (`Tools/GAS/validate_characters.py` with `VC_GATE=1`). FAIL on an asset with errors that is not listed in
  `Tools/CI/validate-baseline.txt` (known errors, each with its issue; the list only shrinks). Report: `Saved/MoveMigration/validate_characters.txt`.
- `Tools\CI\Run-Golden.ps1`: plays the golden replays of `Tools/GASNPPTest/golden/golden.json` (short listen matches, host + 2 clients, kits given
  before frame 1 through `gstn.Replay.WaitForGo`, input-only actions after it; the `.gstnrep` files sit next to the manifest). Every playback must
  log `GSTN Replay: RESULT OK`: the simulation computed the same state, every model and frame, from the same inputs. A refactor that changes one
  model's state layout on purpose runs with `-Allow <model>` (e.g. `CombatSim`) and is judged on every other stream (Mover, ability system,
  the world's query hash). `-Record` records them again: only when the game is meant to change, in the commit that changes it.

## Asset setup script

`Tools/GAS/setup_gas_assets.py` (editor Python console or headless `UnrealEditor-Cmd -run=pythonscript`): idempotent. Step 1: `IMC_GAS_Abilities` with IA_Jump; step 2: abilities and `GSTN_AbilityInputComponent` on the test character; step 3 (opt-in `--wall-transition`): replaces Falling's `GSTN_WallEntryTransition` by `GSTN_AbilityWallEntryTransition`. Backs Blueprints up to `Saved/Backups/GAS` first.

## When to run what

- Changed an ability, tag, effect or anything in the ability tick: run `scenario_abilities` and `scenario_forced_rollback` with lag/jitter/loss on.
- Changed a wall mode or transition, or Mover sync/aux state: run `scenario_jump_wall` (ground jump, grab the wall, wall slide), `scenario_server_correction` on the wall, and `force_reconcile_on_mode` while in the wall mode.
- Reading reconciles: `np.LogReconcileField 1` (every world, editor builds) logs the first differing field of each `ShouldReconcile` (`ReconcileField: History:`, `Different Effects`, `Effect.PeriodTimeMS`...) right before the `Reconcile required` line; the effect leaf lines also appear without a reconcile (the delta serialization calls the same comparison), so read the ones that precede a `Reconcile required` line. `report_reconciles` counts a mismatch as explained when it shares the engine tick and the offset of a `ReconcileFromInputOffset` line (logged for every change while `np.PrintReconciles` is on; otherwise it is rate-limited to one line per second for the whole process, which hid the second change of a startup hitch and made its mismatches look unexplained) (every model of the entity logs its own mismatch a few ms later), and attributes the rest to a model (`unexplained_by_model`: mover, asc, combat). The strict checks require `unexplained_ours` (everything but Mover) to be 0; Mover position corrections are listed apart. The `CameraYaw: 0` against `64` in a combat dump is the command of a frame the server substituted: the command is not part of any `ShouldReconcile`, so it never causes a reconcile.
- Changed adoption or the timeline abilities: `scenario_triggered_timeline` (a timeline ability started by an owned-tag trigger through the tag raiser probe, adopted by the combat tick; two presses, the second with a forced reconcile over the adoption; judges the `Test.State.Triggered` span on the server and the owner, exactly one `TimelineStarted(Adopted)` per press on the authority, nothing left over) and `scenario_timeline_cancel`. The unit tests are `GSTNCombat.NP.Timeline.Adopt`.
- Changed the combat model (`Plugins/GSTNCombatNP`): run `scenario_combat_spike` (the `Dash` button -> test dash, `HitstopTestButton` -> hitstop window, forced reconciles across both) with lag/jitter/loss; `combat_tap(client, mask)` sends a one-frame press. Turn on `np.PrintReconciles 1` in every world: the harness rollback counter counts each rollback twice, the log shows which ones were forced.
- Command locks (`scenario_combat_lock`, PASS 12 checks on the listen server with the test content below): a stance that owns `Input.Lock.Command.Attack` while its button is held; the dash still activates, an attack press does nothing, releasing the stance while attack is held lets the attack out, a forced reconcile while the stance is held. Uses `combat_hold(client, mask)` / `combat_clear(client)` (scripted held buttons). In listen mode also check that the host's own pawn publishes `Input.Event.CommandExecuted` once per activation (the outbox is drained on the authority, never "when there is no local player").
- Changed input resolution (`GSTNInput` slots, bindings, contexts): `scenario_combat_activation`, `scenario_combat_main_inputs` (run it with `camera_yaw=0` and `90`), `scenario_combat_context`.
- Startup: `abilities_startup(runs=3)` restarts PIE and runs `scenario_abilities` `settle_seconds` (3 s) after every pawn has its input ready, to look for a burst of Sync/Aux mismatches at startup (26 at once were seen on client 2). Poll `abilities_startup_result()`. **Known fork startup burst** (fix proposed: the fork now skips server states ahead of the local pending frame, see PATCHES.md §1; re-run `abilities_startup` to confirm the burst is gone, then remove this note): on every PIE start (6-12 mismatches, bursts up to 12-15, in all runs) the log shows reconciles at `Offset: 0` while a late-joining client's local Mover mode is still `None`, followed by `RollbackFrame N AHEAD of PendingFrame 0` (the rollback is a no-op) and the first `ReconcileFromInputOffset`, all before the scenario starts. It happens before the simulation of that pawn exists, so it is reported (`startup_*` keys) but not judged; the verdict looks only at the scenario window (unexplained mismatches, burst, CMP). It was not compared against a build without the M2 code. The first scenario started right after PIE start without the settle period (`combat_spike` run 1) shows it too: 6 unexplained, and 0 on the rerun. Open item: in the scenario window of a freshly started PIE (3 s after ready, lag 60/15) 2 single mismatches per run remain: the client predicts `Falling` for a pawn standing still on the ground (position and velocity equal), the server `Walking`; CMP is 6/6 at the end, and the same scenario in an already running session shows none apart from the jitter-driven offset changes. Not traced (only Mover state differs in the dump), not seen with the combat scenarios.

### Strict combat scenarios (`_Run`)

`scenario_combat_spike`, `scenario_combat_lock`, `scenario_combat_activation`, `scenario_combat_main_inputs` and `scenario_combat_context` do not just inject input: a sampler records every editor tick, for the authoritative copy (world 0) and the client's own copy, the `Test.*` tags, stamina, cooldowns, Mover mode and the combat request (binding index + 1 and frame), and checks run as timeline steps over windows of those samples. A scenario cannot pass vacuously: every absence ("attack locked: no `Test.State.Attacking`") is paired with a positive precondition (stance active the whole window), the activations assert tag + cooldown + stamina drop, the airborne scenario asserts the pawn is not `Walking`. The verdict is one `unreal.log` line (`log_error` on FAIL) listing every check; `last_checks()` returns `(verdict, [(ok, label, detail)])`. `combat_spike` and `combat_lock` also assert that the forced reconciles happened (total client rollbacks went up; `np.ForceReconcile` is one global cvar, so another client may take it) and that `report_reconciles` has 0 unexplained mismatches. Read `np.PrintReconciles 1` and `report()` as before.

Button names are never indices: `button_index('Attack')` / `button_mask(name)` look up `Input.Button.<Name>` in `/Game/GSTN/Input/IC_GASNPP_Test` at scenario start (an int is still accepted as a raw index), so reordering the buttons in the asset does not break anything. `_require_test_config` refuses to run if the pawn's combat component uses another input config.

### Suite reset (`run_suite`)

Before every scenario `reset_lanes()` puts each pawn on its own lane (`lane_offset`: the spawn, 15 m to -X, 15 m to -Y; the floor is clear there, the wall of `scenario_jump_wall` is on +X) through `ServerResetTestState` (teleport onto the floor under the lane, velocity zero, probe and bulk abilities, bulk/stats/hitstun/escape effects, weapon stat effects and meters cleared), and waits until every world shows each pawn on its lane, at rest, in Walking (a second reset if a pawn was nudged by another that had not left yet). A lane that never settles records `RESET FAILED` for that scenario instead of running it from an unknown pose. Lanes are measured from each pawn's own spawn, and the spawn is random: the test pawn's capsule is a Blueprint component, so the class default object has no root primitive and `ChoosePlayerStart`'s occupancy test sees every PlayerStart as free; two or three pawns often spawn on one start. On `L_Test_Combat` (starts (0, ±300) and (-300, 0)) a pawn spawned on (-300, 0) gets lane 1 at (-1800, 0) and falls during a walk (3 of 5 second PIEs, 2026-11-29). A scenario called directly (not through `run_suite`) needs `reset_starts()` first: one PlayerStart per pawn, then `lanes_settled`. `combat_spike` fails the check 'pawns start apart' and `abilities` / `forced_rollback` log a warning when two pawns start within `START_APART_CM` (`pawn_overlaps()`): a walk that pushes another pawn makes Mover reconcile in bursts of 40-70 and moves the pawn in a hitstop window. The loadout is the one thing the reset cannot undo (no empty loadout in the combat API): `run_suite` refuses to start on pawns that carry one, restart PIE first. `ReadSnapshotEntry(frame)` on the test component returns the H6 step snapshot entry of a pawn as JSON (tracker pose, hurt states, reaction flags, damage percent).

### Wall mode in the scenarios (`WALL_MODE`, `wall_mode()`)

The wall scenarios (`jump_wall`, `force_reconcile_on_mode`, `hit_on_wall`, `hit_on_wall_hit`, `impact_wall_mode`) wait for `wall_mode()`: `WALL_MODE` when it is set, otherwise the mode the pawn's Falling wall entry transition grabs on an unmarked wall, read from the live pawn (a surface-driven transition's `UnknownSurfaceModeName`, a plain one's `TargetModeName`). Since `SandboxCharacter_Mover` uses the surface-driven entry (wall-slide-v2.md 6.9) that is `WallSlidingV2`; the scenarios used to compare against a hard-coded `WallSliding` and reported "never on the wall". The test surfaces the scenarios spawn (`AGSTN_TestSurface`) offer `Surface.Behaviour.WallSlide` and `Stand`: a provider that answers without `WallSlide` forbids the slide, and the surface-driven entry refuses it. `hit_on_wall_hit` taps the attack on the way down (200 cm/s under the top of the v2 rise), not at a fixed delay: the v2 slide keeps the entry momentum and is back on the floor about 0.8 s after the top.

### M3 spike probes (`spike_grants`, `spike_stats`, `spike_triggers`)

Live checks of the three M3 spikes (static analysis and numbers: `docs/notes/m3-spike-report.md`). Probe content lives in `GSTN_TestProbeAbilities.h` (trigger abilities, 40 distinct bulk-grant ability classes), `GSTN_TestEffects.h` (`Test.Probe.*` tags and effects) and `UGSTN_TestAttributeSet` (`ProbeEventCount`, `ProbeTagCount`, `ProbeSpeedScale`, `ProbeGravityScale`); nothing is in the test Blueprint's `DefaultAbilities`, the scenarios grant and revoke what they need on the server. `UGSTN_GASNPPTestComponent` has the server-side helpers (callable from Python: `server_grant_bulk(first, count)`, `server_revoke_bulk()`, `server_set_bulk_effect(bool)`, `server_set_stats_preset(0|1|2)`, `server_grant_probe(name)`, `server_revoke_probes()`, `count_owned_bulk_specs()`, `set_stats_probe_enabled(bool)`, `reset_probe_counters()`) and the snapshot gains a `probe` object (owned bulk specs, spec total, active abilities, per-trigger counters, MaxSpeed / gravity in effect) plus the four probe attributes in `attributes`, so `report()` compares them too.

```python
m.setup_editor(True); m.net(60, 15, 0)   # PIE started as above; judge these at 0 % loss (loss causes reconciles of its own)
m.scenario_spike_grants(client=1)        # ~19 s. 40 specs + an infinite effect granted outside the simulation, revoked, a different 20 granted
m.scenario_spike_stats(1, 2)             # ~13 s. two pawns with different speed and gravity scales, forced reconciles across the change and the jump apexes
m.scenario_spike_triggers(client=1)      # ~25 s. GameplayEvent and OwnedTagAdded triggers, forced rollbacks across the activation, swapped grant order
print(m.last_checks())                   # (verdict, [(ok, label, detail)]) once the log shows the verdict; never start another scenario before it
```

Run each with `client=0` too in listen mode (the host's own pawn: no reconcile expected, the owner is the authority). `scenario_spike_triggers(client, fork_patched=False)` turns the "nothing happens while a frame is restored" checks into notes, to measure the unpatched fork (`Plugins/GASNPP/PATCHES.md`, section 1). Not measurable from Python and left as notes: bytes per send of the 40 specs (read `stat net` in the owner's world before and after the grant) and the one-frame cost of creating the 40 instances (Insights). The stats probe rewrites Mover's settings from the component's pre-simulation tick, not from a Mover movement modifier, so queueing a persistent modifier from outside the simulation (L5) is not covered. The raiser abilities activate on the release of `IA_GASNPP_Buff` (the test buff uses its press), and the ability system activates only the first ability found for an (action, event) pair, so grant at most one raiser at a time.

### Test content the scenarios assume

From `docs/notes/test-content-names.md` (`setup_gas_assets.run(combat_input=True)` builds it; the five strict scenarios pass on the listen server with it):

- Abilities `GSTN_GA_TestAttack` (Attack commands x Grounded/Airborne, owns `Test.State.Attacking` for `ActiveFrames`) and `GSTN_GA_TestStance` (Special commands, owns `Test.State.Stance` and `Input.Lock.Command.Attack` while the trigger button is held); existing `GSTN_GA_TestDash`, `GSTN_GA_TestBuff`. The harness reads their tags by name (`Test.*` tags are in the snapshot).
- Buttons in `IC_GASNPP_Test`: Attack, Special, Crouch, Dash, Buff. Slot set `SS_GASNPP_Standard` (16 standard slots), binding set `BS_GASNPP_Test`.
- `Command.Dash` / `Command.Buff` get press slots in `SS_GASNPP_Standard` from the setup script (rebuilt from scratch on every run). Not covered, no content yet: the buffer, motion, chord and spin scenarios of combat-m2-sim-input.md section 8, the light-tilt (aim zone) and "crouch 2 frames after the attack" cases of `main_inputs` (the editor tick cannot place a press with frame accuracy), and the airborne-less / bindingless parts of the context test (every attack command has both bindings). `combat_spike`'s hitstop step runs only if `HitstopTestButton` is set on the combat component; otherwise it is a note.
- `combat_main_inputs` proves the four commands resolve to four different bindings (all use `GSTN_GA_TestAttack`, so the binding index in the request is the only distinguishing signal) and that the camera yaw changes nothing; it does not assert which command is which.
- Other helpers: `start_mode_log` / `stop_mode_log` (mode transitions), `measure_smoothness` (visual smoothing of the simulated pawn), `server_apply` / `server_remove` (apply or remove an effect on the server), `scenario_server_dash`.

### Test map `L_Test_Combat` (M4 H13a)

`Content/GSTN/_Test/Maps/L_Test_Combat.umap`, built by `Tools/GAS/build_test_combat_map.py` (headless `-run=pythonscript` or the editor console; idempotent, it only saves that map): a floor, three player starts, a wall (`PM_Test_Wall`), a breakable glass panel (`AGSTN_TestSurface`, `Surface.Type.Glass`, `PM_Test_Glass` look-alike), a KO zone and three trampolines (flat 300x300, tilted 25 degrees 200x200, wall-mounted 70 degrees 600x400). Its game mode is `GM_GASNPPTest`. To run scenarios on it: `unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level('/Game/GSTN/_Test/Maps/L_Test_Combat')`, then `m.setup_editor(True)` and PIE as usual (never save the harness map). The scenarios keep spawning their own props and clear only what they spawned (`ClearTestSurfaces` skips level actors). Known limits: `impact_wall` counts every test surface, so the panel of the level confuses its glass check, and `trampoline` at 2 % loss was 5.32 cm against 5.0 on the tilted pad (the tolerance is tight, as in H12). Other H13a tools: `validate_combat_content.py` (prints every validator's matrices), `make_hurtbox_set.py`, `bake_sockets.py`, `setup_gas_assets.py --h13-content`.

### Parts scenarios (`SUITE_PARTS`, `Tools/GASNPPTest/parts_scenarios.py`)

`part_break`, `part_cap`, `part_hitgroups`, `part_rollback`, `part_host` (listen only) and `part_restore` for the `GSTNParts` plugin (needs it enabled; not in `SUITE_DEFAULT`). Each needs a FRESH PIE: `parts_batch(names, lag, jitter, loss)` ends and restarts PIE (with the play settings the editor has) before each and runs them; poll `parts_batch_report()`. The test content is adjusted in memory only (the six hurtboxes of `HBS_Test_PawnParts` in the pawns' hurtbox set with only the target part's reachable, a small part cap, `PartResolve` in the rules) and put back by `parts_reset()`; the part set is attached by hand on every world. A run needs the `--parts-content` assets of `setup_gas_assets.py`. The part events are read with `GSTN_PartsKitLibrary.GetPartEventLog` (the project's test component does not record them). Details and numbers: `docs/notes/m4b-doc-deltas.md` "P7 part 2".

### P14 sweep and the parts sample content

`Tools/GAS/setup_parts_sample_content.py` writes the plugin-owned sample content under `/GSTNParts/Samples` (editor Python or headless `UnrealEditor-Cmd ... -run=pythonscript -script=...`; idempotent, rerunning gives a byte-identical part set asset) and `validate_combat_content.py --parts` runs the validators over it (one log line "validation: N assets, E errors, W warnings"). The M4b closing sweep, all at the harness level with the editor's own PIE settings: `SUITE_PARTS` in listen (3 players, one process) and dedicated (2 clients) at `net(60, 15, 0)` and `net(60, 15, 2)`; `SUITE_DEFAULT` in listen with the plugin enabled, then with it disabled in the `.uproject` (rebuild, run, re-enable, rebuild). A scenario that is red once is re-run once in a fresh PIE before it is called red. The first launch of the editor after a build must be left alone for about a minute after the log line "Editor ready": a Rider script call that is cancelled or that arrives while the editor still loads crashed the editor twice (RiderLink script executor). The harness reports no bytes per second; the fragment sizes come from the `GSTNParts.NP.Fragment.*` tests (log lines "Fragment bytes").

### Defence and link suites (M6: `SUITE_DEFENCE`, `SUITE_LINK`)

`Tools/GASNPPTest/defence_scenarios.py` (`SUITE_DEFENCE`, 13: shield block, bubble, out of shield, break, mode off, grab on a shield,
parry from the shield and from a move window, landing bounce and get-up, ground and wall tech, SDI) and `link_scenarios.py` (`SUITE_LINK`,
19: `link_spike`, `link_rollback` and `link_break_distance` in the three pairings host grabs client / client grabs host / client grabs
client, `grab_immunity`, `grab_throw`, `grab_mash`, `grab_interact`, `grab_gate`, `throw_at_enemy`, `latch_big_enemy` in three pairings and
its bystander variant). Both need the plugins enabled and the saved test content (below). Each scenario needs a FRESH PIE:
`defence_batch(names, lag, jitter, loss, report=..., module=None or link_scenarios)` ends and restarts PIE before each (play settings as
the editor has them) and writes the report under `Saved/Logs`; poll `defence_batch_report()`.

- **Pairings.** The host takes either role: the host has no prediction and no wire to itself, so the judged corrections are on the clients
  (exactly one at link start and one at link end on each client that simulates a partner, none while the grabber walks). Presentation is
  judged on the grabber's own world AT THE SAME SIM FRAME against the authority (the frame that world shows the grabber at; the latch
  check does the same for the rider); the time-aligned reading (one constant delay removed) is a note only.
- **Dedicated server.** `setup_editor(True, 'dedicated', 2)` and PIE with `netMode=client, dedicatedServer=true, players=2`: two pawns per
  world, no host pawn, so the pairings that name the host do not apply. `defence_batch`'s ready check accepts it.
- **2 % loss needs a host at tick rate.** In one process the editor runs the three worlds at 20-40 fps (game-thread bound) and an editor
  host alone at about 14 fps, so long host frames starve the server's input buffer (HANDOVER 59). For the link spike at 2 % use the
  standalone host: `powershell -File Tools/GASNPPTest/link_standalone.ps1 -Loss 2 -Report <dir>/<name>.log -Tag <tag> -NullRhi`
  (`-PrintReconciles` for every client reconcile in the client logs, `-NoLink` for the bytes/s control). It launches a standalone listen
  host (a game process running `link_standalone.py` through `-ExecCmds`) and two client processes, runs a warm-up spike (not judged: a
  fresh uncooked client pays one 270-310 ms frame at its first dash) and the three pairings, and reports the host's frame statistics
  (97-101 fps there) and its upload over the held-link window (`UGSTN_GASNPPTestComponent::GetNetDriverTotals`). Only `link_mp`'s
  scenarios run that way: the rest of the suites read the authority's world from the editor's Python.
- **Content.** `Tools/GAS/setup_defence_link_content.py` writes the plugins' test content (Blueprint children of the native shield,
  counter, tech, get-up and link moves; the link types; the six `KIT_Test_Defence*` / `KIT_Test_Link*` kits) and the defence and link
  steps of `/GSTNCombat/Rules/GSTN_CombatRules_Standard`. Idempotent (a rerun saves nothing), refuses to save a package that was already
  dirty, run headless or in a fresh editor, never in a harness editor. `validate_defence_content.py` checks it.
- **Connect refusal.** A client with a different set of combat sync fragments is refused at Hello (the fragment signature is part of the
  network version). Check with two standalone processes, one started with `-DisablePlugins=GSTNLink`: the host logs "connecting with
  invalid version", the client `OutdatedClient` (F14: `Saved/Logs/f14-sweep/refusal-linkoff-*.log`). One-process PIE cannot run it.
- **Extension test.** `Plugins/GSTNExtensionTest` (test only) adds a link type and a defence step from outside both plugins; enable it in
  the local `.uproject` to build and run `GSTNExtTest.*`.
- **Bytes.** `GSTNDefence.NP.Fragment.*` and `GSTNLink.NP.Fragment.*` assert the sizes of combat.md section 15.

### Mount scenarios (M7: `SUITE_MOUNT`, `Tools/GASNPPTest/mount_scenarios.py`)

`SUITE_MOUNT` (10): `mount_basic`, `mount_refused`, `mount_heavy_refused`, `dismount_drop`, `mount_interact_priority`, `dismount_predicted`,
`mounted_hit`, `throw_rider`, `boost_jump` (both measure spike 4) and `mount_forced_reconcile` (forced reconciles on both clients around the
mount and a throw; they must change nothing). `rider_attack` is written but not in the suite (no kit has the `Role.Rider` attack binding).
Run `ds.defence_batch(ms.SUITE_MOUNT, module=ms, report=...)` after `ms.prepare_editor()` (writes the plugin's test kits and pair moves).

- **Headless driver.** An editor process with `-nullrhi -unattended -ExecCmds="py <driver>"` (driver copied to TEMP, forward slashes, no quoted
  path with spaces, quits by itself), as the thread's `Saved/M7xx/run.ps1 -Job harness`. The PIE ini
  (`Saved/Config/WindowsEditor/EditorPerProjectUserSettings.ini`) must be `PlayNetMode=PIE_ListenServer`, `PlayNumberOfClients=3` for the run;
  edit it only with NO editor of the worktree open (a running editor rewrites it on quit) and restore it afterwards. Without it every scenario
  times out with "pawns not ready".
- **Ready check.** `defence_batch` now waits until every pawn is keyed by its player id (`P<id>`) with the same keys on every world; before, a
  pawn whose player state had not replicated was keyed by its actor name and a scenario's rig missed it (a setup flake of long batches).
  A scenario that still fails at setup passes when rerun alone.
- **Not covered.** Dedicated server, a run of the mount suite at 2 % loss after G9, `rider_attack`.

### Minion scenarios (M8: `SUITE_MINION`, `SUITE_MINION_NET`, `SUITE_MINION_BENCH`, `Tools/GASNPPTest/minion_scenarios.py`)

Dedicated server + 2 clients (`PlayNetMode=PIE_Client`, 2 clients), `-nullrhi` on the laptop, with the `GSTNMinion` plugin enabled. The minions come from the bench
(`gstn.Minion.Bench.*`, no content needed: transient definitions). Run `ms.run_batch(names=None, lag=60, jitter=15, loss=0, report='<file>')` (each scenario in a
fresh PIE) and poll `ds.defence_batch_report()`; `names` defaults to `SUITE_MINION`.

- **`SUITE_MINION`** (11): `minion_hits_player`, `minion_tokens`, `minion_replicate`, `minion_late_join`, `minion_player_hits_minion`, `minion_reaction_tiers`,
  `minion_lagcomp`, `minion_lod`, `minion_tokens_brain`, `minion_wave` and `minion_forced_reconcile` (forced reconciles on client 1 while a minion hits a fighter: forced ones
  expected, no unexplained reconcile, corrections bounded by `GSTN_FR_MISMATCH_MAX` / `GSTN_FR_BURST_MAX`, the damage percent equal in every world afterwards).
- **`SUITE_MINION_NET`** (2): `minion_late_join` and `minion_replicate` (packs, relevancy grants, registry check).
- **`SUITE_MINION_BENCH`** (2, about a minute each): `minion_horde` (host budget under a fight, the T0 cap) and `minion_bytes` (bytes per second per client over a window).
  Environment variables: `GSTN_HORDE_SECONDS` (length of the horde fight, default 60, 20 on the laptop) and `GSTN_BENCH_WINDOW` (byte measuring window in seconds,
  default 10). Numbers from a laptop with `-nullrhi` are provisional, not the M8 section 11 measurement.
- **Headless tests** (no PIE): `GSTNMinion.Core.*` (pure, run with `Automation RunTests GSTNMinion.Core`), `GSTNMinion.Runtime.*` and the other runtime families in the
  `GSTNMinionTests` module. Several scenarios read their verdict from the log after fixed waits; a flaky one is re-run once in a fresh PIE before it counts as red.
