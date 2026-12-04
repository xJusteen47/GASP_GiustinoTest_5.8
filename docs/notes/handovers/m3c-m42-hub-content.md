# m3c-m42-hub-content (2026-12-04)
ESITO: OK (Build _ue59 + Reorg M3c/M4.2 + Test 37/37 PASS)
Branch: claude/m3c-m4-content-2026-12-04  Macchina: fisso  Worktree: _ue59

Fatto:
- M3c (`Tools/GAS/build_test_hub_map.py`, `Content/GSTN/Maps/L_Test_Hub.umap`): aggiunte `ZONE_GROUPS` e `assign_hub_zones()` e applicate a `L_Test_Hub` (299 attori organizzati in cartelle Outliner `Hub/*` e layer `Hub_*`: `01_Combat_Spawner`, `02_Movement_Wall_Jump`, `03_Interazioni_Grab_Held`, `04_Camera_Anim`, `00_Lighting`).
- M4.2 (`Content/` su `_ue59`, 61 asset spostati con `rename_asset` + `fixup_referencers`, 0 redirector residui):
  - Svuotata `Content/GAS/`: `DA_Backpack_JetPack` e `DA_Backpack_ShieldDome` -> `Content/GSTN/Equipment/Backpacks/`, `IMC_GAS_Abilities` -> `Content/GSTN/Input/`.
  - Spostati in `Content/GSTN/_Sandbox/Overlord/` (`DirectoriesToNeverCook`) i 58 asset WIP (`DAirV7`, `DAirV8`, `DAirV10*`, `TBK5..8`, `TBR2..4`); lasciati intatti i kit canonici `KIT_Test_*` e `DAirV9` usati dagli script di cattura e da `MontageSampling`.
  - Aggiornato `ABP_GSTN_GreyboxCapsule.uasset` dal fixup automatico, `Config/DefaultGame.ini`, i 6 script `/Game/GAS/` e `docs/notes/plans/piano-audit-architettura-m1-m5.md`.

Verifiche:
- Build `_ue59` (`ue59_m3c_m42_build.log`): `ESITO: OK` (308s, `REGRESS: OK 8 locked versions`).
- Reorg headless (`ue59_m3c_m42_reorg.log`): `ESITO: OK`, `Moved=61`, `Leftover redirectors=0`.
- Test `_ue59` (`ue59_m3c_m42_tests.log`): `PASS ok=37 fail=0 totale=37` (`MontageSampling`, `FindStateMachines`, `GSTNBackpack`, `GSTNCombat.Core.Table`).

SUBAGENTI: 0.
COSTO: Antigravity (Gemini 4 Neon Medium) | ~12 min fisso | 0 $.
