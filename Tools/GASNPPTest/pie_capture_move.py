# ANIM-JAB-3: a REAL Play capture of a kit's move for the animation review (project rule 10: someone watches the in-game video before the owner).
# Unlike Tools/AnimPipeline/ingame_judge.py (a montage scrubbed in L_PilotCapture, no game running), this starts Play in L_Test_Hub (listen host
# + 2 clients, the hub's own automation), gives the host the kit, presses the kit's attack button through the combat component's scripted
# buttons (resolved by name from the input config, no key is named here) and shoots every rendered frame from fixed review cameras plus the
# player's own camera. While a sequence runs the engine steps exactly 1/60 s per rendered frame (t.OverrideFPS 60), so a slow capture drops no
# frame: one image = one 60 fps frame of what a player sees. The simulation rate is not touched.
#
# Launch (editor with a real renderer; the script path must have no space, so boot through a copy or a one-line exec):
#   UnrealEditor.exe <uproject> /Game/GSTN/Maps/L_Test_Hub -ExecCmds="py <boot.py>" -unattended -nosplash
#   boot.py:  exec(open(r"<project>/Tools/GASNPPTest/pie_capture_move.py").read())
# Environment (all optional): PIE_CAPTURE_KIT (KIT_Test_Overlord), PIE_CAPTURE_OUT (default Saved/AnimJab3/capture_<date>_<time>),
# PIE_CAPTURE_SEQUENCES (default: all of SEQUENCES, or all of DAIR_SEQUENCES when the kit's name contains DAir), PIE_CAPTURE_NOVFX=1 (no dust)
# Down-air captures (ANIM-DAIR-1): PIE_CAPTURE_KIT=KIT_Test_OverlordDAirV8 (or ...V7, one kit per Play session) and PIE_CAPTURE_OUT=<dir>; the
# sequences with an 'air' entry jump first and press crouch + attack on the way down, see DAIR_SEQUENCES
# Review stage, this Play session only: the other players are parked in Z1, the kit's placeholder cube is hidden and three shadowless
# directional fill lights shine on the pawn (the hub's sun is behind the player start, the character's front would be black).
# Output: <out>/<sequence>/<view>/f<frame>.png, <out>/<sequence>/frames.jsonl (the host's combat state per frame), <out>/capture.log and
# <out>/done.txt ("ok" or the error). Nothing is saved: the level and the kits stay as they are on disk. Then QUIT_EDITOR.
# The grids and the mp4 are made outside the editor by Tools/GASNPPTest/pie_capture_grid.py.
# ASSERT (project rule 10): sequences with an 'expect' entry, or PIE_CAPTURE_ASSERT=<asserts.json>, are checked at the end by
# Tools/AnimPipeline/capture_assert.py; <out>/assert.txt starts with ASSERT: OK or ASSERT: FAIL. A review starts only on OK.
import json
import math
import os
import re
import sys
import time
import traceback

import unreal

_PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
sys.path.insert(0, os.path.join(_PROJ, 'Tools', 'GASNPPTest'))
import gasnpp_test as g   # noqa: E402
import test_hub as h      # noqa: E402

KIT = os.environ.get('PIE_CAPTURE_KIT', 'KIT_Test_Overlord')
OUT = os.environ.get('PIE_CAPTURE_OUT') or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'AnimJab3',
                                                        time.strftime('capture_%Y%m%d_%H%M%S'))
