# The gorilla medium enemy, greybox prototype (owner 2026-11-30; design and numbers: docs/notes/nemico-medio-gorilla.md). Rerun-safe: every
# asset is created once and its data is rewritten from the specs below (and from the playtest kit it copies) on every run.
#
# Headless (editor closed):
#   UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<proj>/Tools/GAS/setup_enemy_gorilla.py" -unattended -nullrhi
# In the editor: import setup_enemy_gorilla as g; g.run()
#
# Writes under /Game/GSTN/Characters/Enemies/Gorilla (gstn.Enemy.Spawn Gorilla looks for BP_Enemy_Gorilla there):
#   PS_Enemy_Gorilla      parts ArmL, ArmR (hardness 0 = 65 % in the default equal band, break, 0.3 mass each, OnBreak ArmLost tag + hurtbox
#                         off), Head (weak point, x2); the Torso hurtbox is no part (the body: full damage);
#                         grab gate ArmL + ArmR (GrabLocked until both arms are broken; the grab rules respect it by default, bRespectGrabLocked)
#   HBS_Enemy_Gorilla     actor-space hurtboxes for a 1.7x capsule: big arm boxes in front (Priority 2), head sphere and torso box behind (0)
#   Moves/TL_Gorilla_Dropkick, Moves/GA_Gorilla_*      arm swing L / R, two-arm smash, headbutt, dropkick, grab: scaled copies of the playtest moves.
#                         Arm attacks carry a Tags track Enemy.State.GuardOpen.<side> and a Hurtbox Modifier Intangible on their arms from frame 0
#                         to the end (the guard opens: front hits reach the head and the torso)
#   WPN_Enemy_Gorilla     the moves as weapon bindings (arm moves need their arm, headbutt and dropkick need both ArmLost tags)
#   KIT_Enemy_Gorilla     copy of KIT_Test_Playtest (grab, Ganondorf throws, defence, ...): gorilla weapon, slow stats, own locomotion
#                         profile, part set extension, grab binding without the interact-probe requirement (the AI has no probe)
#   BP_EnemyAI_Gorilla    AI controller (GSTN_EnemyAIController) with the gorilla loadout, team 1
#   BP_Enemy_Gorilla      child of BP_GASNPP_TestCharacter: 1.7x capsule and mesh, the hurtbox set, the brain input source (actions and busy
#                         tags), parts attach component, greybox arm cubes shown/hidden by UGSTN_TagVisibilityComponent
#   /Game/GSTN/Data/Locomotion/BP_Locomotion_Gorilla   child of BP_Locomotion_Default: slow run stages, slow ground facing (the slow turn)
#   /Game/GSTN/Combat/Rules/GSTN_CombatRules_StandardParts   the standard rules with PartResolve (parts take damage); the project's
#                         Config/DefaultGSTNCombat.ini points DefaultRules at it
# Out: Saved/Logs/enemy-gorilla/setup.log (one line per asset, WARNING / ERROR lines first on the console)
import os
import re
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

DIR = '/Game/GSTN/Characters/Enemies/Gorilla'
MOVES = DIR + '/Moves'
LOCO_DIR = '/Game/GSTN/Data/Locomotion'
RULES_DIR = '/Game/GSTN/Combat/Rules'
SRC_KIT = '/Game/GSTN/Characters/Overlord/Kits/KIT_Test_Playtest'
SRC_WPN = '/Game/GSTN/Characters/Overlord/Kits/WPN_Test_OverlordDropkick'
SRC_JAB = '/Game/GSTN/Characters/Overlord/Moves/Playtest/GA_Playtest_GroundHit'
SRC_DROPKICK_GA = '/Game/GSTN/Characters/Overlord/Moves/Dropkick/GA_Overlord_Dropkick'
SRC_DROPKICK_TL = '/Game/GSTN/Characters/Overlord/Moves/Dropkick/TL_Overlord_Dropkick'
SRC_GRAB = '/Game/GSTN/Characters/Overlord/Moves/Playtest/GA_Ganon_Playtest_Grab'
SRC_PAWN = '/Game/GSTN/Core/BP_GASNPP_TestCharacter'
SRC_LOCO = LOCO_DIR + '/BP_Locomotion_Default'
SRC_RULES = '/GSTNCombat/Rules/GSTN_CombatRules_Standard'

L = unreal.GSTN_PropertyTextLibrary
EAL = unreal.EditorAssetLibrary

