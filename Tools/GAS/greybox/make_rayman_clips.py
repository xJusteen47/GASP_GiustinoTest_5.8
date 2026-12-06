"""#141 T2 (owner 2026-12-06): the Rayman's move clips, converted from the capsule's.

The Rayman look (ABP_GSTN_GreyboxRayman, a child of the capsule's anim Blueprint) shows a move through the same MoveOverrides /
SequenceMoveOverrides as the capsule: reference montage the driver plays -> clip shown at the montage's time. With empty maps it copied the
driver, and in the dropkick and the stomp the Rayman stood still (owner 2026-12-06: "the feet never come to the chest, the arms never move").

What this script writes (dry run unless GSTN_SAVE=1, like make_capsule_clips.py):
  /Game/GSTN/Greybox/Rayman/AS_GSTN_Rayman_Move_<montage>   one per move with a Rayman pose row (RAYMAN_MOVES), same length as the montage
  /Game/GSTN/Greybox/Rayman/AS_GSTN_Rayman_Seq_<sequence>   one per sequence of a move made of several (the dropkick's startup / air loop /
                                                            land: RAYMAN_ROLES)
  ABP_GSTN_GreyboxRayman MoveOverrides / SequenceMoveOverrides: the Rayman clips; every other move the capsule has a clip for keeps the
                                                            capsule's clip (its limbs move a little), so nothing falls back to a still body.
Report: Saved/Greybox/make_rayman_clips.txt.

Pose language and rig: make_capsule_clips.py (same mannequin skeleton, the Rayman's pieces sit on its bones: torso on the pelvis, head on
'head', hands and feet on hand_* / foot_*). Unlike the capsule the Rayman's hands and feet are its whole body language, so the poses here
are wide: feet to the chest, arms flung out.

Timing. A move is keyed in PHASES, not frames, so an LLM (or the owner) edits a pose without counting frames:
  0 = the clip's start, 1 = the move's first active frame, 2 = the end of the held action (1 + HOLD sim frames), 3 = the clip's end.
The first active frame comes from the move's timeline (TL_ asset whose Montage is this montage: UGSTN_TimelineUtils.GetFirstActiveFrame,
timeline frame N = montage time N / 60 * MontagePlayRate); without one, the row's startup share of the clip. A sequence of a multi-sequence
move is keyed in shares of its own length (0..1) by its role (startup / loop / land, make_capsule_clips.segment_role).

The clips are blocking for the owner's review (frame sheets) and his retouches in the Sequencer; a move made for the prototype from now on has
its Rayman montage directly as the timeline's Montage and does not pass through here.
"""
import os
import sys
import time

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import make_capsule_clips as mcc  # noqa: E402  (pose language, rig, montage scan; importing it runs nothing)

DIR = '/Game/GSTN/Greybox/Rayman'
RAYMAN_ABP = '/Game/GSTN/Greybox/ABP_GSTN_GreyboxRayman'
FPS = mcc.FPS
SIM_HZ = 60.0
SAVE = mcc.SAVE
OUT = unreal.Paths.project_saved_dir() + 'Greybox/make_rayman_clips.txt'
# RAYMAN_ONLY="dropkick,dair" rebuilds only the rows whose pattern is listed (the others keep their clip on disk and in the map)
ONLY = [s.strip().lower() for s in os.environ.get('RAYMAN_ONLY', '').split(',') if s.strip()]

lines = []
errors = []


def p(*a):
    lines.append(' '.join(str(x) for x in a))


def fail(msg):
    errors.append(msg)
    p('ERROR', msg)


# The shared helpers (rig, write_clip, montage scan) report into this script's report
mcc.p = p
mcc.fail = fail


# ------------------------------------------------------------------------------------------------------------------------ feet IK
# The Rayman draws no knees, only the feet, so a pose may place a foot directly: 'foot_l' / 'foot_r' = (forward, up) in cm from the hip, in
# the body's frame (it turns with tilt / lean). resolve() turns it into leg / knee angles before the clip is keyed (v2, owner review of v1:
# "the feet reach the hips, not the chest": angles alone left them low). The knee may bend the wrong way on the hidden skeleton: only the
# foot sphere shows, and the foot then travels up IN FRONT of the body instead of swinging behind it.
THIGH_CM, CALF_CM = 45.0, 45.0


