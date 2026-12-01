# Owner 2026-11-30: the Overlord's neutral special (N.Sp) is a shockwave launched by a sword swing.
#   "Neutral special deve fare un'onda d'urto orizzontale che cresce leggermente nel tempo. Deve farla verticale se si preme giu durante lo
#    startup. (Questo non e un crouched neutral special!) Si puo caricare e direzionare in modo simile al forward smash. L'animazione di carica
#    da abbassato e presente in modo da aiutare a distinguere quale si fa." + "l'onda d'urto parte da uno swing della spada" + "lo swing
#    verticale parte dal basso, non dall'alto". Visual reference: Pokken (project thread upload riferimento-onda-urto.jpeg).
#   Card 2026-11-30, choice B: the charge grows the damage (x1.4, as the F.S) AND the size of the wave (x1.5 at a full hold).
#
# How it is built (data only, on the machinery that exists):
#   H  = GA_Overlord_RefNSpWaveH, Command.Special.Neutral on the ground: side swing, a wide low wave along the floor.
#   V  = GA_Overlord_RefNSpWaveV, the rising swing from a crouched charge pose: a tall narrow wave, launching higher.
#   "Giu" = the crouch button (pad L, Input.Button.Crouch: in this 3D game the stick's down is a direction to walk, the crouch is a button). Its
#   PRESS during H's startup (the charge too) is the kit command Command.Special.WaveVertical (a slot the kit adds: a plain crouch press); H opens
#   a cancel window into it and a Tags window with WAVE_STARTUP_TAG over the same frames, and the kit binds the command to V only while that tag is
#   up, so the crouch press does nothing anywhere else. Crouch HELD before the special press stays the crouched neutral special (another command).
#   Charge and aim: the F.S's (Tools/GAS/overlord_ref_moves_data.py CHARGE): Charge Hold on the special button; while it charges the move stick
#   turns it slowly (CHARGE_TURN_RATE, owner 17:33), and on the release it turns at once by at most CHARGE_STEER degrees.
#   Switching to V (owner 2026-11-30: "fai si che la carica valga per entrambi allo stesso tempo come opzione, che a livello di bilanciamento non so.
#   Dai inoltre un periodo iniziale dove la carica vale per entrambi a prescindere, in modo che non siano richiesti input di crouch frame perfect"):
#   H's cancel window into V carries H's progress (FGSTN_TimelineTrack_CancelWindow::bCarryProgress = CARRY_PROGRESS): V begins on the frame that
#   matches H's (hold frame onto hold frame) with the charge already built, and holds only the rest. Off, V restarts from zero, except inside the
#   grace: a crouch within CARRY_GRACE_FRAMES of H's start carries anyway.
#   The wave: a GSTNProjectile shot (UGSTN_ProjectileDefinition) fired by a Fire Projectile action on the swing's Event key; it flies straight,
#   pierces (one hit per victim), grows linearly to GROWTH over its life (FGSTN_ProjectileParams::ShapeEndScale) and takes the charge
#   (FGSTN_ProjectileShotSpec::bApplyMoveCharge, FullChargeSizeScale). Its box is drawn as a box (AGSTN_Projectile::InitVisualShape).
#
# PLACEHOLDER numbers (greybox phase, the owner judges in game; no Smash move to copy: tuned to read well on the capsule). Timeline frames 0-based,
# one per simulation tick (60 Hz). Sizes in cm around the capsule centre (90 cm above the floor). Pure Python: python3 prints the table.
import math

UNIT_SCALE = 22.5           # Smash BKB -> cm/s (knockback_smash_data.py)
HITLAG_CAP = 30
SIM_HZ, ANIM_FPS = 62.5, 60.0

COMMAND_H = 'Command.Special.Neutral'
COMMAND_V = 'Command.Special.WaveVertical'
SPECIAL_BUTTON, SPECIAL_LAYOUT = 'Input.Button.Special', 'Combat.Special'
CROUCH_BUTTON = 'Input.Button.Crouch'
WAVE_STARTUP_TAG = 'Overlord.State.WaveStartup'
KEY_FIRE = 'Overlord.Key.Wave.Fire'

CHARGE_MAX_HOLD = 60
CHARGE_DAMAGE_SCALE = 1.4    # owner choice B, as the F.S
CHARGE_SIZE_SCALE = 1.5      # owner choice B
CHARGE_STEER = 30.0          # the F.S's turn on the release
# Owner 2026-11-30 17:33: the charge turns too, slowly ("con ergonomia, stessa cosa per neutral special"): the F.S's values, not locked
CHARGE_TURN_RATE = 60.0      # deg/s while it charges (overlord_ref_moves_data.CHARGE_TURN_RATE)
CHARGE_CONE = 180.0          # the slow turn has no cone; the rate and the charge length cap it (overlord_ref_moves_data.CHARGE_CONE)
SIM_HZ_EXACT = 60.0
CARRY_PROGRESS = False       # owner 2026-11-30: an option, balance unknown (True = V always keeps H's charge and startup progress)
CARRY_GRACE_FRAMES = 12      # 0.2 s from H's start: the crouch carries anyway, no frame-perfect press needed
GROWTH = 1.5                # "cresce leggermente nel tempo": half again as big at the end of its life
PENETRATION = 3             # owner 2026-12-01: sword penetration "media" (was 4)

