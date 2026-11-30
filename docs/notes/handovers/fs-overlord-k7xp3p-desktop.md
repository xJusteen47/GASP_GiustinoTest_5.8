# F.S Overlord (k7xp3p): build, asset e PIE sul fisso (2026-11-30)

Branch `claude/project-thread-k7xp3p`, fatto in `GASP_Giustino2_ue59` (Save-Assets.ps1 rifiuta ogni altro checkout; `_ue59` era pulito e
il suo HEAD 7a762352 antenato del branch, quindi fast-forward). Il worktree `GASP_Giustino2_k7xp3p` resta su HEAD staccato, non usato.

- Build: `Run-Timed -Preset Build -Log Saved\Logs\ci\build_k7xp3p.log` ESITO OK (112 s), nessuna correzione al C++.
- Asset: `GREYBOX_STEPS=accessories` Save-Assets `greybox_handsword` -> report `Saved/Greybox/setup_greybox_assets.txt` RESULT PASS
  (ESITO FAIL del runner = i 3 errori GameFeature noti di GSTNMode_Levels). Ha ri-salvato anche M/MI/Collar/Greatsword senza cambi
  voluti: ripristinati, committato solo `SM_GSTN_Greybox_GreatswordHand`.
  `setup_overlord_ref_moves` ESITO OK, report `Saved/OverlordRefMoves/setup_overlord_ref_moves.txt`: 0 ERROR, 5 mosse, F.S "charge hold frame
  13, max 60, damage x1.4 at full, turn 30 deg on frames 14..15", F.S Aerial ChargeHold 1; KIT_Test_Overlord 5 binding, KIT_Test_Playtest F.S
  (a terra) + F.S Aerial (in aria); ABP capsula 5 override uniti (26).
- Test: `-Tests GSTN.Greybox` 2/2 (Sword.Names, Sword.Rotation), `-Tests GSTNCombat` 779/779 (Check-TestLog), pytest
  `test_overlord_ref_moves_data.py` 6/6.
- PIE (L_Test_Hub, KIT_Test_Playtest, -PlaytestLook, gstn.Combat.Debug.Hitboxes 1): nuove sequenze `fs_tap`, `fs_hold`, `fs_air` in
  `pie_capture_move.py` (campo `holds`: tasto tenuto N frame con lo stick). Uscita `Saved/FSk7xp3p/` (frame, mp4 side|back|game 1x e 0.25x,
  scatti debug delle hitbox in `debugshots/`).
  - fs_tap: AM_OverlordRef_FSGanon parte su v21 e finisce ~v108; spada in mano destra dal primo frame, sparisce a fine mossa.
  - fs_hold: il montage resta fermo a 13.53 da v35 finché Strong è giù (rilascio v80), poi riparte: la carica tiene e rilascia.
  - fs_air: AM_OverlordRef_FSAirIke parte su v33 in salto, atterra ~v80.
  - Da guardare: la spada è nella sola mano destra, le hitbox di F.S stanno sull'asse del corpo (y = 0): da dietro la lama passa a destra
    delle sfere. Su F.S Aerial la sfera attiva sembra 1-2 frame avanti alla lama (scatti Shot e cattura non allineati al frame, non misurato)
    e a fine colpo la lama pende verso il basso/indietro. La svolta di 30 gradi al rilascio non è provata (stick sempre avanti).

ESITO: PASS build, asset, test e PIE fatti; carica e spada in mano funzionano, allineamento lama/hitbox da giudicare dall'owner
SUBAGENTI: 0
COSTO: ~4 $ | ~35 min desktop | 0