def leg_ik(forward, up, thigh=None, calf=None):
    """(leg, knee) degrees for a foot at (forward, up) cm from the hip in the body frame (make_capsule_clips angle convention)"""
    import math
    l1, l2 = thigh or THIGH_CM, calf or CALF_CM
    dist = max(abs(l1 - l2) + 1.0, min(l1 + l2 - 0.5, math.hypot(forward, up)))
    phi = math.degrees(math.atan2(forward, -up))  # angle from straight down, forward positive
    alpha = math.degrees(math.acos(max(-1.0, min(1.0, (l1 * l1 + dist * dist - l2 * l2) / (2.0 * l1 * dist)))))
    leg = phi + alpha  # natural knee (foot behind the knee line)
    if leg > 175.0:
        leg = phi - alpha  # thigh would go up behind the body: keep it in front, knee bent the other way (hidden)
    # calf direction from the knee to the foot
    kx, kz = l1 * math.sin(math.radians(leg)), -l1 * math.cos(math.radians(leg))
    calf_dir = math.degrees(math.atan2(forward - kx, -(up - kz)))
    knee = leg - calf_dir
    while knee > 180.0:
        knee -= 360.0
    while knee < -180.0:
        knee += 360.0
    return leg, knee


# Hands the same way (v3, sword capture 6-12: angles left the hands inside the head and beside the grip): 'hand_l' / 'hand_r' =
# (forward, right, up) in cm from the pelvis in the chest's frame. Solved numerically on the same forward kinematics make_capsule_clips
# keys (Rig.own_world: arm = swing about right after the hang / out turn about forward; the elbow bends the reference forearm about right,
# then the arm's turn carries it), so the solved hand lands where asked within a centimetre or two (twist / lean move the chest only).
# Defaults for the mannequin (A pose, arms ~47 deg off vertical); measure_arm() reads the rig at run time.
_A = 47.0
ARM = {'shoulder_l': (0.0, -17.0, 50.0), 'shoulder_r': (0.0, 17.0, 50.0), 'upper': 29.0, 'lower': 29.0,
       'u0_l': (0.0, -0.731, -0.682), 'u0_r': (0.0, 0.731, -0.682), 'f0_l': (0.0, -0.731, -0.682), 'f0_r': (0.0, 0.731, -0.682),
       'swing': -1.0, 'hang_l': 32.1, 'hang_r': -32.1, 'toward_l': 1.0, 'toward_r': -1.0}
_F, _R = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)


def arm_fk(side, arm, out, elbow):
    """Hand (forward, right, up) from the pelvis for the pose angles, in the reference chest frame"""
    turn = mcc.qmul(mcc.quat_axis(_R, ARM['swing'] * arm), mcc.quat_axis(_F, ARM['hang_' + side] - ARM['toward_' + side] * out))
    upper = mcc.qrot(turn, ARM['u0_' + side])
    fore = mcc.qrot(turn, mcc.qrot(mcc.quat_axis(_R, ARM['swing'] * elbow), ARM['f0_' + side]))
    sh = ARM['shoulder_' + side]
    return tuple(sh[i] + upper[i] * ARM['upper'] + fore[i] * ARM['lower'] for i in range(3))


def arm_ik(side, forward, right, up):
    """(arm, out, elbow) degrees that put the hand at (forward, right, up): the elbow from the reach (law of cosines), a coarse grid of arm
    and out, then a pattern search of all three on arm_fk"""
    import math
    target = (forward, right, up)
    err = lambda q: sum((a - b) ** 2 for a, b in zip(arm_fk(side, *q), target)) + 1e-4 * q[2] * q[2]
    sh = ARM['shoulder_' + side]
    l1, l2 = ARM['upper'], ARM['lower']
    reach = math.sqrt(sum((target[i] - sh[i]) ** 2 for i in range(3)))
    if reach > l1 + l2:
        p('WARNING hand_%s %s is %.1f cm from the shoulder, the arm reaches %.1f: the hand stops short' % (side, target, reach, l1 + l2))
    dist = max(abs(l1 - l2) + 1.0, min(l1 + l2 - 0.5, math.sqrt(sum((target[i] - sh[i]) ** 2 for i in range(3)))))
    elbow = 180.0 - math.degrees(math.acos(max(-1.0, min(1.0, (l1 * l1 + l2 * l2 - dist * dist) / (2.0 * l1 * l2)))))
    best, best_err = None, None
    for arm in range(-180, 181, 15):
        for out in range(-60, 91, 15):
            q = [float(arm), float(out), elbow]
            e = err(q)
            if best_err is None or e < best_err:
                best, best_err = q, e
    step = 8.0
    while step > 0.05:
        moved = False
        for i in range(3):
            for d in (step, -step):
                q = list(best)
                q[i] += d
                q[2] = max(0.0, min(150.0, q[2]))
                e = err(q)
                if e < best_err:
                    best, best_err, moved = q, e, True
        if not moved:
            step *= 0.5
    if best[0] > 180.0:
        best[0] -= 360.0
    return best[0], best[1], best[2]