# ---------------------------------------------------------------------------------------------------------------------------- numbers
SCALE = 1.7                                   # the gorilla is 1.7x the player
PLAYER_CAPSULE = (30.0, 86.0)                 # radius, half height of BP_GASNPP_TestCharacter
CAPSULE = (PLAYER_CAPSULE[0] * SCALE, PLAYER_CAPSULE[1] * SCALE)
MESH_Z = -88.0 * SCALE
# Hurtboxes, actor space (origin = capsule centre, 146 cm above the ground; X forward, Y right). The player's punches land around
# z = -20 (126 cm above the ground), so the arms cover the front from the ground to the shoulders and the head sits low and forward
# (gorilla hunch): only jumping attacks and the dropkick reach it from the front, everything reaches the torso once the guard opens
HURTBOXES = [
    # name, shape, extent, location, tag, priority
    ('ArmL', 'BOX', (20.0, 38.0, 125.0), (55.0, -37.0, -20.0), 'Combat.Hurtbox.Torso', 2),
    ('ArmR', 'BOX', (20.0, 38.0, 125.0), (55.0, 37.0, -20.0), 'Combat.Hurtbox.Torso', 2),
    ('Head', 'SPHERE', (30.0, 30.0, 30.0), (25.0, 0.0, 60.0), 'Combat.Hurtbox.Head', 0),
    ('Torso', 'BOX', (35.0, 45.0, 115.0), (0.0, 0.0, -25.0), 'Combat.Hurtbox.Torso', 0),
]
# Knockback weight of every hurtbox (100 = a standard fighter): with both arms it barely flies; each arm lost takes 0.3 of the mass, so
# without arms it weighs 2.2 x 0.49 = 1.08, a little over a player (and under the 120 a playtest kit can grab)
WEIGHT_SCALE = 2.2
# Parts: (name, hurtbox, hardness, cap, main transfer, weak point, broken policy, lost mass, OnBreak tag)
PARTS = [
    # Arms hardness 2 = the tilts' penetration (design: equal band 65 %, jabs at penetration 1 ricochet); 2026-12-01, setup_hit_balance_1201.py
    ('ArmL', 'ArmL', 2, 35.0, 0.3, False, 'Disable', 0.3, 'Combat.Part.Effect.ArmLost.Left'),
    ('ArmR', 'ArmR', 2, 35.0, 0.3, False, 'Disable', 0.3, 'Combat.Part.Effect.ArmLost.Right'),
    ('Head', 'Head', 0, 0.0, 2.0, True, 'Keep', 0.0, None),
]
PART_TYPES = {'ArmL': 'Part.Type.Arm', 'ArmR': 'Part.Type.Arm', 'Head': 'Part.Type.Head'}
# Penetrations since 2026-12-01 (Tools/GAS/hit_balance_1201_data.py): jab 1, tilt 2, heavy kick 3, swords 4-6. Rerun
# setup_hit_balance_1201.py after this script: the gorilla moves copied from the playtest jab need their own penetration (2)

ARM_Y = 45.0          # the hitbox of a one-arm swing sits on its side
SWING_Z = -30.0       # 116 cm above the ground: the player's chest
HEAD_Z = -10.0
# Moves built from the playtest jab (GA_Playtest_GroundHit, 32 frames): (name, arm sides of the hitbox, total frames, startup shift, damage
# scale, guard-open tag sides, intangible arms)
ARM_MOVES = [
    ('ArmSwingL', ['L'], 56, 12, 1.25, ['Left'], ['ArmL']),
    ('ArmSwingR', ['R'], 56, 12, 1.25, ['Right'], ['ArmR']),
    ('DoubleSmash', ['L', 'R'], 70, 20, 1.6, ['Left', 'Right'], ['ArmL', 'ArmR']),
]
HEADBUTT = ('Headbutt', 50, 14, 1.5)
MAX_TURN_DEG = 20.0   # a move snaps the facing at most this much (the gorilla turns slowly)

TAG_ARMLOST_L = 'Combat.Part.Effect.ArmLost.Left'
TAG_ARMLOST_R = 'Combat.Part.Effect.ArmLost.Right'
# Weapon bindings: (command, ability name, require tags, ignore tags)
BINDINGS = [
    ('Command.Attack.Neutral', 'GA_Gorilla_ArmSwingL', ['Input.Context.Grounded'], [TAG_ARMLOST_L]),
    ('Command.Attack.Directional', 'GA_Gorilla_ArmSwingR', ['Input.Context.Grounded'], [TAG_ARMLOST_R]),
    ('Command.Strong.Neutral', 'GA_Gorilla_DoubleSmash', ['Input.Context.Grounded'], [TAG_ARMLOST_L, TAG_ARMLOST_R]),
    ('Command.Strong.Directional', 'GA_Gorilla_Headbutt', ['Input.Context.Grounded', TAG_ARMLOST_L, TAG_ARMLOST_R], []),
    ('Command.Combo.AttackSpecial.Neutral', 'GA_Gorilla_Dropkick', [TAG_ARMLOST_L, TAG_ARMLOST_R], []),
]
KIT_STATS = {'Combat.SetByCaller.Stat.WalkSpeed': 330.0, 'Combat.SetByCaller.Stat.JumpVelocity': 900.0}
LOCO_SPEED_SCALE = 0.55
LOCO_ACCEL_SCALE = 0.6
LOCO_FACING = {'StartFacingTime': 0.7, 'RunFacingTime': 0.9}

# Brain (UGSTN_FighterBrainSource): ranges are capsule centre to capsule centre. A swing reaches ~141 cm from the centre (playtest jab
# 65 cm x 1.7 + its 31 cm hitbox), the player is 30 cm wide: in range under ~165 cm
BRAIN = {'SightRangeCm': 4000.0, 'MaxTurnRateDegPerSec': 90.0, 'StopDistanceCm': 140.0, 'ApproachStick': 1.0, 'TurnStick': 0.25, 'DecisionIntervalFrames': 2,
         'MinFramesBetweenActions': 45, 'ReactionFrames': 12, 'RandomSeed': 7}
BUSY = ['Combat.State.Hitstun', 'Combat.State.Hitstop', 'Combat.State.InTimeline', 'Combat.State.Tumble', 'Combat.State.Knockdown',
        'Combat.Link.Role.Grabbed']