SIZE = int(os.environ.get('PIE_CAPTURE_SIZE', 480))   # review captures (coordinator 2026-11-21): 960 for the cloud appeal review
# Review cameras around the pawn: (name, azimuth in degrees from the pawn's forward, as a yaw: 0 = in front of it, 90 = on its RIGHT, 270 = on
# its left, 45 = front right, 315 = front left). 'game' = the player's camera
VIEWS = [('az0', 0.0), ('az45', 45.0), ('az90', 90.0), ('az180', 180.0), ('az270', 270.0), ('az315', 315.0), ('game', None)]
ELEVATION, DISTANCE, FOV = 10.0, 380.0, 45.0
# Close framing for small things (a 15 cm projectile): PIE_CAPTURE_DIST (cm, default 380) and PIE_CAPTURE_AHEAD (cm the look-at point is moved in front of the pawn, default 0); the camera is scaled, never the projectile
DISTANCE = float(os.environ.get('PIE_CAPTURE_DIST', DISTANCE))
AHEAD = float(os.environ.get('PIE_CAPTURE_AHEAD', 0.0))
FILL_LIGHTS = [(35.0, 5.0), (325.0, 5.0), (95.0, 3.0)]   # (azimuth the light comes from, as in VIEWS; intensity in lux)
PRE = 20         # idle frames shot before the first press (the captures' temporal history settles)
# The button every tap presses, by its name in the input config: PIE_CAPTURE_BUTTON (default Attack; Special for the double-shot kits). It was
# documented but never read until 2026-11-15, so every capture pressed Attack (the CP5 double-shot captures ran the base kit's light attack)
BUTTON = os.environ.get('PIE_CAPTURE_BUTTON', 'Attack')
# taps: rendered frames after PRE on which the button is pressed for one frame. dummy: a dummy this many cm ahead (None = whiff)
SEQUENCES = [
    {'name': 'jab1', 'taps': [0], 'frames': 75, 'dummy': None, 'shoot': True},
    # STANCE-OFFSET: the same jab, long enough to see the upper-body stance come back after the feet step (~frame 106 with the default timing)
    {'name': 'jab1_long', 'taps': [0], 'frames': 140, 'dummy': None, 'shoot': True},
    {'name': 'chain', 'taps': [0, 12], 'frames': 120, 'dummy': None, 'shoot': True},
    {'name': 'chain_buffered', 'taps': [0, 4], 'frames': 120, 'dummy': None, 'shoot': False},
    {'name': 'chain_hit', 'taps': [0, 12], 'frames': 140, 'dummy': 95.0, 'shoot': True},
    # Same as chain / chain_hit under the names of the review notes. jab1_jab2_faf: a third press at the first actionable frame of jab 2
    # (timeline 26; jab 2 starts on the video frame after the press, so 12 + 1 + 26 = tap 38 puts the new jab 1 at timeline 26 of jab 2)
    {'name': 'jab1_jab2', 'taps': [0, 12], 'frames': 120, 'dummy': None, 'shoot': True},
    {'name': 'jab1_jab2_hit', 'taps': [0, 12], 'frames': 140, 'dummy': 95.0, 'shoot': True},
    {'name': 'jab1_jab2_faf', 'taps': [0, 12, 38], 'frames': 130, 'dummy': None, 'shoot': True},
]
# PIE_CAPTURE_SEQUENCES: a comma separated subset of the names above (a recheck of one case does not pay for the other captures)
# Down-air (aerial) sequences. 'air': the pawn jumps on frame PRE (a press of Jump) and, on the way down (z falling) once its height above the
# standing height is at most trigger_h cm, crouch is held and, the next rendered frame, Attack is tapped (command CrouchNeutral, bound while
# Airborne by setup_overlord_dair_kit.py). The press frame is the same for the V8 and the V7 kit (the simulation is deterministic), so frame
# numbers compare; if the height is never reached the press is made at PRE + AIR_GIVE_UP and the log says so. trigger_h is a first guess for the
# jump height of the test character (not measured, the rows hold 'h' per frame to retune it): high = the move finishes in the air, low = the
# character lands in the middle of it. Order matters: the hit case comes last because its dummy stays where it was put.
# Measured on the first run (2026-11-12, capture_v8_r2): the test character's jump peaks 233 cm above the standing height 42 frames after the press
# and lands 37 frames after the peak, so a 43 frame move pressed on the way down always lands before its end (pressed at 136 cm it landed on
# animation frame 12, before the strike). Hence: the whiff is pressed on the way UP ('rise_h': the first rising frame at or above that height) and
# ends in the air; the landing case is pressed at 184 cm falling (lands about frame 20, in the hold); the hit case at 225 cm falling, so the feet are
# at about 150 cm (the dummy's chest and head) on frame 15, with the dummy 62 cm ahead (the hitbox is a 40 cm sphere on the foot, a pawn is about
# 30 cm wide: at 80 cm it did not reach). 'jump_only' never presses: it records where a plain jump lands (the standing height after a landing)
DAIR_SEQUENCES = [
    {'name': 'dair_whiff', 'taps': [], 'frames': 130, 'dummy': None, 'shoot': True, 'air': {'rise_h': 150.0}},
    {'name': 'dair_land', 'taps': [], 'frames': 130, 'dummy': None, 'shoot': True, 'air': {'trigger_h': 184.0}},
    {'name': 'jump_only', 'taps': [], 'frames': 110, 'dummy': None, 'shoot': False, 'air': {}},
    {'name': 'dair_hit', 'taps': [], 'frames': 130, 'dummy': 62.0, 'shoot': True, 'air': {'trigger_h': 225.0}},
    # DAIR-V10 (2026-11-17): with the current jump dair_hit lands on anim ~10, before the strike (with V10's Landing windows the move ends in the
    # heavy landing lag, no hit). dair_hit_rise presses on the way up as the whiff, so the strike happens in the air; dummy PIE_CAPTURE_DAIR_HIT_DIST
    # cm ahead (default 40)
    {'name': 'dair_hit_rise', 'taps': [], 'frames': 130, 'dummy': float(os.environ.get('PIE_CAPTURE_DAIR_HIT_DIST', 40.0)), 'shoot': True,
     'air': {'rise_h': float(os.environ.get('PIE_CAPTURE_DAIR_HIT_RISE', 100.0))}},
    # DAIR-V10 review r1: a landing in the move's first frames (pressed falling just over the floor: light window f1-3) and a late one (pressed
    # rising lower than the whiff: the hang ends near the floor, landing in the last frames: light window f32+)
    {'name': 'dair_land_early', 'taps': [], 'frames': 110, 'dummy': None, 'shoot': True,
     'air': {'trigger_h': float(os.environ.get('PIE_CAPTURE_DAIR_EARLY_H', 30.0))}},
    {'name': 'dair_land_late', 'taps': [], 'frames': 130, 'dummy': None, 'shoot': True,
     'air': {'rise_h': float(os.environ.get('PIE_CAPTURE_DAIR_LATE_RISE', 60.0))}},
    # review r2: try for the late light window from the apex (pressed falling just under the peak, the longest fall the hub's jump gives)
    {'name': 'dair_land_apex', 'taps': [], 'frames': 130, 'dummy': None, 'shoot': True,
     'air': {'trigger_h': float(os.environ.get('PIE_CAPTURE_DAIR_APEX_H', 240.0))}},
    # DEBUG-HUB (owner 2026-11-16, "does the stomp really take the enemies below, or do pushbox and core stop it?"): the dummy almost under the
    # attacker (PIE_CAPTURE_BELOW_DIST cm ahead, default 20), same jump and press; run with gstn.Combat.Debug.Hitboxes/Body on (PIE_CAPTURE_CVARS)
    {'name': 'dair_below', 'taps': [], 'frames': 130, 'dummy': float(os.environ.get('PIE_CAPTURE_BELOW_DIST', 20.0)), 'shoot': True,
     'air': {'trigger_h': 225.0}},
    # PUSHBOX-P3: the same hit on a dummy at a high percent (test-only server write of its DamagePercent, PIE_CAPTURE_DUMMY_PERCENT, default 180: at 150 the launch, ~1700 cm/s up and forward, stayed under the 1800 cm/s tumble threshold and flew ~17 m)
    # so the landing hit tumbles it into a knockdown; then the stick is held forward ('walk': from this many frames after the press, for this many
    # frames) so the attacker walks over the downed body (no pushbox expected while it is down)
    {'name': 'dair_knockdown', 'taps': [], 'frames': 520, 'dummy': 62.0, 'shoot': True, 'air': {'trigger_h': 225.0},
     'dummy_percent': float(os.environ.get('PIE_CAPTURE_DUMMY_PERCENT', 180.0)), 'walk': (50, 400)},
    # NIGHT-KD-1: the same hit, then the attacker walks up to ~3 m from where the dummy lands (~22 m at 180%) and stops, so the side cameras
    # frame the dummy lying on the floor (the 520-frame run ends with the dummy 10 m off camera)
    {'name': 'dair_knockdown_near', 'taps': [], 'frames': 760, 'dummy': 62.0, 'shoot': True, 'air': {'trigger_h': 225.0},
     'dummy_percent': float(os.environ.get('PIE_CAPTURE_DUMMY_PERCENT', 180.0)), 'walk': (50, 480)},
]
# Dropkick (forward air, ANIM-R2): same 'air' mechanism, but the stick is held forward (instead of crouch) and Attack tapped the next frame
# (command Directional while Airborne, setup_overlord_dropkick_kit.py): PIE_CAPTURE_KIT=KIT_Test_OverlordDropkick. The move is 80 frames long
DROPKICK_SEQUENCES = [
    # F4 (owner 2026-11-17, orange Overlord kit): after the forward air (dropkick) lands, the stick is pushed forward: the character must run, not slide
    {'name': 'dropkick_land_walk', 'taps': [], 'frames': 220, 'dummy': None, 'shoot': True, 'air': {'rise_h': 150.0, 'stick': True, 'press_delay': 5},
     'sticks': [(int(os.environ.get('PIE_CAPTURE_LAND_WALK_AT', 130)), (0, 1, 0)), (210, None)]},
    {'name': 'dropkick_whiff', 'taps': [], 'frames': 150, 'dummy': None, 'shoot': True, 'air': {'rise_h': 150.0, 'stick': True, 'press_delay': 5}},
    # PUSHBOX-P2: the same press with a dummy ahead, so the landing and the end meet a body. P3: 120 cm let the kick pass ~230 cm over the dummy
    # (no hit), the kick connects further out: PIE_CAPTURE_DROPKICK_DIST (default 275 cm)
    {'name': 'dropkick_hit', 'taps': [], 'frames': 150, 'dummy': float(os.environ.get('PIE_CAPTURE_DROPKICK_DIST', 275.0)), 'shoot': True, 'air': {'rise_h': 150.0, 'stick': True, 'press_delay': 5}},
    # DROPKICK-BOUNCE-1: a LOW jump case for the user's landing hop: pressed on the way down at PIE_CAPTURE_DROPKICK_LOW_H cm (default 90), so
    # the kick lands from a short fall; the hit variant puts the dummy PIE_CAPTURE_DROPKICK_LOW_DIST cm ahead (default 150)
    {'name': 'dropkick_low_whiff', 'taps': [], 'frames': 150, 'dummy': None, 'shoot': True,
     'air': {'trigger_h': float(os.environ.get('PIE_CAPTURE_DROPKICK_LOW_H', 90.0)), 'stick': True}},
    {'name': 'dropkick_low_hit', 'taps': [], 'frames': 150, 'dummy': float(os.environ.get('PIE_CAPTURE_DROPKICK_LOW_DIST', 150.0)), 'shoot': True,
     'air': {'trigger_h': float(os.environ.get('PIE_CAPTURE_DROPKICK_LOW_H', 90.0)), 'stick': True}},
    # dropkick-k5: the SWEETSPOT case, the strike pose (startup f15) meets the dummy's chest: pressed falling at PIE_CAPTURE_DROPKICK_SWEET_H
    # (default 380 cm: the move drops ~300 cm in its 15 startup frames, measured r4e v122-v137) with PIE_CAPTURE_AIR_GIVE_UP=200, frames 300
    {'name': 'dropkick_sweet_hit', 'taps': [], 'frames': 300, 'dummy': float(os.environ.get('PIE_CAPTURE_DROPKICK_LOW_DIST', 150.0)), 'shoot': True,
     'air': {'trigger_h': float(os.environ.get('PIE_CAPTURE_DROPKICK_SWEET_H', 380.0)), 'stick': True}},
    {'name': 'dropkick_sweet_whiff', 'taps': [], 'frames': 300, 'dummy': None, 'shoot': True,
     'air': {'trigger_h': float(os.environ.get('PIE_CAPTURE_DROPKICK_SWEET_H', 380.0)), 'stick': True}},
]
# CP3 double-shot examples (PIE_CAPTURE_KIT=KIT_Example_DoubleShotA / B, PIE_CAPTURE_BUTTON=Special): one press, two presses 8 frames apart (a double
# press), two presses 40 frames apart (two single shots)
DOUBLE_SHOT_SEQUENCES = [
    {'name': 'shot_single', 'taps': [0], 'frames': 90, 'dummy': None, 'shoot': True},
    {'name': 'shot_double', 'taps': [0, 8], 'frames': 90, 'dummy': None, 'shoot': True},
    {'name': 'shot_slow', 'taps': [0, 40], 'frames': 110, 'dummy': None, 'shoot': True},
]
# CP4 hit cue + hitstop shake (PIE_CAPTURE_KIT=KIT_Example, PIE_CAPTURE_BUTTON=Attack): one light attack on a dummy 95 cm ahead
CUE_SEQUENCES = [{'name': 'cue_hit', 'taps': [0], 'frames': 90, 'dummy': 95.0, 'shoot': True}]
# PUSHBOX-P4 (rigid core): walk_into holds the stick forward from PRE into a standing dummy 200 cm ahead (P3 walked straight through it);
# head_landing jumps at PRE with the stick forward for the first 'walk' frames toward a dummy PIE_CAPTURE_HEAD_DIST cm ahead (lands on or by its head)
PUSHBOX_SEQUENCES = [
    {'name': 'walk_into', 'taps': [], 'frames': 220, 'dummy': 200.0, 'shoot': True, 'walk': (0, 200)},
    {'name': 'head_landing', 'taps': [], 'frames': 160, 'dummy': float(os.environ.get('PIE_CAPTURE_HEAD_DIST', 150.0)), 'shoot': True, 'air': {},
     'walk': (0, int(os.environ.get('PIE_CAPTURE_HEAD_STICK', 40)))},
]
# PUSHBOX-P5 (minion core + pushbox): 'minions': (count, bench scenario) spawned by gstn.Minion.Bench.Spawn in a 600 cm ring around the host at
# the start of the sequence (cleared first). minion_chase: the fighter stands while they run at it (fighter vs minion cores, minions vs each
# other); minion_walk: the same crowd, then the stick is held forward into it. Rows carry the host world's puppet positions ('minions')
MINION_SEQUENCES = [
    {'name': 'minion_chase', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'minions': (8, 'Chase')},
    {'name': 'minion_walk', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'minions': (8, 'Chase'), 'walk': (90, 160)},
]
# PUSHBOX-P5, owner PIE bug 2026-11-16 (run with PIE_CAPTURE_BUTTON=Strong): strong_walk hits a dummy 95 cm ahead with the strong attack, then
# walks at it (the owner stopped ~2 m short for seconds); inside_escape puts the dummy 10 cm ahead (bodies overlapping) and walks away
# ('walk_dir': the stick, default forward). Log the constraint with gstn.Pushbox.Log 1 (PIE_CAPTURE_PUSHLOG=1)
# fthrow-overlord-1 (2026-11-23): grab throws. 'presses' = [(frame after PRE, button name in the input config, stick or None)]: the stick (camera
# relative, as 'sticks') is held on that frame only and the button tapped, so Attack + stick forward = the F. throw of the Notation mode.
# The dummy is grabbed with Interact on frame 0 (it must stand inside the grab reach: PIE_CAPTURE_GRAB_DIST, default 80 cm) and thrown on 45.
GRAB_SEQUENCES = [
    # fthrow-capture-fix (2026-11-24): the grab setup of the network link tests. The v1r2 run grabbed nothing (KIT_Test_Overlord has no link
    # slots): run with PIE_CAPTURE_KIT=KIT_Test_Link and PIE_CAPTURE_PRE_PY=fthrow_capture_pre.py (link steps, the kit's forward throw), and the
    # dummy gets the same kit as the link tests' pawns ('dummy_kit', PIE_CAPTURE_DUMMY_KIT, '' = keep its own). 'link_probe' logs the grab
    # probe 2 frames before the Interact tap and the host's Body link 15 frames after it (formed = role 1, phase 2), so a run that grabs
    # nothing says why in capture.log before anyone reads the assert
    {'name': 'fthrow_hit', 'taps': [], 'frames': 140, 'dummy': float(os.environ.get('PIE_CAPTURE_GRAB_DIST', 80.0)), 'shoot': True,
     'presses': [(0, 'Interact', None), (int(os.environ.get('PIE_CAPTURE_THROW_AT', 45)), 'Attack', (0, 1, 0))],
     'dummy_kit': os.environ.get('PIE_CAPTURE_DUMMY_KIT', 'KIT_Test_Link'), 'link_probe': (-2, 15)},
]
BUG_SEQUENCES = [
    {'name': 'strong_walk', 'taps': [0], 'frames': 300, 'dummy': 95.0, 'shoot': True, 'walk': (40, 240)},
    {'name': 'inside_escape', 'taps': [], 'frames': 160, 'dummy': 10.0, 'shoot': True, 'walk': (20, 120), 'walk_dir': (0, -1, 0)},
    # marker-smooth-1 (2026-11-24, greybox capsule in hit and launch): one ground attack (PIE_CAPTURE_BUTTON, Strong for a launch) on a dummy
    # 95 cm ahead at PIE_CAPTURE_DUMMY_PERCENT (default 150): hitstop, hitstun, the launch and its landing, no walking after
    {'name': 'hit_launch', 'taps': [0], 'frames': 240, 'dummy': 95.0, 'shoot': True,
     'dummy_percent': float(os.environ.get('PIE_CAPTURE_DUMMY_PERCENT', 150.0))},
]
AIR_GIVE_UP, AIR_CROUCH_RELEASE = 100, 4   # frames after the jump press / after the attack press
# dropkick-k5 (2026-11-21): the playtest kits jump ~9 m (apex ~86 frames after the press), so trigger_h was never reached inside 100
# frames and every dropkick_low_* capture pressed at the give-up, 785 cm up: a 35-frame fall that never touched the dummy. Override it here.
AIR_GIVE_UP = int(os.environ.get('PIE_CAPTURE_AIR_GIVE_UP', AIR_GIVE_UP))
# Movement QA clips (qa-movement-1117): no attack. 'sticks' = [(frame from PRE, IA_Move value or None = release)], camera relative ((0, 1) = away
# from the game camera); 'jump' = (frame, frames held) through the combat Jump button; 'crouch_tap' = frame of a Crouch tap (fast fall);
# 'follow' = the review cameras move with the pawn at the start yaw. Select with PIE_CAPTURE_SEQUENCES (the names below), and
# PIE_CAPTURE_VIEWS=az90,az0,game keeps fewer views (one grid per view, project rule 4)
GB_DK_AIR = {'trigger_h': float(os.environ.get('PIE_CAPTURE_GB_DK_H', 400.0)), 'stick': True}
MOVE_SEQUENCES = [
    # Slopes (owner 2026-11-19): with PIE_CAPTURE_PARK=Z7:1 (foot of the 15 deg hill) or Z7_top:1 (its plateau). The pawn spawns facing +X;
    # the hills rise toward -X, so (0, -1) runs uphill from the foot and (0, 1) runs downhill from the plateau
    {'name': 'mv_slope_up_stop', 'taps': [], 'frames': 240, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, -1, 0)), (120, None)]},
    {'name': 'mv_slope_up_skid', 'taps': [], 'frames': 240, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, -1, 0)), (100, (0, 1, 0)), (140, None)]},
    {'name': 'mv_slope_down_stop', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (75, None)]},
    {'name': 'mv_slope_down_skid', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (55, (0, -1, 0)), (95, None)]},
    {'name': 'mv_slope_idle', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': []},
    # Run stop at the BASE run stage (owner 2026-11-18, Ganondorf-style stop): stick let go at stage 1, 100 frames to see brake + settle into idle
    {'name': 'mv_run_stop_base', 'taps': [], 'frames': 135, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (35, None)]},
    # run stop idle (locomotion-finish-4): 150+ frames of rest after the clip, to see which idle the game settles in (combat.anim)
    {'name': 'mv_run_stop_rest', 'taps': [], 'frames': 420, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (160, None)]},
    {'name': 'mv_run_stop', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (160, None)]},
    # run start (idle -> run forward): 1 s idle, full stick forward, held 3 s (60 fps frames); stock check: PIE_CAPTURE_CVARS="gstn.Loco.Base 1"
    {'name': 'mv_run_start', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0, 1, 0))]},
    # run start v3 (runstart-v3-1), same frames as mv_run_start; gate set BEFORE the capture: stick on v80, sim sees it v82, the clip
    # (1.5 s) hands over to the run loop at clip time 1.4 s (~v167); the loop then owns the pose (Run Start Exit Run, 0.75 s), no SS_180
    {'name': 'mv_run_start_v3', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0, 1, 0))],
     # runstart-v3-review-1 (set BEFORE the recapture): window from the end of the idle->v3 blend (input f83 + 0.05 s), the GASP lean
     # BS are additive layers on a cached pose (logged base weight = max(1-a, a) while they ramp in), so they do not compete
     'expect': [{'clip': 'AS_GSTN_RunStart_v3', 'window': [86, 167], 'min_weight': 0.8, 'coverage': 0.9, 'additive': ['BS_Relaxed_*Lean*']},
                {'clip': 'M_Neutral_Run_Loop_F', 'window': [172, 210], 'min_weight': 0.8, 'coverage': 0.9, 'additive': ['BS_Relaxed_*Lean*']}]},
    # run start v3 on the CLEAN GASP base (runstart-v3-review-1, PIE_CAPTURE_CVARS="gstn.Loco.Base 1"): v3 as pose-matched sibling rows of
    # M_Relaxed_Run_Start_F_L/Rfoot in CHT_GSTN_StockMover_PoseMatch (stops_rows_ue.py). Gate set BEFORE the capture: stock reselects
    # walk start -> run start around f90 and reaches the start clip ~f97, so v3 must own f95-160 (clip 1.5 s, stock exits near its end)
    {'name': 'mv_run_start_v3s', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0, 1, 0))],
     'expect': [{'clip': 'AS_GSTN_RunStart_v3', 'window': [95, 160], 'min_weight': 0.8, 'coverage': 0.9, 'additive': ['BS_Relaxed_*Lean*']}]},
    # run start v4 pose round 1 on the clean base (runstart-v3-pose-1): AS_GSTN_RunStart_v4r1 = 1.5 s authored + 0.75 s loop tail, Block
    # Transition notify from 0.05 s (entry only at the start). Gate set BEFORE the capture: the row is reached ~f90-97 (v3s attempt), the
    # authored 1.5 s = 90 frames at 1/60 s per frame, so v4r1 must own f100-180; the stock exit ("almost complete") falls in the tail
    {'name': 'mv_run_start_v4s', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0, 1, 0))],
     'expect': [{'clip': 'AS_GSTN_RunStart_v4r1', 'window': [100, 180], 'min_weight': 0.8, 'coverage': 0.9, 'additive': ['BS_Relaxed_*Lean*']}]},
    # pose round 2 (v4r2: slower torso release clip f39-59, Fable r2): same gate as v4s, set before the capture
    {'name': 'mv_run_start_v4s2', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0, 1, 0))],
     'expect': [{'clip': 'AS_GSTN_RunStart_v4r2', 'window': [100, 180], 'min_weight': 0.8, 'coverage': 0.9, 'additive': ['BS_Relaxed_*Lean*']}]},
    # pose round 3 (v4r3: arms clear of the body, faster first steps; runstart-v3-pose-2): same clip length and rows, same gate, set before
    # the capture
    {'name': 'mv_run_start_v4s3', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0, 1, 0))],
     'expect': [{'clip': 'AS_GSTN_RunStart_v4r3', 'window': [100, 180], 'min_weight': 0.8, 'coverage': 0.9, 'additive': ['BS_Relaxed_*Lean*']}]},
    # extra pose round 4 (v4r4: elbows back to v4r2 height, hands unchanged; runstart-v4r4-elbows): same rows and gate
    {'name': 'mv_run_start_v4s4', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0, 1, 0))],
     'expect': [{'clip': 'AS_GSTN_RunStart_v4r4', 'window': [100, 180], 'min_weight': 0.8, 'coverage': 0.9, 'additive': ['BS_Relaxed_*Lean*']}]},
    # runstart-v5-desktop: v4r5 = v4r4 without its planted first step (f0-9 cut, 59 f) + the DA acceleration ramp (stamp off); the
    # clip is 0.33 s shorter, so the gate stops at f170
    {'name': 'mv_run_start_v5', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0, 1, 0))],
     # runstart-v8-desktop: expect moved to the current clip v4r8 (Luigi rev-up, 38 f, exit_at 0.367 s): reached ~f93, may hand off
     # to the loop from ~f115, so the gate is f97-115 (was v4r5 f95-170, stale since v4r6)
     'expect': [{'clip': 'AS_GSTN_RunStart_v4r8', 'window': [97, 115], 'min_weight': 0.8, 'coverage': 0.9, 'additive': ['BS_Relaxed_*Lean*']}]},
    # runstart-turnaround-desktop: start from idle with the stick reversed (a hair to one side so GASP's FutureFacingDelta picks the
    # 180 L or R reface start, Run F Loco Transitions); same timing as mv_run_start_v5. The gate comes from -Assert (capture script).
    {'name': 'mv_turn_180a', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (-0.2, -1, 0))]},
    {'name': 'mv_turn_180b', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (0.2, -1, 0))]},
    {'name': 'mv_turn_090a', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (-1, 0, 0))]},
    {'name': 'mv_turn_090b', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(60, (1, 0, 0))]},
    # skid-fix-1 gate: the owner's skid clip at >= 0.8 from the reverse input to the skid end. Rows count the PRE idle frames: stick f95 ->
    # row f115, sim turns from f117; clip 0.83 s -> skid end ~f167. (First set as [97, 140] without the PRE offset: wrong frames, corrected)
    {'name': 'mv_skid', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (0, -1, 0)), (170, None)],
     'expect': [{'clip': 'SS_180_Turn*', 'window': [117, 160], 'min_weight': 0.8, 'coverage': 0.9}]},
    # Skid at the BASE run stage (MinStage 0, 11-18): reverse before FramesToNextStage (40 sim f) so the run is still stage 1 (470 > MinSpeed 350)
    # skid-finish-4: released early (30 frames after the reverse, inside Skid Exit Run) and held long (1.5 s)
    # dash-ganon: L3 boost from idle with the stick pushed on the same frame (Smash dash); 'boost' = frame of a RunBoost tap
    # the boost goes 3 frames after the stick: the injected stick reaches the sim one frame after a press (dash cap1/cap2 history
    # "+J" one frame before "8"), and a boost seen with the stick at rest is dropped by the stick-release branch of the run stages
    {'name': 'mv_dash', 'taps': [], 'frames': 120, 'dummy': None, 'shoot': True, 'follow': True, 'boost': 23, 'sticks': [(20, (0, 1, 0)), (80, None)]},
    # dash per stage (owner 2026-11-28, BoostMode PerStage): a late press. mv_dash_walk = slow walk (stick 0.3) for 1.5 s, then L3;
    # mv_dash_sprint = full stick until the top stage (stage 3), then L3 (the stage is kept, the momentum burst goes over its cruise).
    # 'boost' may be a list of frames; 'boost_stage' = (0-based run stage, delay): one press that many frames after the host first
    # reaches that stage. The rows carry combat.run.dash / dashTop and 'vel' (the host pawn's velocity). A 0.3 tilt is under the run
    # stages' StickDeadzone (counted as released: no dash), hence 0.45 and 0.6
    {'name': 'mv_dash_walk', 'taps': [], 'frames': 210, 'dummy': None, 'shoot': True, 'follow': True, 'boost': 113,
     'sticks': [(20, (0, 0.3, 0)), (180, None)]},
    {'name': 'mv_dash_walk45', 'taps': [], 'frames': 210, 'dummy': None, 'shoot': True, 'follow': True, 'boost': 113,
     'sticks': [(20, (0, 0.45, 0)), (180, None)]},
    {'name': 'mv_dash_walk60', 'taps': [], 'frames': 210, 'dummy': None, 'shoot': True, 'follow': True, 'boost': 113,
     'sticks': [(20, (0, 0.6, 0)), (180, None)]},
    # 1A overshoot check: the burst's top speed is divided by the stick tilt, so the stick pushed full 2 frames into the burst must not
    # carry the divided top speed (the speed stays near the cruise)
    {'name': 'mv_dash_walk_push', 'taps': [], 'frames': 210, 'dummy': None, 'shoot': True, 'follow': True, 'boost': 113,
     'sticks': [(20, (0, 0.3, 0)), (115, (0, 1, 0)), (180, None)]},
    {'name': 'mv_dash_sprint', 'taps': [], 'frames': 300, 'dummy': None, 'shoot': True, 'follow': True, 'boost': 223,
     'sticks': [(20, (0, 1, 0)), (270, None)]},
    {'name': 'mv_dash_top', 'taps': [], 'frames': 900, 'dummy': None, 'shoot': True, 'follow': True, 'boost_stage': (2, 30),
     'sticks': [(20, (0, 1, 0)), (860, None)]},
    {'name': 'mv_dash_base','taps': [], 'frames': 120, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(20, (0, 1, 0)), (80, None)]},
    {'name': 'mv_skid_release', 'taps': [], 'frames': 190, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (0, -1, 0)), (125, None)]},
    {'name': 'mv_skid_hold', 'taps': [], 'frames': 280, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (0, -1, 0)), (245, None)]},
    # skid-walkturn-3: run pivot through the stock chooser (gstn.Loco.Base 1, gstn.Skid.Sim 0). Stick reverse f95 -> row f115 (PRE 20); the
    # pivot row enters on f117 and blends in over 0.3 s (QuadraticInOut): >= 0.8 weight f130-f136 (cap_var1, frames.jsonl), then the state
    # machine re-picks a reface start (0.3 s of the clip seen).
    {'name': 'mv_pivot', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (0, -1, 0)), (180, None)],
     'expect': [{'clip': 'AS_GSTN_RunPivot_WalkTurn180*', 'window': [130, 134], 'min_weight': 0.8, 'coverage': 0.9}]},
    # wc8ksn: Overlord run pivot (stock Turn_R_180 retimed to a 0.3 s core + baked mirror), PivotSet rows on. The reversal is ~0.3 s
    # since skid-reversal-1, so the clip is expected right after the row enters (blend 0.1 s). A slight sideways stick picks the side
    # (FutureFacingDelta sign); window = the retimed core seen in cap_ovl1 (row in f118, full weight f124).
    {'name': 'mv_pivot_ovl', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (0, -1, 0)), (180, None)],
     'expect': [{'clip': 'AS_GSTN_RunPivot_Overlord_L', 'window': [122, 130], 'min_weight': 0.8, 'coverage': 0.9}]},
    {'name': 'mv_pivot_ovl_l', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (-0.25, -1, 0)), (180, None)],
     'expect': [{'clip': 'AS_GSTN_RunPivot_Overlord_L', 'window': [122, 130], 'min_weight': 0.8, 'coverage': 0.9}]},
    {'name': 'mv_pivot_ovl_r', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (0.25, -1, 0)), (180, None)],
     'expect': [{'clip': 'AS_GSTN_RunPivot_Overlord_R', 'window': [122, 130], 'min_weight': 0.8, 'coverage': 0.9}]},
    {'name': 'mv_pivot_base_r', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (0.25, -1, 0)), (180, None)],
     'expect': [{'clip': 'M_Relaxed_Run_Turn_*180*', 'window': [130, 134], 'min_weight': 0.8, 'coverage': 0.9}]},
    {'name': 'mv_pivot_base', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (95, (0, -1, 0)), (180, None)],
     'expect': [{'clip': 'M_Relaxed_Run_Turn_*180*', 'window': [130, 134], 'min_weight': 0.8, 'coverage': 0.9}]},
    {'name': 'mv_skid_base', 'taps': [], 'frames': 150, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 1, 0)), (30, (0, -1, 0)), (110, None)]},
    {'name': 'mv_walk_low', 'taps': [], 'frames': 140, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(0, (0, 0.2, 0)), (110, None)]},
    {'name': 'mv_jump_full', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (0, 24)},
    {'name': 'mv_jump_tap', 'taps': [], 'frames': 70, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (0, 0)},
    # Phase 3 batch 2 (jump squat + land): settled idle, full jump, then 110 frames of rest to see the land and the return to idle;
    # mv_run_jump: the same jump from a run (land while moving), stick released after the land to see the stop too
    {'name': 'mv_jump_rest', 'taps': [], 'frames': 190, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (20, 24)},
    {'name': 'mv_run_jump', 'taps': [], 'frames': 220, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (70, 24),
     'sticks': [(0, (0, 1, 0)), (150, None)]},
    {'name': 'mv_air_reverse', 'taps': [], 'frames': 130, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (55, 18),
     'sticks': [(0, (0, 1, 0)), (62, (0, -1, 0)), (115, None)]},
    # M1 depth marker clips (rule 10): 'marker' turns gstn.DepthMarker.Enable on; 'proj_volume' spawns a projection box around the start (owner-local sideways)
    {'name': 'dm_circle_jump', 'taps': [], 'frames': 300, 'dummy': None, 'shoot': True, 'follow': True, 'marker': True, 'jump': (105, 20),
     'sticks': [(0, (0, 1, 0)), (25, (0.7, 0.7, 0)), (50, (1, 0, 0)), (75, (0.7, -0.7, 0)), (100, (0, -1, 0)), (125, (-0.7, -0.7, 0)),
                (150, (-1, 0, 0)), (175, (-0.7, 0.7, 0)), (200, (0, 1, 0)), (240, None)]},
    {'name': 'dm_projection', 'taps': [], 'frames': 160, 'dummy': None, 'shoot': True, 'follow': True, 'marker': True, 'proj_volume': True,
     'sticks': [(0, (1, 0, 0)), (60, (-1, 0, 0)), (120, None)]},
    {'name': 'mv_fast_fall', 'taps': [], 'frames': 80, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (0, 24), 'crouch_tap': 36},
    # Fast crouch (crouch-veloce-2): 'crouch_hold' = (frame from PRE, frames held) of the combat Crouch button. Ground in/out, air crouch
    # released mid-air, and landing with crouch still held
    {'name': 'cr_ground', 'taps': [], 'frames': 130, 'dummy': None, 'shoot': True, 'follow': True, 'crouch_hold': (20, 70)},
    {'name': 'cr_air', 'taps': [], 'frames': 100, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (0, 24), 'crouch_hold': (30, 20)},
    {'name': 'cr_land', 'taps': [], 'frames': 150, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (0, 24), 'crouch_hold': (30, 90)},
    # Frantic run start (run-start-frantic-2): full stick from still after 20 idle frames, run 70 frames, release
    {'name': 'rs_start', 'taps': [], 'frames': 130, 'dummy': None, 'shoot': True, 'follow': True, 'sticks': [(20, (0, 1, 0)), (90, None)]},
    # Land v2 (land-v2-1): jump from idle with 4.5 s of rest after the land (recovery to idle measured from the log), and the same jump
    # with the stick pushed forward ~5 frames before the land and held (recovery to locomotion). Use with PIE_CAPTURE_NOVFX=1
    {'name': 'ld_jump_idle', 'taps': [], 'frames': 380, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (20, 24)},
    {'name': 'ld_jump_fwd', 'taps': [], 'frames': 190, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (20, 24),
     'sticks': [(80, (0, 1, 0))]},
    # greybox-capsula (2026-11-24): one pass over the movement on the capsule (gstn.Greybox 1, gstn.Loco.Base 2, gstn.Debug.SpeedGraph 1):
    # run start from rest, run, stop, second start, skid (stick reversed), stop, jump, crouch, then a jab (Attack tap). The speed graph is
    # canvas: only the viewport shots of PIE_CAPTURE_HIRES show it (the scene captures do not)
    {'name': 'gb_loco', 'taps': [470], 'frames': 540, 'dummy': None, 'shoot': True, 'follow': True,
     'sticks': [(20, (0, 1, 0)), (140, None), (200, (0, 1, 0)), (290, (0, -1, 0)), (330, None)],
     'jump': (370, 24), 'crouch_hold': (430, 25)},
    # dodge dive + roll (owner 2026-11-25, thread dodge-dive-roll): on the capsule. 'presses' frames are from PRE. Run then dodge button; dodge from
    # still; run then crouch held + jump (the crouch-jump dodge, UGSTN_CombatSettings::DodgeInput Both); run, dodge, jump on the belly (roll-out)
    {'name': 'gb_dodge_run', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True,
     'sticks': [(20, (0, 1, 0)), (200, None)], 'presses': [(110, 'Dodge', None)]},
    {'name': 'gb_dodge_still', 'taps': [], 'frames': 160, 'dummy': None, 'shoot': True, 'follow': True, 'presses': [(20, 'Dodge', None)]},
    {'name': 'gb_dodge_crouchjump', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True,
     'sticks': [(20, (0, 1, 0)), (200, None)], 'crouch_hold': (108, 12), 'presses': [(110, 'Jump', None)]},
    {'name': 'gb_dodge_rollout', 'taps': [], 'frames': 260, 'dummy': None, 'shoot': True, 'follow': True,
     'sticks': [(20, (0, 1, 0)), (200, None)],
     'presses': [(110, 'Dodge', None), (int(os.environ.get('PIE_CAPTURE_ROLLOUT_AT', 150)), 'Jump', None)]},
    # greybox run 4: sideways brakes (run right, let go; run right, reverse to left, let go)
    {'name': 'gb_side', 'taps': [], 'frames': 340, 'dummy': None, 'shoot': True, 'follow': True,
     'sticks': [(20, (1, 0, 0)), (120, None), (180, (1, 0, 0)), (270, (-1, 0, 0)), (300, None)]},
    # greybox run-sway-1: straight run from rest held 5 s (reaches the third run stage, ~850 cm/s), then a wide turn at sprint speed (the
    # stick sweeps from forward to right in 7.5 deg steps over 2 s, held right 1 s), then let go
    {'name': 'gb_sprint', 'taps': [], 'frames': 560, 'dummy': None, 'shoot': True, 'follow': True,
     'sticks': [(20, (0, 1, 0))] + [(320 + 10 * _i, (round(math.sin(math.radians(7.5 * _i)), 4), round(math.cos(math.radians(7.5 * _i)), 4), 0))
                                     for _i in range(1, 13)] + [(500, None)]},
    # greybox run-drive-1: boost dash (L3) on the capsule: stick forward from rest, RunBoost 3 frames later (inside the dash window, see
    # mv_dash for why not on the same frame), run held 2 s, then let go
    {'name': 'gb_dash', 'taps': [], 'frames': 180, 'dummy': None, 'shoot': True, 'follow': True, 'boost': 23,
     'sticks': [(20, (0, 1, 0)), (140, None)]},
    # greybox run 4: wall slide on the flat wall of the test hub's Z5 (face at x -3000, lane y -2000..-1000, 12 m tall; build_test_hub_map
    # z5_traversal), as surface_scenarios.wall_phase: control yaw 0 (forward = into the wall), teleport 3 m off it, launch at it with the stick
    # held into it. gb_wall_down: slide down; gb_wall_side: stick into + right, slides along; gb_wall_brake: fast along the wall, then reverse
    {'name': 'gb_wall_down', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True,
     'cmds': [(0, 'yaw 0'), (0, 'gstn.Wall.Teleport -3300 -1700 120 0'), (30, 'gstn.Wall.Teleport -3300 -1700 700 0'),
              (30, 'gstn.Wall.Launch 300 0 400')], 'sticks': [(30, (0, 1, 0)), (190, None)]},
    {'name': 'gb_wall_side', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True,
     'cmds': [(0, 'yaw 0'), (0, 'gstn.Wall.Teleport -3300 -1900 120 0'), (30, 'gstn.Wall.Teleport -3300 -1900 700 0'),
              (30, 'gstn.Wall.Launch 300 0 400')], 'sticks': [(30, (0, 1, 0)), (75, (0.7, 0.7, 0)), (190, None)]},
    {'name': 'gb_wall_brake', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True,
     'cmds': [(0, 'yaw 0'), (0, 'gstn.Wall.Teleport -3300 -1950 120 0'), (30, 'gstn.Wall.Teleport -3300 -1950 900 0'),
              (30, 'gstn.Wall.Launch 300 0 300'), (80, 'gstn.Wall.Launch 0 900 0 1')],
     'sticks': [(30, (0, 1, 0)), (75, (0.7, 0.7, 0)), (110, (-0.7, 0.7, 0)), (190, None)]},
    # r7_b finding: pressed rising (as dropkick_whiff) on the playtest kit's ~9 m jump, the dropkick stays airborne past its Hold Until
    # Landed MaxAirFrames (125 sim frames) and ends by the air timeout a few frames over the floor, so no landing is ever inside the move (no
    # self knockdown, no hop). GB_DK_AIR presses on the way DOWN at PIE_CAPTURE_GB_DK_H cm (default 400): the move lands well inside its
    # air time. Run with PIE_CAPTURE_AIR_GIVE_UP=200 (the jump's apex is ~86 frames after the press, past the default give-up of 100)
    # capsula-a-terra (2026-11-24): the dropkick's landing to its end on the capsule (KIT_Test_Playtest): landing, the move's hop, lying,
    # get-up. 'after_land' = [(frames after the landing, button name or None, stick or None, frames the stick is held)]: the landing is the
    # first frame after the attack press whose z stops falling within 30 cm of the standing height (logged); the downed roll needs Dodge
    # (Movement.Dodge) + stick, a press before the body is free is carried to its first free frame (GSTN_TumbleLanding AfterClocks).
    # Stick (0, 1) = away from the camera = the dropkick's facing (roll forward); (0, -1) against the facing = roll back
    {'name': 'gb_dk_ground', 'taps': [], 'frames': 300, 'dummy': None, 'shoot': True, 'follow': True,
     'air': GB_DK_AIR},
    {'name': 'gb_dk_roll_fwd', 'taps': [], 'frames': 280, 'dummy': None, 'shoot': True, 'follow': True,
     'air': GB_DK_AIR,
     'after_land': [(int(os.environ.get('PIE_CAPTURE_ROLL_AT', 40)), 'Dodge', (0, 1, 0), 20)]},
    {'name': 'gb_dk_roll_back', 'taps': [], 'frames': 280, 'dummy': None, 'shoot': True, 'follow': True,
     'air': GB_DK_AIR,
     'after_land': [(int(os.environ.get('PIE_CAPTURE_ROLL_AT', 40)), 'Dodge', (0, -1, 0), 20)]},
    # a victim downed by a hard hit: the dropkick on a dummy at a high percent (server write, test only), the host walks after it
    {'name': 'gb_dk_victim', 'taps': [], 'frames': 300, 'dummy': float(os.environ.get('PIE_CAPTURE_DROPKICK_DIST', 275.0)), 'shoot': True,
     'follow': True, 'air': GB_DK_AIR,
     'dummy_percent': float(os.environ.get('PIE_CAPTURE_DUMMY_PERCENT', 180.0))},
    # the same, then the host walks after the dummy (r7_a: it lands ~21 m ahead, 1.4 s after the hit, off the following cameras) and stops
    # short of it, so the side cameras frame the downed victim ('walk' from the attack press: start, frames held; PIE_CAPTURE_VICTIM_WALK)
    {'name': 'gb_dk_victim_near', 'taps': [], 'frames': 560, 'dummy': float(os.environ.get('PIE_CAPTURE_DROPKICK_DIST', 275.0)), 'shoot': True,
     'follow': True, 'air': {'rise_h': 150.0, 'stick': True, 'press_delay': 5},
     'dummy_percent': float(os.environ.get('PIE_CAPTURE_DUMMY_PERCENT', 180.0)),
     'walk': tuple(int(v) for v in os.environ.get('PIE_CAPTURE_VICTIM_WALK', '140,240').split(','))},
]
if os.environ.get('PIE_CAPTURE_VIEWS'):
    VIEWS = [v for v in VIEWS if v[0] in os.environ['PIE_CAPTURE_VIEWS'].split(',')]
