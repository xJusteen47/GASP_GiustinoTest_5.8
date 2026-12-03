# Stato attuale del progetto (fonte unica di verità)

Pagine sorelle: [docs/INDICE-PROGETTO.md](INDICE-PROGETTO.md) (mappa codice), [docs/DOVE-METTO-MANO.md](DOVE-METTO-MANO.md) (guida rapida), [docs/notes/regole-progetto.md](notes/regole-progetto.md) (regole di lavoro in vigore), [AGENTS.md](../AGENTS.md) (guardrail workspace).

## 1. Regole di lavoro in vigore
Le 8 regole ufficiali vivono esclusivamente in [docs/notes/regole-progetto.md](notes/regole-progetto.md) (con dettagli in `regole-processo.md` e `regole-animazione.md`). Questo file non le duplica.

## 2. Decisioni vive: gioco, kit, rete e notazione
| Area | Stato / Decisione | Fonte |
|---|---|---|
| **Roster & Kit** | 4 kit (**Overlord**, **BirdKnight**, **FlameFury**, **Voyager**); skin cosmetiche condivise, 2 armi supporto + 1 super per kit. | `INDICE-PROGETTO.md` §5.5 |
| **Notazione mosse** | `F.L` avanti leggero, `N.L` neutro leggero (jab), `Cr.L`/`Cr.F.L` accovacciato, `S` strong, `Sp` special, `Aerial` in aria (`Cr.N.L Aerial` = stomp/dair). | `docs/notes/notazione-mosse.md` |
| **Overlord mosse** | `ftilt v3.1 = F.L`; `F.S` fendente verticale (rif. Ganon); `N.S` mossa a parte orizzontale (rif. Ike); `F.L Aerial` dropkick; `Cr.N.L Aerial` stomp. | `INDICE-PROGETTO.md` §5.5 |
| **Presa & lanci** | Presa al collo e spin/numeri Ganondorf in `main` (`GSTNLink`, PR #53). Lanci: X neutro `N.`, X+stick `F.`, LT+X `Cr.`, LT+stick+X `Cr.F.`, RB lascia. Pose finali in attesa riferimenti. | `docs/notes/grab-ganon-dati.md` |
| **Rete & Rollback** | **Nessun server dedicato** (Listen server + EOS). Decisione 25-11 **"niente misto"**: tutto il gameplay va nel rollback (respawn/missioni M12 ancora da portare nel rollback). | `docs/architecture/tag-verbi-simulazione-rollback.md` §10 |
| **Locomotion & Grafica** | Profili `BP_Locomotion_Default` → `BP_Locomotion_<Kit>` (`DA_Locomotion_Default` locale mai committato). Default playtest: `gstn.Greybox 1`, `gstn.Loco.Base 2` (harness fissa `gstn.Loco.Base 1`). | `INDICE-PROGETTO.md` §5.2–5.3, §5.12 |
| **Stato `main` (27-11+)** | C4 compilato; riordino Content 2b, M12 G0-G8, MCP animazione + `capdet` tutti in `main`. | `INDICE-PROGETTO.md` §4, §6 |

## 3. Versioni approvate e bloccate (`approved/*` — non sovrascrivere)
| Mossa | Versione | Tag / Pubblicazione |
|---|---|---|
| Run start (Overlord) | v4r5 / **v4r7** | `approved/runstart-v4r5`, `approved/runstart-v4r7` |
| Run start generico | w1 / w2 / **29w3** | `approved/runstart-w1`, `approved/runstart-w2`, `approved/runstart-w3` |
| Overlord Jab / FTilt / DAir | **v12** / **v3.1** / **v9** | `approved/jab-v12`, `approved/ftilt-v31`, `approved/dair-v9`, `Content/AnimPipeline/Published/` |

Elenco completo: [docs/notes/anim-approvate.md](notes/anim-approvate.md) · Verifica: `git ls-remote --tags origin 'approved/*'`.

## 4. Sospeso / In coda (richiede via libera owner)
- Unreal Canvas (mesh da 3 viste), filtro ZZZ, VFX generali, pose finali lanci presa, migrazione proporzioni skin / prototipo cosmetica modulare.
- **Da confermare (owner):** binding pad `L3` (dash vs run boost) e ri-tag `v4r5` con force.
