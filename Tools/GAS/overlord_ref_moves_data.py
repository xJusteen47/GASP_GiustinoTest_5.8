# Owner playtest 2026-11-25: four reference moves on the Overlord, with Smash Ultimate's numbers, "che mi servono per fare playtest":
#   F.S        (Forward Strong)        = Ganondorf's forward smash      (vertical overhead sword slash)
#   N.S        (Neutral Strong)        = Ike's forward tilt             (horizontal forward sword swing, "Swing Out")
#   N.L Aerial (Neutral Light Aerial)  = Ganondorf's neutral aerial     (two kicks, the first carries the victim into the second)
#   N.S Aerial (Neutral Strong Aerial) = Ike's neutral aerial           (sword swung in a circle around the body, "Round Slash")
#   F.S Aerial (Forward Strong Aerial) = Ike's forward aerial           (one-handed overhead arc, from above down to the front)
# Owner 2026-11-30: F.S becomes chargeable, low ergonomics (no turning while it charges), and turns at once on the release, at most ~30 deg
# ("come lo spadone di Monster Hunter"); F.S Aerial = Ike's forward aerial. Both are on the playtest kit too (PLAYTEST_MOVES).
# Notation: docs/notes/notazione-mosse.md. Greybox phase: the poses are capsule placeholders, the numbers are the point.
#
# Pure Python (no `unreal`): the data, the conversions and the per-frame hitbox paths, shared by Tools/GAS/setup_overlord_ref_moves.py (the
# editor script) and the table in docs/notes/overlord-ref-moves.md. `python3 Tools/GAS/overlord_ref_moves_data.py` prints the table.
#
# SOURCES (read 2026-11-25; values copied, not guessed):
#   UFD  = ultimateframedata.com/ganondorf, /ike  (startup, total, landing lag, autocancel, active frames, damage; F.S Aerial and the charge
#          frame read again 2026-11-30)
#   SW   = ssbwiki.com Ganondorf_(SSBU)/Forward_smash, /Neutral_aerial; Ike_(SSBU)/Forward_tilt, /Neutral_aerial (hitbox tables: damage,
#          angle, BKB, KBG, radius, bone offsets, timing "Interruptible" and "Animation length")
#   Where they disagree the SW hitbox table wins for hit numbers (UFD lists Ike's ftilt at 12.5 %, the SSB4 value; SW SSBU says 13.5 %) and
#   UFD wins for landing lag (Ganon nair 10, Ike nair 8). Angles: SW shows them as icons (AngleIcon40 = 40 deg, AngleIcon361 = Sakurai angle).
#
# CONVERSIONS (the project's own, not new):
#   frames    Smash frame f (1-based, 60 fps) = timeline frame f - 1 (0-based, one simulation tick each; montages play at 62.5/60 so timeline
#             frame N shows animation frame N, as the jab and dropkick scripts do). FAF = SW "Interruptible" - 1. Total = SW "Animation length".
#   knockback BKB in cm/s = Smash BKB x 22.5 (UNIT_SCALE of knockback_smash_data.py, the Smash formula of the standard rules); KBG as is.
#   hitstop   Ultimate's hitlag: floor((damage x 0.65 + 6) x hitlag multiplier), at most 30, both fighters (attacker = victim).
#   size      1 Smash unit = UNIT_CM cm. ASSUMPTION (no source gives a unit in cm): the Overlord (~190 cm) is as tall as Ganondorf (~20 units),
#             so 9.5 cm. One number to retune for every reach and radius.
# CHARGE (2026-11-30): F.S holds on Smash frame 14 (UFD "Charge hold is frame 14", SW "Charges between 14-15") for at most 60 frames, with
# Ultimate's smash charge damage x1.4 at full; the direction is locked while it charges and the move stick turns it at once, within CHARGE_STEER
# degrees of where it started, on the one frame after the release (FGSTN_TimelineTrack_ChargeHold + FGSTN_SteerWindow, nothing new in C++).
# The aerials get the same Charge Hold every test-kit aerial has (owner 3A, Tools/GAS/setup_aerial_charge_hold.py: a third into the startup,
# x1, 15 deg steering cone after the release).
# SIMPLIFICATIONS (said, not hidden): Ike's ftilt is the
# "angled forward" variant only; Ganon nair hit 1's knee hitbox has a grounded-victim (55 deg, 50/110 set weight) and an aerial-victim version
# (100 deg, 20/30): the timeline has no per-victim-state hitbox, so it uses the knee hitbox shared by both (70 deg, 20/30); Ganon nair's late
# second hit radii are the summary values of SW (6.0 / 5.3 / 4.5), not read verbatim. Every box is a placeholder path around the Overlord's
# root (capsule centre, 90 cm above the floor), shaped after the Smash hitboxes' bones and offsets, not baked from an animation.
# CENTRED (owner 2026-11-25): every path lies on the character's facing axis (vertical arcs and kicks in the X-Z plane, y = 0; the horizontal
# swing symmetric about it), and the capsule poses are symmetric or cross the facing at the middle of the active frames.
#
# PENETRATION (GSTNParts, 0..15 against a part's hardness; owner 11-23: F.S "penetrazione media"). PROPOSALS for the playtest, the owner decides.
import math

