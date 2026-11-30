# Hitstop: Sakurai's 8 techniques (2026-11-18, cloud, branch claude/project-thread-8oy91z from 98dml5 5b22e56e). NOT compiled.

Audit before (code reading) -> what this branch does. All presentation only: no sim state, no sync fragment, deterministic, online-safe.
1. Asymmetric shake: victim 3 cm, attacker 0 -> attacker default **1 cm** (`FGSTN_HitstopShake.AttackerAmplitudeCm`; validator warns if >= victim).
2. Hurtboxes never shake: ALREADY OK (mesh relative offset only, `UGSTN_ReactionAnimComponent::UpdateEntryDrop`).
3. Ground X only / air all axes: was screen-right always -> ground = screen right minus owner-up part; air (`AirTags`, default Combat.State.Falling + Tumble) = new axis per cycle by golden angle in the screen plane. Switch `bAllAxesInAir`.
4. Decay over the precomputed hitstop: was fixed 0.2 s -> `DecayMode` OverHitstop (default; length from the sim's HitstopFramesLeft) / FixedTime (old). A new hit during the freeze restarts the shake.
5. Multipliers: ALREADY OK in the sim: per hitbox `HitstopMultiplier` + `AttackerHitstopMultiplier` (Marth tipper), per hurtbox `ReactionScale.HitstopScale`, per kit via a kit mod `HitstopScale` (empty filter = every move). No per-character field added (owner: kits differ only by moves for now).
6. ~4-frame blend into the damage pose: `UGSTN_ReactionAnimSet.HitstopPoseBlend` (default ON): a reaction starting in the victim's hitstop blends 4 f, CircularOut (~2/3 on frame 1, keeps owner rule 11-14 "first frame reads as a change"), clip runs to `HoldAtFrame` 4 and holds until hitstop ends. Poses untouched ('Loosen arms' thread owns them; could not message it, a person's session).
7. Attacker micro-advance <1 frame: `HitPresentationComponent.HitstopAnimRate` existed but cannot move a synced montage (LandOnSimTime lands on the frozen sim time). New: fork `UNetMontageSimulator::SetPresentationLead` (drawn time + lead, under blend-out) driven by `UGSTN_ReactionAnimSet.HitstopAdvance`: Mode TaggedMoves (default; attacker carries `Combat.Feel.HitstopAdvance` from a move's Tags track) / AllMoves / Off, `AdvanceFrames` 0.6, ease-out; after the hitstop the pose waits for the sim (no jump back).
8. Camera-distance scale: ALREADY OK (`ReferenceCameraDistanceCm` 400, cap x3).
Hooks: `FGSTN_HitstopPresentationHooks` (GSTNCombatGAS) filled in GSTNCombatNP StartupModule. Debug getters: GetHitstopShakeOffset, GetHitstopAdvanceLead, IsHitstopPoseHeld.

Files: GSTN_HitstopFeel.h/.cpp (new), GSTN_ReactionAnimSet.h/.cpp, GSTN_ReactionAnimComponent.h/.cpp, GSTN_CombatTags.h/.cpp, GSTNCombatNPModule.cpp, fork NetMontageSimulator.h/.cpp.
Tests (new): GSTNCombat.GAS.ReactionAnim.HitstopShakeSakurai, .HitstopPoseAndAdvance, GSTNCombat.NP.MontageSync.PresentationLead; existing .HitstopShake still valid.

## Desktop steps (one thread, editor machine; full build: headers and reflection changed)
1. Merge branch, full build (Run-Timed 45 min), run `GSTNCombat.GAS.ReactionAnim` + `GSTNCombat.NP.MontageSync` (Run-Timed 30 min).
2. Likely compile spots: TestEqual(double) overloads in the GAS test, `FAlphaBlend::AlphaToBlendOption`, TFunction statics export.
3. PIE L_Test_Hub, KIT_Test_Playtest vs dummy, game camera, real speed + 4x slow capture (rule 10), heavy hit (strong/smash):
   a. victim shakes more than attacker, attacker visibly trembles a little; b. grounded victim: only side to side, feet never in floor;
   c. air hit (juggle/dair): shake also vertical; d. shake strong on frame 1, gone exactly when the hitstop ends (short jab vs heavy);
   e. victim: no snap and no full freeze, ~4 f blend into the hit pose, holds, then plays on; f. zoomed-out camera: shake still reads.
4. #7: set `HitstopAdvance.Mode = AllMoves` in a COPY of the reaction set (owner edits DA_ReactionAnims: don't touch) or tag one move's
   timeline with Combat.Feel.HitstopAdvance (Tags track); slow capture: weapon/limb creeps forward during the freeze, no jump back after.
5. Known limit: on the attacker's own screen a REMOTE victim is still frozen by HitPresentationComponent's predicted pause (bPauseMeshes),
   so #6 shows on the victim's screen and the host; decide later whether to delay that pause by the blend.
6. Each of 1/3/4/6/7 has an off switch for A/B. Fable review of the capture before it reaches the owner.

## 2026-11-30 port to main (branch claude/project-thread-sowzmh)
Owner playtest: the hit capsule seemed to drift back during the hitstop. Code reading on main: the branch above was never merged; on main the
reaction snapped in 0 frames, the placeholder spine bend (25 deg, peak 0.07 s) leaned back during the freeze, and the shake ran along screen
right (the fight axis with a side camera) at a fixed 0.2 s decay. Ported 029fce74 onto main (one conflict in GSTNCombatNPModule: kept the
SimQuery hook and added the hitstop hooks). Owner 2026-11-30: blend into the hit pose over 3 frames (BlendFrames 3, HoldAtFrame 3).
Fix found while porting: UGSTN_HitPresentationComponent paused the victim's mesh for the whole hitstop on the attacker's machine (host
included), so the pose blend could never advance there. It now skips that pause when the victim's reaction component
HandlesVictimHitstopPose(). PR #71 (render interpolation) is not involved: the drawn position is one tick behind and still during the freeze.

## 2026-11-30 laptop verification (worktree GASP_Giustino2_n7diie)
Build d4c1eb27 OK with no changes (321 s). Tests GSTNCombat.GAS.ReactionAnim + GSTNCombat.NP + GSTNMinion.Runtime.Hits: 265/265 PASS.
Capture: pie_capture_vfx.py through a boot wrapper (host = attacker, dummy, gstn.Greybox 1, t.OverrideFPS 60), jab KIT_Test_Playtest at 0 % and 40 %,
strong = GA_Playtest_Strong of KIT_Test_Medium (KIT_Test_Playtest has no Strong binding; Attack + stick forward is the same jab). BEFORE = main 1d91c4d4.
Videos, per-frame tables (hitstop-frames.txt) and scripts: laptop Saved/Captures/hitstop-*. Findings:
- Actor never moves during the hitstop; knockback starts 1-2 frames after it ends (jab 0 %: 145 cm slide over 29 frames, 9.7 -> 0.3 cm/frame).
- Jab: hit pose = pelvis 15.2 cm behind the root (driver montage held at 0.033 s for the whole hitstun). BEFORE 1 frame, AFTER 11.7/14.4/15.2 (weight
  0.75/0.94/1.00), then held. Capsule pelvis sinks 6 cm over ~8 frames (greybox pelvis squash easing). Shake Y only, decaying 5.8 -> 0.8, mean -0.5.
- Strong (Medium, tumble pose): BEFORE no pose during the freeze, pop at release. AFTER the driver is at 98 deg back by frame 2 but the capsule tilt
  eases 18/38/51/60/67/71/74/76/77 deg over the 9 frames (greybox lying/lean blend): a slow backward tip DURING the hitstop. Montage jumps
  0.050 -> 0.167 s at the release (7-frame catch-up). The shake gets Z +-3 cm / X +-1 cm from frame 3 (Tumble counts as air) although on the ground.
- After the hitstop the drawn capsule trails the actor by one frame of speed (9 cm -> 0), not a pose drift; at hitstun end the pelvis comes 22 cm forward in 4 frames.
ESITO: build+test OK, capture done, no code change. SUBAGENTI: none. COSTO: n/a (laptop thread).

## 2026-11-30 round 2 on the laptop (78a22176 + compile fix 4c79fbf9)
Build: USkeletalMeshComponent has no dynamic OnBoneTransformsFinalized in 5.9 (deprecated 5.5): bound through RegisterOnBoneTransformsFinalizedDelegate
with a stored handle (4c79fbf9). Tests: 265/265 PASS. Capture Saved/Captures/hitstop-after-r2 (tables hitstop-frames-r2.txt). Findings:
- Strong (tumble): capsule tilt 63 deg on frame 2, 80 on frame 3, then held; pelvis 10.4/2.4/0 cm then 0; shake Y only (X, Z = 0). OK.
- Jab: the DRIVER pelvis is held (driver pelvis - actor 0.7 cm, correction 8.8 cm on the mesh), but the visible capsule pelvis stays 6.4 cm back
  (5.0 at 40 %): the capsule layer puts its pelvis ~6 cm further back than the driver's and the correction is measured on the driver only.
- Release: on the first knockback frame the correction jumps by about one frame of travel (jab 8.2 -> 16.1, jab 40 % 8.2 -> 19.2, strong -0.2 -> 29.6)
  and fades only part of it: jab back to ~8 in 4 frames then slow; jab 40 % sticks at ~12 and strong at ~18 cm for the whole hitstun (capsule
  trails the actor by 18-25 cm in the tumble) and snaps at the hitstun end (strong: 20 cm pop in 1 frame, r1 11.5).
- Montage jump 0.050 -> 0.167 s at the strong's release: the reaction component's dynamic montage (CreateSlotAnimationAsDynamicMontage), held by
  SetPlayRate(0); the engine's montage sub-stepper keeps adding each update's delta at rate 0 and spends it all on the first update after
  SetPlayRate(rate) (same carry as NetMontageSimulator.h FGSTN step CarriedSecondsAfter): 6-7 held frames = +0.117 s. Not fixed.

## 2026-11-30 round 3 on the laptop (5f372b2a)
Build OK with no change, tests 265/265 PASS. Capture Saved/Captures/hitstop-after-r3, table hitstop-frames-r3.txt (pelvis vs Mover's presented
transform and vs the actor). During the hitstop the capsule pelvis stays put: jab 0 % +1.4 cm, jab 40 % 0.0, strong 0.0, shake side only and
centred (the pose's side offset is cancelled too). Strong tilt 63/80 deg on frames 2/3. Strong montage 0.050 -> 0.067 -> 0.083 at the release (no jump).
Release: pelvis minus presented root goes back to the pose's own offset over 5-6 frames with no pop (jab 2.3/4.9/8.3/11.8/14.3/15.2; jab 40 %
0.9/3.5/6.9/10.4/12.9/13.8; strong stays -0.2). The 11-18 cm 'lag' vs the actor after the release is the presentation interpolation
(actor minus presented = 18.4 -> 11 cm in the tumble, equal to the driver mesh's relative X): no offset is left by the hold.
Left, not from the hitstop: at the hitstun end the next reaction starts with a pop (strong +9.5 cm and 80 -> 89 deg in 1 frame; jab: the 15 cm pose
offset comes 22 cm forward in 4 frames as the reaction blends out).