def measure_arm(rig):
    """ARM from the rig's reference pose and its signs (component space; forward / right / up are the rig's character axes)"""
    try:
        t = lambda b: rig.cs[b].translation
        comp = lambda v: (v.x * rig.fwd[0] + v.y * rig.fwd[1] + v.z * rig.fwd[2], v.x * rig.right[0] + v.y * rig.right[1] + v.z * rig.right[2],
                          v.x * rig.up[0] + v.y * rig.up[1] + v.z * rig.up[2])
        unit = lambda v: tuple(c / max(1e-6, (v[0] ** 2 + v[1] ** 2 + v[2] ** 2) ** 0.5) for c in v)
        for side in ('l', 'r'):
            ARM['shoulder_' + side] = comp(t('upperarm_' + side) - t('pelvis'))
            ARM['u0_' + side] = unit(comp(t('lowerarm_' + side) - t('upperarm_' + side)))
            ARM['f0_' + side] = unit(comp(t('hand_' + side) - t('lowerarm_' + side)))
            ARM['hang_' + side] = rig.hang[side]
            ARM['toward_' + side] = rig.toward[side]
        ARM['upper'] = (t('lowerarm_l') - t('upperarm_l')).length()
        ARM['lower'] = (t('hand_l') - t('lowerarm_l')).length()
        ARM['swing'] = rig.s_swing
        p('arm from the rig:', {k: (tuple(round(x, 2) for x in v) if isinstance(v, tuple) else round(v, 2)) for k, v in ARM.items()})
    except Exception as exc:
        p('arm from the rig failed, mannequin defaults kept:', exc)


def unwrap(keys):
    """Solved swing angles kept within 180 deg of the previous key's, so the blend between two keys takes the short way round (an IK
    answer of -182 after +150 would swing the arm a whole turn backwards)"""
    out, last = [], {}
    for frame, pose in keys:
        pose = dict(pose)
        for k in ('arm_l', 'arm_r', 'leg_l', 'leg_r'):
            if k in pose and k in last:
                while pose[k] - last[k] > 180.0:
                    pose[k] -= 360.0
                while pose[k] - last[k] < -180.0:
                    pose[k] += 360.0
            if k in pose:
                last[k] = pose[k]
            else:
                last[k] = 0.0
        out.append((frame, pose))
    return out


def resolve(pose):
    """A pose with foot_* / hand_* places replaced by angles"""
    out = dict(pose)
    for side in ('l', 'r'):
        place = out.pop('foot_' + side, None)
        if place is not None:
            out['leg_' + side], out['knee_' + side] = leg_ik(*place)
        place = out.pop('hand_' + side, None)
        if place is not None:
            out['arm_' + side], out['out_' + side], out['elbow_' + side] = arm_ik(side, *place)
    return out


# ------------------------------------------------------------------------------------------------------------------------- poses
# make_capsule_clips pose keys (degrees about the character's axes): lean/tilt (+ forward), leg (+ knee forward), knee (+ foot back),
# arm (+ hand forward; 90 = pointing ahead, 180 = overhead), out (+ arm away from the body), elbow (+ bent), head (+ looks down).
AIR = mcc.AIR_A
IDLE = mcc.IDLE