ROLE_GRABBER = 'Combat.Link.Role.Grabber'
TARGET_NOT_GRABBABLE = ['Combat.Link.Linked', 'Combat.Immunity.Grab', 'Combat.State.Hitstun']
# (name, command, min, max, facing, cooldown, weight, required, blocked, target blocked, reaction override unused)
ACTIONS = [
    ('SwingL', 'Command.Attack.Neutral', 0, 165, 35, 120, 1.0, [], [TAG_ARMLOST_L, ROLE_GRABBER], []),
    ('SwingR', 'Command.Attack.Directional', 0, 165, 35, 120, 1.0, [], [TAG_ARMLOST_R, ROLE_GRABBER], []),
    ('DoubleSmash', 'Command.Strong.Neutral', 0, 160, 30, 240, 0.7, [], [TAG_ARMLOST_L, TAG_ARMLOST_R, ROLE_GRABBER], []),
    ('Headbutt', 'Command.Strong.Directional', 0, 150, 30, 90, 1.0, [TAG_ARMLOST_L, TAG_ARMLOST_R], [ROLE_GRABBER], []),
    ('Dropkick', 'Command.Combo.AttackSpecial.Neutral', 200, 520, 25, 240, 1.0, [TAG_ARMLOST_L, TAG_ARMLOST_R], [ROLE_GRABBER], []),
    ('Grab', 'Command.Link.Grab', 0, 190, 30, 300, 0.6, [], [ROLE_GRABBER], TARGET_NOT_GRABBABLE),
    ('Throw', 'Command.Link.Throw.Forward', 0, 1000, 180, 30, 1.0, [ROLE_GRABBER], [], []),
]
# Greybox arm shapes (engine cube = 100 cm): (component, location, scale)
CUBES = [
    ('ArmL_Guard', (55.0, -37.0, -20.0), (0.4, 0.76, 2.5)),
    ('ArmR_Guard', (55.0, 37.0, -20.0), (0.4, 0.76, 2.5)),
    ('ArmL_Open', (0.0, -85.0, 30.0), (0.35, 0.35, 2.2)),
    ('ArmR_Open', (0.0, 85.0, 30.0), (0.35, 0.35, 2.2)),
]
GUARD_OPEN = 'Enemy.State.GuardOpen'
VIS_RULES = [
    (['ArmL_Guard'], [], [GUARD_OPEN + '.Left', TAG_ARMLOST_L]),
    (['ArmR_Guard'], [], [GUARD_OPEN + '.Right', TAG_ARMLOST_R]),
    (['ArmL_Open'], [GUARD_OPEN + '.Left'], [TAG_ARMLOST_L]),
    (['ArmR_Open'], [GUARD_OPEN + '.Right'], [TAG_ARMLOST_R]),
]

_lines = []


def log(msg):
    _lines.append(str(msg))
    unreal.log(f'[enemy_gorilla] {msg}')


# ---------------------------------------------------------------------------------------------------------------------------- text helpers
NUM = r'(-?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?)'


def _match_paren(s, i):
    depth, quoted = 0, False
    for j in range(i, len(s)):
        c = s[j]
        if c == '"' and s[j - 1] != '\\':
            quoted = not quoted
        if quoted:
            continue
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
            if depth == 0:
                return j
    raise ValueError('unbalanced text')


def _split_top(s):
    items, depth, quoted, start = [], 0, False, 0
    for j, c in enumerate(s):
        if c == '"' and (j == 0 or s[j - 1] != '\\'):
            quoted = not quoted
        if quoted:
            continue
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
        elif c == ',' and depth == 0:
            items.append(s[start:j])
            start = j + 1
    if s[start:]:
        items.append(s[start:])
    return items


def _list_field(text, field):
    """(prefix up to and with the '(' of field=( ), items, suffix from its ')')"""
    m = re.search(r'(?<![A-Za-z])' + field + r'=\(', text)
    if not m:
        raise ValueError(f'no {field} in text')
    open_i = m.end() - 1
    close_i = _match_paren(text, open_i)
    inner = text[open_i + 1:close_i]
    return text[:open_i + 1], (_split_top(inner) if inner else []), text[close_i:]


def _set_scalar(text, field, value):
    new, n = re.subn(r'(?<![A-Za-z])' + field + r'=' + NUM, f'{field}={value}', text, count=1)
    if n == 0:
        # A field at its default is not exported: add it at the front of the struct
        new = '(' + f'{field}={value},' + text[1:]
    return new


def _fmt(v):
    return f'{v:.6f}'


def _scale_vectors(item, key, sx, sy, sz, set_y=None, set_z=None):
    def rep(m):
        x, y, z = float(m.group(1)) * sx, float(m.group(2)) * sy, float(m.group(3)) * sz
        if set_y is not None:
            y = set_y
        if set_z is not None:
            z = set_z
        return f'{key}=(X={_fmt(x)},Y={_fmt(y)},Z={_fmt(z)})'
    return re.sub(r'(?<![A-Za-z])' + key + r'=\(X=' + NUM + r',Y=' + NUM + r',Z=' + NUM + r'\)', rep, item)


def _scale_field(item, key, s):
    return re.sub(r'(?<![A-Za-z])' + key + r'=' + NUM, lambda m: f'{key}={_fmt(float(m.group(1)) * s)}', item)


def _shift_frames(item, shift):
    return re.sub(r'StartFrame=(\d+),EndFrame=(\d+)\)$', lambda m: f'StartFrame={int(m.group(1)) + shift},EndFrame={int(m.group(2)) + shift})', item)


def _track_kind(item):
    return item.split('(', 1)[0].rsplit('.', 1)[-1]


def _tags(names):
    if not names:
        return '(GameplayTags=)'
    return '(GameplayTags=(' + ','.join(f'(TagName="{n}")' for n in names) + '))'


