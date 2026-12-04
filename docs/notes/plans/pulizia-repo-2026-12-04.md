# Pulizia repo, documenti e memorie (proposta, 2026-12-04)

Branch `claude/pulizia-repo-2026-12-04` (da `main` 861d4add + i 2 commit della guida Arte). **Approvata dall'owner: 1A 2A 3A 4A (2026-12-04 13:51 UTC).** Esecuzione in fondo.
Prima di UX-3/UX-4, su richiesta dell'owner: il repo è diventato illeggibile per gli agenti per la quantità di file vecchi, doppi e contraddittori.

## Inventario (misurato oggi)

| Dove | File | Peso | Problema |
|---|---|---|---|
| `docs/notes/reviews/` | 5.975 (3.433 png, 890 mp4, 722 jpg) in 206 cartelle | 3,2 GB | catture di review di ogni giro; quasi tutte di giri chiusi; finiscono nel tree e in ogni worktree |
| `docs/notes/handovers/` | 514 | 5 MB | 455 sono del 19-24 novembre; ogni ricerca di un agente pesca handover vecchi che dicono il contrario di oggi |
| `docs/notes/*.md` (radice) | 95 | | mescolati: regole vive, spike report M3-M8, piani superati, backup, doppioni |
| `docs/notes/` sottocartelle varie | ~90 | 6 MB | storia (assistant, review, pulizia-11-24, bibliotecario, archivio, runstart-accel, life-calib-run...) |
| `catture/`, `Artifacts/` (tracciati) | 27 | 2 MB | `catture/` è in `.gitignore` ma è ancora tracciato |
| memoria Claude `Unreal-Projects/memory` | 31 + indice | | un file per fatto, molti sui giri di locomotion del 15-22/11 |
| memoria Claude `GASP-Giustino2/memory` | 20 + `_archive` | | ottobre-novembre, in parte superata (es. bridge UE, "estetica dopo") |
| `docs/notes/memoria-progetto.md` | 1 | 8 KB | terza "memoria", export del 22/11, già marcata SUPERATA in cima |
| branch remoti / tag | 209 / 18 | | la maggior parte già unita in `main` |
| storia git | pack 3,6 GB | | i media delle review sono già nella storia: toglierli dal tree non la riduce |

Contraddizioni trovate (esempi): `memoria-progetto.md` rimanda a `regole-progetto-2026-11-23.md` (archiviato); `STATO-ATTUALE.md` non dice nulla di M1-M4 e UX-1/2;
`BRIEFING-ANTIGRAVITY.md` ripete `AGENTS.md`; 5 note esistono due volte (`docs/notes/X.md` e `handovers/X.md`: `additive-lean-1`, `camera-tiltshift-1`,
`content-riorganizzazione`, `input-azioni-mappa`, `skin-lyra-confronto`); `anim-process.md` ha 2 backup accanto; `vfx-theory/gstn-vfx-reviewer.SKILL.md` è una copia
vecchia diversa da `.claude/skills/gstn-vfx-reviewer/SKILL.md`; `docs/notes/README.md` descrive ancora le "sessioni M2/M3" di ottobre.

## Cosa resta (il canone)

- Radice: `CLAUDE.md`, `AGENTS.md` (assorbe `docs/BRIEFING-ANTIGRAVITY.md`, che sparisce).
- `docs/STATO-ATTUALE.md` (riscritto: stato al 04-12, M1-M4 e UX-1/2 fatti, UX-3/4 in corso, cosa è approvato), `docs/INDICE-PROGETTO.md` (sezioni 6-7 rifatte), `docs/DOVE-METTO-MANO.md`.
- Regole: `regole-progetto.md`, `regole-processo.md`, `regole-animazione.md`.
- Specifiche: `docs/architecture/**` e `docs/knowledge/**` intatti (sono i documenti di design, non note).
- Piani vivi: `docs/notes/plans/piano-ux-editor-stabilita.md`, `piano-audit-architettura-m1-m5.md`, questo file.
- Riferimenti vivi in `docs/notes/`: `anim-approvate.md`, `notazione-mosse.md`, `gasp-divergenze.md`, `gasp-curves.md`, `abp-architecture.md`, `anim-process.md`,
  `grab-ganon-dati.md`, `guida-setup-claude-e-arte.md`, `networking-spiegato.md`, `rendering-profiles.md`, `perf-debt.md`, `greybox-capsula.md`, `test-content-names.md`,
  `overlord-ref-moves.md`, `nemico-medio-gorilla.md`, `skin-cosmetici-modulari.md`, `skin-proporzioni-analisi.md`, `mesh-pipeline-opzioni.md`, `loadout-table-swap-design.md`,
  `surface-feedback.md`, `foot-lock-and-slides.md`, `mosse/auto-cancel-landing-proposta.md`.
