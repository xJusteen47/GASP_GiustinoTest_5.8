# Handover ads-mira-presa: ADS camera over the left shoulder + aiming a lifted enemy (2026-12-01)

Branch `claude/project-thread-o3w0g9` (base main ca73d508). Desktop, worktree `GASP_Giustino2_o3w0g9` (junctions to sample content: never
`git worktree remove --force`). Commits: 43171d4f (ADS bridge), ae6d701b (side swap test), 06d42313 (PIE check), 95bb9dbc (playtest kit held
bindings, coordinator), this one (escape timer while aiming).

## What changed in this round
- **Owner 2026-12-01, option A "timer fermo mentre miri"** (separate tunable, subject to revision): while a grabber lifts an enemy and holds the
  throw button past `ThrowInput.AimHoldFrames`, the grabbed side's escape timer (GSTNLink mash `Body.EndFrame`) runs at
  `ThrownEnemies.EscapeTimeScaleWhileAiming` (DefaultGSTNHeld.ini, TEST VALUE 0.0 = stopped). `MaxAimFrames` (300) still throws by itself.
  - GSTNLinkCore `FGSTN_LinkEscapeScale` (new): source-keyed "grabber tag -> scale" registry, byte quantisation, `DelayFrames` (deterministic
    from the frame number, no remainder state). GSTNLink names no GSTNHeld tag.
  - GSTNLinkNP: `FGSTN_LinkSnapshotExt::EscapeScaleQ` (fits the 40 B blob padding), filled by the snapshot contributor from the owner's tags
    (end of the previous frame); `FGSTN_LinkMash::DelayEscape` on the grabbed side's link tick (`StepMash`) reads the partner's byte.
  - GSTNHeld: native tag `Combat.Held.AimingEnemy` projected in `FGSTN_HeldTickExtension` (lifting + throw button held >= AimHoldFrames, input
    history), `FGSTN_HeldRules::IsAimingLiftedEnemy`, registration at module startup (read once, like the kit throw blockers: a GameRules asset
    that changes the value per mode is not followed yet).
  - `HeldEnemyThrow` log line now prints the shot velocity and pitch.
- Tests (new): `GSTNLink.Core.EscapeScale.{DelayFrames,Registry}`, `GSTNLink.NP.EscapeScale.StoppedWhileAiming`, `GSTNHeld.Core.AimingEnemy`.
- `Tools/GASNPPTest/ads_camera_pie.py`: playtest kit first, 90-frame wait before the pickup tap, 130-frame RT aim on the lifted dummy,
  Combat.Held.AimingEnemy frame count, escape/throw log lines, enemy Mover mode/velocity per frame after the release.

## Results (logs in the worktree)
- Build OK (`Saved/Logs/ci/build4.log`, build5.log). Tests `GSTNLink+GSTNHeld+GSTN.Camera+GSTN.PawnRig+GSTNCamera+GSTNCombat.Core`:
  544/544 (`Saved/Logs/ci/test5.log.ue.log`, `Tools/CI/Check-TestLog.ps1 -UeLog ...`).
- PIE run 10 (`Saved/AdsPIE/run10/log.txt`, playtest kit): B picks up the object (90 frames after the spawn), B grabs the dummy, RT held 130
  frames: `Combat.Held.AimingEnemy` on 118 frames, no `Link break` line, `HeldEnemyThrow ... pitch=10.1` on release; RT tap throws 205 cm.
  Before the change (run 6) the dummy escaped ~71 frames after the grab (reason 8 = Escape) and RT threw nothing.

## Diagnoses (not fixed: not small)
1. **Lifted enemy ignores the reticle's pitch**: the throw is right (shot velocity Z 158-233, pitch 10-15 deg, `DIAG` log of
   `FGSTN_LinkExitEffect`: GSTN_Linked -> Falling with that velocity). The body is parked at standing height (z 88.1 = on the floor) and falls
   with its own Mover gravity, ~3030 cm/s2 (vz drops ~50.5 cm/s per frame: 107.7 -> 57.1 -> 6.6 -> -44 ...), so it lands after 6 frames
   (Walking, vz 0) and slides ~150 cm with ground friction (`Saved/AdsPIE/run8/log.txt`, TRACK lines). The shot (projectile, -980 arc) flies on
   alone. Fix options: the body rides the shot until it lands, a lower gravity / no-landing window for a thrown body, or a higher launch.
2. **Air attack with the reticle on**: the anchor's standing root comes from the drawn mesh (`StandingRootFromVisual`). During the playtest
   dropkick the capsule moves ~53 cm sideways (root -663,41 -> -708,13 on frames 76-78 of `Saved/Logs/gstn_camera_trace.csv`) while the mesh
   root stays at -663,41 until the bounce (frame 136), where it jumps to -708,-1 in one frame; the camera follows that jump with its damping
   (15 cm on the first frame, then eases over ~8). Cause is the dropkick's mesh presentation (mesh held, then snapped), not the shoulder mode.

## Open
- The throw of an object flies ~4-6 deg right of the reticle and ~8-13 deg above the line (initial arc, from the release point).
- The lifted dummy covers the crosshair while aiming (camera very close).
- A RT tap during the playtest grab move (~38 frames) expires (run 9); after the move it throws.

ESITO: PARZIALE escape timer stopped while aiming done and verified (544/544, PIE 130-frame aim no escape); the pitch of a thrown body and the dropkick camera jerk are diagnosed, not fixed
SUBAGENTI: 0
COSTO: n.d. | ~120 min desktop | 0
