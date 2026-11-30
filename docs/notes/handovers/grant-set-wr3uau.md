# Grant sets: objects (and backpacks, mods) give moves, abilities and effects in rollback

Thread "Far dare mosse e abilità agli oggetti" (wr3uau), 2026-11-29/30. Owner decision A (one package + slots in sync). Plan and as-built
notes: [grant-set.md](../plans/grant-set.md). Review: https://claude.ai/artifact/GJ4FtwJMfbstCe7hraghuY

## Done
- G1: `UGSTN_GrantSet`, registry from `WorldGrantSets` (DefaultGame.ini), grant slots fragment (id 23), grant tick extension, ability gate in
  `UGSTN_GA_Base`; weapons' `PassivesWhileActive` granted for every weapon and gated by the active one (fixes support passives never granted).
- G2: held object as source (`UGSTN_HeldObjectDefinition::GrantSet`, inbox kind `Held.Grant` 48, slot lives with the Hand link);
  `UGSTN_GE_GrantMovement`; test set `GS_Test_JetBox` (3 air jumps, gravity x0.5, shot on special neutral);
  `gstn.Held.Spawn 0 120 Grant=Grant.Test.JetBox`; harness `held_scenarios.held_grant_jetbox`.
- G3: `ContributeLoadoutGrants` extension callback; backpack Movement/Effects and kit mod StatsEffect kept applied in the rollback tick on
  every machine (were authority-only `OnGranted`).

## Proof (desktop, worktree GASP_Giustino2_wr3uau)
- Build OK; 809/809 tests (GSTNCombat.*, GSTNHeld.Runtime, GSTNBackpack.*, GSTNKitMods.*).
- PIE listen + 2, lag 60/15: held_grant_jetbox PASS (holder air jumps 1->4, fall gravity 9->4.5 on all 3 worlds, back to base after the
  throw); held_pickup_throw_hit PASS.

## Open
- No harness scenario proves the backpack air jump; `designer_examples` with the sample backpack crashes the editor (NP ensure
  ClientID/ServerID, then BitArray assert) also before G3: pre-existing, needs its own thread.
- A pawn without a compiled loadout gets no grants (PIE default pawns): harness scenarios apply a test kit first.
- Registry signature not in the match handshake yet; power-ups as a timed source postponed (owner 2026-11-30, B).
- `GS_Test_JetBox` is listed in DefaultGame.ini, so its binding (requires Grant.Test.JetBox) is in every loadout; tests that count rows use
  `FGSTN_GrantRegistryTestScope`.
- Desktop: GASP sample folders in GASP_Giustino2\Content are empty since 00:48 UTC 11-30 (likely a worktree removal that followed
  junctions); no copy found; owner restores from a fresh GASP 5.9 download (robocopy /E /XC /XN /XO per folder).

ESITO: PASS grant set G1-G3 compilati, 809 test verdi, JetBox provato in rete; zaino senza prova PIE (crash preesistente)
SUBAGENTI: nessuno
COSTO: ~25 $ | ~90 min desktop | 0