UNIT_SCALE = 22.5
UNIT_CM = 9.5
HITLAG_CAP = 30
SIM_HZ, ANIM_FPS = 62.5, 60.0

# Owner 2026-12-01: sword penetration "media" for now = 3 on every sword move (was FS 6, NS 4, NSAir 4, FSAir 5); N.L Aerial is a kick (2)
PENETRATION = {'FS': 3, 'NS': 3, 'NLAir': 1, 'NSAir': 3, 'FSAir': 3}   # N.L Aerial 1: owner 12-01, only the sword breaks medium armour

# The moves the playtest kit (KIT_Test_Playtest, the one the hub gives at Play) gets; KIT_Test_Overlord gets them all
PLAYTEST_MOVES = ('FS', 'FSAir')

# Charge Hold of the grounded F.S (see CHARGE above). Timeline frames.
FS_CHARGE = {'hold_frame': 13, 'max_hold_frames': 60, 'full_charge_damage_scale': 1.4}
CHARGE_STEER = 30.0          # owner 2026-11-30: "turn al release istantaneo non oltre credo 30 gradi"
# Owner 2026-11-30 17:33: "la rotazione la voglio ma con ergonomia" (while it charges, slowly), reusing the heavy weapon ergonomics of M11 L9:
# SteerRateDegPerSecond (how fast the facing follows the move stick) with its RateScale curve over the steer window. The charge no longer locks
# the direction (bLockDirection off); the window runs from the press to the frame after the release, at CHARGE_TURN_RATE, and on that last frame
# the curve lets one step of CHARGE_STEER degrees through (the instant turn at the release, at most 30 deg from where the charge left it).
CHARGE_TURN_RATE = 60.0      # deg/s while it charges (and in the startup before): low ergonomics, a starting value for the owner to tune
CHARGE_CONE = 180.0          # the slow turn is not capped by a cone around the start; the rate and the charge length cap it
# Aerials: the shared aerial charge of setup_aerial_charge_hold.py (owner 2026-11-25, 3A: every test-kit aerial)
AERIAL_HOLD_FRACTION, AERIAL_MIN_AFTER_RELEASE, AERIAL_MAX_HOLD, AERIAL_STEER = 0.33, 3, 60, 15.0


def aerial_hold_frame(first_active):
    """Same rule as setup_aerial_charge_hold._hold_frame: a third into the startup, at least 1, at least 3 frames before the first active"""
    return max(1, min(int(round(first_active * AERIAL_HOLD_FRACTION)), first_active - AERIAL_MIN_AFTER_RELEASE))


def release_turn_curve(key):
    """F.S: (rate deg/s, [(time 0..1 of the steer window, rate multiplier)]): the charge rate up to hold + 1, then on the release frame
    (hold + 2) a multiplier that makes one 60 Hz step exactly CHARGE_STEER degrees. None for the other moves"""
    c = charge(key)
    if key != 'FS' or not c:
        return None
    h, _mx, _sc, _deg, start, end = c
    span = float(end - start)
    slow_until, release = (h + 1 - start) / span, (h + 2 - start) / span
    burst = CHARGE_STEER * SIM_HZ_EXACT / CHARGE_TURN_RATE
    return CHARGE_TURN_RATE, [(0.0, 1.0), (slow_until, 1.0), ((slow_until + release) / 2.0, burst), (1.0, burst)]