- Cartelle usate da strumenti o skill: `approved-dumps/` (gate di regressione), `anim-theory/` ("la teoria" dell'owner), `briefs/` (identità delle mosse),
  `stile/` + `vfx-theory/principi-vfx.md` (direzione VFX), `reference-dossiers/`.
- Handover: solo quelli dal 03-12 in poi (ciclo audit M1-M4 e UX). Prima di togliere gli altri si congela `handoffs/INDICE.md` + `costi.csv`
  in `handoffs/storico-fino-2026-12-02.*`, così la riga di sintesi e il costo di ogni thread restano.

## Cosa va via dal tree (recuperabile dal branch `claude/archivio-pre-pulizia-2026-12-04`)

1. `docs/notes/reviews/**` intero. Le catture nuove vanno in `Saved/Reviews/<mossa>/<giro>/` (fuori da git): aggiorno `capture_move.py`, `mcp_server.py`,
   `registry.py` e le 4 skill che citano il percorso. Le versioni approvate restano protette da tag `approved/*`, `Published/` e `approved-dumps/`.
2. `docs/notes/handovers/*` fino al 02-12 (~509 file), dopo il congelamento sopra.
3. Storia in `docs/notes/`: spike report e doc-deltas M3-M8 (`m3..m8-*`, `spin-drill-*`, `traversal-doc-deltas`, `camera-doc-deltas`, `depth-marker-doc-deltas`,
   `interaction-doc-deltas`, `spike-sfp-*`), piani e decisioni superati (`m3-plan`, `decisioni-2026-11-02`, `owner-requirements-2026-10-23`, `corsa-mario-piano`,
   `run-start-drive-capsula`, `review-m3-actions`, `review-pr3-actions`, `m2-agent-instructions`, `speed-up`, `plugin-split-checklist`, `archivio-proposta`),
   audit chiusi (`audit-codice`, `audit-hit-generici-*`, `audit_setup_agentico`, `independence-audit`, `input-memory-audit`, `anim-setup-audit`, `test-hub-audit`,
   `perf-step-audit-*`, `render-decoupling-audit-*`, `pie-perf-probe-2`), backup (`anim-process.backup*`), doppioni (le 5 note doppie, `modularity-and-tags.md`
   vecchia copia della proposta in `architecture/`), `memoria-progetto.md`, `owner-manual-todo-artifact`, `anim-mcp-costo-velocita`, `anim-skill-test-piano`,
   `dropkick-k7-skill-test-brief`, `crouch-veloce-1-brief`, `tempi-import-cattura-*`, `run-stages-s1-test-plan`, `server-dedicato-ricerca`, `balloon-knockback`,
   `depth-marker-pseudocode`, `grab-link-verifica-editor`.
4. Sottocartelle di storia: `archivio/`, `assistant/`, `review/`, `bibliotecario/`, `pulizia-2026-11-24/`, `audit-stop-2026-11-24/`, `runstart-accel/`,
   `life-calib-run/`, `anim-layer/`, `research/`, `spikes/`, `skills/`, `polish-m1/`, `camera-platforming/` (il design vivo della camera è in `architecture/camera.md`),
   `vfx-theory/gstn-vfx-reviewer.SKILL.md` e `agy-vfx-theory-peer-review-prompt.md`.
5. `catture/` e `extracted_animator/` smettono di essere tracciati (`git rm --cached`, restano sul disco).

Prima del commit: grep di ogni nome tolto in codice, Tools, skill e doc rimasti; ogni riferimento vivo viene corretto o il file resta.

## Memorie Claude

Riscrivere in ~8 file per argomento (regola del progetto: un file per argomento) nella memoria `Unreal-Projects`: preferenze owner e barra di qualità;
macchine e corse sul fisso; git, CI e permessi; UE 5.9, MCP e Python; pipeline animazione; GASP/locomotion interna; camera; arte, VFX e testa.
Si tengono solo fatti ancora veri (verificati sul repo), si tolgono quelli superati. La memoria `GASP-Giustino2` (ottobre-novembre) si svuota: il poco ancora valido
entra nei file sopra. Le tre copie nei project files (`regole-progetto`, `STATO-ATTUALE`, `INDICE-PROGETTO`) si ricaricano dal repo a fine lavoro.

## Fuori da questo giro (solo se l'owner lo chiede)

- Riscrivere la storia git per togliere i 3+ GB di media: irreversibile, cambia tutti gli hash e rompe branch e worktree aperti.
- Branch remoti: si possono cancellare quelli già uniti in `main` (i commit restano in `main`); serve il via libera perché la cancellazione è verso GitHub.

## Esecuzione (2026-12-04)

- Recupero: la guardia git accetta solo tag `approved/*`, quindi al posto del tag c'è il branch `claude/archivio-pre-pulizia-2026-12-04` (= `main` 861d4add).
- `handoffs/INDICE.md` e `costi.csv` rigenerati e congelati in `handoffs/storico-fino-2026-12-02-INDICE.md` / `-costi.csv`.
- Rimozione: elenco in `Tools/Reorg/pulizia-2026-12-04-rimozioni.txt` (6.540 file), eseguita da `Tools/Reorg/Pulizia-Docs-2026-12-04.ps1`
  (lo lancia l'owner: le regole di Claude Code vietano `git rm`).
- Restano perché ancora citati da codice, README dei plugin, `docs/architecture/` o skill: spike report e doc-deltas M3-M8, `corsa-mario-piano`,
  `speed-up`, `audit_setup_agentico`, `run-start-drive-capsula`, `additive-lean-1`, `input-azioni-mappa`, `content-riorganizzazione`, `skin-lyra-confronto`,
  `tempi-import-cattura-2026-11-23`, `grab-link-verifica-editor`, `server-dedicato-ricerca`, `perf-step-audit-2026-11-28`, `render-decoupling-audit-2026-11-28`,
  `m3-plan`; le cartelle `assistant/`, `research/`, `runstart-accel/`, `anim-layer/`, `camera-platforming/`, `pulizia-2026-11-24/`; in `review/` i file usati
  dalle skill (critico estetico, dossier, strumenti UE 5.9, consulto e brief skill unica); in `reviews/` solo `ref-astrobot-vfx/` e i due FBX letti dagli
  script (`dash-ganon/r3`, `run-start-frantic/r3`).
- Tolto in più: `anim-process.md` (marcato SUPERSEDED, sostituito dalle skill).
- Catture: default di `anim_capture_move` e dei test in `Saved/Reviews/`; test AnimPipeline 346 ok, gli stessi 7 rossi di prima.
- Memorie: 8 file per argomento nella memoria `Unreal-Projects`; i 31 + 20 file vecchi spostati in `_archive/2026-12-04/` delle due cartelle.