# Dropkick (owner: "the feet come to the chest in the windup, then both go out"). Hitboxes: sweet spot on both soles, legs together
# (setup_dropkick_hitboxes.py), so the feet travel together and end in line with the lying body.
# v2 (review of v1): feet placed by IK at the chest, in front of the 18 cm torso; on the kick the legs level with the body (v1 had them
# ~20 deg above it, over the hitboxes) and the arms straight past the head.
DK_TUCK = {'lean': -15, 'head': 12, 'foot_l': (30, 34), 'foot_r': (32, 30),
           'arm_l': 110, 'arm_r': 110, 'out_l': 40, 'out_r': 40, 'elbow_l': 60, 'elbow_r': 60}
DK_COIL = {'tilt': -30, 'lean': -15, 'head': 18, 'foot_l': (26, 42), 'foot_r': (28, 38),
           'arm_l': 140, 'arm_r': 140, 'out_l': 45, 'out_r': 45, 'elbow_l': 40, 'elbow_r': 40}
# Lying back, legs straight ahead level with the body, arms straight back past the head: one line from the soles to the hands
DK_KICK = {'tilt': -72, 'lean': -25, 'head': 25, 'leg_l': -5, 'knee_l': 0, 'leg_r': -9, 'knee_r': 0,
           'arm_l': 175, 'arm_r': 175, 'out_l': 18, 'out_r': 18, 'elbow_l': 0, 'elbow_r': 0}
DK_KICK_B = dict(DK_KICK, knee_l=12, knee_r=8, out_l=28, out_r=28, arm_l=168, arm_r=168)
DK_LAND = dict(DK_KICK, tilt=-55, lean=-10, leg_l=50, knee_l=80, leg_r=55, knee_r=85, arm_l=95, arm_r=95, out_l=65, out_r=65, elbow_l=30,
               elbow_r=30)

# Stomp = the Overlord's down air (owner: "the knees come up, then the feet go down", the arms balance): both feet pulled up to the chest
# with the arms overhead, then both feet driven straight down with the arms flung out to the sides
ST_TUCK = {'lean': 8, 'head': 15, 'foot_l': (24, 30), 'foot_r': (24, 30),
           'arm_l': 165, 'arm_r': 165, 'out_l': 22, 'out_r': 22, 'elbow_l': 30, 'elbow_r': 30}
ST_COIL = dict(ST_TUCK, lean=14, head=22, foot_l=(22, 38), foot_r=(22, 38), arm_l=175, arm_r=175, out_l=15, out_r=15, elbow_l=20,
               elbow_r=20)
ST_STOMP = {'lean': -4, 'head': 25, 'leg_l': -4, 'knee_l': 0, 'leg_r': -4, 'knee_r': 0,
            'arm_l': 40, 'arm_r': 40, 'out_l': 85, 'out_r': 85, 'elbow_l': 10, 'elbow_r': 10}
ST_STOMP_B = dict(ST_STOMP, arm_l=30, arm_r=30, out_l=95, out_r=95, knee_l=6, knee_r=6)
# Its landings: a deep crouch over the feet, arms out wide, then up
ST_LAND = {'drop': 28, 'lean': 28, 'head': -8, 'leg_l': 70, 'knee_l': 110, 'leg_r': 70, 'knee_r': 110,
           'arm_l': 35, 'arm_r': 35, 'out_l': 75, 'out_r': 75, 'elbow_l': 20, 'elbow_r': 20}
ST_LAND_B = dict(ST_LAND, drop=12, lean=12, leg_l=35, knee_l=55, leg_r=35, knee_r=55, out_l=55, out_r=55)