SIM_HZ_EXACT = 60.0          # the fixed simulation tick (owner 2026-11-28: exact 60 Hz)


def charge(key):
    """(hold frame, max hold, damage scale at full, steer degrees, steer start frame, steer end frame or -1) in timeline frames"""
    m = MOVES[key]
    if not m['air']:
        if key != 'FS':
            return None
        h = FS_CHARGE['hold_frame']
        # The release frame is hold + 2: during the hold the combat tick resolves the steer for the next frame and counts it as hold + 1 (the
        # stall is not known yet), so hold + 1 must stay slow; the first frame after the release resolves as hold + 2 (desktop run 2026-11-30)
        return h, FS_CHARGE['max_hold_frames'], FS_CHARGE['full_charge_damage_scale'], CHARGE_CONE, 0, h + 3
    first_active = tl(m['windows'][0][0])
    h = aerial_hold_frame(first_active)
    return h, AERIAL_MAX_HOLD, 1.0, AERIAL_STEER, h + 2, -1   # h + 2: see the grounded F.S above


def hitlag(damage, mult=1.0):
    return min(HITLAG_CAP, int(math.floor((damage * 0.65 + 6.0) * mult)))


def tl(smash_frame):
    """Smash frame (1-based) -> timeline frame (0-based)"""
    return smash_frame - 1


