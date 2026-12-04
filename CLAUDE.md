# GASP_Giustino2

Unreal Engine **5.9** project built on the Game Animation Sample (GASP). One C++ module, `GASP_Giustino2` (prefix `GSTN_`).
Focus: wall movement for **Mover**, driven by **Gameplay Abilities** simulated by **Network Prediction** (the "GAS-NPP fork").

Read linked docs only when the task touches that area. Every plugin has a README next to its `.uplugin`; index in [Plugins/README.md](Plugins/README.md) (the complete list of the GSTN plugins). Do not read the whole `Plugins/` tree: it is engine-level code.

## Where things are

| Area | Path | Doc |
|---|---|---|
| Project C++ | `Source/GASP_Giustino2/{Public,Private}/` | this file |
| Abilities, tags, ability input | `.../GAS/` | [gas-npp.md](docs/architecture/gas-npp.md) |
| Wall movement modes, transitions, math/query libs | `.../WallMovement/` | [wall-movement.md](docs/architecture/wall-movement.md) |
| Input plugin (Core + NP adapter, `UGSTN_MoverSimStateTracker`) | `Plugins/GSTNInput/`, `Plugins/GSTNInputNP/` | [input.md](docs/architecture/input.md) |
| Combat plugin (Core + GAS + NP adapter) | `Plugins/GSTNCombat/`, `Plugins/GSTNCombatGAS/`, `Plugins/GSTNCombatNP/` | [combat.md](docs/architecture/combat.md), [gas-npp.md](docs/architecture/gas-npp.md) |
| Destructible parts (optional, off by default) | `Plugins/GSTNParts/` | [README](Plugins/GSTNParts/README.md), [combat.md](docs/architecture/combat.md) §3, §15 |
| Defence (shield, parry, DI/SDI; optional, never depends on GSTNLink) | `Plugins/GSTNDefence/` | [README](Plugins/GSTNDefence/README.md), [combat.md](docs/architecture/combat.md) §12 |
| Link (grabs, throws, latch; optional, never depends on GSTNDefence) | `Plugins/GSTNLink/` | [README](Plugins/GSTNLink/README.md), [combat.md](docs/architecture/combat.md) §12b |
| Pickups (kit and support weapon payloads; optional) | `Plugins/GSTNPickups/` | [README](Plugins/GSTNPickups/README.md) |
| Extension test modules (`GSTNExtTest.*`, built with the project, never in Shipping) | `Plugins/GSTNLink/Source/GSTNExtTestLink/`, `Plugins/GSTNDefence/Source/GSTNExtTestDefence/` | [README](Plugins/GSTNLink/README_GSTNExtensionTest.md) |
| Combat editor tooling & debug adapter (`FGSTN_ValidationExtensions`, `GSTNKitModsEditor`) | `Plugins/GSTNCombatEditor/`, `Plugins/GSTNCombatDebug/` | [combat-m5-editor.md](docs/architecture/combat-m5-editor.md), [m5-doc-deltas.md](docs/notes/m5-doc-deltas.md) |
| Traversal surface contract (`Surface.*` tags) | `Plugins/GSTNSurface/` | [traversal-surfaces.md](docs/architecture/traversal-surfaces.md) |
| Animation plugin & wall slide anim state | `Plugins/GSTNAnimation/`, `Source/GASP_Giustino2/.../WallMovement/Animation/` | [anim-layers.md](docs/architecture/anim-layers.md), [wall-anim.md](docs/architecture/wall-anim.md) |
| Network test harness (C++ & Python) | `.../GASNPPTest/`, `Tools/GAS/`, `Tools/GASNPPTest/` | [testing.md](docs/architecture/testing.md) |
| GAS-NPP plugin forks | `Plugins/GASNPP/` | [gas-npp.md](docs/architecture/gas-npp.md) |
| Engine overrides (Mover / ChaosMover / SmartObjects) | `Plugins/EngineOverrides/` | |
| Working notes, plans, handovers | `docs/notes/` (`docs/notes/handovers/`) | [README](docs/notes/README.md) |

Headers carry doc comments explaining intent and invariants: read the class header before its `.cpp`.

## Conventions