def _tag(name):
    tag = unreal.GameplayTag()
    tag.import_text(f'(TagName="{name}")')
    return tag


def _container(names):
    return unreal.GameplayTagLibrary.make_gameplay_tag_container_from_array([_tag(n) for n in names])


def _set_text(obj, prop, text, what):
    if not L.set_property_text(obj, prop, text):
        log(f'ERROR: {what}: {prop} refused the text ({text[:200]}...)')
        return False
    return True


# ---------------------------------------------------------------------------------------------------------------------------- assets
def _ensure_dir(path):
    if not EAL.does_directory_exist(path):
        EAL.make_directory(path)


def _data_asset(folder, name, cls):
    path = f'{folder}/{name}'
    asset = unreal.load_asset(path)
    if asset:
        return asset
    _ensure_dir(folder)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, unreal.DataAssetFactory())
    log(f'created {path}')
    return asset


def _duplicate(src, folder, name):
    path = f'{folder}/{name}'
    asset = unreal.load_asset(path)
    if asset:
        return asset, False
    _ensure_dir(folder)
    if not EAL.duplicate_asset(src, path):
        raise RuntimeError(f'cannot copy {src} to {path}')
    log(f'copied {src} -> {path}')
    return unreal.load_asset(path), True


def _bp_child(folder, name, parent_class, ability=False):
    """A Blueprint child of parent_class, created once (and compiled once); returns (blueprint, generated class)"""
    path = f'{folder}/{name}'
    bp = unreal.load_asset(path)
    if not bp:
        _ensure_dir(folder)
        if ability and hasattr(unreal, 'GameplayAbilitiesBlueprintFactory'):
            factory = unreal.GameplayAbilitiesBlueprintFactory()
            asset_class = unreal.GameplayAbilityBlueprint
        else:
            factory = unreal.BlueprintFactory()
            asset_class = unreal.Blueprint
        factory.set_editor_property('parent_class', parent_class)
        bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, asset_class, factory)
        if bp is None:
            raise RuntimeError(f'cannot create {path}')
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        log(f'created {path} (child of {parent_class.get_name()})')
    return bp, unreal.EditorAssetLibrary.load_blueprint_class(path)


def _class_path(folder, name):
    return f'{folder}/{name}.{name}_C'


# ---------------------------------------------------------------------------------------------------------------------------- parts
def setup_part_set(saves):
    ps = _data_asset(DIR, 'PS_Enemy_Gorilla', unreal.GSTN_PartSetDefinition)
    items = []
    for name, hurtbox, hardness, cap, transfer, weak, policy, mass, tag in PARTS:
        on_break = ''
        if tag:
            on_break = (f'/Script/GSTNPartsCore.GSTN_PartBreakEffect_Tags(Granted={_tags([tag])},Removed=(GameplayTags=)),'
                        f'/Script/GSTNPartsCore.GSTN_PartBreakEffect_DisableHurtbox(Hurtboxes=("{hurtbox}"))')
        items.append(f'(Name="{name}",Types={_tags([PART_TYPES[name]])},Hurtboxes=("{hurtbox}"),Hardness={hardness},PartCap={_fmt(cap)},'
                     f'MainTransfer={_fmt(transfer)},BrokenPolicy={policy},bWeakPoint={"True" if weak else "False"},'
                     f'LostMassFraction={_fmt(mass)},OnBreak=({on_break}))')
    _set_text(ps, 'Parts', '(' + ','.join(items) + ')', 'PS_Enemy_Gorilla')
    names = [p[0] for p in PARTS]
    _set_text(ps, 'GrabGate', f'(MinBrokenParts=0,RequiredParts=({names.index("ArmL")},{names.index("ArmR")}),bAnyOf=False)', 'PS_Enemy_Gorilla')
    # No table of its own: with a set table (hardness 1 arms, a band at delta -1 at 65 %) the arms ricocheted in PIE (2026-11-30 run 2), the
    # hit path used the default bands. Now the default three bands with hardness 0 everywhere: a part takes 65 % (equal band); the torso is
    # no part, so it is the body and takes full damage
    _set_text(ps, 'Table', 'None', 'PS_Enemy_Gorilla')
    back = L.get_property_text(ps, 'Parts')
    log('PS_Enemy_Gorilla ArmL text: ' + back[:900])
    log(f'PS_Enemy_Gorilla parts {names}, grab gate {L.get_property_text(ps, "GrabGate")}; OnBreak ArmLost in text: '
        f'{back.count("ArmLost")} (want 2), Disable policies: {back.count("BrokenPolicy=Disable")} (want 2)')
    saves.append(ps)
    return ps


def setup_hurtboxes(saves):
    hbs = _data_asset(DIR, 'HBS_Enemy_Gorilla', unreal.GSTN_HurtboxSetDefinition)
    boxes = []
    for name, kind, extent, loc, tag, priority in HURTBOXES:
        shape = unreal.GSTN_HitShape()
        shape.set_editor_property('type', getattr(unreal.GSTN_ShapeType, kind))
        shape.set_editor_property('extent', unreal.Vector(*extent))
        shape.set_editor_property('local', unreal.Transform(location=unreal.Vector(*loc)))
        box = unreal.GSTN_Hurtbox()
        box.set_editor_property('name', name)
        box.set_editor_property('shape', shape)
        box.set_editor_property('tags', _container([tag]))
        box.set_editor_property('priority', priority)
        reaction = box.get_editor_property('reaction_scale')
        reaction.set_editor_property('weight_scale', WEIGHT_SCALE)
        box.set_editor_property('reaction_scale', reaction)
        boxes.append(box)
    hbs.set_editor_property('hurtboxes', boxes)
    log(f'HBS_Enemy_Gorilla {[(b[0], b[5]) for b in HURTBOXES]} weight scale {WEIGHT_SCALE}')
    saves.append(hbs)
    return hbs


