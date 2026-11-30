# Grant sets: one way for anything to give moves, abilities and effects

Owner decision 2026-11-29 (thread "Far dare mosse e abilità agli oggetti", option A). Review with the findings that led here:
https://claude.ai/artifact/GJ4FtwJMfbstCe7hraghuY

## Goal

A held object (and later a power-up, a zone, a backpack, a kit mod, a weapon) gives its holder GEs (quadruple jump, lower gravity), GAs
and moves bound to commands (an object that shoots), inside the rollback simulation, with no C++ per object. Low coupling: the thing that
turns a set on (the source) knows nothing of what the set holds, and the set knows nothing of who turns it on.

## What exists and is reused

| Piece | Where | Reused for |
|---|---|---|
| Sync fragments + feature ids | `GSTNCombatCore/Public/Sync/GSTN_SyncFragment.h` | The grant slots fragment (new id `Grant = 23`) |
| Tick extensions, `BeforeTagProjection` | `GSTNCombatNP/.../GSTN_CombatTickExtension.h` | Projecting `Grant.Active.*`, applying/removing effects |
| Effect diff between In and Out fragments, apply by class | `GSTNLinkNP/.../GSTN_LinkEffects.h` | Same pattern for the set's effects (no handles, idempotent) |
| Loadout extension `ContributeCompileInput` / `OnGranted` | `GSTNCombatGAS/.../GSTN_LoadoutExtensions.h` | Adding every compiled set's bindings and abilities to the table |
| Binding `RequireTags` + `PriorityOffset` | `GSTN_AbilityBinding.h` | A set's move answers only while `Grant.Active.<Set>` is projected, and beats the kit's move on the same command |
| `UGSTN_GA_Base::CanActivateAbility` | `GSTNCombatNP/.../GSTN_GA_Base.h` | A set's abilities refuse to start while the set is off |
| Jump params read from the ASC each frame | `GSTN_CombatSimJump.cpp` | Quadruple jump and gravity are plain GEs, nothing new |
| Locomotion value changes (Multiply/Add/Override) | `GSTN_LocomotionProfile.h` | A set's movement tuning (G3, after weapons) |

## Design

1. **`UGSTN_GrantSet`** (`GSTNCombatGAS`, primary asset type `GSTN_GrantSet`, Blueprint children allowed). Identity tag under `Grant.`
   (designer family in `Config/Tags/GSTNGrants.ini`, like commands). Fields: `Bindings` (`FGSTN_AbilityBinding`), `Abilities` (granted for
   the loadout, usable only while active), `AutoActivate` (abilities started on the frame the set turns on and cancelled when it turns
   off), `Effects` (`TSubclassOf<UGameplayEffect>` + set-by-caller magnitudes), `GrantedTags`, `BindingPriorityOffset` (default +50).
2. **Registry** (`UGSTN_GrantSetRegistry`, engine subsystem): every `GSTN_GrantSet` primary asset, sorted by path, index `uint16` from 1
   (0 = empty). A CRC of the sorted paths joins the loadout handshake so two machines with different content refuse the match instead of
   desyncing.
3. **Fragment `FGSTN_GrantFragment`** (`GSTNCombatCore`, id 23): 4 slots `{uint16 SetIndex, uint8 Serial, uint8 SourceKind}`. Source
   kinds: `Weapon = 1`, `Held = 2`, `Pickup = 3`, `Zone = 4`, `Game = 128+`. A source owns its slot by kind (one slot per kind), so two
   sources never fight. Written only by simulation code: the weapon switch, the held tick extension from the Hand link, later the
   power-up pickup. Pure helpers in `FGSTN_GrantSlots` (set, clear, diff In/Out into on/off ops).
4. **Tick extension `FGSTN_GrantTickExtension`** (`GSTNCombatNP`), at `BeforeTagProjection`, after the sources (priority above Held's):
   - diff the slots of In and Out: removals first, then applies (effects by class, as `FGSTN_LinkEffects`);
   - `SetLooseGameplayTagCount(Grant.Active.<Set>, 1/0)` for every set of the loadout (set, never add: a resimulated frame inherits nothing),
     plus the set's `GrantedTags`;
   - `AutoActivate` abilities: an `ActivateEntry`-style request on the on-frame, `CancelAbility` on the off-frame, run by the existing
     pre-tick request loop.
5. **Compile:** a loadout extension adds, for every set the loadout can see, its bindings with `RequireTags += Grant.Active.<Set>` and
   `PriorityOffset += BindingPriorityOffset`, as kit-source entries (no change to the source mask), and its abilities to the grants.
   Which sets: the loadout's own (weapons, backpack, mods) plus every set listed in the project setting `WorldGrantSets` (held objects,
   power-ups). A set's abilities get the spec source tag `Grant.Active.<Set>`; `UGSTN_GA_Base::CanActivateAbility` refuses while that tag
   is absent on the ASC.
6. **Order:** with several sets on, a command resolves by the binding priority already in place; ties go to the lower slot (weapon before
   held), written in the tick extension and tested.

## Phases

