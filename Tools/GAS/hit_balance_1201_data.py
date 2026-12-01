# Hardness and knockback balance (owner 2026-12-01: "Le mosse di oggi rispondono alla durezza > penetrazione? Le animazioni di conseguenza?
# C'e' un distacco abissale tra il knockback fatto dagli attacchi con la spada e quelli corpo a corpo"). Pure Python, no `unreal`: the data
# of Tools/GAS/setup_hit_balance_1201.py and the before/after table (`python3 Tools/GAS/hit_balance_1201_data.py`).
#
# WHAT THE ASSETS HELD (Tools/GAS/dump_kit_hits.py on the desktop, _ue59 = main + thpxuq, 2026-12-01 16:55Z):
#   - Only the five Ref sword/kick moves carry a penetration (FGSTN_PartHitData). Every other move (jab 1/2, playtest ground hit, dropkick,
#     dair, gorilla moves) has none, i.e. penetration 0: against the gorilla's arms (hardness 0) a jab takes the same 65 % as a tilt, and
#     nothing ever ricochets, contrary to the gorilla design ("arms hardness = the tilts' penetration, jabs ricochet").
#   - Every timeline has StrikeKind Unspecified, no ricochet response, and no kit has a ricochet fallback: a ricochet plays NO recoil.
#   - The sword moves are Smash Ultimate's numbers (Ganondorf F.Smash 24 % BKB 61 KBG 75, Ike's ftilt/nair/fair). The melee moves are older
#     hand numbers, and four of them have growth 0 (Jab1 b150, Jab2 b550, DAir b950, the TB dropkicks b1100): their knockback does not grow
#     with percent at all (the F2 conversion of 11-17 never reached their newer timeline assets). Hence the gap: at 100 % F.S 5485 cm/s,
#     DAir 950, Jab2 550.
#
# THE FIX (recommended, option A): every melee move takes its Ganondorf Ultimate counterpart the way the sword moves already do (damage, BKB x
# UNIT_SCALE, KBG), so sword and body sit on one scale, Smash's. The Overlord's jab 1/2 keep the owner's F2 decision (11-17 20:45Z: jab 1 small,
# combos into jab 2; jab 2 = Ganondorf's jab numbers with its own 7 %). Sources (ssbwiki, read 2026-12-01, verbatim hitbox tables):
#   Ganondorf_(SSBU)/Down_special   Wizard's Foot grounded: 16.0 % (ID 1) / 14.0 % (ID 0), angle 45, BK 65, KS 65
#   Ganondorf_(SSBU)/Down_aerial    19.0 % (ID 0, meteor 270) / 17.0 % (ID 1, Sakurai), BK 20, KS 100
#   Ganondorf_(SSBU) (jab)          11 %, BK 41, KS 74 (same values as the F2 jab 2 reference)
# Angles stay the project's (dropkick 40, dair 75 up: the owner's dair launches, it is not a meteor).
#
# PENETRATION (0..15 against hardness; default table: above = full, equal = 65 %, below = ricochet). One scale by move class:
#   jab 1, tilt/light aerial/body swing 2, heavy kick (dropkick, dair) 3, sword 3 (owner 12-01: "media", was 4-6). Gorilla arms hardness 0 -> 2:
#   jabs ricochet, tilts and N.L Aerial take 65 %, dropkick/dair and every sword move get through.
# STRIKE KIND (what a ricochet plays; Config/DefaultGSTNCombat.ini defaults): sword cuts Swing (finish the swing, then the 30 f recoil),
# punches and kicks Stab (recoil at once, 24 f).
import knockback_smash_data as D

UNIT_SCALE = D.UNIT_SCALE
PERCENTS = (0, 50, 100)

GANON_JAB = (11.0, 41, 74)
WIZARDS_FOOT = ((16.0, 14.0), 65, 65)
GANON_DAIR = (19.0, 20, 100)

# Owner 2026-12-01 17:37Z ("si abbassali"): for now only the sword breaks the gorilla's arms (hardness 2), so the player's kicks
# (dropkick, dair, N.L Aerial) drop to the jab's 1 and ricochet off them like the jabs. The gorilla's own moves keep 2 / 3 (they never hit its arms)
PEN_JAB, PEN_TILT, PEN_HEAVY_KICK = 1, 2, 1
PEN_GORILLA_KICK = 3
# Owner 2026-12-01 17:27Z: "per ora la durezza della spada mettila media, poi vediamo": one middle value for every sword move (it was 4-6),
# the middle of the 1..6 scale the moves use. Against the gorilla arms (2) a sword still gets through; a part of hardness 3 takes 65 %.
PEN_SWORD = 3
WAVE_DEFINITIONS = ('/Game/GSTN/Characters/Overlord/Moves/Ref/DA_OverlordRef_NSpWaveH', '/Game/GSTN/Characters/Overlord/Moves/Ref/DA_OverlordRef_NSpWaveV')
GORILLA_ARM_HARDNESS = PEN_TILT


def jab1():
    bkb, kbg = D.convert('overlord_jab1', 'Overlord', 3.0, 150.0)
    return 3.0, bkb, kbg


def jab2():
    bkb, kbg = D.convert('overlord_jab2', 'Overlord', 7.0, 550.0)
    return 7.0, bkb, kbg