# ---------------------------------------------------------------------------------------------------------------------------- moves
def _guard_tracks(sides, arms, total):
    out = []
    if sides:
        out.append(f'/Script/GSTNCombatCore.GSTN_TimelineTrack_Tags(Tags={_tags([GUARD_OPEN + "." + s for s in sides])},StartFrame=0,EndFrame={total})')
    if arms:
        names = ','.join(f'"{a}"' for a in arms)
        out.append(f'/Script/GSTNCombatCore.GSTN_TimelineTrack_HurtboxModifier(Kind=Intangible,AffectedHurtboxes=({names}),StartFrame=0,EndFrame={total})')
    return out


def _jab_variant(jab_text, sides, total, shift, damage_scale, z, guard_sides, arms):
    prefix, tracks, suffix = _list_field(jab_text, 'Tracks')
    out = []
    for track in tracks:
        kind = _track_kind(track)
        if kind == 'GSTN_TimelineTrack_CancelWindow':
            continue  # no cancels into specials for the gorilla
        if kind == 'GSTN_TimelineTrack_Hitbox':
            base = _scale_vectors(track, 'Extent', SCALE, SCALE, SCALE)
            base = _scale_field(base, 'Damage', damage_scale)
            base = _shift_frames(base, shift)
            for side in sides:
                y = {'L': -ARM_Y, 'R': ARM_Y, 'C': 0.0}[side]
                out.append(_scale_vectors(base, 'Offset', SCALE, 1.0, 1.0, set_y=y, set_z=z))
            continue
        out.append(track)
    out += _guard_tracks(guard_sides, arms, total)
    text = prefix + ','.join(out) + suffix
    text = _set_scalar(text, 'TotalFrames', total)
    text = _set_scalar(text, 'FirstActionableFrame', total)
    text = re.sub(r'MaxTurnDegrees=' + NUM, f'MaxTurnDegrees={_fmt(MAX_TURN_DEG)}', text, count=1)
    return text


def _scaled_copy(text):
    """Every hitbox / body capsule shape and key of a timeline scaled by SCALE (dropkick, grab)"""
    prefix, tracks, suffix = _list_field(text, 'Tracks')
    out = []
    for track in tracks:
        kind = _track_kind(track)
        if kind in ('GSTN_TimelineTrack_Hitbox', 'GSTN_TimelineTrack_Hurtbox'):
            track = _scale_vectors(track, 'Extent', SCALE, SCALE, SCALE)
            track = _scale_vectors(track, 'Offset', SCALE, SCALE, SCALE)
        elif kind == 'GSTN_TimelineTrack_BodyCapsule':
            track = _scale_vectors(track, 'Offset', SCALE, SCALE, SCALE)
            track = _scale_field(track, 'HalfHeight', SCALE)
        out.append(track)
    return prefix + ','.join(out) + suffix


def setup_moves(saves):
    jab_class = unreal.EditorAssetLibrary.load_blueprint_class(SRC_JAB)
    jab_text = L.get_property_text(unreal.get_default_object(jab_class), 'Timeline')
    classes = {}
    for name, sides, total, shift, dmg, guard_sides, arms in ARM_MOVES:
        bp, cls = _bp_child(MOVES, f'GA_Gorilla_{name}', jab_class, ability=True)
        text = _jab_variant(jab_text, sides, total, shift, dmg, SWING_Z, guard_sides, arms)
        if _set_text(unreal.get_default_object(cls), 'Timeline', text, name):
            back = L.get_property_text(unreal.get_default_object(cls), 'Timeline')
            log(f'GA_Gorilla_{name}: {total} f, hitbox sides {sides} shift +{shift}, damage x{dmg}, guard open {guard_sides}, intangible {arms}; '
                f'tracks hitbox={back.count("GSTN_TimelineTrack_Hitbox(")} tags={back.count("GSTN_TimelineTrack_Tags(")} '
                f'modifier={back.count("GSTN_TimelineTrack_HurtboxModifier(")}')
        saves.append(bp)
        classes[name] = cls
    name, total, shift, dmg = HEADBUTT
    bp, cls = _bp_child(MOVES, f'GA_Gorilla_{name}', jab_class, ability=True)
    text = _jab_variant(jab_text, ['C'], total, shift, dmg, HEAD_Z, [], [])
    if _set_text(unreal.get_default_object(cls), 'Timeline', text, name):
        log(f'GA_Gorilla_{name}: {total} f, shift +{shift}, damage x{dmg}')
    saves.append(bp)

    # Dropkick: its own scaled timeline asset under a child of the playtest dropkick
    src_tl = unreal.load_asset(SRC_DROPKICK_TL)
    tl, _ = _duplicate(SRC_DROPKICK_TL, MOVES, 'TL_Gorilla_Dropkick')
    _set_text(tl, 'Data', _scaled_copy(L.get_property_text(src_tl, 'Data')), 'TL_Gorilla_Dropkick')
    saves.append(tl)
    dk_bp, dk_cls = _bp_child(MOVES, 'GA_Gorilla_Dropkick', unreal.EditorAssetLibrary.load_blueprint_class(SRC_DROPKICK_GA), ability=True)
    _set_text(unreal.get_default_object(dk_cls), 'TimelineAsset', f'{MOVES}/TL_Gorilla_Dropkick.TL_Gorilla_Dropkick', 'GA_Gorilla_Dropkick')
    log(f'GA_Gorilla_Dropkick -> {L.get_property_text(unreal.get_default_object(dk_cls), "TimelineAsset")} (x{SCALE})')
    saves.append(dk_bp)

    # Grab: the kit's (Ganondorf frames) with its grab box scaled
    grab_class = unreal.EditorAssetLibrary.load_blueprint_class(SRC_GRAB)
    gr_bp, gr_cls = _bp_child(MOVES, 'GA_Gorilla_Grab', grab_class, ability=True)
    _set_text(unreal.get_default_object(gr_cls), 'Timeline', _scaled_copy(L.get_property_text(unreal.get_default_object(grab_class), 'Timeline')), 'GA_Gorilla_Grab')
    log('GA_Gorilla_Grab: grab box x%.1f' % SCALE)
    saves.append(gr_bp)