# capdet (owner 2026-11-23, deterministic captures): PIE_CAPTURE_VIEWSET=det = four fixed views in ONE Play session, the review set of
# Tools/AnimPipeline/capdet/: behind, side, q34 (3/4 front left), close (feet and legs, tight). VIEW_GEOM = per view (distance, elevation deg,
# aim height offset cm, fov); a view not in it uses the globals. The cameras are placed once from the start yaw (never follow the pawn
# unless the sequence flies), the fill lights are fixed (FILL_LIGHTS): same picture on every run. PIE_CAPTURE_SEED: python's RNG
# (the simulation has none, VFX are off in capdet); logged to the capture log.
VIEW_GEOM = {}
if os.environ.get('PIE_CAPTURE_VIEWSET') == 'det':
    VIEWS = [('behind', 180.0), ('side', 90.0), ('q34', 315.0), ('close', 90.0)]
    VIEW_GEOM = {'behind': (380.0, 10.0, 0.0, 45.0), 'side': (380.0, 10.0, 0.0, 45.0), 'q34': (380.0, 10.0, 0.0, 45.0),
                 'close': (170.0, 8.0, -35.0, 40.0)}
SEED = int(os.environ.get('PIE_CAPTURE_SEED', '1'))
import random  # noqa: E402
random.seed(SEED)
# jump + attack pressed together (owner 2026-11-29, branch claude/project-thread-48pxt1): the press yield must give the jump, then the aerial
# from the buffer 1-2 frames later. 'presses' button names joined by '+' are pressed on the SAME frame. Run with PIE_CAPTURE_HOST_SNAP=1
# (grounded per frame) and KIT_Test_OverlordDropkick (its aerial is attack + stick forward while Airborne). Pictures off: the rows are the check
_FWD = (0, 1, 0)
BUG_SEQUENCES = [
    {'name': 'ja_jump_attack_fwd', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'sticks': [(0, _FWD), (80, None)],
     'presses': [(20, 'Jump+Attack', None)]},
    {'name': 'ja_jump_strong_fwd', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'sticks': [(0, _FWD), (80, None)],
     'presses': [(20, 'Jump+Strong', None)]},
    {'name': 'ja_jump_attack', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'presses': [(20, 'Jump+Attack', None)]},
    {'name': 'ja_jump_strong', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'presses': [(20, 'Jump+Strong', None)]},
    {'name': 'ja_attack_fwd', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'sticks': [(0, _FWD), (80, None)],
     'presses': [(20, 'Attack', None)]},
    {'name': 'ja_attack', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'presses': [(20, 'Attack', None)]},
    {'name': 'ja_jump', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'presses': [(20, 'Jump', None)]},
    {'name': 'ja_strong', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'presses': [(20, 'Strong', None)]},
    # strong pressed alone in the air (10 frames after the jump): is there an airborne strong binding at all
    {'name': 'ja_air_strong', 'taps': [], 'frames': 90, 'dummy': None, 'shoot': False, 'presses': [(20, 'Jump', None), (30, 'Strong', None)]},
] + BUG_SEQUENCES
# Overlord F.S (k7xp3p, KIT_Test_Playtest or KIT_Test_Overlord): Strong + stick forward on the ground tapped, held ~1 s (charge hold on
# Smash frame 13, max 60), and F.S Aerial (jump, Strong + stick forward 12 frames later). Run on the capsule (-PlaytestLook)
FS_SEQUENCES = [
    {'name': 'fs_tap', 'taps': [], 'frames': 120, 'dummy': None, 'shoot': True, 'holds': [(0, 'Strong', _FWD, 3)]},
    {'name': 'fs_hold', 'taps': [], 'frames': 180, 'dummy': None, 'shoot': True, 'holds': [(0, 'Strong', _FWD, 60)]},
    {'name': 'fs_air', 'taps': [], 'frames': 120, 'dummy': None, 'shoot': True, 'follow': True, 'jump': (0, 0),
     'holds': [(12, 'Strong', _FWD, 3)]},
    # release turn: stick forward while charging, pushed to the side (90 / 20 degrees right of forward) on the release frame; fs_turn_charge
    # pushes it to the side 30 frames into the charge (the facing must not move until the release)
    {'name': 'fs_turn90', 'taps': [], 'frames': 180, 'dummy': None, 'shoot': True, 'holds': [(0, 'Strong', None, 60)],
     'sticks': [(0, _FWD), (60, (1, 0, 0)), (75, None)]},
    {'name': 'fs_turn20', 'taps': [], 'frames': 180, 'dummy': None, 'shoot': True, 'holds': [(0, 'Strong', None, 60)],
     'sticks': [(0, _FWD), (60, (0.342, 0.940, 0)), (75, None)]},
    {'name': 'fs_turn_charge', 'taps': [], 'frames': 180, 'dummy': None, 'shoot': True, 'holds': [(0, 'Strong', None, 60)],
     'sticks': [(0, _FWD), (30, (1, 0, 0)), (75, None)]},
    # slow charge turn (owner 2026-11-30): the stick goes to the side 3 frames after the press and stays there through the whole charge
    {'name': 'fs_turn_charge_full', 'taps': [], 'frames': 180, 'dummy': None, 'shoot': True, 'holds': [(0, 'Strong', None, 60)],
     'sticks': [(0, _FWD), (3, (1, 0, 0)), (75, None)]},
]
# Charge coil (2026-12-01, greybox capsule: gstn.Greybox 1, KIT_Test_Playtest): aerials pressed on the rise with Attack HELD 'hold' frames
# (the Charge Hold track stalls the move on its hold frame), the same press tapped, and a held press falling low so the body lands inside the
# charge (floor check). cc_crl_*: the crouched light aerial (air crouch + Attack, crouch let go 4 frames later, Attack kept down).
# Run with PIE_CAPTURE_AIR_GIVE_UP=200 (the playtest jump's apex is past the default give-up)
_CC_RISE = float(os.environ.get('PIE_CAPTURE_CC_RISE', 150.0))
_CC_LAND = float(os.environ.get('PIE_CAPTURE_CC_LAND_H', 400.0))
CC_SEQUENCES = [
    {'name': 'cc_dk_hold', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True,
     'air': {'rise_h': _CC_RISE, 'stick': True, 'press_delay': 5, 'hold': 40}},
    {'name': 'cc_dk_tap', 'taps': [], 'frames': 160, 'dummy': None, 'shoot': True, 'follow': True,
     'air': {'rise_h': _CC_RISE, 'stick': True, 'press_delay': 5}},
    {'name': 'cc_crl_hold', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True,
     'air': {'rise_h': _CC_RISE, 'press_delay': 5, 'hold': 40, 'crouch_lead': 4}},
    {'name': 'cc_crl_tap', 'taps': [], 'frames': 160, 'dummy': None, 'shoot': True, 'follow': True,
     'air': {'rise_h': _CC_RISE, 'press_delay': 5, 'crouch_lead': 4}},
    {'name': 'cc_dk_hold_land', 'taps': [], 'frames': 200, 'dummy': None, 'shoot': True, 'follow': True,
     'air': {'trigger_h': _CC_LAND, 'stick': True, 'hold': 60}},
]
BUG_SEQUENCES = BUG_SEQUENCES + FS_SEQUENCES + CC_SEQUENCES
# crouch jab (owner playtest 2026-11-30, branch claude/project-thread-4la8p0): crouch held on the ground and Attack tapped (the crouch attack
# falls back to the jab), slow spam (each jab ends, the body crouches between) and fast spam; cr_jab_ref = the same jab standing. Rows:
# body.cap_hh, tags (Combat.State.Crouch), hb (hitbox world centre). Run on the capsule (-PlaytestLook), KIT_Test_Playtest
CROUCH_JAB_SEQUENCES = [
    {'name': 'cr_jab_ref', 'taps': [40], 'frames': 110, 'dummy': None, 'shoot': True, 'follow': True},
    {'name': 'cr_jab_spam', 'taps': [40, 80, 120, 160, 200], 'frames': 270, 'dummy': None, 'shoot': True, 'follow': True,
     'crouch_hold': (5, 240)},
    {'name': 'cr_jab_spam_fast', 'taps': [40, 46, 52, 58, 64, 70, 76, 82, 88, 94], 'frames': 180, 'dummy': None, 'shoot': True, 'follow': True,
     'crouch_hold': (5, 150)},
]
BUG_SEQUENCES = BUG_SEQUENCES + CROUCH_JAB_SEQUENCES
if os.environ.get('PIE_CAPTURE_SEQUENCES'):
    SEQUENCES = [s for s in SEQUENCES + MOVE_SEQUENCES + DAIR_SEQUENCES + DROPKICK_SEQUENCES + DOUBLE_SHOT_SEQUENCES + CUE_SEQUENCES + PUSHBOX_SEQUENCES + MINION_SEQUENCES + BUG_SEQUENCES + GRAB_SEQUENCES if s['name'] in os.environ['PIE_CAPTURE_SEQUENCES'].split(',')]
