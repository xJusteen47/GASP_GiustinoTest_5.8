# Character creator, F0: contratto per l'arte (bozza 2026-11-30)

Cosa deve rispettare chi modella le teste perché i pezzi si saldino e si combinino (decisioni owner 1B 2A 3A,
`character-creator-piano.md`). Fonte dello stile: artifact "Ringo smontato" (owner + Antigravity, 2026-11-30).
I personaggi del gioco sono **originali**: Date A Live è solo riferimento di stile. Le forme le giudica l'occhio
dell'owner; questo documento fissa solo **dove** si taglia e **cosa** deve combaciare. È una bozza: zone e numeri si
correggono sulla prima testa base fatta a mano.

## 1. Quanto deve variare (richiesta owner 11-30)
"Particolarmente variabile", fino a modelli molto diversi come gli adulti di Ringo. Quattro leve, dalla più grossa:
1. **Famiglia di cranio** (2-4 calotte: tonda, lunga, squadrata): stessi anelli, volumi diversi.
2. **Variante di zona** (pezzo 3D saldato): naso a punta / a patata, mascella a V / squadrata / affilata...
3. **Morph della zona** (continui, dentro il pezzo, senza toccare il proprio anello).
4. **Posizione e scala da ossa facciali** (stile Mii: occhi più alti, naso più grande), limitate.

Testa base (owner 11-30, scelta B): **neutra, a metà tra ragazzi e adulti**, di nessun personaggio; tutti, compresi gli
adulti modificabili dal giocatore in futuro, si spostano dal centro.