def setup_weapon(saves):
    wpn, _ = _duplicate(SRC_WPN, DIR, 'WPN_Enemy_Gorilla')
    rows = []
    for command, ability, require, ignore in BINDINGS:
        rows.append(f'(Command=(TagName="{command}"),Requirements=(RequireTags={_tags(require)},IgnoreTags={_tags(ignore)}),'
                    f'Ability="{_class_path(MOVES, ability)}")')
    _set_text(wpn, 'Bindings', '(' + ','.join(rows) + ')', 'WPN_Enemy_Gorilla')
    _set_text(wpn, 'DisplayName', 'INVTEXT("GORILLA ARMS")', 'WPN_Enemy_Gorilla')
    wtext = L.get_property_text(wpn, 'Bindings')
    log(f'WPN_Enemy_Gorilla bindings: {[b[0] + " -> " + b[1] for b in BINDINGS]}; ArmLost tags in text {wtext.count("ArmLost")} (want 7)')
    saves.append(wpn)
    return wpn


# ---------------------------------------------------------------------------------------------------------------------------- locomotion, kit
def setup_locomotion(saves):
    parent = unreal.EditorAssetLibrary.load_blueprint_class(SRC_LOCO)
    bp, cls = _bp_child(LOCO_DIR, 'BP_Locomotion_Gorilla', parent)
    cdo = unreal.get_default_object(cls)
    parent_cdo = unreal.get_default_object(parent)
    rs = parent_cdo.get_editor_property('run_stages')
    stages = list(rs.get_editor_property('stages'))
    for st in stages:
        st.set_editor_property('max_speed', st.get_editor_property('max_speed') * LOCO_SPEED_SCALE)
        st.set_editor_property('acceleration', st.get_editor_property('acceleration') * LOCO_ACCEL_SCALE)
    rs.set_editor_property('stages', stages)
    cdo.set_editor_property('run_stages', rs)
    walk_prop = next((p.split(' : ')[0] for p in L.list_properties(cdo) if 'AnalogWalk' in p), None)
    if walk_prop:
        walk = L.get_property_text(parent_cdo, walk_prop)
        for k, v in LOCO_FACING.items():
            walk = _set_scalar(walk, k, _fmt(v))
        _set_text(cdo, walk_prop, walk, 'BP_Locomotion_Gorilla')
    else:
        log('WARNING: BP_Locomotion_Gorilla has no AnalogWalk property: the slow facing is not written')
    log(f'BP_Locomotion_Gorilla: stage speeds {[round(s.get_editor_property("max_speed")) for s in stages]}, facing {LOCO_FACING} ({walk_prop})')
    saves.append(bp)


def setup_kit(ps, saves):
    src = unreal.load_asset(SRC_KIT)
    kit, _ = _duplicate(SRC_KIT, DIR, 'KIT_Enemy_Gorilla')
    _set_text(kit, 'DisplayName', 'INVTEXT("GORILLA")', 'kit')
    _set_text(kit, 'PrimaryWeapon', f'{DIR}/WPN_Enemy_Gorilla.WPN_Enemy_Gorilla', 'kit')
    _set_text(kit, 'Stats', '(Values=(' + ','.join(f'(Stat=(TagName="{k}"),Value={_fmt(v)})' for k, v in KIT_STATS.items()) + '))', 'kit')
    # No filler moves: the gorilla's commands are exactly its bindings
    cs = L.get_property_text(src, 'CommandSet').replace('bFillMissingMoves=True', 'bFillMissingMoves=False')
    _set_text(kit, 'CommandSet', cs, 'kit')
    # The grab: the gorilla's scaled grab, without the interact probe requirement (an AI pawn has no probe target)
    prefix, rows, suffix = _list_field('(KitBindings=' + L.get_property_text(src, 'KitBindings') + ')', 'KitBindings')
    out = []
    for row in rows:
        if 'TagName="Command.Link.Grab"' in row and 'Ability=' in row:
            row = re.sub(r'Requirements=\(RequireTags=\(GameplayTags=\(\(TagName="Interact\.Target\.Grab"\)\)\)\),?', '', row)
            row = re.sub(r'Ability="[^"]+"', f'Ability="{_class_path(MOVES, "GA_Gorilla_Grab")}"', row)
        out.append(row)
    _set_text(kit, 'KitBindings', '(' + ','.join(out) + ')', 'kit')
    ext = L.get_property_text(src, 'Extensions')
    ext = re.sub(r'ProfileClass="[^"]+"', f'ProfileClass="{_class_path(LOCO_DIR, "BP_Locomotion_Gorilla")}"', ext)
    _set_text(kit, 'Extensions', ext, 'kit')
    ok = unreal.GSTN_PartsKitLibrary.set_kit_part_set(kit, ps)
    ext_back = L.get_property_text(kit, 'Extensions')
    grab_row = next((r for r in out if 'Command.Link.Grab"' in r), '')
    log(f'KIT_Enemy_Gorilla: stats {KIT_STATS}, part set attached={ok} ({"PS_Enemy_Gorilla" in ext_back}), '
        f'locomotion {"BP_Locomotion_Gorilla" in ext_back}, grab row {grab_row[:160]}')
    if 'Hurtbox' in ext_back:
        log('WARNING: the kit has a hurtbox extension (movement body): it may add a player-size body to the gorilla')
    saves.append(kit)
    return kit


