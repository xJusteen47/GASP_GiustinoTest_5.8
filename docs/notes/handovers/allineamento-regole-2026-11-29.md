# Handover: allineamento cartelle locali a main dopo PR #85 (2026-11-29/30)

Porta CLAUDE.md, AGENTS.md, .mcp.json e .claude/settings.json di main (#85) in tutte le cartelle locali, senza perdere lavoro.

## Fisso
- GASP_Giustino2: già su #85 (owner). Riferimento per settings.local.json e hook.
- _wr3uau: merge di origin/main (a5ad11b6, locale, non pushato); settings.local.json e hook copiati.
- _ue59, _lifecal, _testcubes: merge impossibile (file sporchi / conflitto LFS su KIT_Test_Overlord). Con ok dell'owner: solo i 4 file di config presi da origin/main (in stage, non committati) + settings.local.json e hook copiati. Altri file intatti.
- 10 worktree obsoleti (_26hd7a _2an5mh _3dyy2t _48pxt1 _ca2a _ehhteg _n7diie _wt60hz + 2 in Temp): puliti e in main; owner ha approvato la rimozione ma i permessi bloccano `git worktree remove`: comando dato all'owner.
- GASP_jolt e worktree Antigravity: non toccati (lavoro su altri branch, già su remoto).
- CLAUDE.md utente e memoria: già allineati dall'owner.

## Portatile
- GASP_Giustino2: da claude/project-thread-65g9ca (tutto su remoto) a main @1d91c4d4. 28 file bloccanti in stash "allineamento-regole-2026-11-29 laptop" (.uproject, 17 asset VFX, 10 file arrivati da main).
- Backup: claude/backup-laptop-r70-2026-11-29 = be5e32c2 (pushato). claude/backup-laptop-vfx-2026-11-29 = 2827b117 pronto in %TEMP%\gstn-backup-vfx, push bloccato dai permessi: lo fa l'owner.
- 16 worktree del portatile: solo letti, config vecchia (branch di thread).

ESITO: PARZIALE cartelle principali e _ue59 su regole nuove; rimozione worktree e push backup VFX passano all'owner per permessi.
SUBAGENTI: 0 (5 sessioni Remote Control, Opus)
COSTO: ~2 $ | ~20 min desktop + laptop | 0 token review
