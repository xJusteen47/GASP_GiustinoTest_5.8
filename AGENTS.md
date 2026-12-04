# GASP GiustinoTest 5.9 — Regole Workspace (Antigravity)

Rispondi a Giustino (`xJusteen47`) in **italiano**, sintetico, con passi manuali numerati quando serve azione owner.

## Cosa leggere (solo ciò che serve al task)
1. `docs/notes/regole-progetto.md` — fonte unica su processo, modelli, decisioni (dettagli: `regole-processo.md`, `regole-animazione.md`).
2. `CLAUDE.md` — mappa codice, convenzioni, build/test.
3. `docs/INDICE-PROGETTO.md` — cosa esiste già (prima di scrivere codice).
4. `docs/STATO-ATTUALE.md` — cosa è fatto, cosa è in corso, cosa è approvato.
5. Il brief del task (non rileggere vecchie chat, handover vecchi o log interi se non richiesto; la storia fino al 02-12 è nel branch `claude/archivio-pre-pulizia-2026-12-04`).

## Guardrail
- **Git:** tronco `main`, push solo su `claude/*`; hooks (`Test-GitGuard.ps1`) proteggono `main`, `feature/*`, file owner (`DA_Locomotion_Default`, `_ue59/IN-USO.txt`, `Mixamo/`) e tag `approved/*`.
- **UE animazioni:** import, dump e catture solo su `_ue59` via `Tools/CI/Run-Timed.ps1`.
- **EULA Epic:** `Plugins/EngineOverrides/`, `Plugins/GASNPP/`, `UE_5.9/` mai a servizi terzi (es. DeepSeek). Nessun LLM locale con `UnrealEditor*` attivo.
- **Skill:** fonte unica `.claude/skills/`; `~/.gemini/config/skills/` solo junction (`Tools/CI/Sync-AgentSkills.ps1`).
- **Review animazioni:** passa griglie `.jpg`, mai `.mp4` in blocco. Le catture vanno in `Saved/Reviews/<mossa>/<giro>/` (fuori da git), mai in `docs/`.

## Tracciamento con le GitHub Issues (owner, 2026-12-04, dove pertinente)
Lavoro a più passi, follow-up e decisioni aperte stanno in una issue del repo (`gh issue`), con una casella per passo, non in nuove note in `docs/`. La chat riporta solo esiti e link. Il repo è pubblico: niente dati privati, segreti o codice Epic nelle issue.

## Pull request e branch (owner, 2026-12-04)
Aprire PR (in bozza) verso `main` ed eliminare i branch già uniti in `main` non richiede il permesso dell'owner. Il merge resta suo. Le regole di Claude Code vietano ancora la cancellazione dei branch agli agenti: finché l'owner non cambia `~/.claude/settings.json`, si usa `Tools/CI/Cleanup-Branches.ps1 -Apply` lanciato da lui.

## Chiusura task
Solo per task con modifiche/deliverable: `docs/notes/handovers/<task>.md` (<= 30 righe) con `ESITO:`, `SUBAGENTI:`, `COSTO:`, commit e push su `claude/*`; l'handover resta breve (serve a `Build-Indice.py`) e rimanda all'issue. Mai editare a mano `handoffs/INDICE.md`, `handoffs/costi.csv` (li genera `Tools/CI/Build-Indice.py`) o `Tools/AnimPipeline/registro-clip.csv`.