# (total, FAF, charge hold frame, fire frame = the swing crosses the facing, the wave leaves)
MOVES = {
    'H': {
        'name': 'N.Sp (orizzontale)', 'asset': 'NSpWaveH', 'command': COMMAND_H, 'total': 50, 'faf': 42, 'hold': 6, 'fire': 14,
        # the wave: half extents (thin along the flight, wide, low), muzzle in the capsule's space (low: rolls along the floor)
        'extent': (12.0, 70.0, 25.0), 'muzzle': (80.0, 0.0, -45.0),
        'hit': dict(damage=10.0, angle=40.0, bkb=50, kbg=60, mult=1.0),
    },
    'V': {
        'name': 'N.Sp (verticale)', 'asset': 'NSpWaveV', 'command': COMMAND_V, 'total': 50, 'faf': 42, 'hold': 4, 'fire': 12,
        # a standing blade of air: thin, narrow, tall, from the floor to above the head; launches up
        'extent': (12.0, 25.0, 75.0), 'muzzle': (80.0, 0.0, -10.0),
        'hit': dict(damage=10.0, angle=80.0, bkb=50, kbg=60, mult=1.0),
    },
}
SPEED = 1400.0               # cm/s
LIFETIME = 24                # frames: about 5.6 m of travel (1400 x 24 / 60)
MAX_HITS = 4                 # pierces: one hit per victim, up to four victims


def hitlag(damage, mult=1.0):
    return min(HITLAG_CAP, int(math.floor((damage * 0.65 + 6.0) * mult)))


def hit_numbers(key):
    h = MOVES[key]['hit']
    return {'damage': h['damage'], 'angle': h['angle'], 'bkb_cms': round(h['bkb'] * UNIT_SCALE, 1), 'kbg': h['kbg'],
            'hitstop': hitlag(h['damage'], h['mult']), 'penetration': PENETRATION}


def switch_window(key):
    """[first, end) of H's cancel and Tags windows: the whole startup up to the fire frame (the hold frame included, so during the charge too)"""
    return (0, MOVES[key]['fire']) if key == 'H' else None


def steer(key):
    """(start, end) of the steer window: from the press to the frame after the release (owner 17:33, "la rotazione la voglio ma con ergonomia",
    the same as the F.S: overlord_ref_moves_data.release_turn_curve). The release frame is hold + 2: during the hold the tick resolves the steer of
    the next frame as hold + 1 (F.Strong thread k7xp3p, 2026-11-30), so hold + 1 must stay slow"""
    h = MOVES[key]['hold']
    return 0, h + 3


def release_turn_curve(key):
    """(rate deg/s, [(time 0..1 of the steer window, rate multiplier)]): CHARGE_TURN_RATE while it charges (and before), then on the release
    frame a multiplier that makes one 60 Hz step exactly CHARGE_STEER degrees. The F.S's numbers (overlord_ref_moves_data)"""
    h = MOVES[key]['hold']
    start, end = steer(key)
    span = float(end - start)
    slow_until, release = (h + 1 - start) / span, (h + 2 - start) / span
    burst = CHARGE_STEER * SIM_HZ_EXACT / CHARGE_TURN_RATE
    return CHARGE_TURN_RATE, [(0.0, 1.0), (slow_until, 1.0), ((slow_until + release) / 2.0, burst), (1.0, burst)]


def size_at(key, frames_since_spawn, charge_fraction=0.0):
    """The wave's half extents at a frame of its flight (FGSTN_BallisticMode::ShapeScaleAt with the charge's ShapeScale)"""
    start = 1.0 + (CHARGE_SIZE_SCALE - 1.0) * max(0.0, min(1.0, charge_fraction))
    t = max(0.0, min(1.0, frames_since_spawn / LIFETIME))
    s = start * (1.0 + (GROWTH - 1.0) * t)
    return tuple(round(e * s, 2) for e in MOVES[key]['extent'])


def check():
    """The invariants the editor script relies on"""
    for key, m in MOVES.items():
        assert 0 < m['hold'] < m['fire'] < m['faf'] <= m['total'], key
        assert steer(key)[1] <= m['fire'], key
    assert switch_window('H')[1] == MOVES['H']['fire']
    assert CARRY_GRACE_FRAMES >= 0
    assert MOVES['H']['hold'] - MOVES['V']['hold'] >= 0, 'the carry maps H onto V through the hold frames: V must not hold later than H'
    assert size_at('H', 0) == MOVES['H']['extent']
    assert size_at('H', LIFETIME) == tuple(round(e * GROWTH, 2) for e in MOVES['H']['extent'])
    assert size_at('H', LIFETIME, 1.0) == tuple(round(e * GROWTH * CHARGE_SIZE_SCALE, 2) for e in MOVES['H']['extent'])
    return True


def table():
    rows = []
    for key, m in MOVES.items():
        n = hit_numbers(key)
        rows.append(f"{m['name']:<20} {m['command']:<30} hold {m['hold']:>2} fire {m['fire']:>2} FAF {m['faf']} total {m['total']}  "
                    f"{n['damage']}% (x{CHARGE_DAMAGE_SCALE} full) angle {n['angle']} BKB {n['bkb_cms']} KBG {n['kbg']} hitstop {n['hitstop']}  "
                    f"size {m['extent']} -> {size_at(key, LIFETIME)} (full charge {size_at(key, LIFETIME, 1.0)})")
    rows.append(f'wave: {SPEED} cm/s, {LIFETIME} frames ({SPEED * LIFETIME / 60.0 / 100.0:.1f} m), pierces {MAX_HITS}, grows x{GROWTH}')
    return rows


if __name__ == '__main__':
    check()
    for r in table():
        print(r)
