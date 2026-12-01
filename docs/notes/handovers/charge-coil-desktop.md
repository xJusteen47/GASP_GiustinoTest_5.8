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
