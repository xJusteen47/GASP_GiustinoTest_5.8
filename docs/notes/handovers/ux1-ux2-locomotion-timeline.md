# ux1-ux2-locomotion-timeline (2026-12-04)
ESITO: OK (Editor Build + Automation Tests 13/13 PASS)
Branch: claude/ux1-ux2-locomotion-timeline-2026-12-04  Macchina: fisso  Worktree: GASP_Work_UX

Fatto:
- Piano UX completo UX-1..UX-4 salvato in `docs/notes/plans/piano-ux-editor-stabilita.md` (con nota flicker VRR/MPO).
- UX-1 Locomotion Details (`FGSTN_LocomotionProfileCustomization`, registrata in `GSTNCombatEditorModule`):
  - Tab bar orizzontale (`Run Stages | Walk & Skid | Jump & Air | Wall | Bindings / Legacy | All`), nascondendo categorie fuori tab.
  - Tabella compatta stadi attivi (`1..StageCount`) e nascondimento slot `Stages[i >= StageCount]` mantenendo handle nativi BP.
  - `EditConditionHides` su `WallSlide`, `WallBrake`, `WallJump` in `GSTN_LocomotionProfile.h`.
- UX-2 Timeline Editor, Hitbox & Hurtbox:
  - `EditConditionHides` sui campi opzionali di `FGSTN_TimelineTrack_Hitbox` e `FGSTN_HitboxSpec`.
  - Layout `GSTN_TimelineEditor_Layout_v3` (colonna destra 32%: Details 65% + tab stack `[Hitboxes | Frame Data]` 35%).
  - `SGSTN_TimelineDetails` a 3 tab orizzontali (`Track / Group | Hitbox | Key`) + `SWidgetSwitcher` + ricerca (`bAllowSearch = true`).
  - `IsAttackOnlyPropertyForHurtbox`: nasconde tutti i campi d'attacco sulle tracce `Hurtbox` (Track + Spec).
  - Pulsante `Add Hitbox` nella barra in cima a `SGSTN_HitboxOutliner`.
- Unit test puri in `GSTN_EditorTests_UX.cpp` (`LocomotionProfileTabs`, `HurtboxHidesAttackFields`).

Verifiche:
- Build (`ux12_build.log`, 1072s): `ESITO: OK`, `REGRESS: OK 8 locked versions`.
- Test (`ux12_tests.log` + `Check-TestLog.ps1`): `PASS ok=13 fail=0 totale=13`.

SUBAGENTI: 0.
COSTO: Antigravity (Gemini 4 Neon Medium) | ~20 min fisso | 0 $.