- Project types prefixed `GSTN_` (`UGSTN_`, `FGSTN_`, `EGSTN_`); export macro `GASP_GIUSTINO2_API`.
- Public headers in `Public/<Area>/`, implementations in `Private/<Area>/`; includes module-relative (`"GAS/GSTN_GameplayAbility.h"`).
- Comments explain *why* and simulation constraints in English; no restating code.
- Gameplay tags are native (`UE_DECLARE_GAMEPLAY_TAG_EXTERN` in `GAS/GSTN_AbilityTags.h`), except designer input tags in `Config/Tags/GSTNCommands.ini` (input.md §3.1).
- Tuning values: `UPROPERTY(EditAnywhere/EditDefaultsOnly)` with `Category = "Area|Section"` and `meta = (ClampMin, ForceUnits)`, stored in small `USTRUCT`s (`GSTN_WallMovementTypes.h`).
- Stateless math/queries go in `UBlueprintFunctionLibrary` (`*Utils`), not in mode classes.

## Rules that are easy to break

1. **Simulation code must be deterministic and rollback-safe.** No `IsServer()` / "is resimulating" branches, no state outside sync/aux state or `FSync*`, no reading Mover component queries from abilities (use `GetMoverSimState`). See gas-npp.md.
2. Abilities **never set character state directly**: move via Mover queued moves (`UApplyMoveGameplayEffectComponent`).
3. Only `UNpGameplayAbility` children work in the fork: derive from `UGSTN_GameplayAbility`.
4. Add wall mode behaviour by **subclassing and overriding extension points**, never editing base core. See wall-movement.md.
5. Ability system ticks **before** Mover in fixed tick: tags/effects granted in frame N are seen by Mover in frame N; Mover's new mode is visible to abilities in frame N+1.

## Content and versioning

- Only `Content/{Blueprints,GAS,GASNPPTest,Input,Levels,GSTN,AnimPipeline/Published}` are versioned via Git LFS (no locks). Tell the user before editing a shared Blueprint; never edit the same one from two sessions.
- `Tools/GAS/setup_gas_assets.py` is idempotent and backs up to `Saved/Backups/GAS`. Prefer it (or `unreal-mcp`) over hand-editing uassets.
- Ability input mapping contexts must be listed in `Config/DefaultGame.ini` under `AbilitySystemMappingContexts`.

## Build and run

- Engine: UE `5.9` (`C:\Program Files\Epic Games\UE_5.9\Engine`). Project rules: [regole-progetto.md](docs/notes/regole-progetto.md) (source of truth), [regole-animazione.md](docs/notes/regole-animazione.md). Check `docs/INDICE-PROGETTO.md` before writing new code.
- Build (editor closed): `.\Tools\CI\Run-Timed.ps1 -Preset Build -Log Saved\Logs\ci\build.log`; test log parser: `Tools/CI/Check-TestLog.ps1`. Network behaviour verified via `Tools/GASNPPTest/gasnpp_test.py` inside `Run-Timed.ps1` (see testing.md).
- Editor automation: `unreal-mcp` (`.mcp.json`) when editor is running; engine questions via `Tools/UE59/ask_unreal_assistant.py`.
- Git safety enforced by hooks (`Tools/CI/Install-GitHooks.ps1` / `Test-GitGuard.ps1`).

## Git

`main` is the only trunk; daily integration `claude/integ-<date>`, thread branches `claude/*`. Commit messages: short imperative subject + body explaining why.
Track multi-step work, follow-ups and open decisions in GitHub Issues of this repo where it fits (owner, 2026-12-04), not in new notes under `docs/`; the repo is public, so nothing private there.
Opening PRs (as drafts) to `main` and deleting branches already merged into `main` need no owner permission (owner, 2026-12-04); the merge stays his. Claude Code deny rules still block branch deletion for agents: until they change, the owner runs `Tools/CI/Cleanup-Branches.ps1 -Apply`.

## Working with owner feedback

- A comment, correction, or preference from the owner in conversation is feedback for the **current task**: **do not** promote it to a permanent project rule or save it in `MEMORY.md` unless the owner explicitly asks to save it as a rule.
- Do not invent unrequested constraints or generalize a single case into a global rule.
