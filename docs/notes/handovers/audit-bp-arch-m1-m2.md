# audit-bp-arch-m1-m2 (2026-12-03)
ESITO: OK (Build + Automation Tests 5/5 NP + 1/1 Editor PASS)
Branch: claude/audit-bp-arch-2026-12-03  Macchina: fisso  Worktree: GASP_Work_BPArch

Riuso dichiarato:
- `UGSTN_GA_BaseCombat`, `UGSTN_CombatTableSet::AppendPlayableTimelines`, `UGSTN_PlayCombatTimelineTask`, `FGSTN_CombatValidators::ValidateAbilityTimeline`, `Plugins/README.md`.

Fatto:
- M1 governance/config: aggiornati `CLAUDE.md`, `STATO-ATTUALE.md`, `BRIEFING-ANTIGRAVITY.md`, `DOVE-METTO-MANO.md`, `Plugins/README.md` + 2 README (`GSTNBackpackPickups`, `GSTNDepthMarkerMover`); `TargetAllowList: ["Editor"]` su `GSTNCombatDebug` e `GSTNCapture`; `GSTN_GA_Jump` nascosto dai dropdown (`NotBlueprintable, HideDropdown`); `EditConditionHides` su `bEndWhenTimelineInterrupted`; `.gitignore` aggiornato e rimosso `IN-USO.txt` duplicato alla radice.
- M2 mosse BP custom rollback-safe:
  - `NamedTimelines` (`TMap<FName, FGSTN_CombatTimelineData>`) registrato deterministicamente (`FNameLexicalLess`) in `UGSTN_CombatTableSet` + nodo `Play Named Timeline And Wait` (`UGSTN_PlayNamedTimelineTask`).
  - `UGSTN_PlaySyncedMontageTask` (`Play Synced Montage And Wait`, zero modifiche a `GASNPP`).
  - Sync Slots rollback-safe: `SetMoveInt`/`GetMoveInt` (0..3) e `SetMoveBool`/`GetMoveBool` (0..7) con guardia `CanMutateSimState()`.
  - `UGSTN_GA_TimelineMove` concreta per mosse data-driven + estensione `ValidateAbilityTimeline` a `NamedTimelines`.
- Aggiunta guida offline owner `docs/notes/guida-setup-claude-e-arte.md`.

Verifiche:
- Build: `Run-Timed.ps1 -Preset Build -Log Saved\Logs\ci\build3.log` -> `ESITO: OK` (42s, exit 0).
- Test NP: `Run-Timed.ps1 -Preset Test -Tests "GSTNCombat.NP.TimelinePlay"` + `Check-TestLog.ps1` -> `ESITO TEST: PASS ok=5 fail=0 totale=5`.
- Test Editor: `Run-Timed.ps1 -Preset Test -Tests "GSTNCombat.Editor.Validate.AbilityInlineTimeline"` + `Check-TestLog.ps1` -> `ESITO TEST: PASS ok=1 fail=0 totale=1`.

SUBAGENTI: 1 (`flash_lite` per M1 doc/config).
COSTO: Antigravity (Gemini 4 Neon Medium + 1 subagent flash_lite) | ~50 min fisso | 0 DeepSeek (bloccato da guardia EULA su directory Epic nel worktree).