# Ability class prefix (no _C) -> rule. 'hit' returns (damage, bkb cm/s, kbg) for a hit given (its damage, the move's top damage);
# None keeps the knockback. 'pen' None keeps the penetration. 'kind' None keeps the strike kind.
def _ref(dmg, bkb, kbg):
    return lambda d, top: (dmg, round(bkb * UNIT_SCALE), kbg)


RULES = [
    ('GA_Overlord_Jab1', dict(hit=lambda d, top: jab1(), pen=PEN_JAB, kind='STAB')),
    ('GA_Overlord_Jab2', dict(hit=lambda d, top: jab2(), pen=PEN_JAB, kind='STAB')),
    ('GA_Playtest_GroundHit', dict(hit=_ref(*GANON_JAB), pen=PEN_JAB, kind='STAB')),
    ('GA_Overlord_Dropkick', dict(hit=lambda d, top: (WIZARDS_FOOT[0][0] if d >= top else WIZARDS_FOOT[0][1], round(WIZARDS_FOOT[1] * UNIT_SCALE),
                                                      WIZARDS_FOOT[2]), pen=PEN_HEAVY_KICK, kind='STAB')),
    ('GA_Overlord_DAir', dict(hit=_ref(*GANON_DAIR), pen=PEN_HEAVY_KICK, kind='STAB')),
    ('GA_Overlord_RefFSGanon', dict(hit=None, pen=PEN_SWORD, kind='SWING')),
    ('GA_Overlord_RefNSIke', dict(hit=None, pen=PEN_SWORD, kind='SWING')),
    ('GA_Overlord_RefNSAirIke', dict(hit=None, pen=PEN_SWORD, kind='SWING')),
    ('GA_Overlord_RefFSAirIke', dict(hit=None, pen=PEN_SWORD, kind='SWING')),
    ('GA_Overlord_RefNLAirGanon', dict(hit=None, pen=PEN_HEAVY_KICK, kind='STAB')),
    # Gorilla (enemy): knockback untouched (its own tuning thread), only the hardness rule and the recoil
    ('GA_Gorilla_ArmSwing', dict(hit=None, pen=PEN_TILT, kind='STAB')),
    ('GA_Gorilla_DoubleSmash', dict(hit=None, pen=PEN_TILT, kind='STAB')),
    ('GA_Gorilla_Headbutt', dict(hit=None, pen=PEN_TILT, kind='STAB')),
    ('GA_Gorilla_Dropkick', dict(hit=None, pen=PEN_GORILLA_KICK, kind='STAB')),
]


def rule_for(class_name):
    base = class_name[:-2] if class_name.endswith('_C') else class_name
    for prefix, rule in RULES:
        if base.startswith(prefix):
            return rule
    return None


# ---- the table (values the dump read before -> after), on a weight-100 victim
BEFORE = [  # name, damage, bkb, kbg (dump 2026-12-01)
    ('F.S (spada, Ganon F.Smash)', 24.0, 1372, 75),
    ('N.S (spada, Ike ftilt)', 13.5, 675, 97),
    ('F.S Aerial (spada, Ike fair)', 13.0, 1238, 60),
    ('N.S Aerial (spada, Ike nair)', 7.5, 788, 130),
    ('N.L Aerial colpo 2 (calcio, Ganon nair)', 12.0, 562, 106),
    ('Colpo a terra (X, kit Playtest)', 8.0, 462, 60),
    ('Jab 1 (Overlord)', 3.0, 150, 0),
    ('Jab 2 (Overlord)', 7.0, 550, 0),
    ('Dropkick', 10.0, 851, 42),
    ('Dair', 11.0, 950, 0),
]


def after_of(label, dmg, bkb, kbg):
    if label.startswith('Colpo a terra'):
        return _ref(*GANON_JAB)(dmg, dmg)
    if label.startswith('Jab 1'):
        return jab1()
    if label.startswith('Jab 2'):
        return jab2()
    if label.startswith('Dropkick'):
        return RULES[3][1]['hit'](dmg, dmg)
    if label.startswith('Dair'):
        return _ref(*GANON_DAIR)(dmg, dmg)
    return dmg, bkb, kbg


def k(dmg, bkb, kbg, p):
    return round(D.k_new(bkb, kbg, dmg, p))


def table():
    rows = []
    for label, dmg, bkb, kbg in BEFORE:
        a = after_of(label, dmg, bkb, kbg)
        rows.append((label, (dmg, bkb, kbg), a, [k(dmg, bkb, kbg, p) for p in PERCENTS], [k(*a, p) for p in PERCENTS],
                     D.first_percent_reaching(D.TUMBLE, bkb, kbg, dmg), D.first_percent_reaching(D.TUMBLE, a[1], a[2], a[0])))
    return rows


if __name__ == '__main__':
    print('| Mossa | Prima: danno, BKB, KBG | K a 0/50/100 % | Tumble da | Dopo: danno, BKB, KBG | K a 0/50/100 % | Tumble da |')
    print('|---|---|---|---|---|---|---|')
    for label, b, a, kb, ka, tb, ta in table():
        print(f'| {label} | {b[0]:g} %, {b[1]}, {b[2]} | {" / ".join(map(str, kb))} | {tb if tb is not None else "mai"} % | '
              f'{a[0]:g} %, {a[1]}, {a[2]} | {" / ".join(map(str, ka))} | {ta if ta is not None else "mai"} % |')