elif 'DoubleShot' in KIT:
    SEQUENCES = DOUBLE_SHOT_SEQUENCES
elif 'Dropkick' in KIT:
    SEQUENCES = DROPKICK_SEQUENCES
elif 'DAir' in KIT:
    SEQUENCES = DAIR_SEQUENCES
# PIE_CAPTURE_FRAMES=<n> (dropkick-tb-4): every selected sequence runs n frames after the press setup, e.g. to see a landing clip to its end
# (the dropkick sequences stop 12 frames into the tech bounce)
if os.environ.get('PIE_CAPTURE_FRAMES'):
    SEQUENCES = [dict(s, frames=int(os.environ['PIE_CAPTURE_FRAMES'])) for s in SEQUENCES]
# capture-speed (2026-11-21, owner "tutte le varianti in una sessione"): PIE_CAPTURE_RUNS=<runs.json> = several variants in ONE Play session
# (editor boot + Play start + quit paid once, ~100 s of the ~139 s of a capture). runs.json: [{"name": "v25_h1", "cvars": "a 1;b 2",
# "sequences": ["mv_run_start_v5"], "assert": {sequence: [expect, ...]}}, ...]. Each run writes to <out>/<name>/ as a one-run capture did
# (frames, frames.jsonl, assert.txt); before each run its cvars are set (give every cvar a run changes in EVERY run: nothing is undone) and
# the host goes back to its spawn spot (server_reset_to_spawn), so every run starts from the same place and yaw. <out>/assert.txt = OK only
# if every run is OK. PIE_CAPTURE_SEQUENCES is ignored. A run may carry "kit": the host gets that kit before the run (default: the
# session's PIE_CAPTURE_KIT), so a combat move's base and variant kits are captured in ONE session (skill-gaps 2026-11-23).
RUNS = json.load(open(os.environ['PIE_CAPTURE_RUNS'], encoding='utf-8')) if os.environ.get('PIE_CAPTURE_RUNS') else None
if RUNS:
    _ALL = {s['name']: s for s in SEQUENCES + MOVE_SEQUENCES + DAIR_SEQUENCES + DROPKICK_SEQUENCES + DOUBLE_SHOT_SEQUENCES + CUE_SEQUENCES
            + PUSHBOX_SEQUENCES + MINION_SEQUENCES + BUG_SEQUENCES + GRAB_SEQUENCES}
    SEQUENCES = []
    for _r in RUNS:
        for _n in _r['sequences']:
            SEQUENCES.append(dict(_ALL[_n], run=_r['name'], run_cvars=_r.get('cvars', ''), run_kit=_r.get('kit'), run_out=os.path.join(OUT, _r['name']),
                                  run_first=_n == _r['sequences'][0]))
    # skill-k8 (owner 2026-11-23, K8 round 1): EVERY whiff (no dummy) of every run is captured before ANY hit, else the dummy placed by a
    # hit run is still in front of the next run's whiff (K8 r1: seen under K8 in the whiff views). Stable sort, so each run keeps its own
    # order; a run met again after the switch re-runs its setup (kit, cvars, spawn reset), so every block starts from a reset scene.
    # PIE_CAPTURE_KEEP_ORDER=1 keeps the runs.json order.
    if os.environ.get('PIE_CAPTURE_KEEP_ORDER') != '1':
        SEQUENCES.sort(key=lambda s: s.get('dummy') is not None)
        for _i, _s in enumerate(SEQUENCES):
            _s['run_first'] = _i == 0 or SEQUENCES[_i - 1]['run'] != _s['run']
SHOOT = [int(v) for v in os.environ['PIE_CAPTURE_SHOOT'].split(',')] if os.environ.get('PIE_CAPTURE_SHOOT') else None
TIMEOUT = 900.0 if not RUNS else 900.0 + 60.0 * len(SEQUENCES)
# PIE_CAPTURE_COLLISION=1: draw collision (the pawn's movement capsule) in every view and the game viewport (DROPKICK-CAPSULE, 2026-11-15)
COLLISION = os.environ.get('PIE_CAPTURE_COLLISION', '') == '1'
# FAST CAPTURE (owner 2026-11-24, 2A; plugin GSTNCapture): PIE_FASTCAP=1 shoots through UGSTN_FastCapture instead of _shoot(): all views
# queued in one pass, GPU readback asynchronous, PNGs written on worker tasks (same <seq>/<view>/f<NNN>.png files, so asserts, grids and
# review packs are unchanged). The simulation still steps 1/60 s per rendered frame. On top of it:
#  - window: frames reach the disk only from PIE_FASTCAP_WINDOW's first value before the press to its second value after it (default
#    '20,90'), plus the frames the attacker spent in hitstop since the press (hit runs show the whole freeze and the snap after it). Before
#    the press the frames wait in a ring (an aerial's press frame is known only when it happens); a sequence without a press keeps all;
#  - simple light on the review views (az*): no shadows, Lumen, AO, motion blur; the shadowless fill lights still shade the body (NOT
#    unlit: elbows and arms keep their depth). PIE_FASTCAP_FULL_LIGHT=1 keeps the full light everywhere; the game view always has it;
#  - early end: the sequence stops once the window is shot and every assert window of the sequence is in frames.jsonl
#    (PIE_FASTCAP_EARLY_END=0 runs the sequence's full length);
#  - no frame limit: t.MaxFPS 0 and the editor's background CPU throttle off, so a window on the second monitor runs at full speed.
# An editor built without the plugin falls back to _shoot() and says so in capture.log ("FASTCAP: unavailable").
FAST = os.environ.get('PIE_FASTCAP', '') == '1'
# Determinism (C5 2026-11-24): the host spawns at whichever PlayerStart PIE gives it (y 150 / -450 / 450 seen in three captures of the
# same run) and only a run's FIRST sequence was reset, so the hit of a whiff+hit run started where the whiff ended. Two fresh captures
# of one run differed by ~34 cm in the move window. PIE_CAPTURE_HOST_SPOT="x,y" teleports the host to that world point (same facing
# rule as before) and PIE_CAPTURE_RESET_EACH=1 does the run reset (reorient, kit, cvars, teleport) before EVERY sequence.
HOST_SPOT = tuple(float(v) for v in os.environ['PIE_CAPTURE_HOST_SPOT'].split(',')) if os.environ.get('PIE_CAPTURE_HOST_SPOT') else None
RESET_EACH = os.environ.get('PIE_CAPTURE_RESET_EACH', '') == '1'
FRESH_HOLD, FRESH_STOP, FRESH_SETTLE, FRESH_ALIGN = 12, 60, 15, 5   # frames of the fresh-idle step (see 'fresh idle' in _tick)
FAST_PRE, FAST_POST = (int(v) for v in os.environ.get('PIE_FASTCAP_WINDOW', '20,90').split(','))
FAST_EARLY_END = os.environ.get('PIE_FASTCAP_EARLY_END', '1') != '0'
st = {'phase': 'boot', 't': time.time(), 'start': time.time(), 'seq': 0, 'frame': 0, 'cams': [], 'rts': [], 'lights': [], 'handle': None, 'log': None, 'rows': None}


def _log(msg):
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, 'capture.log'), 'a') as f:
        f.write(f'{time.time() - st["start"]:7.1f}s {msg}\n')


def _world():
    return g.worlds()[0]


def _pawn():
    return g._local_pawn(0)[1]


def _console(cmd):
    unreal.SystemLibrary.execute_console_command(_world(), cmd, g._local_pawn(0)[0])


def _ready():
    ws = g.worlds()
    if len(ws) < int(os.environ.get('PIE_CAPTURE_CLIENTS', '2')) + 1 or _pawn() is None:
        return False
    comp = g.local_comp(ws[0])
    return bool(comp and json.loads(comp.get_state_snapshot()).get('inputReady'))


