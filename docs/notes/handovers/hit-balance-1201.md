# Handover: hardness and sword/melee knockback balance (thread "Bilanciare durezza e knockback spada"), 2026-12-01

ESITO: done, built and proven on the desktop. Melee moves on Ganondorf's Ultimate numbers (owner card A), every move carries a penetration
and a strike kind (ricochets now recoil), sword penetration 3 ("media", owner), player kicks 1 so only the sword breaks the gorilla's
arms (hardness 2, owner). 219/219 targeted tests, gorilla PIE all checks pass (docs/notes/reviews/hit-balance-1201/run2/).

## What was wrong (dump of the assets, Tools/GAS/dump_kit_hits.py)
- Only the five Ref moves had a penetration; jab, ground hit, dropkick, dair and the gorilla moves had none (0).
- No timeline had a StrikeKind and no kit a ricochet fallback: a ricochet played no recoil.
- Jab 1, jab 2 and the dair had knockback growth 0 (no percent scaling): at 100 % F.S 5485 cm/s, dair 950, jab 2 550.

## What changed
- Data and reasons: Tools/GAS/hit_balance_1201_data.py (prints the before/after table). Applied by Tools/GAS/setup_hit_balance_1201.py
  (--preset A|B|none, --revert from Saved/HitBalance1201/before.json). Rerun it after setup_enemy_gorilla, setup_overlord_hop0,
  setup_knockback_smash or setup_overlord_ref_moves (they rewrite these fields).
- C++: UGSTN_TestKitContentLibrary::WriteMoveHitTuning / WriteMoveStrikeKind (project module, editor scripting only).
- Penetration: jab and ground hit 1, player kicks (dropkick, dair, N.L Aerial) 1, sword moves and the wave 3, gorilla moves 2 (dropkick 3).
  Gorilla arms hardness 2 (setup_enemy_gorilla.py PARTS too).
- Knockback at 0 / 100 %: ground hit 781/1726 -> 1388/2904 (Ganon jab 11 %), jab 1 150 flat -> 401/558, jab 2 550 flat -> 1296/2345,
  dropkick 1100/1894 -> 2020/3863 (Wizard's Foot 16/14 %), dair 950 flat -> 1483/4791 (Ganon dair 19 %, angle kept 75). Swords unchanged.
- gorilla_pie.py: arms broken with F.S; waits for the gorilla to get up before each sword hit and the grab (grab rules refuse Tumble/Knockdown).

## Open
- The armless gorilla throw flies 20 m (2073 cm, peak 518), already noted in gorilla-1.md.
- The Stab recoil is in the hit log but not readable on the greybox capsule video.
- No launch distance measurement tool in the harness (not measured).

SUBAGENTI: 3 web-fetch (ssbwiki Ganondorf tables). COSTO: one Opus thread + ~1.5 h desktop Remote Control (2 PIE runs + 2 failed).
