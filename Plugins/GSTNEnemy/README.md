# GSTNEnemy

Enemies that are **full fighters** (medium enemies, bosses): the same pawn, kit, moves, hurtboxes, parts and grabs as a player, driven by a
brain instead of a pad. Few at a time (minions stay in GSTNMinion). Everything they do goes through the input command, so they are inside
the rollback like a player (owner rule "niente misto", 2026-11-25).

Status: **experimental (0.1)**, `EnabledByDefault: false`, enabled in `GASP_Giustino2.uproject`. First user: the gorilla medium enemy
prototype ([docs/notes/nemico-medio-gorilla.md](../../docs/notes/nemico-medio-gorilla.md)).

## What it has

| Class | What it does |
|---|---|
| `UGSTN_FighterBrainSource` | Input source (child of `UGSTN_AIInputSource`) that thinks on the authority, inside `ProduceInput`: picks a target (default: nearest pawn a player controls), walks toward it with the stick until `StopDistanceCm`, turns in place when close, and asks for one of its `Actions` by command tag when the target is in range, in front (`MaxFacingErrorDeg`) and the tags allow it. Cooldowns, a reaction time, a pause between actions, `BusyTags` (no decisions while hit, held or in a move). `ChooseTarget` / `ChooseAction` are Blueprint native events. Put it in the combat component's `InputSource`. |
| `AGSTN_EnemyAIController` | Possesses the enemy, wants a PlayerState (the loadout lives there), sets its team and accepts `Loadout` on the PlayerState's `UGSTN_LoadoutComponent` (the same server path as a player's request). |
| `UGSTN_TagVisibilityComponent` | Presentation only: shows/hides the owner's named components from its gameplay tags (an arm shape hidden when `Combat.Part.Effect.ArmLost.Left` is on, a guard shape swapped for an open one while `Enemy.State.GuardOpen` is on). |
| `gstn.Enemy.Spawn [Gorilla\|ClassPath] [Distance=700]`, `gstn.Enemy.Clear` | Dev commands on the authority. |
| `gstn.Enemy.Debug.Brain`, `.Passive`, `.NoWalk` | Log decisions; brains only turn (practise on the guard and parts); brains attack but never walk. |

Tags (designer vocabulary, declared natively in `GSTNEnemyModule.cpp`; `Config/Tags/GSTNEnemy.ini` repeats them but the engine does not read
a plugin's Config/Tags, and registering it with `AddTagIniSearchPath` did not pick it up on the desktop build, 2026-11-30): `Enemy.State.GuardOpen` (`.Left`, `.Right`), `Combat.Part.Effect.ArmLost.Left/Right`.

Loadout: `AGSTN_EnemyAIController` looks for the `UGSTN_LoadoutComponent` on the pawn first (the test character has one; the hub's PlayerState
is the engine's plain class), then on the PlayerState, and applies it on the first tick after the pawn began play.

Content of the first enemy: `Tools/GAS/setup_enemy_gorilla.py` (rerun-safe) writes the gorilla under `/Game/GSTN/Characters/Enemies/Gorilla`;
`Tools/GASNPPTest/gorilla_pie.py` plays the checks of the design doc in PIE (listen host + 1 client) and films them,
`Tools/GASNPPTest/gorilla_clips.ps1` makes the mp4s.

Second enemy, many at once: the critter, a small four-legged minion that bites, hops and pounces (`Tools/GAS/setup_enemy_critter.py`, rerun-safe,
under `/Game/GSTN/Characters/Enemies/Critter`; its moves are move assets `MD_Critter_*`). Its room is `L_Test_Minions`
(`Tools/GAS/build_minion_arena_map.py`): a closed 40 x 40 m room where `Tools/GASNPPTest/minion_arena.py` (started by `hub_startup.py`) spawns
12 critters 5 s after every Play; `a.reset()`, `a.spawn(n)`, `a.clear()` by hand. Each critter is a full fighter, so the count is bounded by
the fighters' cost, not by GSTNMinion's.

## Seam it needs in GSTNCombatNP

`UGSTN_CombatSimComponent::ProduceInput_Implementation`: a pawn no player controls walks by its command's stick when the pawn's own Mover
input producer gave no move intent (the GASP Blueprint builds it from the player's mapping context only). Generic: any AI fighter.

## Dependencies

Engine, AIModule, GameplayAbilities (owner tags), GSTNInputNP (the AI source), GSTNCombatCore + GSTNCombatGAS (loadout). Never
GSTNParts, GSTNLink, the project module or Network Prediction code of its own: parts and grabs reach the brain as tags the content names.