# ---------------------------------------------------------------------------------------------------------------------------- Blueprints
def setup_ai_controller(saves):
    bp, cls = _bp_child(DIR, 'BP_EnemyAI_Gorilla', unreal.GSTN_EnemyAIController.static_class())
    cdo = unreal.get_default_object(cls)
    _set_text(cdo, 'Loadout', '(PrimaryKit=GSTN_PrimaryKit:KIT_Enemy_Gorilla)', 'BP_EnemyAI_Gorilla')
    _set_text(cdo, 'Team', '1', 'BP_EnemyAI_Gorilla')
    log(f'BP_EnemyAI_Gorilla loadout {L.get_property_text(cdo, "Loadout")[:80]} team {L.get_property_text(cdo, "Team")}')
    saves.append(bp)
    return cls


def _subobjects(bp):
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    found = {}
    for h in sub.k2_gather_subobject_data_for_blueprint(bp):
        data = lib.get_data(h)
        found[str(lib.get_variable_name(data))] = (h, data)
    return sub, lib, found


def _editable_template(bp, lib, data, name):
    """The component template this Blueprint owns for an inherited component (its override), never the parent's"""
    obj = None
    if hasattr(lib, 'get_object_for_blueprint'):
        obj = lib.get_object_for_blueprint(data, bp)
    if obj is None:
        obj = lib.get_object(data)
    owner = obj.get_outermost().get_name() if obj else ''
    if not obj or bp.get_outermost().get_name() != owner:
        log(f'ERROR: no template of {name} owned by {bp.get_name()} (got {obj.get_path_name() if obj else None}): not written')
        return None
    return obj


def _brain(outer):
    brain = unreal.new_object(unreal.GSTN_FighterBrainSource, outer, 'FighterBrain')
    tuning = brain.get_editor_property('tuning')
    for k, v in BRAIN.items():
        tuning.set_editor_property(re.sub(r'(?<!^)(?=[A-Z])', '_', k).lower().replace('_cm', '_cm'), v)
    tuning.set_editor_property('busy_tags', _container(BUSY))
    brain.set_editor_property('tuning', tuning)
    actions = []
    for name, cmd, lo, hi, facing, cooldown, weight, req, blocked, target_blocked in ACTIONS:
        a = unreal.GSTN_FighterBrainAction()
        a.set_editor_property('name', name)
        a.set_editor_property('command', _tag(cmd))
        a.set_editor_property('min_range_cm', float(lo))
        a.set_editor_property('max_range_cm', float(hi))
        a.set_editor_property('max_facing_error_deg', float(facing))
        a.set_editor_property('cooldown_frames', cooldown)
        a.set_editor_property('weight', weight)
        a.set_editor_property('required_tags', _container(req))
        a.set_editor_property('blocked_tags', _container(blocked))
        a.set_editor_property('target_blocked_tags', _container(target_blocked))
        actions.append(a)
    brain.set_editor_property('actions', actions)
    return brain