def _make_cameras():
    """Scene captures cannot be spawned in a Play world from Python: the cheat manager's Summon does it (one per call, found on the next tick)"""
    if st['cams']:
        return True
    found = list(unreal.GameplayStatics.get_all_actors_of_class(_world(), unreal.SceneCapture2D))
    if len(found) < len(VIEWS):
        _console('Summon SceneCapture2D')
        return False
    st['cams'] = found[:len(VIEWS)]
    for (vname, _az), cam in zip(VIEWS, st['cams']):
        comp = cam.capture_component2d
        rt = unreal.RenderingLibrary.create_render_target2d(_world(), SIZE, SIZE, unreal.TextureRenderTargetFormat.RTF_RGBA8)
        st['rts'].append(rt)
        for prop, value in (('capture_every_frame', False), ('capture_on_movement', False), ('always_persist_rendering_state', True),
                            ('fov_angle', VIEW_GEOM.get(vname, (0, 0, 0, FOV))[3]), ('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR), ('texture_target', rt)):
            comp.set_editor_property(prop, value)
        if COLLISION:   # the movement capsule drawn in every view (ECB review): the scene captures have their own show flags
            comp.set_editor_property('show_flag_settings', [unreal.EngineShowFlagsSetting(show_flag_name='Collision', enabled=True)])
    if COLLISION:
        _console('show collision')
    return True


def _clear_stage():
    """Review only, nothing saved: the other players leave the piazza (they spawn a step away and hide the move) and the kit's placeholder cube
    on the back is hidden (it covers the trunk and the arms from behind)"""
    parked = [h.park(i, 'Z1') for i in h._players() if i != 0]
    me = _pawn().get_actor_location()
    # F4 (2026-11-17): the clients' worlds often have no possessed pawn yet (h._players() = host only), so their pawns stayed in the piazza
    # (one 48 cm from ours in the dair capture). Park any other player pawn (key P<n>) found on the server within 1000 cm, by its comp
    if not parked:
        spots = h.hub.PARK['Z1']
        for n, (key, comp) in enumerate(sorted(g.comps(g.worlds()[0]).items())):
            owner = comp.get_owner()
            if owner == _pawn() or not str(key).startswith('P') or owner.get_actor_location().distance(me) > 1000:
                continue
            x, y = spots[n % len(spots)]
            spawn = comp.get_spawn_location()
            comp.server_reset_to_spawn(unreal.Vector(x - spawn.x, y - spawn.y, 0.0))
            parked.append((key, (x, y)))
    _console('gstn.Combat.KitPlaceholderLook 0')
    others = [round(c.get_owner().get_actor_location().distance(me)) for c in g.comps(_world()).values() if c.get_owner() != _pawn()]
    return f'parked {parked}, other pawns at {sorted(others)[:4]} cm'


def _park_dummies():
    """skill-k8 (owner 2026-11-23): before a whiff the level's dummies leave the stage (same server reset _clear_stage uses for the other
    players), so no dummy stands in the behind (az180) or side view of a whiff. Returns the log text; a dummy still within 1500 cm of the
    host is logged as DUMMY IN VIEW (the review pack must not be built on that capture)."""
    spots = h.hub.PARK['Z1']
    out = []
    for n, key in enumerate(h.dummies()):
        comp = g.comps(g.worlds()[0])[key]
        x, y = spots[(n + 3) % len(spots)]
        spawn = comp.get_spawn_location()
        comp.server_reset_to_spawn(unreal.Vector(x - spawn.x, y - spawn.y, 0.0))
        out.append(key)
    return f'dummies parked {out}'


def _dummies_in_view(limit=1500.0):
    me = _pawn().get_actor_location()
    return [k for k in h.dummies() if g.comps(g.worlds()[0])[k].get_owner().get_actor_location().distance(me) < limit]


def _make_lights():
    """The hub's only light is a sun behind the player start and it has no sky: the front of the character is black (point lights do not help,
    the mannequin is metallic). Shadowless directional fill lights (summoned like the cameras, aimed with them) make every side readable;
    they exist only in this Play session"""
    if st['lights']:
        return True
    if st.get('lights_before') is None:
        st['lights_before'] = {a.get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(_world(), unreal.DirectionalLight)}
    new = [a for a in unreal.GameplayStatics.get_all_actors_of_class(_world(), unreal.DirectionalLight) if a.get_name() not in st['lights_before']]
    if len(new) < len(FILL_LIGHTS):
        _console('Summon DirectionalLight')
        return False
    st['lights'] = new[:len(FILL_LIGHTS)]
    for (_az, intensity), light in zip(FILL_LIGHTS, st['lights']):
        comp = light.get_component_by_class(unreal.DirectionalLightComponent)
        comp.set_mobility(unreal.ComponentMobility.MOVABLE)
        comp.set_intensity(intensity)
        comp.set_cast_shadows(False)
    return True


# Camera follow (coordinator 2026-11-24: in the K7/K8 slow motion the side and back cameras jumped at v156-v158 and it read as a snap of
# the body). The old follow put the cameras on the ACTOR location every frame; the actor is not smoothed (a landing or correction snap
# moves it in one frame) while the mesh is, so the picture jumped and the body seemed to. PIE_CAPTURE_CAM_FOLLOW=mesh (default with
# PIE_FASTCAP=1) follows the skeletal mesh component's location, i.e. what the picture shows; =actor keeps the old behaviour (an older
# capture compared to a new one must use the same follow: it is in the capture chain). The rows keep every camera ('cams');
# capture_move.camera_jumps warns about a camera step that differs from the previous one by more than CAM_JUMP_CM after the capture.
CAM_FOLLOW = os.environ.get('PIE_CAPTURE_CAM_FOLLOW', 'mesh' if FAST else 'actor')
# capsula-a-terra round 8: a follow camera that rises with the pawn hides a small hop (the floor moves, the body stays still in the
# picture). PIE_CAPTURE_CAM_LOCK_Z=<z> (the standing actor z on the floor, 88 on the test map) holds the follow height at z while the
# pawn is within PIE_CAPTURE_CAM_LOCK_BAND cm above it (default 60): a fall still follows, everything near the floor is seen against it
CAM_LOCK_Z = float(os.environ['PIE_CAPTURE_CAM_LOCK_Z']) if os.environ.get('PIE_CAPTURE_CAM_LOCK_Z') else None
CAM_LOCK_BAND = float(os.environ.get('PIE_CAPTURE_CAM_LOCK_BAND', 60.0))


def _follow_point(pawn, reset=False):
    """The follow centre: the mesh location plus the actor-mesh offset taken when the sequence's cameras were placed, so the framing
    is the actor's (as before) and only the jumps are gone"""
    mesh = pawn.get_component_by_class(unreal.SkeletalMeshComponent) if CAM_FOLLOW == 'mesh' else None
    a = pawn.get_actor_location()
    if not mesh:
        return a
    m = mesh.get_world_location()
    if reset or st.get('cam_mesh_off') is None:
        st['cam_mesh_off'] = (a.x - m.x, a.y - m.y, a.z - m.z)
    o = st['cam_mesh_off']
    return unreal.Vector(m.x + o[0], m.y + o[1], m.z + o[2])


def _place_cameras(follow=False):
    """follow=True (aerial sequences, every frame): the cameras keep the yaw of the sequence start and move with the pawn, which stays in the
    centre of the picture (the jump is 233 cm high, a fixed camera at 380 cm loses it); the height is in the rows ('h'), not in these pictures"""
    pawn = _pawn()
    centre, yaw = pawn.get_actor_location(), pawn.get_actor_rotation().yaw
    if follow:
        yaw = st.get('cam_yaw', yaw)
        centre = _follow_point(pawn)
        if CAM_LOCK_Z is not None and centre.z < CAM_LOCK_Z + CAM_LOCK_BAND:
            centre = unreal.Vector(centre.x, centre.y, CAM_LOCK_Z)
    else:
        st['cam_yaw'] = yaw
        _follow_point(pawn, reset=True)
    if AHEAD:
        centre = unreal.Vector(centre.x + AHEAD * math.cos(math.radians(yaw)), centre.y + AHEAD * math.sin(math.radians(yaw)), centre.z)
    for (az, _intensity), light in zip(FILL_LIGHTS, st['lights']):
        light.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=-25.0, yaw=yaw + az + 180.0), False)   # shines from azimuth az toward the pawn
    for (name, az), cam in zip(VIEWS, st['cams']):
        if az is None:
            continue
        dist, elev, dz, _fov = VIEW_GEOM.get(name, (DISTANCE, ELEVATION, 0.0, FOV))
        a, e = math.radians(yaw + az), math.radians(elev)
        aim = unreal.Vector(centre.x, centre.y, centre.z + dz)
        pos = unreal.Vector(aim.x + dist * math.cos(e) * math.cos(a), aim.y + dist * math.cos(e) * math.sin(a), aim.z + dist * math.sin(e))
        cam.set_actor_location_and_rotation(pos, unreal.MathLibrary.find_look_at_rotation(pos, aim), False, False)
    return (round(centre.x), round(centre.y), round(centre.z)), round(yaw)


def _game_camera():
    """FAST path: the 'game' view takes the player's camera, and every view's camera is logged for the hitbox overlay (as _shoot does)"""
    manager = g._local_pawn(0)[0].get_editor_property('player_camera_manager')
    for (name, az), cam in zip(VIEWS, st['cams']):
        comp = cam.capture_component2d
        if az is None:
            cam.set_actor_location_and_rotation(manager.get_camera_location(), manager.get_camera_rotation(), False, False)
            comp.set_editor_property('fov_angle', manager.get_fov_angle())
        _cl, _cr = cam.get_actor_location(), cam.get_actor_rotation()
        st.setdefault('cam_rows', {})[name] = [[round(_cl.x, 2), round(_cl.y, 2), round(_cl.z, 2)],
                                                [round(_cr.pitch, 3), round(_cr.yaw, 3), round(_cr.roll, 3)],
                                                round(float(comp.get_editor_property('fov_angle')), 3), SIZE]


def _shoot(seq, frame):
    manager = g._local_pawn(0)[0].get_editor_property('player_camera_manager')
    if seq.get('air') is not None or seq.get('follow'):
        _place_cameras(follow=True)
    for (name, az), cam, rt in zip(VIEWS, st['cams'], st['rts']):
        comp = cam.capture_component2d
        if az is None:
            cam.set_actor_location_and_rotation(manager.get_camera_location(), manager.get_camera_rotation(), False, False)
            comp.set_editor_property('fov_angle', manager.get_fov_angle())
        # skill-gaps 2026-11-23: the camera of every view per frame, so pie_capture_grid.py can draw the logged hitboxes into the picture
        # (scene captures do not render debug lines)
        _cl, _cr = cam.get_actor_location(), cam.get_actor_rotation()
        st.setdefault('cam_rows', {})[name] = [[round(_cl.x, 2), round(_cl.y, 2), round(_cl.z, 2)],
                                                [round(_cr.pitch, 3), round(_cr.yaw, 3), round(_cr.roll, 3)],
                                                round(float(comp.get_editor_property('fov_angle')), 3), SIZE]
        t0 = time.perf_counter()
        comp.capture_scene()
        folder = os.path.join(_seq_dir(seq), name)
        os.makedirs(folder, exist_ok=True)
        t1 = time.perf_counter()
        unreal.RenderingLibrary.export_render_target(_world(), rt, folder, f'f{frame:03d}.png')
        st['t_cap'] = st.get('t_cap', 0.0) + t1 - t0          # capture-speed: where a frame's time goes (logged per sequence)
        st['t_exp'] = st.get('t_exp', 0.0) + time.perf_counter() - t1


def _seq_dir(seq):
    return os.path.join(seq.get('run_out', OUT), seq['name'])


def _montage():
    """[montage name, position in 60 fps animation frames] of the first skeletal mesh that plays one, or None: what the picture really shows"""
    try:
        for comp in _pawn().get_components_by_class(unreal.SkeletalMeshComponent):
            anim = comp.get_anim_instance()
            montage = anim.get_current_active_montage() if anim else None
            if montage:
                return [montage.get_name(), round(anim.montage_get_position(montage) * 60.0, 2)]
    except Exception as e:
        return ['error', repr(e)[:80]]
    return None


def _fl_row(mesh, body):
    # NIGHT-FOOTLOCK: the blend-out foot lock's request and phases (UGSTN_CharacterAnimInstance; L*10+R, 0 free 1 locked 2 step 3 release)
    try:
        ai = mesh.get_anim_instance()
        body['fl'] = [int(ai.get_editor_property('foot_lock_debug_phase')), int(ai.get_editor_property('foot_lock_request')),
                      round(float(ai.get_editor_property('foot_lock_montage_weight')), 2)]
    except Exception as e:
        body['fl_err'] = repr(e)[:60]
    # STANCE-OFFSET: [debug state (0 none, 1 hidden, 2 delay, 3 returning/shown, 4 moving), seconds since the return started, rest alpha, montage scale]
    try:
        ai = mesh.get_anim_instance()
        body['st'] = [int(ai.get_editor_property('stance_debug_state')), round(float(ai.get_editor_property('stance_return_time')), 3),
                      round(float(ai.get_editor_property('stance_rest_alpha')), 2), round(float(ai.get_editor_property('stance_montage_scale')), 2)]
    except Exception as e:
        body['st_err'] = repr(e)[:60]


