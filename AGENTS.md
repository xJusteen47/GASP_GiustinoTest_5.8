# GASP GiustinoTest 5.9 — Regole Workspace (Antigravity)

Rispondi a Giustino (`xJusteen47`) in **italiano**, sintetico, con passi manuali numerati quando serve azione owner.

## Cosa leggere (solo ciò che serve al task)
1. `docs/notes/regole-progetto.md` — fonte unica su processo, modelli, decisioni (dettagli: `regole-processo.md`, `regole-animazione.md`).
2. `CLAUDE.md` — mappa codice, convenzioni, build/test.
3. `docs/INDICE-PROGETTO.md` — cosa esiste già (prima di scrivere codice).
4. Brief in `handoffs/` (non rileggere vecchie chat o log interi se non richiesto).

## Guardrail
- **Git:** tronco `main`, push solo su `claude/*`; hooks (`Test-GitGuard.ps1`) proteggono `main`, `feature/*`, file owner (`DA_Locomotion_Default`, `_ue59/IN-USO.txt`, `Mixamo/`) e tag `approved/*`.
- **UE animazioni:** import, dump e catture solo su `_ue59` via `Tools/CI/Run-Timed.ps1`.
- **EULA Epic:** `Plugins/EngineOverrides/`, `Plugins/GASNPP/`, `UE_5.9/` mai a servizi terzi (es. DeepSeek). Nessun LLM locale con `UnrealEditor*` attivo.
- **Skill:** fonte unica `.claude/skills/`; `~/.gemini/config/skills/` solo junction (`Tools/CI/Sync-AgentSkills.ps1`).
- **Review animazioni:** passa griglie `.jpg`, mai `.mp4` in blocco.

## Chiusura task
Solo per task con modifiche/deliverable: `docs/notes/handovers/<task>.md` (<= 30 righe) con `ESITO:`, `SUBAGENTI:`, `COSTO:`, commit e push su `claude/*`. Mai editare a mano `handoffs/INDICE.md`, `handoffs/costi.csv` o `Tools/AnimPipeline/registro-clip.csv`.
