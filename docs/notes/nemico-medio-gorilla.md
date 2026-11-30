# Nemico medio "gorilla": prototipo greybox

Owner, 2026-11-30 (thread "Proporre il primo prototipo di nemici medi e boss", strada A: fighter con IA semplice). Prima prova
giocabile di un nemico medio. Il boss viene dopo, sulla stessa base.

## Design (parole dell'owner, riassunte)

- 1,7x il giocatore. Due braccia molto grandi tipo gorilla, qualche attacco. Armatura media. Si gira lentamente. Meno vita di un boss.
- Di base tiene le braccia davanti: testa e corpo coperti. Quando attacca le braccia scoprono testa e corpo, che sono il punto debole.
- Il resto del corpo ha penetrazione bassa (si danneggia facilmente quando è scoperto).
- Ogni braccio è una parte e si rompe da solo (confermato 11-30). Con le braccia è troppo pesante per essere preso; senza diventa grabbabile e lanciabile.
- Senza braccia attacca di testate e dropkick. Può anche afferrarti e lanciarti.
- Scelte del thread (correggibili): con un braccio solo para solo quel lato; la schiena è scoperta (girargli intorno paga);
  grabbabile solo con tutte e due le braccia rotte.

## Come è fatto (cosa si riusa)

| Pezzo | Da dove viene |
|---|---|
| Pawn, mosse, colpi, rollback | Il pawn del player (`BP_GASNPP_TestCharacter`), figlio Blueprint `BP_Enemy_Gorilla`. È un fighter vero: tutto passa dal comando di input, quindi è in rollback come un giocatore. |
| Cervello | Nuovo plugin `GSTNEnemy`: `UGSTN_FighterBrainSource` (figlio di `UGSTN_AIInputSource`, che esisteva già) nel `InputSource` del componente di combattimento. Decide sull'host e chiede i comandi per nome. |
| Kit e team | `AGSTN_EnemyAIController`: PlayerState con il componente loadout, `AcceptLoadout(KIT_Enemy_Gorilla)`, team 1. |
| Camminata dell'IA | Seam generico in `GSTN_CombatSimComponent::ProduceInput_Implementation`: un pawn senza giocatore cammina con lo stick del comando (lo spike M8 aveva visto bot fermi). |
| Guardia | Hurtbox nello spazio dell'attore: braccia grandi davanti con `Priority` 2, testa e busto dietro con 0. Un colpo frontale che tocca braccio e testa prende il braccio (`UGSTN_HitShapeUtils`, priorità più alta vince). Da dietro tocca solo il busto. |
| Guardia aperta | Le timeline degli attacchi: traccia Tags `Enemy.State.GuardOpen` dall'inizio al recupero, traccia `HurtboxModifier` Intangible sulle braccia dello stesso lato negli stessi frame (le braccia "si spostano" e la testa resta scoperta). |
| Parti e peso | GSTNParts: `PS_Enemy_Gorilla` con ArmL, ArmR (durezza media, si rompono, `LostMassFraction` alta), Head (punto debole, durezza 0), Torso (durezza 0). Grab gate `RequiredParts = [ArmL, ArmR]`. OnBreak di ogni braccio: tag `Combat.Part.Effect.ArmLost.Left/Right` e hurtbox del braccio Disable. |
| Mosse | Attacchi di braccio (uno per lato, uno a due braccia), testata e dropkick (copie in scala delle timeline del kit di playtest), presa e lanci (la presa di Ganondorf del kit di playtest). Le mosse di braccio richiedono che il loro braccio non sia rotto (requisiti del binding), testata e dropkick solo senza braccia. |
| Forme greybox | Cubi per le braccia (in guardia e aperte), `UGSTN_TagVisibilityComponent` li mostra/nasconde dai tag. |
| Giro lento | Velocità di rotazione del Mover del Blueprint (TurningRate) bassa, profilo locomotion `BP_Locomotion_Gorilla` lento. |

## Numeri di partenza (tutti nei Blueprint e negli asset, regolabili)

- Capsula: raggio e mezza altezza del player x 1,7. Massa/peso del set hurtbox alto: con le braccia non vola quasi.
- Braccia: box grandi davanti al busto, dalle spalle a terra, più larghe del busto. Durezza = penetrazione dei tilt del kit di playtest
  (banda "uguale", ~65 % del danno; i jab rimbalzano). Cap delle braccia: ~5-6 colpi forti ciascuna.