def _row(frame, tapped, extra=None):
    view = g._view(0, h._key(0)) or {}
    row = {'f': frame, 'tap': tapped, 'combat': view.get('combat'), 'tags': view.get('tags'), 'loc': view.get('location'), 'montage': _montage()}
    if st.get('cam_rows'):
        row['cams'] = st.pop('cam_rows')
    try:   # skill-gaps 2026-11-23: the hitbox shapes gstn.Combat.Debug.Hitboxes draws (world, on the mesh), drawn later on the pictures
        # k8 capture 2026-11-23: g.comps() holds the test component, not the combat one (AttributeError on every frame)
        _cs = _pawn().get_component_by_class(unreal.GSTN_CombatSimComponent)
        _hb = _cs.get_debug_hitbox_shapes() if _cs else ''
        if _hb and _hb != '[]':
            row['hb'] = json.loads(_hb)
    except Exception as e:   # an editor built before GetDebugHitboxShapes: no shapes, the grid says so
        row['hb_err'] = repr(e)[:80]
    try:   # skid "two poses for the same input": actor and mesh yaw (world), logged every frame
        _pw = _pawn()
        _mesh = _pw.get_component_by_class(unreal.SkeletalMeshComponent)
        row['yaw'] = [round(_pw.get_actor_rotation().yaw, 2), round(_mesh.get_world_rotation().yaw, 2) if _mesh else None]
        _vel = _pw.get_velocity()   # dash per stage: the presented velocity (ground speed = hypot of x, y)
        row['vel'] = [round(_vel.x, 1), round(_vel.y, 1), round(_vel.z, 1)]
    except Exception as e:  # noqa: BLE001
        row['yaw_err'] = repr(e)[:80]
    try:   # k7xp3p: the greybox hand sword (pommel world point, blade axis = the component's +Z, mesh length), to compare with 'hb'
        for _c in _pawn().get_components_by_class(unreal.StaticMeshComponent):
            _sm = _c.get_editor_property('static_mesh')
            if _sm and 'GreatswordHand' in _sm.get_name() and _c.is_visible():
                _l, _u = _c.get_world_location(), _c.get_up_vector()
                row['sword'] = [[round(_l.x, 1), round(_l.y, 1), round(_l.z, 1)], [round(_u.x, 3), round(_u.y, 3), round(_u.z, 3)],
                                round(_sm.get_bounding_box().max.z * _c.get_world_scale().z, 1)]
    except Exception as e:  # noqa: BLE001
        row['sword_err'] = repr(e)[:80]
    row.update(extra or {})
    if st.get('dummy_key') is not None:   # PUSHBOX-P2: the dummy's state and place (knockdown tag, the push between the two)
        try:
            dv = g._view(0, st['dummy_key']) or {}
            row['dummy'] = {'tags': dv.get('tags'), 'loc': dv.get('location'), 'combat': dv.get('combat')}
            # P3: the step snapshot's action state, reaction flags and percent (tumble and knockdown are not in the GAS tags above)
            se = json.loads(g.comps(g.worlds()[0])[st['dummy_key']].read_snapshot_entry(-1) or '{}')
            row['dummy']['snap'] = {k: se.get(k) for k in ('actionState', 'reactionFlags', 'damagePercent', 'stateTags') if k in se}
        except Exception as e:
            row['dummy_err'] = repr(e)[:80]
    if os.environ.get('PIE_CAPTURE_ABPVARS'):   # runstart-entry (2026-11-21): main ABP variables whose name matches this regex (Gait, state names...)
        try:
            _pv = json.loads(g.comps(g.worlds()[0])[h._key(0)].get_presentation_snapshot() or '{}').get('abp') or {}
            row['abpv'] = {k: v for k, v in _pv.items() if re.search(os.environ['PIE_CAPTURE_ABPVARS'], k)}
        except Exception as e:  # noqa: BLE001
            row['abpv_err'] = repr(e)[:80]
    if os.environ.get('PIE_CAPTURE_HOST_SNAP') == '1':   # DROPKICK-BOUNCE-1: the host's own step snapshot (action state, state tags, reaction flags)
        try:
            se = json.loads(g.comps(g.worlds()[0])[h._key(0)].read_snapshot_entry(-1) or '{}')
            row['snap'] = {k: se.get(k) for k in ('actionState', 'reactionFlags', 'stateTags', 'grounded') if k in se}
        except Exception as e:
            row['snap_err'] = repr(e)[:80]
    try:   # charge coil (2026-12-01): the Charge Hold view, the greybox squash and the lowest visible point of the body against the floor
        _pw = _pawn()
        _cs = _pw.get_component_by_class(unreal.GSTN_CombatSimComponent)
        _cv = _cs.get_combat_state_view()
        row['charge'] = {'on': bool(_cv.get_editor_property('charging')), 'n': _cv.get_editor_property('charge_frames'),
                         'hold': _cv.get_editor_property('charge_hold_frame'), 'max': _cv.get_editor_property('charge_max_frames'),
                         'mf': _cv.get_editor_property('move_frame')}
        _gb = None
        for _sk in _pw.get_components_by_class(unreal.SkeletalMeshComponent):   # the greybox instance may sit on any mesh, or a linked graph
            _ai = _sk.get_anim_instance()
            if _ai is None:
                continue
            if not hasattr(_ai, 'get_debug_squash'):
                _ai = _ai.get_linked_anim_graph_instance_by_tag('Greybox') if hasattr(_ai, 'get_linked_anim_graph_instance_by_tag') else None
            if _ai is not None and hasattr(_ai, 'get_debug_squash'):
                _gb = (_sk, _ai)
                break
        if _gb is None and 'gb_scan' not in st:   # once: what the meshes run, to find the instance
            st['gb_scan'] = True
            _log('charge coil: no greybox instance; meshes: ' + ', '.join(f'{_s.get_name()}={_s.get_anim_instance().get_class().get_name() if _s.get_anim_instance() else None}'
                                                                     for _s in _pw.get_components_by_class(unreal.SkeletalMeshComponent)))
        if _gb is not None:
            row['charge']['sq'] = round(_gb[1].get_debug_squash(), 3)
            row['charge']['psq'] = round(_gb[1].get_debug_pelvis_squash(), 3)
            _zs = [_gb[0].get_socket_location(_gb[0].get_bone_name(_i)).z for _i in range(_gb[0].get_num_bones())]
            if _zs:   # the capsule mesh's lowest and highest bone, world z (floor check, visible height)
                row['charge']['bone_lo'] = round(min(_zs), 1)
                row['charge']['bone_hi'] = round(max(_zs), 1)
            _o, _e, _r = unreal.SystemLibrary.get_component_bounds(_gb[0])
            row['charge']['gb_lo'] = round(_o.z - _e.z, 1)
        _al = _pw.get_actor_location()
        row['charge']['z'] = round(_al.z, 1)
        _low = None   # the lowest visible static mesh piece (greybox capsule parts) against the actor: the floor check
        for _c in _pw.get_components_by_class(unreal.StaticMeshComponent):
            if not _c.is_visible():
                continue
            _o, _e, _r = unreal.SystemLibrary.get_component_bounds(_c)
            if _low is None or _o.z - _e.z < _low[0]:
                _low = (_o.z - _e.z, _c.get_name())
        if _low is not None:
            row['charge']['low_z'] = round(_low[0], 1)
            row['charge']['low_c'] = _low[1]
    except Exception as e:  # noqa: BLE001
        row['charge_err'] = repr(e)[:120]
    try:   # body vs capsule (DROPKICK-CAPSULE): pelvis world z, capsule half height/radius, mesh z relative to the actor
        pawn = _pawn()
        cap = pawn.get_component_by_class(unreal.CapsuleComponent)
        mesh = pawn.get_component_by_class(unreal.SkeletalMeshComponent)
        row['body'] = {'pelvis_z': round(mesh.get_socket_location('pelvis').z, 1), 'actor_z': round(pawn.get_actor_location().z, 1),
                       'cap_hh': round(cap.get_unscaled_capsule_half_height(), 1), 'cap_r': round(cap.get_unscaled_capsule_radius(), 1),
                       'cap_bottom_z': round(pawn.get_actor_location().z - cap.get_unscaled_capsule_half_height(), 1),
                       'mesh_rel_z': round(mesh.get_editor_property('relative_location').z, 1)}
        # NIGHT-ROOT: root bone and feet, world, against the actor (root-capsule offset, foot creep)
        _al = pawn.get_actor_location()
        for _b in ('root', 'foot_l', 'foot_r', 'pelvis', 'head', 'hand_l', 'hand_r'):   # STANCE-OFFSET: head and hands (upper-body stance)
            _v = mesh.get_socket_location(_b)
            row['body'][_b] = [round(_v.x - _al.x, 1), round(_v.y - _al.y, 1), round(_v.z - _al.z, 1)]
        row['body']['actor'] = [round(_al.x, 1), round(_al.y, 1), round(_al.z, 1)]
        # turnarounds-3 (review v27 r1, item 1): body facing seen in game vs the clip's root yaw. Hips and shoulders lines (world
        # yaw of the facing = lateral L->R line rotated -90) and the root bone's world yaw (Offset Root Bone result)
        import math as _m
        def _face(a, b):
            _p, _q = mesh.get_socket_location(a), mesh.get_socket_location(b)
            return round((_m.degrees(_m.atan2(_p.y - _q.y, _p.x - _q.x)) + 90.0 + 180.0) % 360.0 - 180.0, 1)   # r->l (= -Y when facing +X) to forward
        row['body']['face_hips'] = _face('thigh_l', 'thigh_r')
        row['body']['face_chest'] = _face('clavicle_l', 'clavicle_r')
        row['body']['root_yaw'] = round(mesh.get_socket_rotation('root').yaw, 1)
        # turnaround-foot (P5, 2026-11-23): the pivot foot's spin as SHOWN (foot world yaw/roll, ball location) and the curves that
        # decide who holds it: contact_l/_r pin the foot in CR_Biped_FootPlacement, GSTN_FootSlide* frees it from our pop guard
        # (fl below: R phase 4 = pop guard Smoothing). Compare with the clip's own foot-pelvis gap (gates_joints_*.json).
        for _b in ('foot_l', 'foot_r'):
            _r = mesh.get_socket_rotation(_b)
            row['body'][_b + '_rot'] = [round(_r.yaw, 1), round(_r.pitch, 1), round(_r.roll, 1)]
        _v = mesh.get_socket_location('ball_r')
        row['body']['ball_r'] = [round(_v.x - _al.x, 1), round(_v.y - _al.y, 1), round(_v.z - _al.z, 1)]
        try:
            _ai = mesh.get_anim_instance()
            row['body']['curves'] = {_c: round(float(_ai.get_curve_value(_c)), 2) for _c in
                                     ('contact_l', 'contact_r', 'GSTN_FootSlide', 'GSTN_FootSlide_r', 'enable_warping')}
        except Exception as e:
            row['body']['curves_err'] = repr(e)[:60]
        _fl_row(mesh, row['body'])
    except Exception as e:
        row['body_err'] = repr(e)[:80]
    try:   # LANDING-SYNC (2026-11-19): the ABP state of each machine and its time in it, to line the pose up with the sim's touchdown
        anim = _pawn().get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
        row['abp'] = {}
        for _m in ('State Controller', 'Locomotion'):
            _i = anim.get_state_machine_index(_m)
            if _i is not None and _i >= 0:
                row['abp'][_m] = [str(anim.get_current_state_name(_i)), round(anim.get_instance_current_state_elapsed_time(_i), 3)]
    except Exception as e:
        row['abp_err'] = repr(e)[:80]
    if st.get('minions_spawned'):   # PUSHBOX-P5: the host world's minion puppets [x, y, z] (hidden pooled ones left out)
        try:
            cls = getattr(unreal, 'GSTN_MinionPuppet', None)
            row['minions'] = [[round(l.x, 1), round(l.y, 1), round(l.z, 1)] for a in unreal.GameplayStatics.get_all_actors_of_class(g.worlds()[0], cls)
                              for c in [a.get_component_by_class(unreal.SkeletalMeshComponent)] if c is None or c.is_visible() for l in [a.get_actor_location()]] if cls else None
        except Exception as e:
            row['minions_err'] = repr(e)[:80]
    try:   # projectiles alive in the host world: [x, y, z, hidden, visual mesh set] (what a camera can see, 1 vs 2 shots)
        cls = getattr(unreal, 'GSTN_Projectile', None)
        if cls:
            row['proj'] = []
            for wi, w in enumerate(g.worlds()):   # every world: host (0) and the clients' ghosts
                for a in unreal.GameplayStatics.get_all_actors_of_class(w, cls):
                    l = a.get_actor_location()
                    row['proj'].append([wi, round(l.x), round(l.y), round(l.z)])
            # Shots the host fired in this sequence (each rise of the host's count), logged at its end: a capture of a shooting move that
            # shows no shot says so in capture.log instead of only in the rows
            host = sum(1 for p in row['proj'] if p[0] == 0)
            st['shots'] = st.get('shots', 0) + max(0, host - st.get('host_proj', 0))
            st['host_proj'] = host
    except Exception as e:
        row['proj_err'] = repr(e)[:80]
    st['rows'].write(json.dumps(row) + '\n')
    return row


def _presentation_off():
    """PIE_CAPTURE_NOVFX=1: UGSTN_PresentationComponent.bPlayEffects = false on every pawn (events still derive, no dust/sparks spawn). There
    is no cvar for it. Do NOT turn UGSTN_CombatPresentationEvents.bEnabled off instead: the Mover sim then stops reaching the component
    (land-v2-1, pawn stuck in the air), and set the flag without set_editor_property (same symptom). Returns how many were muted."""
    n = 0
    for w in g.worlds():
        for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Pawn):
            for c in a.get_components_by_class(unreal.GSTN_PresentationComponent):
                c.play_effects = False   # plain set: set_editor_property sends PostEditChange (suspected: reruns the pawn's construction in PIE)
                n += 1
    return n


def _fast_init():
    """Creates the C++ capture over the summoned scene captures (after _make_cameras). Returns a log line."""
    cls = getattr(unreal, 'GSTN_FastCapture', None)
    if cls is None:
        return 'FASTCAP: unavailable (editor built without GSTNCapture), PNG export path used'
    cfg = unreal.GSTN_FastCaptureSettings()
    cfg.set_editor_property('size', SIZE)
    cfg.set_editor_property('pre_roll_frames', FAST_PRE)
    fc = cls.create_fast_capture(_world(), cfg)
    if fc is None:
        return 'FASTCAP: create failed, PNG export path used'
    full = os.environ.get('PIE_FASTCAP_FULL_LIGHT') == '1'
    for (name, az), cam in zip(VIEWS, st['cams']):
        fc.add_view(name, cam.capture_component2d, az is not None and not full)
    st['fc'] = fc
    try:   # a capture window on the second monitor must not be throttled as a background app
        unreal.get_default_object(unreal.EditorPerformanceSettings).set_editor_property('throttle_cpu_when_not_foreground', False)
    except Exception as e:  # noqa: BLE001
        _log(f'FASTCAP: background throttle not changed: {e!r}')
    _console('t.MaxFPS 0')
    return f'FASTCAP: on, {len(st["cams"])} views, window -{FAST_PRE}/+{FAST_POST} from the press, simple light {"off" if full else "on review views"}'


def _assert_end(seq):
    """Last capture frame any expectation of this sequence needs in frames.jsonl (None = unknown: no early end)"""
    exp = list(seq['expect'] if isinstance(seq.get('expect'), list) else ([seq['expect']] if seq.get('expect') else []))
    if RUNS:
        r = next((x for x in RUNS if x['name'] == seq.get('run')), {})
        e = (r.get('assert') or {}).get(seq['name'])
        exp += e if isinstance(e, list) else ([e] if e else [])
    if os.environ.get('PIE_CAPTURE_ASSERT'):
        try:
            e = json.load(open(os.environ['PIE_CAPTURE_ASSERT'], encoding='utf-8')).get(seq['name'])
            exp += e if isinstance(e, list) else ([e] if e else [])
        except Exception:  # noqa: BLE001
            return None
    ends = [int(x['window'][1]) for x in exp if x.get('window')]
    return max(ends) if ends else None


def _fast_step(seq, frame, tapped, row):
    """FAST path, once per rendered frame after the row is logged: shoot, commit on the press, stop after the window. Returns True when
    the sequence may end now (window shot and every assert window logged)."""
    fc = st['fc']
    has_press = bool(seq['taps']) or ('rise_h' in (seq.get('air') or {}) or 'trigger_h' in (seq.get('air') or {}))
    if not seq['shoot']:
        return False
    if st['fc_press'] is None and tapped:
        st['fc_press'] = frame
        st['fc_paused0'] = ((row or {}).get('combat') or {}).get('timelinePaused', 0)
        fc.commit(frame)
    paused = ((row or {}).get('combat') or {}).get('timelinePaused', 0) - st.get('fc_paused0', 0) if st['fc_press'] is not None else 0
    if not has_press and st['fc_press'] is None:
        st['fc_press'] = frame                     # nothing will be pressed: keep the whole sequence, as the PNG path did
        st['fc_paused0'] = 0
        fc.commit(frame + FAST_PRE)
    first = (PRE + seq['taps'][0] - FAST_PRE) if seq['taps'] else (PRE if has_press else 0)
    last = None if st['fc_press'] is None else (st['fc_press'] + FAST_POST + max(0, paused) if has_press else None)
    if frame >= first and (last is None or frame <= last):
        fc.shoot(frame)
        st['fc_last'] = frame
    done = last is not None and frame > last
    end = st.get('fc_assert_end')
    return FAST_EARLY_END and done and (end is not None and frame >= end)