def setup_pawn(ai_class, hbs, saves):
    bp, cls = _bp_child(DIR, 'BP_Enemy_Gorilla', unreal.EditorAssetLibrary.load_blueprint_class(SRC_PAWN))
    sub, lib, found = _subobjects(bp)
    log(f'BP_Enemy_Gorilla components: {sorted(found)}')

    cap = _editable_template(bp, lib, found['Capsule'][1], 'Capsule') if 'Capsule' in found else None
    if cap:
        cap.set_editor_property('capsule_radius', CAPSULE[0])
        cap.set_editor_property('capsule_half_height', CAPSULE[1])
    mesh = _editable_template(bp, lib, found['SkeletalMesh'][1], 'SkeletalMesh') if 'SkeletalMesh' in found else None
    if mesh:
        mesh.set_editor_property('relative_location', unreal.Vector(0.0, 0.0, MESH_Z))
        mesh.set_editor_property('relative_scale3d', unreal.Vector(SCALE, SCALE, SCALE))
    combat = _editable_template(bp, lib, found['GSTN_CombatSim'][1], 'GSTN_CombatSim') if 'GSTN_CombatSim' in found else None
    if combat:
        # The override template keeps no instanced subobject of the parent's (the first PIE logged "no context provider"): make the
        # gorilla's own copy of the parent's context provider (Mover facing, grounded/airborne context tags)
        _, plib, pfound = _subobjects(unreal.load_asset(SRC_PAWN))
        parent_combat = plib.get_object(pfound['GSTN_CombatSim'][1])
        parent_cp = parent_combat.get_editor_property('context_provider') if parent_combat else None
        if parent_cp:
            cp = unreal.new_object(parent_cp.get_class(), combat, 'ContextProvider')
            for p in L.list_properties(parent_cp):
                p = p.split(' : ')[0]
                L.set_property_text(cp, p, L.get_property_text(parent_cp, p))
            combat.set_editor_property('context_provider', cp)
            log(f'combat: context provider {parent_cp.get_class().get_name()} copied ({L.get_property_text(combat, "ContextProvider")[:120]})')
        else:
            log('WARNING: the parent combat component has no context provider to copy')
        _set_text(combat, 'HurtboxSet', f'{DIR}/HBS_Enemy_Gorilla.HBS_Enemy_Gorilla', 'combat')
        combat.set_editor_property('input_source', _brain(combat))
        _set_text(combat, 'bAddPrecisionAim', 'False', 'combat')
        _set_text(combat, 'bAddSteerIndicator', 'False', 'combat')
        log(f'combat: hurtboxes {L.get_property_text(combat, "HurtboxSet")}, input source {L.get_property_text(combat, "InputSource")}')

    # New components of the gorilla: parts, tag visibility, greybox arm cubes (children of the capsule)
    root_handle = found['Capsule'][0] if 'Capsule' in found else None
    cube_mesh = unreal.load_asset('/Engine/BasicShapes/Cube')

    def add(name, cls_, attach):
        if name in found:
            return lib.get_object(found[name][1])
        parent = attach if attach is not None else found[next(iter(found))][0]
        params = unreal.AddNewSubobjectParams(parent_handle=parent, new_class=cls_, blueprint_context=bp)
        handle, fail = sub.add_new_subobject(params)
        if not fail.is_empty():
            log(f'ERROR: cannot add {name}: {fail}')
            return None
        sub.rename_subobject(handle, unreal.Text(name))
        log(f'added component {name} ({cls_.__name__})')
        return lib.get_object(lib.get_data(handle))

    actor_handle = next(h for h, d in found.values() if str(lib.get_variable_name(d)) in ('None', ''))  if False else None
    add('PartsAttach', unreal.GSTN_PartsAttachComponent, root_handle)
    vis = add('TagVisibility', unreal.GSTN_TagVisibilityComponent, root_handle)
    for name, loc, scale in CUBES:
        c = add(name, unreal.StaticMeshComponent, root_handle)
        if c:
            c.set_editor_property('static_mesh', cube_mesh)
            c.set_editor_property('relative_location', unreal.Vector(*loc))
            c.set_editor_property('relative_scale3d', unreal.Vector(*scale))
            c.set_collision_profile_name('NoCollision')
            c.set_editor_property('generate_overlap_events', False)
            c.set_editor_property('can_character_step_up_on', unreal.CanBeCharacterBase.ECB_NO)
    if vis:
        rules = []
        for comps, require, block in VIS_RULES:
            r = unreal.GSTN_TagVisibilityRule()
            r.set_editor_property('components', comps)
            r.set_editor_property('require_all', _container(require))
            r.set_editor_property('block_any', _container(block))
            rules.append(r)
        vis.set_editor_property('rules', rules)

    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(cls)
    cdo.set_editor_property('ai_controller_class', ai_class)
    _set_text(cdo, 'AutoPossessAI', 'PlacedInWorldOrSpawned', 'pawn')
    _set_text(cdo, 'AutoPossessPlayer', 'Disabled', 'pawn')
    log(f'BP_Enemy_Gorilla: capsule {CAPSULE}, mesh x{SCALE}, AI {L.get_property_text(cdo, "AIControllerClass")}, auto possess {L.get_property_text(cdo, "AutoPossessAI")}')
    saves.append(bp)


def setup_rules(saves):
    rules, _ = _duplicate(SRC_RULES, RULES_DIR, 'GSTN_CombatRules_StandardParts')
    # Rebuilt from the standard rules every run, then PartResolve in place of HealthWeight and ApplyDamage
    _set_text(rules, 'HitPipeline', L.get_property_text(unreal.load_asset(SRC_RULES), 'HitPipeline'), 'rules')
    unreal.GSTN_PartsContentLibrary.convert_rules_to_parts(rules)
    log(f'GSTN_CombatRules_StandardParts pipeline: {L.get_property_text(rules, "HitPipeline")}')
    saves.append(rules)


def run():
    del _lines[:]
    unreal.AssetRegistryHelpers.get_asset_registry().search_all_assets(True)
    saves = []
    steps = [('table', None)]
    try:
        ps = setup_part_set(saves)
        hbs = setup_hurtboxes(saves)
        setup_moves(saves)
        setup_weapon(saves)
        setup_locomotion(saves)
        setup_kit(ps, saves)
        ai = setup_ai_controller(saves)
        setup_pawn(ai, hbs, saves)
        setup_rules(saves)
    except Exception as e:  # report what was done so far
        import traceback
        log('ERROR: ' + repr(e))
        log(traceback.format_exc())
    saved = []
    for asset in {a.get_path_name(): a for a in saves if a}.values():
        if EAL.save_loaded_asset(asset, False):
            saved.append(asset.get_name())
        else:
            log(f'ERROR: could not save {asset.get_path_name()}')
    log(f'saved {len(saved)}: {", ".join(saved)}')
    out = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'Logs', 'enemy-gorilla', 'setup.log')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'w', encoding='utf-8') as f:
        f.write('\n'.join(_lines) + '\n')
    bad = [l for l in _lines if 'WARNING' in l or 'ERROR' in l]
    for line in bad[:6] + [_lines[-1][:300]]:
        print(line)
    unreal.log('ESITO: ' + ('FAIL' if any('ERROR' in l for l in bad) else 'OK'))
    return saved


if __name__ == '__main__':
    run()
