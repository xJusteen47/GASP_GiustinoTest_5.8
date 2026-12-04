# Stato attuale del progetto (fonte unica di verità)

Aggiornato il **2026-12-04** (pulizia del repo, `main` 861d4add). Pagine sorelle: [INDICE-PROGETTO.md](INDICE-PROGETTO.md) (mappa codice),
[DOVE-METTO-MANO.md](DOVE-METTO-MANO.md) (guida rapida), [notes/regole-progetto.md](notes/regole-progetto.md) (regole di lavoro), [AGENTS.md](../AGENTS.md) (guardrail Antigravity).
Questo file vince sugli altri documenti. Il repo è l'unica fonte: niente copie nei file del progetto claude.ai (owner, 04-12).

## 0. A che punto siamo
- **Fatto e in `main`:** audit M1-M4 (governance, mosse BP rollback-safe, menu GSTN Debug a 3 tab, nemici BP con StateTree, hub a zone,
  plugin accorpati, build Shipping, Content riordinato) e UX-1/UX-2 (Details a tab del Locomotion Profile, Timeline Editor layout v3).
  Piani: [piano-audit-architettura-m1-m5.md](notes/plans/piano-audit-architettura-m1-m5.md), [piano-ux-editor-stabilita.md](notes/plans/piano-ux-editor-stabilita.md).
- **In corso:** pulizia di repo, note e memorie ([pulizia-repo-2026-12-04.md](notes/plans/pulizia-repo-2026-12-04.md)), poi **UX-3** (DepthMarker senza
  scatti, audit della posa presentata, debug draw spenti di default, test di regressione, sospetti del flicker in Editor) e **UX-4** (Mappa Mosse
  del kit, validazione HurtboxSet/PartSet).
- **Arte (progetto separato "GASP Arte / Personaggi"):** M5, personaggi modulari stile Mii su base UEFN ([guida-setup-claude-e-arte.md](notes/guida-setup-claude-e-arte.md)).
- **Flicker giallo/seppia in Editor:** lato Windows/GPU (VRR, MPO, Luce notturna); fix e 4 sospetti lato progetto nella nota del piano UX.

## 1. Regole di lavoro
Le 8 regole vivono solo in [notes/regole-progetto.md](notes/regole-progetto.md) (dettagli in `regole-processo.md` e `regole-animazione.md`).

## 2. Decisioni vive: gioco, kit, rete e notazione
| Area | Stato / Decisione | Fonte |
|---|---|---|
| **Roster & Kit** | 4 kit (**Overlord**, **BirdKnight**, **FlameFury**, **Voyager**); skin cosmetiche condivise, 2 armi supporto + 1 super per kit. | `INDICE-PROGETTO.md` §5.5 |
| **Notazione mosse** | `F.L` avanti leggero, `N.L` neutro leggero (jab), `Cr.L`/`Cr.F.L` accovacciato, `S` strong, `Sp` special, `Aerial` in aria (`Cr.N.L Aerial` = stomp/dair). | `docs/notes/notazione-mosse.md` |
| **Overlord mosse** | `ftilt v3.1 = F.L`; `F.S` fendente verticale (rif. Ganon); `N.S` mossa a parte orizzontale (rif. Ike); `F.L Aerial` dropkick; `Cr.N.L Aerial` stomp. | `INDICE-PROGETTO.md` §5.5 |
| **Presa & lanci** | Presa al collo e spin/numeri Ganondorf in `main` (`GSTNLink`). Lanci: X neutro `N.`, X+stick `F.`, LT+X `Cr.`, LT+stick+X `Cr.F.`, RB lascia. Pose finali in attesa riferimenti. | `docs/notes/grab-ganon-dati.md` |
| **Rete & Rollback** | **Nessun server dedicato** (Listen server + EOS). Decisione 25-11 **"niente misto"**: tutto il gameplay va nel rollback (respawn/missioni M12 ancora da portare nel rollback). | `docs/architecture/tag-verbi-simulazione-rollback.md` §10 |
| **Locomotion & Grafica** | Profili `BP_Locomotion_Default` → `BP_Locomotion_<Kit>` (`DA_Locomotion_Default` locale mai committato). Default playtest: `gstn.Greybox 1`, `gstn.Loco.Base 2` (harness fissa `gstn.Loco.Base 1`). | `INDICE-PROGETTO.md` §5.2–5.3, §5.12 |
| **Documenti e catture** | Catture di review in `Saved/Reviews/` (fuori da git); handover solo del ciclo in corso; storia nel branch `claude/archivio-pre-pulizia-2026-12-04` (owner 1A 2A 3A 4A, 04-12). | `docs/notes/plans/pulizia-repo-2026-12-04.md` |

### Decisioni architettura del 2026-12-04 (owner 1A 2B 3A 4A, dettagli: https://claude.ai/artifact/7bRKvWzujzBWkE7Bp5QRfn)
- **1A Mossa come asset:** `UGSTN_MoveDefinition`, implementata in un thread nuovo; la fase 1 parte solo dopo il merge di UX-4 (tocca i binding del kit).
- **2B Plugin piccoli:** i 6 plugin sotto 600 righe si accorpano nei plugin vicini.
- **3A Vertical slice:** Overlord + un livello co-op + gorilla. Il resto è congelato: niente codice nuovo su SpinScrew, Backpack, PlatformParts, Cosmetics modulari Congelamento da verificare **lunedì 7 dicembre 2026**, poi si estende se serve (owner, 04-12).
- **4A** Smontare `UGSTN_CombatSimComponent`.

## 3. Versioni approvate e bloccate (`approved/*`: non sovrascrivere)
| Mossa | Versione | Tag / Pubblicazione |
|---|---|---|
| Run start (Overlord) | v4r5 / **v4r7** | `approved/runstart-v4r5`, `approved/runstart-v4r7` |
| Run start generico | w1 / w2 / **29w3** | `approved/runstart-w1`, `approved/runstart-w2`, `approved/runstart-w3` |
| Overlord Jab / FTilt / DAir | **v12** / **v3.1** / **v9** | `approved/jab-v12`, `approved/ftilt-v31`, `approved/dair-v9`, `Content/AnimPipeline/Published/` |

Elenco completo: [notes/anim-approvate.md](notes/anim-approvate.md) · Verifica: `git ls-remote --tags origin 'approved/*'`.

## 4. Sospeso / in coda (serve il via libera dell'owner)
- Unreal Canvas (mesh da 3 viste), filtro ZZZ, VFX generali, pose finali lanci presa.
- **Da confermare (owner):** binding pad `L3` (dash vs run boost) e ri-tag `v4r5` con force.
- Fuori dalla pulizia del 04-12: riscrittura della storia git (3,6 GB di media) e cancellazione dei branch remoti già uniti.