def _run_asserts():
    """Project rule 10 (2026-11-20): a review starts only on ASSERT: OK. Expectations come from each sequence's 'expect' entry
    ({'clip', 'window': [first, last] capture frames, 'min_weight'?, 'coverage'?} or a list of them) and from the JSON file named by
    PIE_CAPTURE_ASSERT ({sequence: [expect, ...]}, same format as Tools/AnimPipeline/capture_assert.py --spec). Writes <out>/assert.txt
    (first line = the gate) and logs it. No expectation at all = ASSERT: FAIL (nothing proves the video shows the clip)."""
    sys.path.insert(0, os.path.join(_PROJ, 'Tools', 'AnimPipeline'))
    import capture_assert as ca
    spec = {}
    for seq in SEQUENCES:
        if seq.get('expect'):
            spec[seq['name']] = seq['expect'] if isinstance(seq['expect'], list) else [seq['expect']]
    path = os.environ.get('PIE_CAPTURE_ASSERT')
    if path:
        for name, exp in json.load(open(path, encoding='utf-8')).items():
            if not name.startswith('_'):
                if os.environ.get('PIE_CAPTURE_ASSERT_REPLACE') == '1':   # runstart-v6: A/B of a variant clip replaces the built-in expect
                    spec[name] = []
                spec.setdefault(name, []).extend(exp if isinstance(exp, list) else [exp])
    if RUNS:
        oks, top = [], []
        for r in RUNS:
            rspec = {k: (v if isinstance(v, list) else [v]) for k, v in r.get('assert', {}).items() if k in r['sequences']}
            for s in SEQUENCES:
                if s.get('run') == r['name'] and s.get('expect') and s['name'] not in rspec:
                    rspec[s['name']] = s['expect'] if isinstance(s['expect'], list) else [s['expect']]
            rok, rres = ca.check_spec(rspec, os.path.join(OUT, r['name']))
            rl = ca.summary_lines(rok, rres)
            with open(os.path.join(OUT, r['name'], 'assert.txt'), 'w', encoding='utf-8') as f:
                f.write(rl[0] + '\n' + '\n'.join(ca.line(x, s) for s, x in rres) + '\n')
            oks.append(rok)
            top.append(f'{r["name"]}: {rl[0]}')
            _log(f'{r["name"]}: ' + ' | '.join(rl[:3]))
        head = 'ASSERT: OK' if all(oks) else f'ASSERT: FAIL {oks.count(False)}/{len(oks)} runs'
        with open(os.path.join(OUT, 'assert.txt'), 'w', encoding='utf-8') as f:
            f.write(head + '\n' + '\n'.join(top) + '\n')
        _log(head)
        return
    ran = {s['name'] for s in SEQUENCES}
    spec = {k: v for k, v in spec.items() if k in ran}
    ok, results = ca.check_spec(spec, OUT)
    lines = ca.summary_lines(ok, results)
    with open(os.path.join(OUT, 'assert.txt'), 'w', encoding='utf-8') as f:
        f.write(lines[0] + '\n' + '\n'.join(ca.line(r, s) for s, r in results) + '\n')
    for ln in lines[:5]:
        _log(ln)


def _finish(status):
    _log(f'finish: {status}')
    if st.get('fc'):
        try:
            st['fc'].release()
        except Exception as e:  # noqa: BLE001
            _log(f'fastcap release failed: {e!r}')
        st['fc'] = None
    st['phase'] = 'ending'
    st['status'] = status
    try:
        _console('t.OverrideFPS 0')
    except Exception:
        pass
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