- Testa: punto debole, `MainTransfer` 2. Busto: `MainTransfer` 1. Vita totale più bassa di un boss (cap principale ~ 1,5x quello di un player).
- Peso: le due braccia insieme `LostMassFraction` ~0,6 (senza braccia pesa poco più di un player).
- Cervello: avvicinamento fino a 220 cm, decisioni a 30 Hz, 45 frame minimo tra due azioni, reazione 12 frame, `BusyTags` = stati di
  hitstun, presa subita e mossa in corso.

## Numeri scelti sul fisso (2026-11-30, `Tools/GAS/setup_enemy_gorilla.py`, tutti in cima allo script)

- Capsula 51 x 146,2 (player 30 x 86 per 1,7); mesh mannequin scalata 1,7. Hurtbox nello spazio dell'attore (origine = centro capsula, 146 cm da
  terra): ArmL/ArmR box 40x76x250 cm davanti (x 35..75, y 0..+-75, z -145..105), Priority 2; Torso box 70x90x230 (z -140..90); Head sfera r 30 a
  (25, 0, 60), cioè 176..236 cm da terra: davanti la raggiungono solo salti e dropkick, il busto lo raggiunge tutto quando la guardia è aperta.
  WeightScale 2,2 su ogni hurtbox (senza braccia 2,2 x 0,49 = 1,08).
- Durezza: le mosse del kit di playtest hanno penetrazione 0. Braccia e testa durezza 0 = banda "uguale" della tabella di default (65 %); il busto
  non è una parte, quindi è il corpo e prende il danno pieno. Una tabella propria (braccia durezza 1, banda -1 al 65 %) in PIE faceva rimbalzare
  le braccia: il percorso del colpo usava le bande di default, la tabella del set non veniva letta (da capire se serve). I jab non rimbalzano.
- Braccia: cap 35 (si rompono in 6-7 jab), MainTransfer 0,3, LostMassFraction 0,3, policy Disable + OnBreak Tags ArmLost.<lato> e DisableHurtbox.
  Testa: punto debole, MainTransfer 2, infrangibile. Grab gate RequiredParts = ArmL, ArmR.
- Regole: le regole standard non avevano `PartResolve`, quindi le parti non prendevano danno; `Config/DefaultGSTNCombat.ini` ora punta
  `DefaultRules` a `GSTN_CombatRules_StandardParts` (standard + PartResolve; per chi non ha parti identico ad ApplyDamage).
- Mosse (hitbox x1,7 in avanti e in grandezza, altezza fissata al petto del player perché x1,7 in Z passava sopra la testa): swing sinistro e destro
  (jab di playtest, 56 frame, attivo +12, danno x1,25), colpo a due braccia (70 frame, +20, x1,6), testata (50 frame, +14, x1,5), dropkick (timeline del
  dropkick x1,7), presa (presa di Ganondorf, box x1,7, senza il requisito della sonda di interazione che un'IA non ha). Svolta massima di una mossa 20°.
- Lentezza: WalkSpeed 330 (player 600), JumpVelocity 900, `BP_Locomotion_Gorilla` (figlio di BP_Locomotion_Default): velocità degli stadi x0,55,
  accelerazioni x0,6, StartFacingTime 0,7 s e RunFacingTime 0,9 s. Il giro lento vero è nel cervello: `MaxTurnRateDegPerSec` 90 (lo stick non
  punta mai più di 90°/s oltre la facing; GASP gira con la molla della facing, non con TurningRate del Mover).
- Cervello: StopDistance 140 cm, range swing 0..165, doppio 0..160, testata 0..150, dropkick 200..520, presa 0..190, lancio quando è Grabber;
  45 frame tra due azioni, reazione 12, cooldown 120/120/240/90/240/300/30. BusyTags: Hitstun, Hitstop, InTimeline, Tumble, Knockdown, Link.Role.Grabbed.

## Prova (definizione di fatto)

1. `gstn.Enemy.Spawn Gorilla` in `L_Test_Hub` (listen, host + 1 client): il gorilla cammina verso il player e si gira lentamente.
2. Colpi frontali in guardia prendono le braccia (log `gstn.Combat.Debug.HitLog`), colpi dietro o durante un attacco prendono busto/testa.
3. Un braccio si rompe: sparisce il suo cubo, quel lato resta scoperto, le sue mosse non escono più.
4. Due braccia rotte: si può prendere e lanciare; lui usa testata e dropkick.
5. Ti afferra e ti lancia.
6. Harness: 0 riconciliazioni non spiegate con il gorilla in campo (`report_reconciles`).
7. Video in gioco nei project files, poi giudizio dell'owner.