# A hit: (name, damage %, angle deg or 'sakurai', BKB smash, KBG, hitlag multiplier, priority)
# A hitbox window: (first smash frame, last smash frame, path kind, [(hit name, radius units, distance along the path's arm units)])
MOVES = {
    'FS': {
        'name': 'F.S', 'ref': 'Ganondorf forward smash (SSBU)', 'command': 'Command.Strong.Directional', 'air': False,
        'total': 90, 'faf': tl(70),
        'sources': 'SW Ganondorf_(SSBU)/Forward_smash: early hit 29, clean 30-31, interruptible 70, animation 90, all IDs 24 %, '
                   'AngleIcon40, BK 61, KS 75, bone haver; UFD: startup 29, total 69, active 29-31, 24.0, "hits targets above him on frame 29"',
        'hits': {'Early': (24.0, 40.0, 61, 75, 1.0, 1), 'Clean': (24.0, 40.0, 61, 75, 1.0, 1)},
        # vertical arc: the arm (sword) pivots at the hand; angle 90 = straight up, 0 = straight ahead, negative = toward the floor
        'windows': [
            (29, 29, ('vertical', (35.0, 40.0), 80.0, 60.0), [('Early', 4.5, 4.0), ('Early', 4.0, 12.0)]),
            (30, 31, ('vertical', (55.0, 15.0), 45.0, -25.0), [('Clean', 5.0, 6.5), ('Clean', 4.5, 14.5), ('Clean', 4.0, 0.0)]),
        ],
        'landing': None,
    },
    'NS': {
        'name': 'N.S', 'ref': 'Ike forward tilt (SSBU), angled forward', 'command': 'Command.Strong.Neutral', 'air': False,
        'total': 60, 'faf': tl(42),
        'sources': 'SW Ike_(SSBU)/Forward_tilt: hitboxes 12-13, interruptible 42, animation 60, ID 0 13.5 %, Sakurai angle, BK 30, KS 97, '
                   'radius 4.0, bone top, offset 10 -> 24 (a stretched box); UFD: startup 12, total 41, on shield -17',
        'hits': {'Swing': (13.5, 'sakurai', 30, 97, 1.0, 0)},
        # horizontal arc at chest height, CENTRED on the facing (owner 2026-11-25: a crooked swing costs precision): yaw +60 (right) -> -60
        # (left), so the middle of the active frames is straight ahead; the box stretched from 10 to 24 units along the arm
        'windows': [
            (12, 13, ('horizontal', (25.0, 10.0), 60.0, -60.0), [('Swing', 4.0, (10.0, 24.0))]),
        ],
        'landing': None,
    },
    'NLAir': {
        'name': 'N.L Aerial', 'ref': 'Ganondorf neutral aerial (SSBU)', 'command': 'Command.Attack.Neutral', 'air': True,
        'total': 55, 'faf': tl(41),
        'sources': 'UFD: startup 7/17, total 40, landing lag 10, autocancel 1-3 and 37+, active (7-8/9-12)(17-18/19-26), damage '
                   '(7.0/5.25)(12.0/9.5); SW Ganondorf_(SSBU)/Neutral_aerial: hit 1 hip r5.5 55 deg 20/30, knee r5.5 70 deg 20/30, '
                   'knee+6 r4.3; hit 2 kneel r7.8 Sakurai 25/106 H x1.2, animation 55, interruptible 41',
        'hits': {'K1': (7.0, 70.0, 20, 30, 1.0, 0), 'K1Late': (5.25, 70.0, 20, 30, 1.0, 0),
                 'K2': (12.0, 'sakurai', 25, 106, 1.2, 0), 'K2Late': (9.0, 'sakurai', 25, 106, 1.2, 0)},
        # kicks: the leg is the arm, pivot at the hip; angle 0 = straight ahead, negative = down. First kick low, second higher and longer
        'windows': [
            (7, 8, ('fixed', (0.0, -20.0), -35.0), [('K1', 5.5, 0.0), ('K1', 5.5, 4.5), ('K1', 4.3, 9.0)]),
            (9, 12, ('fixed', (0.0, -20.0), -35.0), [('K1Late', 5.5, 0.0), ('K1Late', 5.5, 4.5), ('K1Late', 4.3, 9.0)]),
            (17, 18, ('fixed', (0.0, -10.0), -10.0), [('K2', 6.5, 0.0), ('K2', 7.0, 5.0), ('K2', 7.8, 10.0)]),
            (19, 26, ('fixed', (0.0, -10.0), -10.0), [('K2Late', 4.5, 0.0), ('K2Late', 5.3, 5.0), ('K2Late', 6.0, 10.0)]),
        ],
        # (first smash frame, last smash frame or None = to the end, 'auto' | landing lag frames)
        'landing': [(1, 3, 'auto'), (4, 36, 10), (37, None, 'auto')],
    },
    'NSAir': {
        'name': 'N.S Aerial', 'ref': 'Ike neutral aerial (SSBU)', 'command': 'Command.Strong.Neutral', 'air': True,
        'total': 68, 'faf': tl(60),
        'sources': 'SW Ike_(SSBU)/Neutral_aerial: clean 10-14 7.5 %, late 15-22 6.0 %, AngleIcon80, BK 35, KS 130, bone sword offsets '
                   '5 / 7 / 10.2, radius 4.0 clean, 3.0 late, autocancel 1-2 and 50+, interruptible 60, animation 68; UFD: landing lag 8',
        'hits': {'Clean': (7.5, 80.0, 35, 130, 1.0, 0), 'Late': (6.0, 80.0, 35, 130, 1.0, 0)},
        # a full circle around the body in the vertical plane: from up-front (100) forward, down under, behind and back up
        'windows': [
            (10, 14, ('vertical', (10.0, 10.0), 100.0, -80.0), [('Clean', 4.0, 5.0), ('Clean', 4.0, 7.0), ('Clean', 4.0, 10.2)]),
            (15, 22, ('vertical', (10.0, 10.0), -80.0, -260.0), [('Late', 3.0, 5.0), ('Late', 3.0, 7.0), ('Late', 3.0, 10.2)]),
        ],
        'landing': [(1, 2, 'auto'), (3, 49, 8), (50, None, 'auto')],
    },
    'FSAir': {
        'name': 'F.S Aerial', 'ref': 'Ike forward aerial (SSBU)', 'command': 'Command.Strong.Directional', 'air': True,
        'total': 69, 'faf': tl(52),
        'sources': 'SW Ike_(SSBU)/Forward_aerial (read 2026-11-30): hitboxes 11-15, autocancel 1 and 42-, interruptible 52, animation 69, '
                   'IDs 0-2 13.0 %, AngleIcon30, BK 55, KS 60, radius 5.0, bone sword offsets Y 9.4 / 6.2 / 3.0, H x1.0; '
                   'UFD: startup 11, active 11-15, landing lag 14, 13.0, "Autocancels on frame 42 onward"',
        'hits': {'Slash': (13.0, 30.0, 55, 60, 1.0, 0)},
        # one-handed overhead arc in the vertical plane: the arm pivots at the shoulder (5 units ahead, 12 up of the root) and sweeps from
        # above-front (95) down to the front-low (-30) over the 5 active frames; the sword hitboxes sit 3 / 6.2 / 9.4 units past the hand
        # (arm 5 units), so 8 / 11.2 / 14.4 along the arm
        'windows': [
            (11, 15, ('vertical', (5.0, 12.0), 95.0, -30.0), [('Slash', 5.0, 14.4), ('Slash', 5.0, 11.2), ('Slash', 5.0, 8.0)]),
        ],
        'landing': [(1, 1, 'auto'), (2, 41, 14), (42, None, 'auto')],
    },
}

