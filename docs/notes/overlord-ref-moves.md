# Mosse di riferimento dell'Overlord (Ganon e Ike)

Richiesta owner 2026-11-25: "Forward Strong metti all'overlord il forward smash di Ganon. Strong neutrale l'ftilt di Ike. Neutral light
Aerial il nair di Ganon. Neutral strong aerial il nair di Ike. Che mi servono per fare playtest. Programma qualche superficie tipo cubi a
penetrazione diverse. Fissi che posso attaccare." E: "centra le animazioni e gli swing: se sono storti la precisione ne risente".

Fase greybox: pose da capsula fatte con numeri, nessuna animazione definitiva toccata, nessuna clip approvata toccata.

## Aggiornamento 2026-11-30: F.S caricabile e F.S Aerial (branch `claude/project-thread-k7xp3p`, PR #89)

Owner: "F. Strong aerial uguale al F. Aerial di Ike, F. strong come il forward smash di Ganondorf ... caricabile, con ergonomia bassa e turn al
release istantaneo non oltre credo 30 gradi. Come lo spadone di Monster Hunter". "Ergonomia bassa" letto come: nessun controllo mentre carica.

- **F.S**: Charge Hold sul frame Smash 14 (timeline 13), max 60 frame, danno x1.4 a carica piena, direzione bloccata durante la carica. Turn:
  stick di movimento, cono 30°, velocità 0 (istantaneo), finestra di UN frame 15..16 (hold + 2: con hold + 1 la simulazione, che risolve lo
  steer del frame dopo, girava il personaggio durante la carica; provato sul fisso). Solo dati: `FGSTN_TimelineTrack_ChargeHold` + `FGSTN_SteerWindow`.
- **F.S Aerial** (`Command.Strong.Directional` in aria) = F.Air di Ike: 13 %, 30°, BKB 55, KBG 60, f11-15, FAF 52, totale 69, landing lag 14,
  autocancel 1 e 42+, 3 sfere r 5 sulla lama; carica aerial condivisa (regola 3A).
