# Piano unico: pipeline di stile + character creator (2026-11-30)

Il piano mette insieme i thread "Rifare il busto 3D di Tohka in stile Ringo" (pipeline di stile) e "Pianificare il
character creator modulare". Tohka è solo la cavia: lo scopo sono i personaggi originali e il creator Mutable con morph.

Fonti:
- requisiti del creator: `requisiti-per-pipeline-stile.md`;
- contratto: `character-creator-f0-contratto.md`;
- piano Tohka: https://claude.ai/artifact/M9CTwEavXpsS8PbP5jKpAv

## Accordi
**La pipeline di stile accetta**:
- un template unico su cui si avvolgono tutti i personaggi;
- solo quad, con le 7 zone;
- anelli fissi con raccordo;
- morph `Zona_Cosa`;
- un atlante UV a rettangoli;
- un solo master pelle PBR;
- il formato di consegna.

**Gabbia**: circa 1,5-2k quad + Subdivision 1, quindi circa 6-8k quad e 12-16k triangoli, nel budget.

**Morph della cavia**: `Guance_Giu`, `Mento_CortoTondo`, `Naso_Morbido`, `Bocca_VicinaMento`, `Mandibola_Dritta`.

**Tratti del viso**: niente decal proiettati, si usano maschere RGBA e l'occhio incassato parametrico. Condizione della
pipeline di stile: la forma grafica dell'occhio di Ringo (contorno spesso, ciglia, palpebra) sta nella maschera o nel
materiale, e va provata su Tohka subito dopo il wrap.

## Chi fa cosa, in ordine
| # | Passo | Chi | Costo |
|---|---|---|---|
| 1 | Banco di misura delle regole Ringo | Pipeline di stile | gratis, ~30 min |
| 2 | Mappa dei tagli delle 7 zone sul template | Creator | 1-2 $ |
| 3 | Template neutro su topologia MPFB2 o Blender Studio (CC0), giudicato dall'owner | Pipeline di stile | da piano Tohka |
| 4 | Script Blender di controllo anelli (vertici, normali, UV, pesi, raccordo) | Creator | 2-3 $ |
| 5 | Pelle e capelli di Tohka separati, wrap sul template, correzioni come morph | Pipeline di stile | da piano Tohka |
| 6 | Prova occhio parametrico + maschere | Pipeline di stile | da piano Tohka |
| 7 | Master pelle PBR stilizzato | Pipeline di stile | da piano Tohka |
| 8 | Zone + 2 varianti di prova + Customizable Object Mutable sul template vero | Creator | 5-8 $ |
| 9 | F2: dati dei pezzi, preset, strumento editor | Creator | 12-19 $, su via dell'owner |

Il passo 4 controlla il passo 3 prima del wrap, così un errore di anelli non si propaga a ogni personaggio.

## Licenza Tripo (verificata dalla pipeline di stile il 30-11)
- **Free**: modelli pubblici, non commerciale, export solo H2.5.
- **Pro**: 20 $/mese, 3.000 crediti; modelli privati, uso commerciale, multiview, segmentazione.

Per i personaggi originali serve Pro. Busti e capelli fatti con Tripo vanno avvolti sull'anello del collo.

## Scelte per l'owner (consigliate 1B 2A 3A)
1. **Separare pelle e capelli di Tohka**:
   - A: a mano, 5-10 minuti;
   - **B: segmentazione Tripo Free**, 5 crediti; va bene perché Tohka è solo studio.
2. **Tripo Pro**:
   - **A: quando si passa a busti e capelli o al primo personaggio originale**;
   - B: subito, per lo sconto Black Friday fino al 4/12;
   - C: niente Pro.
3. **Template**:
   - **A: neutro per età ma già con le regole Ringo** (naso alto, occhi grandi e alti, mento corto, mandibola dritta);
   - B: neutro anatomico.

## Stato alla chiusura della fase (owner 2026-11-30 20:21: stop ai modelli per i costi)
Fatto:
- Scelte owner:
  - faccia a pezzi saldati, con prova prima di scegliere la tecnologia;
  - testa separata con il suo rig;
  - Mutable con morph real-time;
  - testa base neutra;
  - piano unico 1B 2A 3A.
- Contratto F0: zone, anelli, fascia di raccordo, UV per variante, occhi e bocca 3D, mappa dei tagli (sezione 7).
- Prova F1 sul fisso (`Saved\CharacterCreator\F1\`, progetto `CharacterCreatorSpike59`).
- Basi CC0 scaricate (`Saved\CharacterCreator\Basi\`).
- Script `Tools/CharacterCreator/controllo_anelli.py`, provato.
- Template v0 della pipeline di stile: `F:\Date A Live\_CharacterCreator_Refs\16_Template_Testa\Template_Testa.blend`.

Fermo, da riprendere in quest'ordine:
1. Giudizio dell'owner sulla forma del template v0.
2. Tagli delle 7 zone sul template (pipeline di stile), con le custom normals trasferite dalla testa intera.
3. `controllo_anelli.py` sul template tagliato.
4. Wrap di Tohka sul template, prova dell'occhio, master della pelle.
5. Zone, 2 varianti e Customizable Object Mutable sul template vero.
6. F2, su via dell'owner.

Aperti: sfaccettature con morph forti; vertici di rendering in UE circa 3,8 volte quelli di Blender; Tripo Pro al primo
personaggio originale.
