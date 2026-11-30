# Handover: config-audit-cleanup

Audit e pulizia di configurazioni, regole e memorie per ridurre ridondanze, contraddizioni e vincoli inventati, senza toccare skill/regole di animazione.

## Cosa è stato modificato
- `AGENTS.md`: aggiornato titolo a 5.9, ridotto a puro bootstrap Antigravity (~1.5 KB -> ~1.3 KB) rimuovendo duplicati e obbligo handover su domande/micro-check.
- `CLAUDE.md`: snellita la tabella plugin (mantenuti tutti i path/link), rimosso il riferimento a `memoria-progetto.md` superato e le ripetizioni di processo, aggiunta sezione `Working with owner feedback` contro regole inventate da feedback one-off.
- `.mcp.json`: rimosso server morto `"rider"`.
- `.claude/settings.json`: integrati i permessi project-specific da `~/.claude/settings.json`.
- Locale (non tracciato): ripuliti `.claude/settings.local.json`, reso non-bloccante `FileNotFoundError` in `.claude/hooks/post-tool-call.py`, aggiornati `C:\Users\jacop\.claude\CLAUDE.md` (allineato a `regole-progetto.md` decisione 1A) e `settings.json` (rimosse allow morte ed eccezione scaduta 2026-11-27, mantenuti 5 plugin `awesome-gamedev-agent-skills`), archiviati 10 file obsoleti in `memory/_archive/`.
- Intoccati: `.claude/skills/**`, `docs/notes/regole-animazione.md`, `_ue59/`.

## Verifiche
- `json.load` su `.mcp.json`, `.claude/settings.json`, `.claude/settings.local.json`, `C:\Users\jacop\.claude\settings.json`: PASS.
- `python -m py_compile .claude/hooks/post-tool-call.py`: PASS.
- `git diff --stat`: nessuna modifica a `.claude/skills/` o `docs/notes/regole-animazione.md`.

ESITO: PASS Pulizia configurazioni repo e Claude completata su claude/config-audit-cleanup senza toccare skill o regole animazione.
SUBAGENTI: 0, eseguito direttamente nel thread corrente
COSTO: ~$0.30 | 0 min desktop | 0 token review