# Asset names (Tools/GAS/gstn_content.py places them: Characters/Overlord/Moves/Ref)
ASSET = {'FS': 'FSGanon', 'NS': 'NSIke', 'NLAir': 'NLAirGanon', 'NSAir': 'NSAirIke', 'FSAir': 'FSAirIke'}


def arm_angle(path, i, n):
    """The arm angle at sub-frame i of n (0..n-1) of a window: linear from start to end; a 'fixed' path keeps its one angle"""
    if path[0] == 'fixed':
        return path[2]
    a0, a1 = path[2], path[3]
    return a0 if n <= 1 else a0 + (a1 - a0) * i / (n - 1)


def box_at(path, angle_deg, along):
    """(centre (x, y, z) cm in root space, rotator (pitch, yaw) deg that turns the local Z axis along the arm, half length cm).
    along: units along the arm, or (from, to) for a stretched box (a capsule)"""
    (px, pz) = path[1]
    a = math.radians(angle_deg)
    if path[0] == 'horizontal':
        d = (math.cos(a), math.sin(a), 0.0)
        rot = (-90.0, angle_deg)
    else:   # vertical and fixed: in the X-Z plane
        d = (math.cos(a), 0.0, math.sin(a))
        rot = (angle_deg - 90.0, 0.0)
    if isinstance(along, tuple):
        mid, half = (along[0] + along[1]) / 2.0, (along[1] - along[0]) / 2.0
    else:
        mid, half = along, 0.0
    m = mid * UNIT_CM
    return (px + d[0] * m, d[1] * m, pz + d[2] * m), rot, half * UNIT_CM


def window_keys(window):
    """[(hit name, radius cm, half length cm, [(frame from window start, centre, rot)])] of one window"""
    first, last, path, boxes = window
    n = last - first + 1
    out = []
    for hit, radius, along in boxes:
        keys = []
        for i in range(n):
            centre, rot, half = box_at(path, arm_angle(path, i, n), along)
            keys.append((i, centre, rot))
        out.append((hit, radius * UNIT_CM, half, keys))
    return out


def hit_numbers(move, hit):
    damage, angle, bkb, kbg, mult, priority = MOVES[move]['hits'][hit]
    return {'damage': damage, 'angle': angle, 'bkb_cms': round(bkb * UNIT_SCALE, 1), 'kbg': kbg, 'hitstop': hitlag(damage, mult),
            'priority': priority, 'penetration': PENETRATION[move]}


def table():
    rows = []
    for key, m in MOVES.items():
        for first, last, _path, boxes in m['windows']:
            hit = boxes[0][0]
            h = hit_numbers(key, hit)
            rows.append(f"{m['name']:<11} {hit:<7} f{first}-{last} (tl {tl(first)}-{tl(last)})  {h['damage']:>5}%  "
                        f"{h['angle'] if h['angle'] != 'sakurai' else 'Sakurai':>7}  BKB {h['bkb_cms']:>6} cm/s  KBG {h['kbg']:>3}  "
                        f"hitstop {h['hitstop']:>2}  pen {h['penetration']}")
    return rows


if __name__ == '__main__':
    for r in table():
        print(r)