| Phase | Content | Proof |
|---|---|---|
| G1 | Asset, registry, fragment, tick extension, compile extension, `CanActivateAbility` gate. Weapons write slot `Weapon` from `ActiveWeaponIndex` with an implicit set built from `PassivesWhileActive` (this fixes the support weapon passives bug: today only the primary's are granted, never removed) | Automation `GSTNCombat.Grant.*` (slot diff, ordering, determinism under resimulation); harness: switch weapon, its passive can and cannot start |
| G2 | `UGSTN_HeldObjectDefinition::GrantSet`; the host writes the set index with the hold (`FGSTN_HeldLinkType::MakeHold` gets the index, carried in a held fragment because the link payload byte is full); held tick extension writes slot `Held`. Test object `DA_Held_TestJetBox`: `AirJumpCount +3`, `FallGravityScale x0.5`, strong attack fires a projectile (`Fire Projectile` move action). `CommandActions`/`RangedAction` hooks are migrated into its set and removed | PIE harness, dedicated server + 2 clients: pick up, quadruple jump, low gravity, shot, drop: every effect ends on drop, throw, hit; no extra reconciles in `np.PrintReconciles` |
| G3 | Backpack, kit mods and `GSTNPickups` power-ups become set sources; backpack `Effects` stop being host-only; locomotion changes in the set | Existing backpack/kitmod tests green, jet-pack double jump unchanged |

Known limit: the projectile an object fires is still spawned by the host until projectiles join the rollback (plan "tutto in rollback", F2).
The move, the effects and the jump are rollback from G1/G2.

## G1 as built (2026-11-29, cloud, not compiled yet)

- Core: `GSTNCombatCore/Public/Grants/GSTN_GrantSlots.h` (fragment id 23, `GSTNGrantSources`, `FGSTN_GrantSlots`), native root tag `Grant`,
  tests `GSTNCombat.Core.Grant.*`.
- GAS: `GSTNCombatGAS/Public/Grants/GSTN_GrantSet.h` (asset, `UGSTN_GrantSettings` with `WorldGrantSets` in DefaultGame.ini,
  `FGSTN_GrantRegistry`), `GSTN_GrantLoadout.h` (`FGSTN_GrantAttach`, extension `GSTNGrants` priority 1000), tests `GSTNCombat.GAS.Grant.*`.
  The registry is an explicit settings list sorted by path, not an Asset Manager scan: no primary asset config, and the index depends on content only.
- NP: `GSTNCombatNP/Public/Simulation/GSTN_GrantTickExtension.h` (priority 1000), gate in `UGSTN_GA_Base::CanActivateAbility`.
- Weapons: no slot is stored; the active weapon's set is derived from `ActiveWeaponIndex`, its `ActiveTag` is the weapon's identity leaf
  (projected while it is the active weapon, so any binding can also require it). Every weapon's `PassivesWhileActive` is granted with the
  loadout and gated by that tag. `UGSTN_GameplayAbility` (project module) is not gated: passives must derive from `UGSTN_GA_Base` to follow
  the active weapon.
- `AutoActivate` from the design is not in G1 (no use yet); it comes with the first set that needs it.
- Known gaps for G2: the registry signature is not in the match handshake yet; a set's spin bindings are added after GSTNLink's spin
  suppression (priority 100), so a set must add its own `IgnoreTags` there.

## G2 as built (2026-11-29, cloud, not compiled yet)

- Held: `GSTNHeldRuntime/Public/GSTN_HeldGrant.h`. The link payload stays as it is: the set index rides on its own inbox kind
  `GSTNHeldInboxKinds::Grant` (48, `FGSTN_HeldGrantEntry {SetIndex, HandSerial}`) posted by the host with the hold, same stamp and sender;
  it drains after the link command (33) and writes slot `Held` only if the Hand link holds that serial. `FGSTN_HeldGrant::Maintain` (held
  tick extension, every frame, every machine) empties the slot when the Hand link no longer holds the slot's serial. Test `GSTNHeld.Runtime.Grant`.
- `UGSTN_HeldObjectDefinition::GrantSet`; `CommandActions`/`RangedAction` marked superseded (never read, no content used them).
- Starter effect `UGSTN_GE_GrantMovement` (CombatGAS): AirJumpCount AddBase by `Combat.SetByCaller.Grant.AirJumps`, rise/cut/fall gravity
  scales MultiplyCompound by `Combat.SetByCaller.Grant.GravityScale`; `Validate` refuses it without both magnitudes.
- Test content: `Tools/GAS/setup_grant_test_content.py` makes `/Game/GSTN/_Test/Combat/GS_Test_JetBox` (3 extra air jumps, gravity x0.5,
  `Command.Special.Neutral` -> `UGSTN_GA_AimedHitscanShot`); listed in `DefaultGame.ini`; `gstn.Held.Spawn 0 120 Grant=Grant.Test.JetBox`.
  Special, not strong: the throw has its own command and input slot, and special neutral is free while holding on the test kits.

## G3 as built (2026-11-30, cloud, not compiled yet)

- New loadout extension callback `ContributeLoadoutGrants` (`GSTN_LoadoutExtensions.h`): always-on grants of the loadout's own pieces,
  collected by the grant extension into `FGSTN_GrantAttach::FEntry::Loadout`. `FGSTN_ResolvedGrant::FEffect` also takes set-by-caller by name.
- Grant tick extension: every frame, each class of the loadout grants must have exactly as many active instances as the loadout wants, else
  they are applied again (state, not events: safe across a resimulated frame and the first frame after a compile); `Retired` classes (the
  previous loadout had them, this one has not) are removed unless an active set uses them. Loadout grants project their tags.
- Backpack `Movement` + `Effects` and kit mod `StatsEffect` moved there from `OnGranted` (authority only, outside the tick: a client
  predicted its jumps without the backpack's air jump). Their `OnGranted`/`OnCleared` are gone. Test `GSTNCombat.GAS.Grant.LoadoutGrants`.
- Not in G3 yet: power-ups (a timed `Pickup` slot needs an end frame in the slot and a pickup payload; a new feature, asked to the owner
  first), kit `InitStatsEffect` and weapon `StatsEffect` (still the loadout component's).

## Open points (decided by the thread, reversible)

- Slot count 4: one per source kind in use. Grows by a constant if a fifth source appears.
- `BindingPriorityOffset` +50 by default: above the kit's moves, below supers. Tunable per set.