Bersagli per misurare l'ampiezza (tipi, non copie): adolescente standard femmina e maschio; adulto **mascella lunga e
squadrata**; adulto **naso tondo a patata**; adulto **viso affilato**; registro gag escluso (è un'espressione, non una faccia).

## 2. Zone (proposta)
| Zona | Contiene | Anelli | Note di stile |
|---|---|---|---|
| Calotta | cranio, fronte, nuca, sede orecchie | fascia occhi, orecchie, collo | Fronte quasi sempre coperta dalla frangia: l'anello alto della fascia occhi può stare sotto la frangia |
| Fascia occhi | orbite di entrambi gli occhi, palpebre, ponte del naso | calotta, naso, mandibola | Un pezzo simmetrico. Owner 11-30: niente bulbi veri. L'occhio è una **superficie curva scolpita** nel pezzo (incassata, non sferica) con un **materiale** sopra: iride, pupilla, riflessi e palpebra nera piena sono parametri del materiale; lo sguardo si muove spostando l'iride nel materiale (UV/parallax), non ruotando un bulbo |
| Naso | dalla punta fino al labbro superiore (la "lunga diagonale" del profilo) | fascia occhi, bocca, mandibola | Punta alta, mezzo occhio sotto la palpebra; con ponte (owner 11-28: misto occidentale/anime). La correzione in base alla camera (Guilty Gear Xrd) è F5 |
| Bocca | labbra, angoli, **interno 3D visibile** | naso, mandibola, anello interno delle labbra | Piccola, larga quanto lo spazio tra gli occhi o meno. Owner 11-30: l'interno è geometria vera, non un decal (vedi 2b) |
| Mandibola | guance, mento, linea orecchio-mento | fascia occhi, naso, bocca, collo | La leva più forte per gli adulti (squadrata, lunga, affilata) |
| Orecchie (×2, specchiate) | orecchio | calotta | Piccole, tra occhio e naso, spesso sotto i capelli |
| Collo | anello fisso verso il corpo | calotta, mandibola | Mai variabile: si aggancia alla skin |

### 2b. Interno della bocca (owner 11-30)
- Un **sacco bocca** 3D unico (cavità, denti superiori e inferiori, lingua) condiviso da tutte le varianti, skinnato a
  mascella, lingua e labbra. Si aggancia alla zona Bocca con un **anello interno delle labbra** a numero fisso di vertici
  e pesi identici, come gli anelli esterni.
- Le varianti di Bocca cambiano labbra e forma esterna, non l'anello interno; denti e lingua possono avere varianti di
  scala/forma (morph) ma non di attacco. Materiale interno scuro a parte, che non deve toccare la luce della pelle.
- Rischio: con bocca aperta e testa grande la cavità si vede da vicino; serve verificarla nelle viste fronte e ¾ e nelle
  espressioni gag (bocca a goccia spalancata).

Capelli e frangia **non** sono zone saldate: sono cosmetici a parte (slot capelli), coprono la fronte in ogni vista.

## 3. Regole degli anelli
1. Ogni anello ha un **numero di vertici fisso** (proposta: 12-24 secondo la zona) con **posizioni, normali e UV
   identiche** in tutte le varianti e in tutte le famiglie di cranio. Il bordo è un edge loop pulito.
2. **Pesi di skinning dell'anello identici** su entrambi i lati e in tutte le varianti (copiati dalla testa modello):
   così le ossa facciali muovono i due lati insieme e la cucitura non si apre (leva 4).
3. I morph di una zona **non muovono il suo anello**. I morph che devono muovere un anello (larghezza viso, altezza
   occhi) sono **morph globali**, scolpiti sulla testa modello e trasferiti identici a tutte le varianti.
4. **Un solo materiale pelle** per tutta la testa (PBR, non cel shaded): niente salti di luce al bordo. Ogni zona ha
   un'**isola UV a rettangolo fisso** nell'atlante della testa, così cambiare variante non sposta la texture.
   Dentro il suo rettangolo **ogni variante ha le sue UV** (owner 11-30): un pezzo adulto molto diverso si scuce di nuovo
   e non eredita lo stiramento; devono coincidere solo le UV dell'anello e della fascia di raccordo. I morph invece non
   cambiano le UV: per morph molto forti il dettaglio fine della pelle (pori, rughe leggere) va in un livello del
   materiale in spazio oggetto/triplanare, che non si stira.
5. Dopo la saldatura si ricalcolano le normali solo sull'anello; vietato avere pieghe dure sul bordo.
6. **Fascia di raccordo** (da F1, 2026-11-30): oltre all'anello, i primi **1-2 edge loop** di ogni variante restano uguali
   alla testa base (posizione e pendenza), e la deformazione della variante parte da lì. Senza, l'anello combacia ma la
   pendenza no e si vede uno scalino (Naso_B della prova). Anche i morph locali vanno a zero sulla fascia.
7. UV dell'anello identiche su tutto il giro: nessuna cucitura UV che attraversa un anello (in F1 la testa sorgente ne aveva una su Mandibola-Calotta).

## 4. Rig della faccia (3A)
Testa separata con 10-20 ossa (mascella, palpebre ×4, sopracciglia ×2-4, angoli bocca ×2, labbro sup/inf, occhi ×2 per
posizione/scala, naso), attaccata all'osso `head` dello scheletro di gioco. Espressioni degli occhi = materiale della superficie curva (iride/pupilla/forma) + palpebre; bocca = ossa su labbra, mascella e lingua
(registro gag: occhi a puntino o bianchi = texture). Nomi delle ossa e dei morph: `Zona_Cosa` (es. `Naso_Lunghezza`).

## 5. Budget (da confermare in F1)
Testa intera LOD0 ~8-15k triangoli, 3 LOD; atlante pelle 2k + texture occhi 1k; per zona e variante ≤ 3-5 morph locali
all'inizio. Ogni variante si consegna con: mesh della zona, i suoi morph, pesi dell'anello copiati, render fronte e ¾.

## 6. Cosa serve per partire con F1
- La **testa base fatta a mano** dall'owner (in corso in Blender) con gli **edge loop già sui tagli** della sezione 2.
- Da quella testa: **una variante estrema per 2-3 zone** (es. naso a patata, mascella squadrata) e una seconda calotta.
  Per la prova tecnica bastano pezzi greybox: si misura la saldatura, non la bellezza.
- Claude fornisce controlli e sovrapposizioni (tagli disegnati sulla testa, viste orto fronte/¾/profilo, check degli
  anelli via Blender MCP), non scolpisce le forme.

## 7. Mappa dei tagli (passo 2 del piano unico, 2026-11-30)
Anteprima sulla testa MPFB2 (CC0): `mappa_tagli_mpfb_{fronte,tre_quarti,profilo}.png` nei project files
`character-creator/`, script `mappa_tagli_mpfb_script.py` (bpy). I bordi dell'anteprima sono a scalini perché le facce
sono assegnate per regione: **sul template i tagli vanno spostati sull'edge loop pulito più vicino**.

Misure relative, valide su qualunque template. E = metà della distanza tra i centri degli occhi.
| Zona | Alto | Basso | Larghezza | Note |
|---|---|---|---|---|
| Fascia occhi | linea delle sopracciglia (centro occhio + ~1,0 E) | ~0,9 E sotto il centro occhio | fino alle tempie, ±~1,9 E | comprende il ponte del naso; il bordo alto può stare sotto la frangia |
| Naso | bordo basso della fascia occhi | subnasale | ~0,4 E in alto, ~0,7 E alle ali | include la "lunga diagonale" del profilo fino al labbro |
| Bocca | subnasale | piega labio-mentoniera | ±~0,85 E (oltre gli angoli) | + anello interno delle labbra verso l'interno 3D |
| Mandibola | bordo basso della fascia occhi | piega sotto il mento, verso il collo | dalla bocca/naso fino davanti all'orecchio | la leva più forte per gli adulti |
| Orecchie (×2) | — | — | attaccatura dell'orecchio | anello alla base |
| Collo | piega sotto la mandibola | base del collo | — | anello fisso verso il corpo |
| Calotta | il resto | | | fronte, nuca, tempie |

Numero di vertici degli anelli: lo fissa chi costruisce il template. Ordine di grandezza con la gabbia da 1,5-2k quad:
naso 16-20, bocca esterno 20-24 + interno 16, fascia occhi 40-56, orecchie 12-16, collo 24-32.