def _tick(_dt):
    try:
        now, phase = time.time(), st['phase']
        les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if phase != 'ending' and now - st['start'] > TIMEOUT:
            return _finish(f'timeout in phase {phase}')
        if phase == 'boot' and now - st['t'] > 8:
            # PIE_CAPTURE_CLIENTS (default 2 = 3 players): 0 for single-character captures (locomotion): 1 PIE world, ~3x faster (speed-up.md 4)
            _log(f'capdet: seed {SEED}, views {[v[0] for v in VIEWS]}, size {SIZE}')
            _log(f'setup_editor: {g.setup_editor(True, "listen", int(os.environ.get("PIE_CAPTURE_CLIENTS", "2")))}')
            les.editor_request_begin_play()
            st.update(phase='wait_ready', t=now)
        elif phase == 'wait_ready':
            if les.is_in_play_in_editor() and _ready():
                st.update(phase='settle', t=now)
            elif now - st['t'] > 180:
                _finish('pawns not ready after 180 s')
        elif phase == 'settle' and now - st['t'] > 12:     # the hub's watcher runs play_setup 4 s after Play (dummies, kits, hit rules)
            _log(f'kit {KIT}: {h.kit(0, KIT)}')
            st.update(phase='kit_wait', t=now)
        elif phase == 'kit_wait' and now - st['t'] > 3:
            # F4 (2026-11-17): the two clients' players can join after the host's input is ready; parking ran with [] and a hub pawn stood
            # next to ours in the R4/playtest_r3 captures. Wait up to 15 s for all three players before staging
            if len(h._players()) < int(os.environ.get('PIE_CAPTURE_CLIENTS', '2')) + 1 and now - st['t'] < 15:   # capture-speed: 1 player = no 15 s wait
                return
            view = g._view(0, h._key(0)) or {}
            _log(f'loadout: {json.dumps(view.get("loadout"))[:300]}')
            _log(f'review stage: {_clear_stage()}')
            if os.environ.get('PIE_CAPTURE_PARK'):   # 'Z7:1' = test_hub.park(host, zone, slot): slope captures
                _z, _, _slot = os.environ['PIE_CAPTURE_PARK'].partition(':')
                _log(f'park host: {h.park(0, _z, int(_slot) if _slot else None)}')
            st.update(phase='cameras', t=now)
        elif phase == 'cameras':
            if _make_cameras() and _make_lights():
                _log(f'{len(st["cams"])} cameras, {len(st["lights"])} fill lights')
                if FAST:
                    _log(_fast_init())
                st.update(phase='seq_begin', t=now)
            elif now - st['t'] > 20:
                _finish('could not summon the scene captures')
        elif phase == 'seq_begin' and now - st['t'] > 2:
            if st['seq'] >= len(SEQUENCES):
                return _finish('ok')
            seq = SEQUENCES[st['seq']]
            if (seq.get('run_first') or RESET_EACH) and st.get('run_ready') != st['seq']:   # PIE_CAPTURE_RUNS: next variant, same Play session
                # The spawn reset moves the host but keeps its facing (a 180 run left it at -168 deg and the next run's stick, camera
                # relative, made a forward start: ASSERT FAIL, turn2 t1). So: camera yaw back to the first run's, a short stick
                # forward (the pawn turns to face it, orient to movement), release, settle, then the spawn reset.
                pc, pawn = g._local_pawn(0)
                step = st.get('reorient', 0)
                if 'yaw0' not in st:
                    st.update(yaw0=pawn.get_actor_rotation().yaw, cyaw0=pc.get_control_rotation().yaw, reorient=3)
                    _log(f'run start facing: actor {st["yaw0"]:.1f}, camera {st["cyaw0"]:.1f}')
                    step = 3
                off = abs((pawn.get_actor_rotation().yaw - st['yaw0'] + 180.0) % 360.0 - 180.0)
                if step == 0:
                    pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=pc.get_control_rotation().pitch, yaw=st['cyaw0']))
                    if off > 2.0:
                        g.hold(0, 'move', (0, 1, 0))
                        st.update(reorient=1, t=now)
                        return None
                    step = 2
                if step == 1:
                    if now - st['t'] < 0.6:
                        return None
                    g.release(0, 'move')
                    st.update(reorient=2, t=now)
                    return None
                if step == 2 and now - st['t'] < 1.5:
                    return None
                # skill-gaps 2026-11-23: a run can name its own kit ("kit" in runs.json), so base and variant of a MOVE share one Play
                # session (the kit is given after the reorient, before the spawn reset; kits are server state, the reset waits 3 s)
                if seq.get('run_kit') and seq['run_kit'] != st.get('kit_now', KIT):
                    _log(f'run {seq["run"]}: kit {seq["run_kit"]}: {h.kit(0, seq["run_kit"])}')
                    st['kit_now'] = seq['run_kit']
                for cv in [c.strip() for c in seq.get('run_cvars', '').split(';') if c.strip()]:
                    _console(cv)
                comp = g.comps(g.worlds()[0])[h._key(0)]
                spawn = comp.get_spawn_location()
                comp.server_reset_to_spawn(unreal.Vector(HOST_SPOT[0] - spawn.x, HOST_SPOT[1] - spawn.y, 0.0) if HOST_SPOT
                                           else unreal.Vector(0.0, 0.0, 0.0))
                st.update(run_ready=st['seq'], t=now + 1.0, reorient=0)    # 3 s real time: the reset lands and the idle settles
                _log(f'run {seq.get("run", "-")}: cvars [{seq.get("run_cvars", "")}], facing off by {off:.1f} deg before the reset, '
                     f'host reset to {"spot " + str(HOST_SPOT) if HOST_SPOT else "spawn"} (PlayerStart at {spawn.x:.0f},{spawn.y:.0f})')
                return None
            if not seq['dummy'] and not st.get('dummy_placed'):   # skill-k8: whiff = empty stage, checked after the teleport settles
                if not st.get('dummies_parked'):
                    _log(_park_dummies())
                    st.update(dummies_parked=True, t=now)
                    return None
                near = _dummies_in_view()
                if near:
                    _log(f'DUMMY IN VIEW before whiff {seq["name"]} ({seq.get("run", "")}): {near}')
                    os.makedirs(_seq_dir(seq), exist_ok=True)   # read by capture_move: no review pack on a dirty whiff
                    open(os.path.join(_seq_dir(seq), 'dummy_in_view.txt'), 'w', encoding='utf-8').write(' '.join(near) + '\n')
                st.update(dummy_placed=True, dummy_key=None)
            if seq['dummy'] and not st.get('dummy_placed'):
                keys = h.dummies()
                _log(f'dummy {keys[:1]} ahead: {h._place_ahead(0, keys[0], seq["dummy"]) if keys else "NO DUMMY"}')
                if keys and seq.get('dummy_percent') is not None:   # test harness only (server write of the health set's DamagePercent)
                    ok = g.comps(g.worlds()[0])[keys[0]].server_set_damage_percent(seq['dummy_percent'])
                    _log(f'dummy {keys[0]} percent {seq["dummy_percent"]}: {ok}')
                if keys and seq.get('dummy_kit'):   # fthrow-capture-fix: the grab target carries the link kit, as in link_scenarios
                    _log(f'dummy {keys[0]} kit {seq["dummy_kit"]}: {g._apply_loadout(keys[0], seq["dummy_kit"])}')
                st.update(dummy_placed=True, dummy_key=keys[0] if keys else None, t=now)         # one more wait for the teleport to settle
                return None
            if seq.get('minions') and not st.get('minions_spawned'):
                count, mode = seq['minions']
                _console('gstn.Minion.Bench.Clear')
                _console(f'gstn.Minion.Bench.Spawn {count} {mode}')
                _log(f'{seq["name"]}: spawned {count} {mode} minions')
                st.update(minions_spawned=True, t=now)               # one more wait: the spawns activate and land
                return None
            if seq.get('air') is not None:
                z = _pawn().get_actor_location().z
                if (st.get('rest_z') is None or abs(z - st['rest_z']) > 0.05) and now - st['t'] < 10:
                    st['rest_z'] = z
                    return None                              # still falling or landing from the last sequence
                # Per sequence: the standing height is not the same before and after the first landing (100 then 88 cm on the first run)
                st['ground_z'] = z
                _log(f'{seq["name"]}: standing height z {z:.1f}')
            if RESET_EACH and st.get('fresh_done') != st['seq']:
                # C5 determinism: GASP's Idle Loop -> Idle Break after 3 s in state, and the break clip is RANDOM (chooser Randomize,
                # 13 clips): two captures of one run showed v05 / v07 and 23 cm at the press frame. The real-time waits above let the
                # break start before frame 0. So, frame-stepped from here (t.OverrideFPS 60, ticks counted, no wall clock): a short
                # stick nudge along the start facing leaves Idle Loop, the walk stops, the host is teleported back to the spot and the
                # sequence starts with a FRESH Idle Loop (state time << 3 s at the press). Same frames every time.
                pc, pawn = g._local_pawn(0)
                n = st.get('fresh_n', 0)
                if n == 0:
                    _console('t.OverrideFPS 60')
                    if 'cyaw0' in st:
                        pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=pc.get_control_rotation().pitch, yaw=st['cyaw0']))
                    g.hold(0, 'move', (0, 1, 0))
                elif n == FRESH_HOLD:
                    g.release(0, 'move')
                elif n == FRESH_HOLD + FRESH_STOP:
                    comp = g.comps(g.worlds()[0])[h._key(0)]
                    spawn = comp.get_spawn_location()
                    tgt = HOST_SPOT or (spawn.x, spawn.y)
                    comp.server_reset_to_spawn(unreal.Vector(tgt[0] - spawn.x, tgt[1] - spawn.y, 0.0))
                elif n >= FRESH_HOLD + FRESH_STOP + FRESH_SETTLE:
                    # Sim/render phase: the sim ticks at 62.5 Hz, the capture renders 60 fps, so every 24 frames one frame carries
                    # TWO sim ticks. Its place decides which tick each frame shows (two captures were identical tick by tick but 22 cm
                    # apart on the frame where one had the double tick). Start a fixed number of frames after an observed double tick.
                    hf = ((g._view(0, h._key(0)) or {}).get('combat') or {}).get('historyFrame')
                    prev = st.get('fresh_hf')
                    st['fresh_hf'] = hf
                    if st.get('fresh_go') is None and hf is not None and prev is not None and hf - prev >= 2:
                        st['fresh_go'] = n + FRESH_ALIGN
                    if st.get('fresh_go') is not None and n >= st['fresh_go'] or n > FRESH_HOLD + FRESH_STOP + FRESH_SETTLE + 60:
                        aligned = st.get('fresh_go') is not None
                        st.update(fresh_done=st['seq'], fresh_n=0, fresh_go=None, fresh_hf=None)
                        _log(f'{seq["name"]}: fresh idle (nudge {FRESH_HOLD} + stop {FRESH_STOP} + settle {FRESH_SETTLE} frames, '
                             f'frame-stepped), sim phase {"ALIGNED (start " + str(FRESH_ALIGN) + " frames after a double tick)" if aligned else "NOT ALIGNED (no double tick seen)"}')
                        return None
                st['fresh_n'] = n + 1
                return None
            if os.environ.get('PIE_CAPTURE_NOVFX') == '1':   # land-v2-1: no presentation events (landing/jump dust, sparks) on any pawn
                _log(f'{seq["name"]}: presentation events off on {_presentation_off()} components')
            _log(f'sequence {seq["name"]}: pawn at {_place_cameras()}')
            os.makedirs(_seq_dir(seq), exist_ok=True)
            st['rows'] = open(os.path.join(_seq_dir(seq), 'frames.jsonl'), 'w')
            _console('t.OverrideFPS 60')
            if st.get('fc'):
                st['fc'].begin_sequence(_seq_dir(seq).replace('\\', '/'))
                st.update(fc_press=None, fc_paused0=0, fc_last=None, fc_assert_end=_assert_end(seq))
            if os.environ.get('PIE_CAPTURE_PUSHLOG') == '1':
                _console('gstn.Pushbox.Log 1')
            st.update(shots=0, host_proj=0)
            st.update(seq_t0=now)
            st.update(phase='seq_run', frame=0, mask=g.button_mask(BUTTON), crouch=g.button_mask('Crouch'), jumped=None, fired=None, prev_z=None, landed=None, land_prev_z=None, boost_stage_at=None)
        elif phase == 'seq_run':
            seq, frame = SEQUENCES[st['seq']], st['frame']
            _tp = time.perf_counter()
            # capture-speed: PIE_CAPTURE_SHOOT='70,210' shoots only those frames (the PNG export is ~28 ms per view and frame, 85% of a
            # sequence's time); frames.jsonl still has every frame, so the ASSERT is unchanged
            if st.get('fc'):
                if seq.get('air') is not None or seq.get('follow'):
                    _place_cameras(follow=True)
                _game_camera()                              # the game view follows the player's camera; the shot itself is in _fast_step
            elif seq['shoot'] and (not SHOOT or SHOOT[0] <= frame <= SHOOT[1]):
                _shoot(seq, frame)
            # The scene captures do not show the debug draw (hitboxes, body): PIE_CAPTURE_HIRES='86,91' takes a real viewport shot on those
            # frames (Saved/Screenshots/WindowsEditor/HighresScreenshot*.png, in frame order)
            if str(frame) in os.environ.get('PIE_CAPTURE_HIRES', '').split(','):
                # PIE_CAPTURE_SHOT_UI=1: 'Shot showui' grabs the viewport with its canvas (debug draw service panels such as
                # gstn.Debug.SpeedGraph), which HighResShot leaves out; files are Saved/Screenshots/WindowsEditor/ScreenShot*.png
                _console('Shot showui' if os.environ.get('PIE_CAPTURE_SHOT_UI') == '1' else 'HighResShot 1')
                _log(f'{seq["name"]}: HighResShot on v{frame}')
            tapped = (frame - PRE) in seq['taps']
            extra, hold_crouch = None, False
            air = seq.get('air')
            if air is not None:
                z = _pawn().get_actor_location().z
                height = z - st.get('ground_z', z)
                extra = {'h': round(height, 1)}
                rising = st['prev_z'] is not None and z > st['prev_z']
                falling = st['prev_z'] is not None and z < st['prev_z']
                if 'rise_h' in air:
                    reached = rising and height >= air['rise_h']
                    if reached and air.get('press_delay'):   # capture tuning: press this many frames after the height was reached
                        st.setdefault('reached_at', frame)
                        reached = frame - st['reached_at'] >= air['press_delay']
                elif 'trigger_h' in air:
                    reached = falling and height <= air['trigger_h']
                else:
                    reached = None                           # a plain jump: nothing is pressed
                if frame == PRE:
                    st['jumped'] = frame
                    g.press(0, 'jump')
                elif reached is not None and st['jumped'] is not None and st['fired'] is None and frame > PRE + 3 and (
                        reached or frame - PRE >= AIR_GIVE_UP):
                    st['fired'] = frame + air.get('crouch_lead', 1)   # crouch now, Attack on the next frame (or crouch_lead frames later)
                    hold_crouch = True
                    _log(f'{seq["name"]}: crouch on v{frame} (height {height:.0f} cm, {"rising" if rising else "falling"}), attack on v{frame + 1}')
                tapped = st['fired'] is not None and frame == st['fired']
                st['prev_z'] = z
            _logged = _row(frame, tapped, extra)
            _fast_done = _fast_step(seq, frame, tapped, _logged) if st.get('fc') else False
            if hold_crouch:
                if air.get('stick'):
                    g.hold(0, 'move', (0, 1, 0))            # stick forward (relative to the camera, as in scenario_combat_main_inputs)
                else:
                    g.combat_hold(0, st['crouch'])
            if tapped:
                g.combat_tap(0, st['mask'])                 # read by the next simulation tick
                if air is not None and air.get('hold'):    # charge coil: keep Attack down (with the air crouch for a crouched aerial)
                    g.combat_hold(0, st['mask'] | (0 if air.get('stick') else st['crouch']))
                    _log(f'{seq["name"]}: attack held from v{frame} for {air["hold"]} frames')
            if air is not None and st['fired'] is not None and frame == st['fired'] + AIR_CROUCH_RELEASE:
                if air.get('hold') and air['hold'] > AIR_CROUCH_RELEASE:
                    g.combat_hold(0, st['mask'])            # crouch (or stick) let go, Attack still down
                else:
                    g.combat_clear(0)
                if air.get('stick'):
                    g.release(0, 'move')
            if air is not None and air.get('hold') and st['fired'] is not None and frame == st['fired'] + max(air['hold'], AIR_CROUCH_RELEASE + 1):
                g.combat_clear(0)
                _log(f'{seq["name"]}: attack released on v{frame}')
            if seq.get('marker') and frame == PRE - 5:
                _console('gstn.DepthMarker.Enable 1')
            if seq.get('proj_volume') and frame == PRE:
                try:
                    w = g.worlds()[0]
                    loc = _pawn().get_actor_location()
                    cls = unreal.GSTN_DepthProjectionVolume
                    tf = unreal.Transform(loc, unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1))
                    vol = None
                    for fn in ('begin_spawning_actor_from_class', 'begin_deferred_actor_spawn_from_class'):
                        if hasattr(unreal.GameplayStatics, fn):
                            vol = getattr(unreal.GameplayStatics, fn)(w, cls, tf)
                            vol = unreal.GameplayStatics.finish_spawning_actor(vol, tf)
                            break
                    if vol is None and hasattr(unreal.EditorLevelLibrary, 'spawn_actor_from_class'):
                        _log('spawn candidates: ' + ','.join(n for n in dir(unreal.GameplayStatics) if 'pawn' in n))
                        raise RuntimeError('no PIE-world spawn function')
                    pr = unreal.GSTN_DepthProjection()
                    pr.set_editor_property('mode', unreal.GSTN_DepthProjectionMode.OWNER_LOCAL)
                    pr.set_editor_property('direction', unreal.Vector(0, 1, 0))
                    box = vol.get_editor_property('box')
                    box.set_editor_property('projection', pr)
                    box.set_editor_property('priority', 10)
                    box.set_box_extent(unreal.Vector(1500, 1500, 600), True)
                    _log(f'{seq["name"]}: projection volume spawned at {loc}')
                except Exception as e:  # noqa: BLE001
                    _log(f'{seq["name"]}: projection volume FAILED: {e!r}')
            for at, cmd in seq.get('cmds', []):   # greybox run 4: console commands at a frame; 'yaw D' = control + review camera yaw D
                if frame == PRE + at:
                    if cmd.startswith('yaw '):
                        pc = g._local_pawn(0)[0]
                        pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=pc.get_control_rotation().pitch, yaw=float(cmd[4:])))
                        st['cam_yaw'] = float(cmd[4:])
                    else:
                        _console(cmd)
                    _log(f'{seq["name"]}: {cmd} on v{frame}')
            if seq.get('link_probe'):                                   # fthrow-capture-fix: why a grab did (not) form
                before, after = seq['link_probe']
                if frame in (PRE + before, PRE + after):
                    try:
                        import link_scenarios as ls
                        host = h._key(0)
                        if frame == PRE + before:
                            _log(f'{seq["name"]}: grab probe v{frame}: {ls.Lib.describe_grab_probe(ls.actor(0, host))}')
                        else:
                            b = ls.body(0, host)
                            _log(f'{seq["name"]}: host Body link v{frame}: {b} ({"FORMED" if b and b[0] == 1 and b[1] == 2 else "NOT FORMED"})'
                                 f' text {ls.link_text(0, host)}')
                    except Exception as e:  # noqa: BLE001  a diagnostic must not stop the capture
                        _log(f'{seq["name"]}: link probe failed: {e!r}')
            for at, button, stick in seq.get('presses', []):          # grab throws (fthrow-overlord-1)
                if frame == PRE + at:
                    if stick is not None:
                        g.hold(0, 'move', stick)
                    _mask = 0
                    for _b in button.split('+'):   # 'Jump+Attack': both on the same frame
                        _mask |= g.button_mask(_b)
                    g.combat_tap(0, _mask)
                    _log(f'{seq["name"]}: {button} tap{" + stick " + str(stick) if stick else ""} on v{frame}')
                elif stick is not None and frame == PRE + at + 2:
                    g.release(0, 'move')
            if seq.get('after_land') and air is not None and st['fired'] is not None:   # capsula-a-terra: presses timed from the landing
                z = _pawn().get_actor_location().z
                if st.get('landed') is None and frame > st['fired'] + 5 and st.get('land_prev_z') is not None                         and z >= st['land_prev_z'] - 0.5 and z - st.get('ground_z', z) < 30.0:
                    st['landed'] = frame
                    _log(f'{seq["name"]}: landed on v{frame} (z {z:.1f})')
                st['land_prev_z'] = z
                for at, button, stick, held in seq['after_land']:
                    if st.get('landed') is None:
                        break
                    if frame == st['landed'] + at:
                        if stick is not None:
                            g.hold(0, 'move', stick)
                        if button:
                            g.combat_tap(0, g.button_mask(button))
                        _log(f'{seq["name"]}: {button} tap + stick {stick} on v{frame} (landing + {at})')
                    elif stick is not None and frame == st['landed'] + at + held:
                        g.release(0, 'move')
            for at, value in seq.get('sticks', []):                 # movement QA clips
                if frame == PRE + at:
                    if value is None:
                        g.release(0, 'move')
                    else:
                        g.hold(0, 'move', value)
                    _log(f'{seq["name"]}: stick {value} on v{frame}')
            if seq.get('jump') is not None:
                at, held = seq['jump']
                if frame == PRE + at:
                    jump_mask = g.button_mask('Jump')
                    g.combat_tap(0, jump_mask)
                    if held > 0:
                        g.combat_hold(0, jump_mask)
                    _log(f'{seq["name"]}: jump on v{frame}, held {held} frames')
                elif held > 0 and frame == PRE + at + held:
                    g.combat_clear(0)
            # F.S charge (k7xp3p): 'holds' = [(frame after PRE, button, stick or None, frames held)]: the button is pressed and kept down
            # (a charge hold reads the held button), the stick with it; both let go together
            for at, button, stick, held in seq.get('holds', []):
                if frame == PRE + at:
                    if stick is not None:
                        g.hold(0, 'move', stick)
                    g.combat_tap(0, g.button_mask(button))
                    if held > 0:
                        g.combat_hold(0, g.button_mask(button))
                    _log(f'{seq["name"]}: {button} down{" + stick " + str(stick) if stick else ""} on v{frame}, held {held} frames')
                elif frame == PRE + at + max(held, 2):
                    if held > 0:
                        g.combat_clear(0)
                    if stick is not None:
                        g.release(0, 'move')
                    _log(f'{seq["name"]}: {button} released on v{frame}')
            _boosts = seq.get('boost')
            _boosts = [] if _boosts is None else ([_boosts] if isinstance(_boosts, int) else list(_boosts))   # dash per stage: several presses
            if seq.get('boost_stage') is not None and st.get('boost_stage_at') is None:
                # dash per stage: press 'delay' frames after the host's run stage (0-based) first reaches 'stage' (the kit's stage timing
                # is the owner's tuning, not the C++ default, so a fixed frame may never reach the top stage)
                _want, _delay = seq['boost_stage']
                try:
                    _run = ((g._view(0, h._key(0)) or {}).get('combat') or {}).get('run') or {}
                    if frame > PRE and _run.get('stage', -1) >= _want:
                        st['boost_stage_at'] = frame + _delay
                        _log(f'{seq["name"]}: run stage {_run.get("stage")} on v{frame}, boost on v{frame + _delay}')
                except Exception as e:  # noqa: BLE001
                    _log(f'{seq["name"]}: boost_stage read failed: {e!r}')
            if st.get('boost_stage_at') is not None and frame == st['boost_stage_at']:
                _boosts = _boosts + [frame - PRE]
            if frame in [PRE + b for b in _boosts]:   # dash-ganon: the L3 run boost through its combat button
                # the boost is an input-data key read by the locomotion profile (not a combat button: a combat tap did nothing, dash r3 cap1)
                g.IA.setdefault('runboost', '/Game/GSTN/Input/IA_GASNPP_RunBoost')
                g.press(0, 'runboost')
                _log(f'{seq["name"]}: boost (IA_GASNPP_RunBoost press) on v{frame}')
            if seq.get('crouch_tap') is not None and frame == PRE + seq['crouch_tap']:
                g.combat_tap(0, st['crouch'])
                _log(f'{seq["name"]}: crouch tap on v{frame}')
            if seq.get('crouch_hold') is not None:
                at, held = seq['crouch_hold']
                if frame == PRE + at:
                    g.combat_hold(0, st['crouch'])
                    _log(f'{seq["name"]}: crouch held from v{frame}')
                elif frame == PRE + at + held:
                    g.combat_clear(0)
                    _log(f'{seq["name"]}: crouch released on v{frame}')
            walk = seq.get('walk')
            # From the attack press; a plain jump (no press) from the jump; a ground sequence with no air entry from PRE (pushbox P4)
            plain_jump = air is not None and 'rise_h' not in air and 'trigger_h' not in air
            walk_base = st['fired'] if st['fired'] is not None else (st['jumped'] if plain_jump else (PRE if air is None else None))
            if walk and walk_base is not None:
                if frame == walk_base + walk[0]:
                    g.hold(0, 'move', seq.get('walk_dir', (0, 1, 0)))
                    _log(f'{seq["name"]}: walk forward from v{frame}')
                elif frame == walk_base + walk[0] + walk[1]:
                    g.release(0, 'move')
            st['frame'] = frame + 1
            st['t_drv'] = st.get('t_drv', 0.0) + time.perf_counter() - _tp
            if st['frame'] >= PRE + seq['frames'] or _fast_done:
                st['rows'].close()
                if st.get('fc'):
                    _ok = st['fc'].end_sequence(30.0)
                    _log(f'fastcap {seq["name"]}: {"ok" if _ok else "INCOMPLETE"} {st["fc"].get_stats()}'
                         f'{" (early end on v%d)" % frame if _fast_done else ""}, press v{st.get("fc_press")}, last shot v{st.get("fc_last")}')
                g.combat_clear(0)
                if seq.get('sticks'):
                    g.release(0, 'move')
                _console('t.OverrideFPS 0')
                _log(f'timing {seq["name"]}: wall {now - st["seq_t0"]:.1f} s, capture_scene {st.get("t_cap", 0):.1f} s, export png {st.get("t_exp", 0):.1f} s, driver {st.get("t_drv", 0):.1f} s')
                st.update(t_cap=0.0, t_exp=0.0, t_drv=0.0)
                _log(f'sequence {seq["name"]} done: {st["frame"]} frames, pawn z {_pawn().get_actor_location().z:.1f}, host shots {st.get("shots", 0)}')
                if seq.get('dummy_percent') is not None and st.get('dummy_key'):   # NIGHT-KD-1: why the landing did (not) down the dummy
                    try:
                        dummy = g.comps(g.worlds()[0])[st['dummy_key']].get_owner()
                        sim = dummy.get_component_by_class(unreal.GSTN_CombatSimComponent)
                        _log(f'dummy impact debug: {sim.get_impact_debug() if sim else "no sim"}')
                        _log(f'dummy defence: {unreal.GSTN_DefenceContentLibrary.get_defence_state_string(dummy)}')
                    except Exception as e:  # noqa: BLE001
                        _log(f'dummy diag failed: {e}')
                if st.get('minions_spawned'):
                    _console('gstn.Minion.Bench.Clear')
                st.update(phase='seq_begin', seq=st['seq'] + 1, t=now, dummy_placed=False, dummies_parked=False, minions_spawned=False)
        elif phase == 'ending' and not les.is_in_play_in_editor():
            unreal.unregister_slate_post_tick_callback(st['handle'])
            try:
                g.setup_editor(False)
            except Exception as e:
                _log(f'setup_editor(False) failed: {e!r}')
            try:
                _run_asserts()
            except Exception as e:  # noqa: BLE001
                _log(f'ASSERT: FAIL assert step crashed: {e!r}')
                with open(os.path.join(OUT, 'assert.txt'), 'w') as f:
                    f.write(f'ASSERT: FAIL assert step crashed: {e!r}\n')
            with open(os.path.join(OUT, 'done.txt'), 'w') as f:
                f.write(st.get('status', '?') + '\n')
            # Run-Timed closes the editor itself a few seconds after this line if QUIT_EDITOR does not take effect
            unreal.log('ESITO: ' + ('OK' if st.get('status', '?') == 'ok' else 'FAIL'))
            unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
    except Exception:
        _log('ERROR ' + traceback.format_exc())
        if st['phase'] != 'ending':
            _finish('error (see capture.log)')
        else:
            unreal.unregister_slate_post_tick_callback(st['handle'])
            with open(os.path.join(OUT, 'done.txt'), 'w') as f:
                f.write('error while ending\n')
            unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
    return None


# NIGHT-FOOTLOCK: console variables set before Play (';' separated, as in pie_capture_react_ingame.py), e.g. a.GSTN.BlendOutFootLock 0
for _cv in [c.strip() for c in os.environ.get('PIE_CAPTURE_CVARS', '').split(';') if c.strip()]:
    unreal.SystemLibrary.execute_console_command(None, _cv)
    _log(f'cvar: {_cv}')
# fthrow-overlord-1: PIE_CAPTURE_PRE_PY=<file.py> is exec'd once before Play (in-memory data for the capture, e.g. fthrow_capture_pre.py)
if os.environ.get('PIE_CAPTURE_PRE_PY'):
    _pre = {}
    try:
        exec(open(os.environ['PIE_CAPTURE_PRE_PY'], encoding='utf-8').read(), _pre)
        _log(_pre.get('_pre_msg', 'pre script run: ' + os.environ['PIE_CAPTURE_PRE_PY']))
    except Exception:  # noqa: BLE001  a broken pre script must not leave the editor idle until the time limit
        _log('ERROR pre script: ' + traceback.format_exc())
        with open(os.path.join(OUT, 'done.txt'), 'w') as _f:
            _f.write('error in the pre script (see capture.log)\n')
        unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
        raise
_log(f'driver loaded: kit {KIT}, button {BUTTON}, out {OUT}')
st['handle'] = unreal.register_slate_post_tick_callback(_tick)
