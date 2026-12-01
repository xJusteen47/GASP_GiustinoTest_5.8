# Handover spin-presa-tarature (2026-12-01, cloud + fisso) - spin a terra più lungo, giri di stick e presa tarabili, capsula di presa e lanci
Branch `claude/project-thread-mafb0h`, partito da `claude/project-thread-thpxuq` (PR #97, spin jump, ancora aperta): si unisce DOPO la #97.
OBIETTIVO (owner 16:47Z): (1) più tempo nello stato di spin a terra dopo un giro, o in base al numero di giri; (2) giri o gradi di stick tarabili
nell'editor; (3) timer di presa tarabile; (4) animazioni capsula di presa e lancio dopo lo spin migliori.

## Fatto (codice, cloud)
- Spin a terra: `FGSTN_GroundSpinTuning::HoldFrames` (24) nell'asset di tuning. Quando la timeline dello spin a terra finisce da sola, la fase
  Spinning resta fino a `HoldUntilFrame` (nuovo campo del fragment, gruppo wire "Hold", 4 byte solo mentre tiene): tag Spinning, spin procedurale,
  trivella, spin jump e cancel opposto funzionano ancora. Finisce al frame, o con qualunque mossa (non più Actionable). Dopo, la tolleranza dello
  spin jump (PR #97) parte dalla fine del hold. Un altro giro nello stesso senso fa un nuovo spin: più giri = spin più lungo. Hitbox solo nella timeline.
- Stick dello spin: `FGSTN_SpinInputTuning` (`StickDegrees` 360, `StickMaxFrames` 30), scritto sulla condizione Spin delle righe
  `Command.Movement.Spin.*` in `FGSTN_SpinDrillLoadout::AttachFromLoadout` (`FGSTN_SpinSlots::ApplyStickTuning`, anche dentro l'AnyOf con la tastiera).
- Asset unico da tarare: `DefaultTuning=/Game/GSTN/Data/SpinDrill/DA_SpinDrill_Default` in `Config/DefaultGame.ini`; l'asset lo crea
  `Tools/GAS/setup_spin_drill_tuning.py` (solo se manca). Un kit con estensione SpinDrill senza tuning ora usa questo (prima: i default del codice).
- Spin con presa: `UGSTN_LinkSettings` (Project Settings > GSTN Link > Link|Grab Spin): `GrabSpinStickDegrees`, `GrabSpinStickMaxFrames`,
  `GrabSpinTurns` (2), `GrabSpinTurnFrames` (48), `GrabSpinGrabTimeCostFrames` (20), `GrabSpinMontage`. Le due classi native ricostruiscono la
  timeline dai settings all'avvio del modulo e a ogni compilazione del kit (`UGSTN_GA_LinkGrabSpin::ApplySettingsToNativeDefaults`).
- Timer di presa: già tarabile per kit, `KIT_*` > Extensions > Link > Grab Rules > Mash (`BaseFrames` 90, `FramesPerDamagePercent` 1.7 sul kit
  playtest/overlord, `MinFrames`, `MaxFrames`); ogni spin con presa toglie `GrabSpinGrabTimeCostFrames`.
- Test nuovi: `GSTNSpinDrill.NP.Spin.GroundSpinHold`, `GSTNSpinDrill.Core.Spin.StickTuning`, caso "held" in `NP.Fragment.RoundTripAndBits`,
  `SpinJumpGrace` ora con hold 0; `GSTNLink` KitThrows: slot spin con presa a 720.

## Da fare sul fisso
Build, test GSTNSpinDrill/GSTNLink/GSTNInput, script dell'asset, capsule clip di presa/spin/lanci, prova in gioco con video.

## Fisso (2026-12-01, RC): build, test, asset, capsule di presa e lanci, prova in gioco
- Build OK (25 azioni). Test: GSTNSpinDrill 39/39, GSTNLink 133/133, GSTNInput 143/143 (GroundSpinHold, StickTuning, RoundTripAndBits, KitThrows inclusi).
- `DA_SpinDrill_Default` creato (StickDegrees 360, HoldFrames 24). Save-Assets dice FAIL solo per l'errore GameFeature `GSTNMode_Levels` (non legato).
- `Tools/GAS/greybox/make_grab_capsule_clips.py`: clip capsula 60 Hz + montage `AM_Greybox_Link_*` (presa, spin con presa, 5 lanci), lunghi come le
  timeline, rilascio sul frame Throw della `GSTN_LinkOutcomeTrack` (13; Cr.F. 23). Montage su `Timeline.Montage` dei `GA_Ganon_Playtest_*`, spin in
  `Config/DefaultGSTNLink.ini` (GrabSpinMontage), MoveOverrides della capsula. Le proprietà di `UGSTN_LinkSettings` non si leggono da Python.
- In gioco (L_Test_Hub, kit Overlord, aspetto capsula): spin a terra Spinning 54 frame (k14-k68, prima 31); salto nel hold (k56) = spin jump con gravità
  bassa all'apice; giri continui rinnovano lo spin; presa+spin (60 f)+lancio F./Giù con le pose nuove (prima capsula rigida). Con 720 un giro non basta;
  anche due giri in 36 frame non partono perché `GrabSpinStickMaxFrames` resta 30: per 720 conviene alzarlo (~60).
- Nota: con il nemico allo 0 % il timer di presa (90 - 20 di costo spin) finisce durante lo spin (k~81-100): il lancio dopo un giro intero arriva tardi.
- Video: `_catture/spin-presa-2026-12-01/` (prima_*, dopo_*, spin_terra_*, giri_continui, ognuno anche _025x). Driver lì (non committato).
ESITO: OK build, test, asset, clip e prova in gioco; giudizio delle pose all'owner
SUBAGENTI: 0
COSTO: ~6 $ | ~75 min desktop | 0