# Overlord sword moves (setup_overlord_ref_moves.py; their montages play the capsule's clips, keyed in 60 fps frames). Same keys and timing
# as the capsule's, but the Rayman's hands meet on the body's axis: the hitboxes and the greybox sword of these moves are centred
# (gstn.Greybox.SwordCentredMoves), and with the capsule's arms the sword was drawn between two hands a torso apart (owner review 6-12).
# out -30 crosses the arm in from the 15 deg hang so the hand reaches the middle (shoulders ~17 cm off the axis, arm ~58 cm).
GRIP_IN = -30
# v3: hands placed on the grip (hand_* in cm from the pelvis; head centre ~73 cm above it, radius 18, torso radius 18): overhead in front
# of the head's top, never inside it; a low guard in front of the hips from the first frame to the last, since the sword shows for the
# whole montage (the capsule's keys started and ended in the rest pose: the sword hung alone ~0.4 s).
# v4 (capture v3: on the grip everywhere, but the raised hands sat 6-7 cm inside the head): the mannequin's arm reaches 49 cm from a
# shoulder ~41 cm over the pelvis, so a hand cannot go over the 36 cm head; the raised grip is in front of the forehead instead, and the
# F.S Aerial's cocked hand behind the right shoulder. arm_ik logs any target out of reach.
GUARD_2H = {'hand_l': (26, -2, 8), 'hand_r': (26, 2, 8)}
FS_UP = dict({'lean': -12, 'drop': 4, 'head': -10}, hand_l=(30, -3, 70), hand_r=(30, 3, 70))
FS_CHOP = {'lean': 30, 'drop': 14, 'fwd': 12, 'arm_l': 35, 'arm_r': 35, 'out_l': GRIP_IN, 'out_r': GRIP_IN, 'elbow_l': 5, 'elbow_r': 5,
           'leg_l': 35, 'knee_l': 30, 'leg_r': -20, 'knee_r': 20}
FS_GUARD = dict(GUARD_2H, lean=6)
AIR_GUARD = dict(AIR, hand_r=(28, 4, 14), arm_l=10, out_l=55, elbow_l=30)
FAIR_COCK = dict(AIR, hand_r=(-10, 22, 80), arm_l=10, out_l=55, lean=-14, twist=15)
FAIR_TOP = dict(AIR, hand_r=(30, 4, 68), arm_l=0, out_l=60, lean=-6)
FAIR_FRONT = dict(AIR, hand_r=(40, 2, 46), arm_l=-10, out_l=60, lean=10)
FAIR_LOW = dict(AIR, hand_r=(28, 2, 10), arm_l=-20, out_l=65, lean=22, twist=-10, leg_l=60, leg_r=35)

# Rows keyed in frames of the montage's own clip: (name contains, fps of the frames, [(frame, pose)]). Checked before RAYMAN_MOVES.
RAYMAN_TIMED = [
    ('overlordref_fsair', 60.0, [(0, AIR), (3, AIR_GUARD), (6, FAIR_COCK), (9, FAIR_TOP), (11, FAIR_FRONT), (13, FAIR_LOW), (28, FAIR_LOW),
                                 (48, AIR_GUARD), (69, AIR_GUARD)]),
    ('overlordref_fs', 60.0, [(0, IDLE), (3, FS_GUARD), (13, FS_UP), (27, dict(FS_UP, lean=-16)), (31, FS_CHOP), (52, FS_CHOP), (70, FS_GUARD),
                              (90, FS_GUARD)]),
]

# Spin (owner 2026-12-06: "arms open and feet together"). Not a move: the spin is a procedural turn with no montage, so the pose is a
# state pose (UGSTN_GreyboxAnimInstance::StatePoses) shown while the owner has the tag, looped
SPIN_A = {'head': -5, 'leg_l': 0, 'knee_l': 0, 'leg_r': 0, 'knee_r': 0, 'in_l': 7, 'in_r': 7,
          'arm_l': 0, 'arm_r': 0, 'out_l': 78, 'out_r': 78, 'elbow_l': 0, 'elbow_r': 0}
SPIN_B = dict(SPIN_A, out_l=84, out_r=84, head=-2)

# State poses: (gameplay tag, clip name, frames at 30 fps, [(share, pose)], blend frames at 60 fps). Written into the Rayman ABP's StatePoses
RAYMAN_STATES = [
    ('Combat.State.Spinning', 'AS_GSTN_Rayman_State_Spin', 20, [(0.0, SPIN_A), (0.5, SPIN_B), (1.0, SPIN_A)], 4.0),
]

# Rows: (name contains, startup share without a timeline, HOLD sim frames, [(phase, pose)]). First matching row wins: specific first.
RAYMAN_MOVES = [
    ('dairland', 0.05, 6, [(0.0, ST_STOMP), (1.0, ST_LAND), (2.0, ST_LAND), (2.6, ST_LAND_B), (3.0, IDLE)]),
    ('dropkick', 0.4, 10, [(0.0, AIR), (0.45, DK_TUCK), (0.8, DK_COIL), (1.0, DK_KICK), (2.0, DK_KICK_B), (2.5, DK_LAND), (3.0, AIR)]),
    ('dair', 0.4, 8, [(0.0, AIR), (0.4, ST_TUCK), (0.85, ST_COIL), (1.0, ST_STOMP), (2.0, ST_STOMP_B), (2.5, ST_TUCK), (3.0, AIR)]),
]

