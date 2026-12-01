# Handover charge-coil (desktop, 2026-12-01)

Branch `claude/project-thread-shwv1y` (main ca73d508 + greybox charge coil 4ec58f76), worktree `GASP_Giustino2_mainca73`.

## Checked
- Build OK; tests `GSTNCombat.NP.Greybox` 6/6, `GSTNCombat` 782/782 PASS (Saved/Logs/ci/test.log).
- PIE capsule (gstn.Greybox 1, gstn.Loco.Base 2), `pie_capture_move.py` sequences `cc_*` (new: Attack held through 'hold' in the air entry,
  'crouch_lead', rows `charge` = view bCharging/ChargeFrames/hold frame + greybox `GetDebugSquash`, capsule mesh bounds/bones).
- KIT_Test_Playtest dropkick held 35 sim frames: squash 1.21 (air stretch) -> 0.71 at n=8 -> 0.635 at n=35 (target 0.648 + tremble about
  +-0.01); release pops to 1.16 five frames later, settles ~1.04. Tap: no coil (1.22 -> 1.14 air stretch only).
- Landing during the charge (pressed falling at 400 cm, 8 charge frames): the timeline jumps to its landing (mf 59), squash 0.84 -> 0.63 ->
  1.07 rebound. Visible capsule bounds stay 1.5 cm above the floor. The one-frame floor dip on the knockdown landing frame (v163) is the same
  without any charge (cap3 v154): pre-existing, not the coil.
- Cr.L Aerial: KIT_Test_Playtest has NO crouched aerial (its weapon WPN_Test_OverlordDropkick binds only Attack.Directional = dropkick, which
  also fires for Attack with crouch held). The crouched light aerial (Attack.CrouchNeutral, Airborne) is TL_Overlord_DAirV9 in WPN_Test_Overlord
  (KIT_Test_Overlord) and KIT_Test_PlaytestTBR3/R4: V9 has no Charge Hold track (locked, CHARGE_SKIP), so no coil there. On
  KIT_Test_OverlordDAirV10 (has the track) the coil is identical to the dropkick (0.71 at n=8, 0.635 at n=35, pop 1.16).
- Videos and rows: `GASP_Giustino2/Saved/ChargeCoil/` (side | back | game, label = charging, n, hold, squash). Full kit list kit_aerials.txt.

## Open (owner)
- Charge on the V9 dair needs a variant of the locked V9 (anim-approvate) or the owner's OK; the playtest kit needs a crouched aerial binding
  if that is the move meant.
- Defaults left as written (no tuning): the tremble is subtle (+-0.01 at 60 fps, 22 Hz aliases into an irregular flicker).

ESITO: OK build, test e catture; coil verificato su dropkick e dair V10, nessun effetto sulla V9 (senza traccia di carica)
SUBAGENTI: 0
COSTO: ~6 $ | ~60 min desktop | 0

## Follow-up 2026-12-01 ~19:05: V9 with charge (owner decision card "Variante V9 con carica")
- New assets (V9 untouched, still in CHARGE_SKIP): `TL_Overlord_DAirV9Charge` (duplicate of TL_Overlord_DAirV9 + Charge Hold: hold frame 5 of
  startup 15, max 60, damage x1, direction locked, layout Combat.Attack; V9 already steers 20 deg so no cone added), `GA_Overlord_DAirV9Charge`
  (duplicate of GA_Overlord_DAirV9, TimelineAsset -> the copy). Montage stays AM_OverlordDAirV9 (same animation).
- KIT_Test_Playtest: one kit binding `Command.Attack.CrouchNeutral + Input.Context.Airborne -> GA_Overlord_DAirV9Charge` (V9's own binding copied
  from WPN_Test_OverlordDAirV9). The shared weapon WPN_Test_OverlordDropkick is untouched: the dropkick stays the F.L / neutral aerial (cc_dk_tap
  still plays AM_OverlordDropkick).
- Scripts: `Tools/GAS/setup_playtest_dair_v9_charge.py` (idempotent, dry run by default, GSTN_SAVE=1 writes; ran headless in mainca73) and
  `setup_aerial_charge_hold.py` CHARGE_ONLY / run(only=...) to write one timeline.
- PIE KIT_Test_Playtest (gstn.Greybox 1, gstn.Loco.Base 2), Saved/ChargeCoil/v9c1: crouched aerial held 40 f -> charging n1..34 on mf 5, squash
  0.84 n4, 0.73 n7, 0.70 n10, 0.68 n16-28, 0.656 n34; release on mf 6, pop to 1.14 at mf 10, settles ~1.03. Tap: never charges, montage
  linear. V9 base (KIT_Test_Overlord, Saved/ChargeCoil/v9base): tap montage frames equal to V9Charge within 0.06 f on all 33 frames, squash
  within 0.004 (air stretch from the jump speed); V9 held never charges.
- Videos: `GASP_Giustino2/Saved/ChargeCoil/crouch_aerial_V9Charge_{hold,tap}_{1x,025x}.mp4` (side | back | game, label charging/n/hold/mf/squash).
- Not run: GSTNCombat tests (no C++ changed).

ESITO: OK variante V9Charge creata, legata come Cr.L Aerial in KIT_Test_Playtest, coil verificato in PIE, tap uguale alla V9
SUBAGENTI: 0
COSTO: ~4 $ | ~35 min desktop | 0