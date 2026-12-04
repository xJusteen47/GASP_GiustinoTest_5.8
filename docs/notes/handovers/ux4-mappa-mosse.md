# ux4-mappa-mosse (2026-12-04)
Issue: https://github.com/xJusteen47/GASP_GiustinoTest_5.8/issues/109
Branch: claude/ux4-mappa-mosse-2026-12-04 (da claude/ux3-stabilita-2026-12-04)  Macchina: fisso  Worktree: GASP_Work_UX

Fatto:
- "Mappa Mosse" in cima ai Details di `UGSTN_PrimaryKitDefinition` (`FGSTN_PrimaryKitDefinitionCustomization`, modello puro `FGSTN_KitMoveMap`): Comando | Ground/Air | Ability | Sorgente Kit/Weapon | Note, con conflitti (rosso), slot vuoti o senza abilità (giallo), binding dell'arma coperti dal kit (grigio). Si aggiorna quando cambiano binding, arma o command set.
- Data Validation `UGSTN_CombatVolumeValidator` sui Blueprint con `UGSTN_CombatSimComponent`: HurtboxSet mancante (warning), vuoto (errore), forme fuori scala rispetto alla capsula (warning), parti del `DefaultPartSet` che nominano hurtbox assenti (errore, letto per reflection: nessuna dipendenza da GSTNParts).
- Test `GSTNCombat.Editor.UX.MoveMapRows`, `.VolumeChecks`; corretto `ToolkitLayoutAndAssetDefinition` (si aspettava ancora il layout v2 di prima di UX-2).

Verifiche: build `ux4_build2.log` ESITO OK (REGRESS OK); test `ux4_tests2.log` 268/269, l'unico rosso è `MontageSampling` (scheletro del contenuto sample assente nel worktree, noto).
Non coperto: `UGSTN_EnemyArchetype` (kit con PartSet contro l'HurtboxSet del BP nemico) e i kit con PartsKitExtension: la coppia kit/BP si forma solo a runtime.

ESITO: PASS UX-4 compilato e testato, da vedere nell'editor su un kit vero
SUBAGENTI: 0
COSTO: 5 $ | 3 min desktop | 0 token review