# Multi-sequence moves: role -> [(share of the sequence, pose)]. The loop repeats in the air while the move falls.
RAYMAN_ROLES = {
    'dropkick': {
        'startup': [(0.0, AIR), (0.45, DK_TUCK), (0.8, DK_COIL), (1.0, DK_KICK)],
        'loop': [(0.0, DK_KICK), (0.5, DK_KICK_B), (1.0, DK_KICK)],
        'land': [(0.0, DK_KICK), (0.2, DK_LAND), (1.0, IDLE)],
    },
}


def timed_for(name):
    low = name.lower()
    for row in RAYMAN_TIMED:
        if row[0] in low:
            return row
    return None


def timed_keys(frames, fps, keyed):
    """[(clip frame, pose)] from keys in frames at fps (the clip runs at FPS over the same time)"""
    return share_keys(frames, [(min(1.0, f / fps * FPS / float(frames)), pose) for f, pose in keyed])


def row_for(name):
    low = name.lower()
    for row in RAYMAN_MOVES:
        if row[0] in low:
            return row
    return None


def wanted(pattern):
    return not ONLY or pattern in ONLY


# ------------------------------------------------------------------------------------------------------------------------ timing
def first_active_by_montage():
    """montage path -> earliest first active frame in clip seconds, from every TL_ asset that plays it"""
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    reg.search_all_assets(True)
    out = {}
    for data in reg.get_assets_by_path('/Game/GSTN', recursive=True):
        if str(data.asset_class_path.asset_name) != 'GSTN_CombatTimeline':
            continue
        try:
            asset = data.get_asset()
            tl = asset.get_editor_property('data')
            montage = tl.get_editor_property('montage')
            if not montage:
                continue
            first = unreal.GSTN_TimelineUtils.get_first_active_frame(tl)
            if first <= 0:
                continue
            rate = float(tl.get_editor_property('montage_play_rate')) or 1.0
            seconds = first / SIM_HZ * rate
            key = montage.get_path_name().split('.')[0]
            if key not in out or seconds < out[key][0]:
                out[key] = (seconds, rate, str(data.asset_name))
        except Exception as exc:
            p('timeline', data.asset_name, 'unreadable:', exc)
    return out


def phase_keys(frames, active_frame, hold_frames, phases):
    """[(frame, pose)] from [(phase, pose)]: 0 start, 1 first active, 2 first active + hold, 3 end (piecewise linear)"""
    a = min(max(1, active_frame), frames - 2)
    b = min(max(a + 1, a + hold_frames), frames - 1)
    marks = [0.0, float(a), float(b), float(frames)]
    out = []
    for phase, pose in phases:
        i = min(int(phase), 2)
        f = marks[i] + (marks[i + 1] - marks[i]) * (phase - i)
        f = int(round(f))
        if out and f <= out[-1][0]:
            f = out[-1][0] + 1
        if out and f >= frames and out[-1][0] >= frames:
            out[-1] = (frames, pose)  # a clip too short for every key: the later key wins the last frame
            continue
        out.append((min(f, frames), pose))
    if out[-1][0] < frames:
        out.append((frames, out[-1][1]))
    return out


def share_keys(frames, shares):
    out = []
    for share, pose in shares:
        f = int(round(share * frames))
        if out and f <= out[-1][0]:
            f = out[-1][0] + 1
        out.append((min(f, frames), pose))
    return out


# ------------------------------------------------------------------------------------------------------------------------- build
def existing_capsule_clip(name):
    path = '%s/%s' % (mcc.DIR, name)
    return unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None


_written = {}


