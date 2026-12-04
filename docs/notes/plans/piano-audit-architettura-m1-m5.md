# Piano completo audit architettura, Blueprint e pipeline (M1 → M5)

Data: 2026-12-03 · Riferimenti: [STATO-ATTUALE.md](../../STATO-ATTUALE.md), [INDICE-PROGETTO.md](../../INDICE-PROGETTO.md), [guida-setup-claude-e-arte.md](../guida-setup-claude-e-arte.md).

## M1 — Governance, `AGENTS.md`, Config & Quick Wins *(FATTO su `claude/audit-bp-arch-2026-12-03`)*
- Allineamento `CLAUDE.md`, `STATO-ATTUALE.md`, `BRIEFING-ANTIGRAVITY.md`, `DOVE-METTO-MANO.md`, `Plugins/README.md` + README mancanti (`GSTNBackpackPickups`, `GSTNDepthMarkerMover`).
- `"TargetAllowList": ["Editor"]` su `GSTNCombatDebug` e `GSTNCapture` in `.uproject`.
- `UGSTN_GA_Jump` marcato `NotBlueprintable, HideDropdown`; `EditConditionHides` sui campi Host di `UGSTN_GA_BaseCombat`.
- `.gitignore` esteso (`catture/`, `extracted_animator/`, `user_tweaked_keys.json`) + rimosso `IN-USO.txt` duplicato alla radice.

## M2 — Mosse Blueprint Custom Rollback-Safe *(FATTO su `claude/audit-bp-arch-2026-12-03`)*
- `NamedTimelines` (`TMap<FName, FGSTN_CombatTimelineData>`) su `UGSTN_GA_BaseCombat` con registrazione deterministica (`FNameLexicalLess`) in `UGSTN_CombatTableSet` + nodo **`Play Named Timeline And Wait`** (`UGSTN_PlayNamedTimelineTask`).
- **`Play Synced Montage And Wait`** (`UGSTN_PlaySyncedMontageTask`, zero modifiche a `GASNPP`) per fasi senza hitbox.
- **Sync Slots rollback-safe:** `SetMoveInt`/`GetMoveInt` (0..3) e `SetMoveBool`/`GetMoveBool` (0..7) con guardia `CanMutateSimState()`.
- **`UGSTN_GA_TimelineMove`** concreta per mosse standard data-driven + estensione di `ValidateAbilityTimeline` a `NamedTimelines` + unit test verdi (5/5 NP, 1/1 Editor).

## M3 — Nemici BP Custom, Menu Debug 3 Tab & Mappa Hub *(M3a/M3b FATTI su `claude/audit-m3-debug-enemy-2026-12-03`; M3c su `_ue59`)*
- **M3a — Menu GSTN Debug a 3 Tab (`SGSTN_DebugOptionsPanel`):**
  - Tab `Playtest` (controlli quotidiani: greybox, loco base, hitbox/hurtbox/hitlog, camera anchor, enemy spawn, speed graph, kit/skin), tab `Tuning` (cvar attive di gameplay), tab `All / Legacy` (tutte le cvar collassate di default; SearchBox cerca su tutto).
- **M3b — Nemici BP Custom (`GSTNEnemy`):**
  - `UGSTN_EnemyArchetype` (`Loadout`, `Team`, `BrainTuning`, `Actions`, `StateTreeAsset`) + `UGSTN_EnemyConfigComponent` letto automaticamente da `AGSTN_EnemyAIController::OnPossess` (un solo controller generico).
  - Ponte `StateTree` → `UGSTN_AIInputSource`: 4 Task (`ApproachTarget`, `FaceTarget`, `OrbitOrRetreat`, `RequestCommand`) + 4 Condition (`TargetInRange`, `TargetInAngle`, `OwnerHasTags`, `IsActionable`), tutto su authority fuori dal rollback.
- **M3c — Mappa Hub (`L_Test_Hub`, con editor su `_ue59`):**
  - Suddividere `L_Test_Hub` in 4 zone / DataLayer (`Combat/Spawner`, `Movement/Wall/Jump`, `Interazioni/Grab/Held`, `Camera/Anim`) lasciando `DefaultLevel_Harness` alla sola CI.

## M4 — Pulizia `Content/` & Consolidamento Plugin
- **M4.1 — Codice, plugin & Shipping build *(FATTO su `claude/m4-plugins-shipping-2026-12-04`)*:**
  - Accorpati 8 plugin satellite nei 5 plugin dominio (`GSTNCombat`, `GSTNInput`, `GSTNAnimation`, `GSTNKitMods`, `GSTNDepthMarker`) mantenendo invariati i nomi dei moduli C++, spostati `PlaytestCamera`/`SatinLook`/`TestKitArchetypes` fuori da `GASNPPTest/`, aggiunto `_Sandbox` a `DirectoriesToNeverCook` e validata la build **Shipping**.
- **M4.2 — Riordino asset `Content/` *(richiede editor su `_ue59`)*:**
  - Spostare varianti WIP (`DAirV7..V10R4`, `TBK5..K8`, `Ref/`, `Playtest/`) in `Content/GSTN/_Sandbox/` (esclusa dal cook), spostare residui di `Content/GAS/`, rinominare `KIT_Test_*` → `KIT_*` con Fix Up Redirectors.

## M5 — Pipeline Personaggi Modulari stile Mii / Nintendo *(UEFN + curve ARKit/MetaHuman)*
- **Corpo:** base mesh UEFN ufficiale esportata da UE 5.9 → 3–4 profili di proporzione pesati su UEFN (`Data Transfer` pesi sugli abiti in Blender, zero Tripo sulla pelle).
- **Testa base neutra chiusa (una tantum):** da `owner_modificato 2`, 1 sola pulizia topologica simmetrica (`QRemeshify` ~2–3k quad, senza capelli) + normali morbide (basta script Python di sculpt/ICP).
- **Moduli viso Mii-style:**
  - Occhi & sopracciglia: materiale 2D/atlas su UV pilotato da curve ARKit/MetaHuman (`eyeBlink*`, `brow*`, `eyeLook*`).
  - Nasi 3D: mesh modulari su socket/bone `nose` con normali copiate dalla testa sul bordo.
  - Bocche 3D: mesh autonoma (labbra + cavità + denti/lingua) con 6–8 blendshape ARKit (`jawOpen`, `mouthSmile*`, `mouthFrown*`, `mouthFunnel`, `mouthPucker`) + cutout materiale sulla pelle dietro l'apertura.
  - Capelli, orecchie, caschi, prop: dai disegni multiview su carta (front + profilo + 3/4, ombre morbide, senza solchi disegnati) via Tripo Multiview + Part Segmentation + Quad.