- Kit: `KIT_Test_Playtest` (quello dell'hub) riceve F.S e F.S Aerial; `KIT_Test_Overlord` tutte e 5.
- Spadone in mano sulla capsula: `UGSTN_GreyboxSubsystem` mostra `SM_GSTN_Greybox_GreatswordHand` nella mano destra (fra le mani se vicine) durante i
  montage di `gstn.Greybox.SwordMoves`; per `gstn.Greybox.SwordCentredMoves` (F.S, F.S Aerial) la spada è disegnata sul piano di sguardo, dove
  stanno le hitbox. Solo presentazione.
- Prove sul fisso: `docs/notes/handovers/fs-overlord-k7xp3p-desktop.md`.
- Nota per la carica degli aerial condivisa (`setup_aerial_charge_hold.py`): apre lo steer su hold + 1, quindi probabilmente gira durante la carica
  come faceva F.S. Non corretto qui (fuori ambito).

## Dove

| Cosa | File |
|---|---|
| Numeri, fonti, conversioni, percorsi delle hitbox (Python puro) | `Tools/GAS/overlord_ref_moves_data.py` (`python3` lo stampa) |
| Script editor: clip capsula, montage, timeline, abilità, binding sul kit, set di parti dei bersagli | `Tools/GAS/setup_overlord_ref_moves.py` |
| Bersagli fissi a durezza diversa | NON qui: thread `claude/project-thread-k3aapg`, comando `gstn.TestCubes.Spawn` |

Riuso: abilità `UGSTN_GA_TestKitStrike` + timeline asset come jab e dropkick; hitbox con `AddHitboxTrack`; finestre di atterraggio
`FGSTN_TimelineTrack_Landing`; knockback con la formula Smash già nelle regole standard (`knockback_smash_data.py`); linguaggio delle pose e
rig della capsula di `greybox/make_capsule_clips.py`; penetrazione dei colpi come dato di GSTNParts (`FGSTN_PartHitData`).

## Comandi (kit `KIT_Test_Overlord`, pedana "OVERLORD JAB" nell'hub; il kit Playtest non è toccato)

| Notazione | Comando | Contesto | Mossa |
|---|---|---|---|
| F.S | `Command.Strong.Directional` (RT + stick avanti) | a terra | forward smash di Ganondorf |
| N.S | `Command.Strong.Neutral` (RT) | a terra | ftilt di Ike (angolato avanti) |
| N.L Aerial | `Command.Attack.Neutral` (X) | in aria | nair di Ganondorf |
| N.S Aerial | `Command.Strong.Neutral` (RT) | in aria | nair di Ike |

Un binding del kit con lo stesso comando e contesto viene sostituito sul posto; se manca, il nuovo va per primo. I nuovi ignorano
`Combat.Link.Linked`, quindi durante una presa vincono i binding della presa. Il kit è salvato in `Saved/Backups/GAS/<ora>/` prima.

## Numeri (Smash Ultimate)

Frame Smash f (da 1) = frame di timeline f-1. BKB cm/s = BKB x 22.5. Hitstop = floor((danno x 0.65 + 6) x moltiplicatore), max 30.

| Mossa | Finestra (frame Smash) | Danno | Angolo | BKB | KBG | Hitstop | Totale / FAF | Atterraggio |
|---|---|---|---|---|---|---|---|---|
| F.S | early 29, clean 30-31 | 24 | 40 | 61 (1372 cm/s) | 75 | 21 | 90 / 69 | - |
| N.S | 12-13 | 13.5 | Sakurai | 30 (675) | 97 | 14 | 60 / 41 | - |
| N.L Aerial | colpo 1: 7-8 (late 9-12), colpo 2: 17-18 (late 19-26) | 7 / 5.25, 12 / 9 | 70, Sakurai | 20, 25 | 30, 106 | 10/9, 16/14 | 55 / 40 | autocancel 1-3 e 37+, lag 10 |
| N.S Aerial | clean 10-14, late 15-22 | 7.5 / 6 | 80 | 35 (787) | 130 | 10 / 9 | 68 / 59 | autocancel 1-2 e 50+, lag 8 |

Fonti (lette 2026-11-25): ultimateframedata.com/ganondorf e /ike; ssbwiki.com Ganondorf_(SSBU)/Forward_smash, Ganondorf_(SSBU)/Neutral_aerial,
Ike_(SSBU)/Forward_tilt, Ike_(SSBU)/Neutral_aerial. Disaccordi risolti così: ftilt di Ike 13.5 % (SmashWiki SSBU; UFD ha il 12.5 di Smash 4);
landing lag dei nair da UFD (Ganon 10, Ike 8).

Semplificazioni dichiarate: fsmash non caricabile; ftilt solo angolato avanti; nair di Ganon colpo 1, hitbox del ginocchio unica (70 gradi,
20/30) perché la timeline non distingue vittima a terra o in aria; raggi del colpo 2 late del nair di Ganon presi dal riassunto SmashWiki, non
letti parola per parola. Scala: 1 unità Smash = 9.5 cm (ASSUNZIONE: Overlord ~190 cm alto come Ganondorf ~20 unità), un solo numero
(`UNIT_CM`) da ritoccare per tutte le portate.

## Centratura (owner 2026-11-25)

Tutti i percorsi delle hitbox stanno sull'asse in cui guarda il personaggio: archi verticali e calci nel piano X-Z (y = 0), lo swing
orizzontale di N.S simmetrico (+60 -> -60 gradi), quindi a metà dei frame attivi la lama è dritta davanti. Le pose della capsula sono
simmetriche (F.S a due mani) o passano dalla direzione di sguardo a metà dei frame attivi (N.S: torso +45 -> 0 -> -45).

## Penetrazione e bersagli

Proposte per il playtest (decide l'owner): F.S 6 ("penetrazione media"), N.S 4, N.L Aerial 2, N.S Aerial 4. Le mosse vecchie non hanno dati
di parte: penetrazione 0.

I bersagli per provarle sono i cubi di `gstn.TestCubes.Spawn` (altro thread, stessa regola penetrazione/durezza).

## Sul fisso

1. Editor chiuso: `.\Tools\CI\Save-Assets.ps1 -Script Tools\GAS\setup_overlord_ref_moves.py` (ESITO e report in
   `Saved/OverlordRefMoves/setup_overlord_ref_moves.txt`). Modifica il Blueprint condiviso `ABP_GSTN_GreyboxCapsule` (solo MoveOverrides,
   unite) e `KIT_Test_Overlord`: `REF_MOVES_CAPSULE=0` salta l'ABP, `REF_MOVES_KITS=KIT_A,KIT_B` cambia i kit.
2. Play in `L_Test_Hub`, prendi il kit dalla pedana OVERLORD JAB, `gstn.TestCubes.Spawn` per i cubi. Nessuna build C++: solo dati e Python.

Non provato: niente di questo è stato eseguito nell'editor (macchine spente il 25-11).

## N.Sp: onda d'urto (owner 2026-11-30)

Richiesta: "Neutral special deve fare un'onda d'urto orizzontale che cresce leggermente nel tempo. Deve farla verticale se si preme giù durante lo
startup (non è un crouched neutral special). Si può caricare e direzionare in modo simile al forward smash. L'animazione di carica da abbassato
aiuta a distinguere quale si fa." L'onda parte da uno swing della spada; lo swing verticale parte dal basso. Card: la carica fa crescere danno
(x1.4) e dimensione dell'onda (x1.5) (scelta B). Riferimento visivo: Pokkén (upload del thread).

| Cosa | File |
|---|---|
| Numeri e regole (Python puro, `python3` stampa la tabella) | `Tools/GAS/overlord_wave_special_data.py`, test `Tools/GAS/tests/test_overlord_wave_special_data.py` |
| Script editor (clip capsula, montage, onde, timeline, abilità, kit) | `Tools/GAS/setup_overlord_wave_special.py` |
| Tag di design | `Config/Tags/GSTNOverlordMoves.ini` |
| Onda che cresce, forma disegnata, carica sullo sparo (C++) | `GSTNProjectile`: `FGSTN_ProjectileParams::ShapeScale/ShapeEndScale`, `FGSTN_BallisticMode::ShapeScaleAt/ScaleShape`, `FGSTN_ProjectileShotSpec::bApplyMoveCharge/FullChargeSizeScale`, `AGSTN_Projectile::InitVisualShape`; test `GSTNProjectile.Core.ShapeGrowth` |

Come funziona (solo dati sopra il C++ generico):
- **H** (`GA_Overlord_RefNSpWaveH`, `Command.Special.Neutral` a terra): swing laterale, al frame 14 parte un'onda larga e bassa lungo il pavimento.
- **"Giù" = tasto accovacciati** (pad L): in questo gioco 3D il giù dello stick è una direzione di camminata. La **pressione** di accovacciati durante lo
  startup di H (anche durante la carica) è il comando del kit `Command.Special.WaveVertical` (slot del kit: una semplice pressione, fall-through);
  H apre una cancel window verso quel comando e una Tags window `Overlord.State.WaveStartup` sugli stessi frame, e il kit lega il comando a **V**
  solo con quel tag. Accovacciati tenuto PRIMA dello special resta il crouched neutral special.
- **V** (`GA_Overlord_RefNSpWaveV`): posa di carica accovacciata con la spada bassa, swing dal basso verso l'alto, onda alta e stretta che lancia in alto (80°).
- **Carica e direzione** come il F.S: Charge Hold sul tasto special (frame 6 in H, 4 in V; max 60, x1.4). Durante la carica
  lo stick gira il personaggio lentamente (owner 17:33 "con ergonomia": 60°/s, senza cono, gli stessi valori del F.S), poi turn immediato ≤30° al
  rilascio (curva RateScale della finestra di steer, frame hold+2: con hold+1 il personaggio girava di colpo DURANTE la carica, fix del thread F.Strong).
- **Passaggio H -> V e carica** (owner 2026-11-30: "la carica valga per entrambi come opzione... e un periodo iniziale dove vale a prescindere"):
  la cancel window di H verso V ha `bCarryProgress` (opzione, `CARRY_PROGRESS` nel file dati, ora **False**: bilanciamento da decidere in gioco) e
  `CarryGraceFrames` (`CARRY_GRACE_FRAMES` = 12, 0,2 s). Con il carry V parte dal frame corrispondente di H (frame di carica su frame di carica,
  mai oltre il suo startup) con la carica già fatta, e tiene solo il resto fino a 60. Senza opzione V riparte da zero, tranne se accovacciati
  arriva entro 12 frame dall'inizio di H: allora la carica passa comunque, così non serve un input frame perfect. C++ generico:
  `FGSTN_CombatTimelineLogic::ComputeCarry/ApplyCarry`, test `GSTNCombat.NP.ChargeHold.CarryRule/CarryClock`.
- **Onda**: proiettile GSTNProjectile (sparo solo dell'host, ghost sul client che lo predice), dritta, 1400 cm/s per 24 frame (~5,6 m), attraversa
  (un colpo per vittima, fino a 4), cresce linearmente fino a x1.5 a fine vita; con la carica parte fino a x1.5 più grande e fa fino a x1.4 di danno.
  Disegnata come box grigio (fase greybox). Una hitbox vuota al frame dello sparo segna il frame attivo (start aim, reverse e controllo della carica).
- Spadone in mano: i montage si chiamano `AM_OverlordRef_NSpWave*`, quindi rientrano in `gstn.Greybox.SwordMoves` (`OverlordRef_NS`).

Numeri PROVVISORI (nessuna mossa Smash da copiare): danno 10, BKB 50 (1125 cm/s), KBG 60, angolo 40 (H) / 80 (V), hitstop 12, penetrazione 4,
box H 12x70x25 cm (mezze misure), V 12x25x75. Totale 50, FAF 42. Kit: `KIT_Test_Overlord` e `KIT_Test_Playtest`.

Sul fisso: build C++ (GSTNProjectile), poi editor chiuso `.\Tools\CI\Save-Assets.ps1 -Script Tools\GAS\setup_overlord_wave_special.py`
(dopo `setup_overlord_ref_moves.py`). Report in `Saved/OverlordRefMoves/setup_overlord_wave_special.txt`.