def write_once(rig, name, frames, loop, keys):
    """mcc.write_clip, once per clip name in a run. A clip's name comes from its montage or sequence name only, and some are met more than
    once: the dropkick variants share AS_OverlordDropkick_Land (and K7/K8 reuse K6's settle and loop), and the DAir V7/V8/V10 montages
    exist in two folders. Writing the same name again deletes the asset already in the maps, whose Python object then dies ("ObjectInstance
    is null" when the maps are set). Same frames and keys: the first clip is reused; different ones cannot share one name, so it fails."""
    sig = (frames, bool(loop), tuple(k[0] for k in keys))
    if name in _written:
        clip, first_sig = _written[name]
        if first_sig != sig:
            fail('%s is wanted twice with different timing (%s, then %s): one name cannot hold both' % (name, first_sig, sig))
        else:
            p('clip', name, 'already written in this run: reused')
        return clip
    clip = mcc.write_clip(rig, name, frames, loop, unwrap([(f, resolve(pose)) for f, pose in keys]), folder=DIR)
    _written[name] = (clip, sig)
    return clip


def run():
    p('make_rayman_clips', time.strftime('%Y-%m-%d %H:%M:%S'), 'SAVE' if SAVE else 'DRY RUN', 'only', ONLY or 'all')
    mannequin = unreal.EditorAssetLibrary.load_asset(mcc.MANNEQUIN)
    rig = mcc.Rig(mannequin.get_editor_property('skeleton'))
    measure_arm(rig)
    actives = first_active_by_montage()
    p('timelines with a montage and an active frame:', len(actives))
    overrides, sequence_overrides = {}, {}
    covered = set()
    made = 0
    for path in mcc.find_montages():
        montage = unreal.EditorAssetLibrary.load_asset(path)
        name = montage.get_name()
        row = row_for(name)
        sequences = mcc.segment_sequences(montage)
        length = montage.get_play_length()
        frames = max(3, int(round(length * FPS)))
        timed = timed_for(name)
        if timed and wanted(timed[0]) and len(sequences) <= 1:
            keys = timed_keys(frames, timed[1], timed[2])
            overrides[montage] = write_once(rig, 'AS_GSTN_Rayman_Move_' + name, frames, False, keys)
            made += 1
            played = mcc.first_segment_sequence(montage)
            if played and played not in sequence_overrides:
                sequence_overrides[played] = overrides[montage]
                covered.add(played.get_path_name().split('.')[0])
            p('move', name, 'timed row', timed[0], 'frames', frames, 'keys', [k[0] for k in keys])
            continue
        if row and not wanted(row[0]):
            row = None
            existing = '%s/AS_GSTN_Rayman_Move_%s' % (DIR, name)
            if unreal.EditorAssetLibrary.does_asset_exist(existing):
                overrides[montage] = unreal.load_asset(existing)
                for sequence in sequences if len(sequences) > 1 else []:
                    seq_path = '%s/AS_GSTN_Rayman_Seq_%s' % (DIR, sequence.get_name())
                    if unreal.EditorAssetLibrary.does_asset_exist(seq_path):
                        sequence_overrides[sequence] = unreal.load_asset(seq_path)
                        covered.add(sequence.get_path_name().split('.')[0])
                p('move', name, 'keeps its Rayman clips (not in RAYMAN_ONLY)')
                continue
        if not row:
            # No Rayman pose yet: the capsule's clip (or the greybox clip the montage itself plays)
            played = mcc.first_segment_sequence(montage)
            clip = played if played and played.get_name().startswith('AS_GSTN_Greybox_') else existing_capsule_clip('AS_GSTN_Greybox_Move_' + name)
            if clip:
                overrides[montage] = clip
            for sequence in sequences if len(sequences) > 1 else []:
                seq_clip = existing_capsule_clip('AS_GSTN_Greybox_Seq_' + sequence.get_name())
                if seq_clip:
                    sequence_overrides[sequence] = seq_clip
                    covered.add(sequence.get_path_name().split('.')[0])
            p('move', name, 'capsule clip', clip.get_name() if clip else 'none (copies the driver)')
            continue
        pattern, startup_share, hold, phases = row
        key = path.split('.')[0]
        if key in actives:
            seconds, rate, tl_name = actives[key]
            active = int(round(seconds * FPS))
            source = 'timeline %s (rate %.2f)' % (tl_name, rate)
        else:
            active = int(round(frames * startup_share))
            source = 'startup share %.2f (no timeline found)' % startup_share
        hold_clip = max(1, int(round(hold / SIM_HZ * (actives[key][1] if key in actives else 1.0) * FPS)))
        keys = phase_keys(frames, active, hold_clip, phases)
        overrides[montage] = write_once(rig, 'AS_GSTN_Rayman_Move_' + name, frames, False, keys)
        made += 1
        p('move', name, 'row', pattern, 'frames', frames, 'first active', active, 'from', source, 'keys', [k[0] for k in keys])
        if len(sequences) > 1 and pattern in RAYMAN_ROLES:
            for index, sequence in enumerate(sequences):
                role = mcc.segment_role(sequence.get_name(), index, len(sequences))
                shares = RAYMAN_ROLES[pattern].get(role)
                if not shares:
                    fail('%s: no Rayman keys for role %s of %s' % (pattern, role, sequence.get_name()))
                    continue
                seq_frames = max(2, int(round(sequence.get_play_length() * FPS)))
                seq_keys = share_keys(seq_frames, shares)
                sequence_overrides[sequence] = write_once(rig, 'AS_GSTN_Rayman_Seq_' + sequence.get_name(), seq_frames, role == 'loop', seq_keys)
                covered.add(sequence.get_path_name().split('.')[0])
                made += 1
                p('  segment', sequence.get_name(), 'role', role, 'frames', seq_frames, 'keys', [k[0] for k in seq_keys])
        elif len(sequences) > 1:
            fail('%s has %d sequences but RAYMAN_ROLES has no %s entry: its segments would show the montage clip' % (name, len(sequences), pattern))
        else:
            played = mcc.first_segment_sequence(montage)
            if played and played not in sequence_overrides:
                sequence_overrides[played] = overrides[montage]
                covered.add(played.get_path_name().split('.')[0])
    # Sequences played as dynamic montages (the Playtest jab): the capsule's clip for each
    for path in mcc.find_sequences(covered):
        sequence = unreal.EditorAssetLibrary.load_asset(path)
        clip = existing_capsule_clip('AS_GSTN_Greybox_Seq_' + sequence.get_name()) if sequence else None
        if clip:
            sequence_overrides[sequence] = clip
            p('sequence', sequence.get_name(), 'capsule clip', clip.get_name())
    states = []
    for tag_name, clip_name, frames, shares, blend in RAYMAN_STATES:
        clip = write_once(rig, clip_name, frames, True, share_keys(frames, shares))
        made += 1
        tag = unreal.GameplayTag()
        tag.import_text('(TagName="%s")' % tag_name)  # 5.9 Python: no request_gameplay_tag (setup_aerial_charge_hold.py)
        entry = unreal.GSTN_GreyboxStatePose()
        entry.set_editor_property('tag', tag)
        entry.set_editor_property('clip', clip)
        entry.set_editor_property('blend_frames', blend)
        states.append(entry)
        p('state pose', tag_name, '->', clip_name, 'frames', frames)
    write_overrides(overrides, sequence_overrides, states)
    p('Rayman clips written:', made, '| move overrides', len(overrides), '| sequence overrides', len(sequence_overrides), '| state poses',
      len(RAYMAN_STATES))
    p('RESULT:', 'PASS' if not errors else 'FAIL (%d errors)' % len(errors))


def write_overrides(overrides, sequence_overrides, states):
    bp = unreal.EditorAssetLibrary.load_asset(RAYMAN_ABP)
    if not bp:
        fail('%s missing: run setup_greybox_assets.py steps rayman, rayman_abp first' % RAYMAN_ABP)
        return
    cdo = unreal.get_default_object(unreal.BlueprintEditorLibrary.generated_class(bp))
    # Replaced, not merged: the maps are generated (this script is their only writer), so a renamed or removed move does not linger
    cdo.set_editor_property('move_overrides', dict(overrides))
    cdo.set_editor_property('sequence_move_overrides', dict(sequence_overrides))
    cdo.set_editor_property('state_poses', states)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    if SAVE:
        unreal.EditorAssetLibrary.save_asset(RAYMAN_ABP, only_if_is_dirty=False)


def main():
    try:
        run()
    except Exception as exc:
        import traceback
        fail('exception: %s' % exc)
        p(traceback.format_exc())
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    print('[make_rayman_clips] %s, report %s' % ('PASS' if not errors else 'FAIL %d: %s' % (len(errors), errors[0][:160]), OUT))


if __name__ != 'make_rayman_clips':
    main()
