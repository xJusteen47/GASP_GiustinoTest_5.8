# Character creator: basi aperte e progetti simili (ricerca, 2026-11-30)

Richiesta owner 11-30: "fai ricerca su altri esistenti e progetti simili, scarica quello che vuoi". Fonti lette il
2026-11-30, elencate in fondo. Nessuna base è nello stile di Ringo: servono come **topologia di partenza** (loop di
occhi e bocca già puliti) da scolpire, e come **esempi di metodo**.

## 1. Basi di teste e corpi
| Base | Cosa è | Licenza (verificata) | Uso per noi | Scaricata |
|---|---|---|---|---|
| **MPFB2** (MakeHuman per Blender) 2.0.18 | Umano base a quad, centinaia di target (morph) di viso e corpo, rig | Asset core (mesh base, target) **CC0**; codice GPL. Asset pack di terzi: CC0 o CC-BY, pacchetto per pacchetto | **Base consigliata**: CC0 = nessun obbligo; i target di viso sono già "leve" pronte per il creator | Sì (repo main, mesh `data/3dobjs/base.obj` + target) |
| **Blender Studio, base mesh stilizzate** (Julien Kaspar) | Teste e corpi stilizzati, quad, volumi chiusi, face set, UV UDIM | **CC0** | **La più vicina allo stile cartoon**: ottima per la calotta e per studiare dove tagliare | No: il sito è bloccato dalla rete del fisso e del cloud. Va scaricata a mano (link sotto) |
| CharMorph (erede di MB-Lab) | Add-on Blender con morph | Codice GPL; Antonia **CC-BY 3.0**, Reom **CC-BY** (citare l'autore), MB-Lab **AGPL** (da evitare per asset di gioco), Vitruvian CC0 | Antonia e Reom come confronto di topologia e morph | Sì: add-on + Antonia + Reom (MB-Lab no) |
| Blender Studio, Character Library | Personaggi dei film open (Victor, Emo, Proog...) | CC-BY | Riferimento di rig e topologia da produzione | No (a mano, se serve) |
| VRoid Studio | Anime puro | Output dell'utente | Solo occhi e capelli (già provato, viso troppo piatto) | Già sul fisso |
| MetaHuman | Realistico, rig DNA | Solo in Unreal | Inadatto allo stile | No |
| FLAME e simili | Modelli di ricerca | Non commerciali | No | No |
| Hunyuan3D | Generativo | Esclude UE | No | No |

## 2. Progetti simili: cosa impariamo
- **Zelda BOTW/TOTK**: i PNG minori sono "Mii avanzati" (file UMii): componenti facciali del Mii con più dettaglio e
  ritocchi di stile; i protagonisti sono fatti a mano. Conferma il nostro modello: creator per i "molti", mano per i
  principali (i personaggi base possono partire dal creator ed essere rifiniti a mano).
- **The Sims 4** (GDC 2015): "asset pairing" per scambiare parti della stessa zona senza compenetrazioni, mappe di
  deformazione in alternativa a morph e ossa, manipolazione diretta trascinando il viso, casuale "intelligente" che
  sceglie solo parti compatibili. Da prendere: compatibilità tra parti come dato, casuale con regole.
- **Horizon Forbidden West** (GDC 2022): 168 teste in 3 anni; un tool ("Gene Splicer", 3Lateral) crea facce nuove
  mescolando quelle esistenti; trucco e pitture facciali per nascondere il riuso, con trasparenza guidata dalla cavity
  map. Da prendere: strumento di **mescolanza** tra preset (non solo slider), pitture facciali come strato del materiale.
- **Mutable** (UE 5.8, dichiarato *Production-Ready*): il sample aggiornato a 5.8 usa un MetaHuman personalizzabile
  (corpo, viso, capelli, vestiti, morph di corporatura con adattamento automatico dei vestiti, proiettori, colori,
  merge di materiali). Si scarica da Fab. Problema noto (forum, 5.6): morph facciali applicati solo in parte con
  "Reshape Skeleton" e crash su MetaHuman; su mesh non-MetaHuman funzionava. Va misurato nella prova F1.
- **Simplygon Modular Seams**: tiene combacianti i bordi di parti intercambiabili **anche nei LOD**. È il problema che
  avremo con gli anelli quando faremo i LOD: o un tool così, o LOD fatti a mano rispettando gli anelli.
- **Build-a-Builder** (80.lv 2026): pezzi modulari scolpiti a parte e uniti, espressioni provate con i layer di ZBrush,
  colori per zona da maschere impacchettate in una mappa e guidati da parametri di tinta. Utile per le pitture e i colori.

## 3. Consiglio
1. Partire dalla **testa MPFB2 (CC0)** per la topologia e dalla **base stilizzata di Blender Studio (CC0)** per i volumi
   cartoon; scolpire verso il design dell'owner tenendo i loop di occhi e bocca. Niente obblighi di licenza.
2. Usare i **target di MPFB2** come esempio di naming e ampiezza dei morph per le nostre leve.
3. Scaricare il **Mutable Sample 5.8** da Fab sul fisso prima della prova F1 (lo fa l'owner dal launcher/Fab: serve il suo account).
4. Aggiungere al contratto F0: LOD che rispettano gli anelli; strato "pitture facciali" nel materiale; casuale con regole di
   compatibilità; preset mescolabili.

## 4. Dove sono i file sul fisso
`GASP_Giustino2\Saved\CharacterCreator\Basi\` (fuori da git): `mpfb2\` (base.obj + target), `CharMorph\` (add-on),
`CharMorph-db\characters\antonia` e `reom` (con `license.txt`/config), `VERSIONI.txt` (commit scaricati).
MPFB2 si installa più semplicemente da Blender (Edit > Preferences > Get Extensions > "MPFB"); il repo serve per leggere mesh e target.

## Fonti
- MakeHuman, licenza: https://static.makehumancommunity.org/about/license.html ; FAQ asset pack: https://static.makehumancommunity.org/assets/assetpacks/faq.html ; estensione: https://extensions.blender.org/add-ons/mpfb/
- CharMorph: https://charmorph-docs.readthedocs.io/en/main/Introduction.html
- Blender Studio base mesh stilizzate: https://studio.blender.org/training/stylized-character-workflow/base-meshes/ ; Character Library: https://studio.blender.org/blog/new-the-character-library
- Mutable 5.8: https://www.unrealengine.com/news/mutable-sample-for-runtime-character-customization-now-updated-for-ue-5-8 ; problema morph: https://forums.unrealengine.com/t/technical-issue-mutable-plugin-compatibility-with-facial-morphs-and-metahuman-skeletal-reshape-in-unreal-engine-5-6/2681952
- Horizon FW: https://www.gamedeveloper.com/marketing/creating-and-integrating-the-many-faces-of-horizon-forbidden-west
- Simplygon Modular Seams: https://simplygon.com/features/modularseams
- BOTW UMii: https://www.gamespot.com/articles/zelda-breath-of-the-wild-npcs-are-reportedly-advanced-miis-modder-discovers-how-to-insert-new-ones/1100-6485832/
- Sims 4 GDC 2015: https://www.gdcvault.com/play/1022085/
- Build-a-Builder: https://80.lv/articles/breakdown-how-to-sculpt-and-texture-a-character-with-customisable-features
