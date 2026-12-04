# ux3-stabilita (2026-12-04)
Issue: https://github.com/xJusteen47/GASP_GiustinoTest_5.8/issues/108 (audit e procedura flicker nei commenti)
Branch: claude/ux3-stabilita-2026-12-04 (da claude/pulizia-repo-2026-12-04)  Macchina: fisso  Worktree: GASP_Work_UX

Fatto:
- DepthMarker (`UGSTN_DepthSubjectAdapter_Mover`): nei frame senza stato smoothed tiene l'ultimo offset smoothed sulla radice simulata (12 frame), poi lo sfuma (12 frame); niente salto a Simulated né lettura della mesh con gli offset cosmetici.
- `gstn.Launch.Debug.Arrow/Zoom/Effects` e `gstn.Combat.Debug.HitRing` a 0; pulsante "Spegni tutti i Debug Draw" in GSTN Debug Options (`SGSTN_DebugOptionsPanel::TurnOffAllDebugDraws`).
- Test: `GSTNDepthMarker.Mover.HeldOffsetFades`, `.NoSnapToSimulatedOnMissingSmoothing`, `GSTNCombat.Debug.OptionsWindow.DebugDrawsOffByDefault`, `GSTNCombat.NP.FallingMode.LandingAfterLongHitstop`, `GSTNCombat.Core.BodyCapsule.CrouchDAirLanding`, `GSTN.Camera.Anchor.CrouchDAirLandingNoStep`.
- Flicker: `gstn.Camera.Debug.ModifierOff` (sospetto 3) e `GSTN_HUB_STARTUP=0` in `hub_startup.py` (sospetto 1); sospetti 2 e 4 con `gstn.Render.Profile 1/2` e un livello diverso.

Verifiche: build `ux3_build.log` ESITO OK (REGRESS OK 8 locked versions); test `ux3_tests.log` PASS ok=133 fail=0.
Da provare a mano: marker in gioco su hitstop/rollback, procedura flicker.

ESITO: PASS UX-3 compilato e testato, prova in gioco e flicker all'owner
SUBAGENTI: 0
COSTO: 5 $ | 2 min desktop | 0 token review
