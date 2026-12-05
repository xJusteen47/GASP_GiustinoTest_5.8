# The "critter": a small four-legged minion for the minion arena (owner 2026-12-05: "tanti minion, nemici piccoli a quattro zampe che
# attaccano, saltano, hanno un attacco in salto, e basta"). A full fighter like the gorilla (GSTNEnemy: brain -> input command, so it is in the
# rollback like a player and gets the fighters' knockback, tumble and wall bounce-off), only small, light and fast. Rerun-safe: every asset is
# created once and its data is rewritten from the specs below on every run.
#
# Headless (editor closed):
#   UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<proj>/Tools/GAS/setup_enemy_critter.py" -unattended -nullrhi
# In the editor (Output Log, Python):  py "<proj>/Tools/GAS/setup_enemy_critter.py"
#
# Writes under /Game/GSTN/Characters/Enemies/Critter (Tools/GASNPPTest/minion_arena.py spawns BP_Enemy_Critter):
#   HBS_Enemy_Critter     actor-space hurtboxes for a low capsule: a long body box and a head sphere in front; light (WeightScale 0.6): flies far
#   Moves/TL_Critter_Bite, MD_Critter_Bite      the bite: the playtest jab (TL_Playtest_GroundHit) slower to start, low (the player's legs and
#                         hips) and short. Behaviour GA_Playtest_GroundHit, like MD_Playtest_GroundHit
#   Moves/TL_Critter_Pounce, MD_Critter_Pounce  the jump attack: the Overlord dropkick (TL_Overlord_Dropkick, it takes off from the ground by itself)
#                         with hitboxes and body capsules scaled to the critter. Behaviour GA_Overlord_Dropkick, like MD_Overlord_Dropkick
#   WPN_Enemy_Critter     bite on Command.Attack.Neutral (grounded), pounce on Command.Combo.AttackSpecial.Neutral (the gorilla's dropkick slot)
#   KIT_Enemy_Critter     copy of KIT_Test_Playtest (its jump, defence and landing content): critter weapon, quick walk, low jump
#   BP_EnemyAI_Critter    AI controller (GSTN_EnemyAIController) with the critter loadout, team 1
#   BP_Enemy_Critter      child of BP_GASNPP_TestCharacter: low capsule, the mannequin hidden (greybox: body, head, four legs and a tail as cubes),
#                         the hurtbox set, the brain (bite, hop = Command.Movement.Jump, pounce)
# Moves are move assets (MD_ + TL_, move-as-asset phase 4): the kit binds the MD_, no inline timeline is written on any ability.
# Out: Saved/Logs/enemy-critter/setup.log (one line per asset; WARNING / ERROR lines first on the console). Last line: ESITO: OK | FAIL
import os
import re
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
# Pure text helpers of the gorilla script (no editor state): the timeline text is edited the same way
from setup_enemy_gorilla import (_fmt, _list_field, _scale_field, _scale_vectors, _set_scalar, _shift_frames, _tags,  # noqa: E402
                                 _track_kind, NUM)

DIR = '/Game/GSTN/Characters/Enemies/Critter'
MOVES = DIR + '/Moves'
SRC_KIT = '/Game/GSTN/Characters/Overlord/Kits/KIT_Test_Playtest'
SRC_WPN = '/Game/GSTN/Characters/Overlord/Kits/WPN_Test_OverlordDropkick'
SRC_BITE_TL = '/Game/GSTN/Characters/Overlord/Moves/Playtest/TL_Playtest_GroundHit'
SRC_BITE_GA = '/Game/GSTN/Characters/Overlord/Moves/Playtest/GA_Playtest_GroundHit.GA_Playtest_GroundHit_C'
SRC_POUNCE_TL = '/Game/GSTN/Characters/Overlord/Moves/Dropkick/TL_Overlord_Dropkick'
SRC_POUNCE_GA = '/Game/GSTN/Characters/Overlord/Moves/Dropkick/GA_Overlord_Dropkick.GA_Overlord_Dropkick_C'
SRC_PAWN = '/Game/GSTN/Core/BP_GASNPP_TestCharacter'
COLOUR_MATERIAL = '/Game/GSTN/Maps/Hub/MI_Hub_Red'   # made by the hub builder; the engine's grey when missing

L = unreal.GSTN_PropertyTextLibrary
EAL = unreal.EditorAssetLibrary

# ---------------------------------------------------------------------------------------------------------------------------- numbers
# Capsule: radius, half height (the player is 30 x 86). Low and wide: the capsule centre is 40 cm above the ground
CAPSULE = (32.0, 40.0)
# The mannequin stays (the pawn's animation and presentation need a mesh) but is hidden: the cubes below are the critter. Small, feet on the floor
HIDE_MANNEQUIN = True
MESH_SCALE = 0.45
MESH_Z = -CAPSULE[1] - 2.0
# Hurtboxes, actor space (origin = capsule centre, X forward, Y right): (name, shape, extent, location, tag, priority)
HURTBOXES = [
    ('Body', 'BOX', (45.0, 22.0, 22.0), (0.0, 0.0, 0.0), 'Combat.Hurtbox.Torso', 0),
    ('Head', 'SPHERE', (17.0, 17.0, 17.0), (52.0, 0.0, 12.0), 'Combat.Hurtbox.Head', 1),
]
# Knockback weight (1 = a standard fighter): light, so a launch carries it across the room and into the walls
WEIGHT_SCALE = 0.6

# Bite, from the playtest jab (32 frames): (total frames, startup shift, damage scale, reach scale, hitbox size scale, hitbox height)
# The hitbox sits 55 cm above the ground (Z +15 from the capsule centre): the player's legs and hips (feet hurtbox to ~54 cm, torso from ~46 cm)
BITE = dict(total=40, shift=6, damage=0.6, reach=0.75, size=0.7, z=15.0)
# Pounce, from the Overlord dropkick: every hitbox, extra hurtbox and body capsule scaled; damage scaled
POUNCE = dict(scale=0.55, damage=0.7)
MAX_TURN_DEG = 60.0   # a move snaps the facing at most this much (critters are nimble)

# Weapon bindings: (command, move asset, require tags, ignore tags)
BINDINGS = [
    ('Command.Attack.Neutral', 'MD_Critter_Bite', ['Input.Context.Grounded'], []),
    ('Command.Combo.AttackSpecial.Neutral', 'MD_Critter_Pounce', ['Input.Context.Grounded'], []),
]
KIT_STATS = {'Combat.SetByCaller.Stat.WalkSpeed': 480.0, 'Combat.SetByCaller.Stat.JumpVelocity': 650.0}

# Brain (UGSTN_FighterBrainSource). Ranges are capsule centre to capsule centre: the bite reaches ~49 cm (jab 65 x 0.75) plus its hitbox,
# the player is 30 cm wide, so in range under ~120 cm. Many critters at once: a long pause between actions, so the room is not a blender
BRAIN = {'SightRangeCm': 4000.0, 'MaxTurnRateDegPerSec': 0.0, 'StopDistanceCm': 95.0, 'ApproachStick': 1.0, 'TurnStick': 0.3,
         'DecisionIntervalFrames': 2, 'MinFramesBetweenActions': 50, 'ReactionFrames': 10, 'RandomSeed': 11}
BUSY = ['Combat.State.Hitstun', 'Combat.State.Hitstop', 'Combat.State.InTimeline', 'Combat.State.Tumble', 'Combat.State.Knockdown',
        'Combat.Link.Role.Grabbed']
# (name, command, min cm, max cm, facing deg, cooldown frames, weight)
ACTIONS = [
    ('Bite', 'Command.Attack.Neutral', 0, 120, 40, 60, 1.0),
    ('Hop', 'Command.Movement.Jump', 140, 650, 70, 100, 0.5),
    ('Pounce', 'Command.Combo.AttackSpecial.Neutral', 180, 450, 25, 180, 0.8),
]
# Greybox look (engine cube = 100 cm): (component, location, scale). Legs reach the floor (z -40), body above them
CUBES = [
    ('Look_Body', (0.0, 0.0, 2.0), (0.9, 0.44, 0.4)),
    ('Look_Head', (52.0, 0.0, 14.0), (0.32, 0.3, 0.3)),
    ('Look_LegFL', (30.0, -16.0, -26.0), (0.12, 0.12, 0.3)),
    ('Look_LegFR', (30.0, 16.0, -26.0), (0.12, 0.12, 0.3)),
    ('Look_LegBL', (-30.0, -16.0, -26.0), (0.12, 0.12, 0.3)),
    ('Look_LegBR', (-30.0, 16.0, -26.0), (0.12, 0.12, 0.3)),
    ('Look_Tail', (-56.0, 0.0, 12.0), (0.25, 0.06, 0.06)),
]

_lines = []


def log(msg):
    _lines.append(str(msg))
    unreal.log(f'[enemy_critter] {msg}')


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
    if asset is None:
        raise RuntimeError(f'cannot create {path}')
    log(f'created {path}')
    return asset


def _duplicate(src, folder, name):
    path = f'{folder}/{name}'
    asset = unreal.load_asset(path)
    if asset:
        return asset
    _ensure_dir(folder)
    if not EAL.duplicate_asset(src, path):
        raise RuntimeError(f'cannot copy {src} to {path}')
    log(f'copied {src} -> {path}')
    return unreal.load_asset(path)


def _bp_child(folder, name, parent_class):
    path = f'{folder}/{name}'
    bp = unreal.load_asset(path)
    if not bp:
        _ensure_dir(folder)
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent_class)
        bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Blueprint, factory)
        if bp is None:
            raise RuntimeError(f'cannot create {path}')
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        log(f'created {path} (child of {parent_class.get_name()})')
    return bp, EAL.load_blueprint_class(path)


def _object_path(folder, name):
    return f'{folder}/{name}.{name}'


def _class_path(folder, name):
    return f'{folder}/{name}.{name}_C'


# ---------------------------------------------------------------------------------------------------------------------------- hurtboxes
def setup_hurtboxes(saves):
    hbs = _data_asset(DIR, 'HBS_Enemy_Critter', unreal.GSTN_HurtboxSetDefinition)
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
    log(f'HBS_Enemy_Critter {[(b[0], b[3]) for b in HURTBOXES]} weight scale {WEIGHT_SCALE}')
    saves.append(hbs)


# ---------------------------------------------------------------------------------------------------------------------------- moves
def _bite_text(jab_text):
    prefix, tracks, suffix = _list_field(jab_text, 'Tracks')
    out, hitboxes = [], 0
    for track in tracks:
        kind = _track_kind(track)
        if kind == 'GSTN_TimelineTrack_CancelWindow':
            continue   # no cancels: a critter bites and that is it
        if kind == 'GSTN_TimelineTrack_Hitbox':
            track = _scale_vectors(track, 'Extent', BITE['size'], BITE['size'], BITE['size'])
            track = _scale_vectors(track, 'Offset', BITE['reach'], 1.0, 1.0, set_y=0.0, set_z=BITE['z'])
            track = _scale_field(track, 'Damage', BITE['damage'])
            track = _shift_frames(track, BITE['shift'])
            hitboxes += 1
        out.append(track)
    text = prefix + ','.join(out) + suffix
    text = _set_scalar(text, 'TotalFrames', BITE['total'])
    text = _set_scalar(text, 'FirstActionableFrame', BITE['total'])
    text = re.sub(r'MaxTurnDegrees=' + NUM, f'MaxTurnDegrees={_fmt(MAX_TURN_DEG)}', text, count=1)
    return text, hitboxes


def _pounce_text(text):
    s = POUNCE['scale']
    prefix, tracks, suffix = _list_field(text, 'Tracks')
    out, scaled = [], 0
    for track in tracks:
        kind = _track_kind(track)
        if kind in ('GSTN_TimelineTrack_Hitbox', 'GSTN_TimelineTrack_Hurtbox'):
            track = _scale_vectors(track, 'Extent', s, s, s)
            track = _scale_vectors(track, 'Offset', s, s, s)
            if kind == 'GSTN_TimelineTrack_Hitbox':
                track = _scale_field(track, 'Damage', POUNCE['damage'])
            scaled += 1
        elif kind == 'GSTN_TimelineTrack_BodyCapsule':
            track = _scale_vectors(track, 'Offset', s, s, s)
            track = _scale_field(track, 'HalfHeight', s)
            track = _scale_field(track, 'Radius', s)
            scaled += 1
        out.append(track)
    return prefix + ','.join(out) + suffix, scaled


def _move_asset(name, timeline_name, behaviour, note, saves):
    md = _data_asset(MOVES, name, unreal.GSTN_MoveDefinition)
    _set_text(md, 'Kind', 'WithGraph', name)
    _set_text(md, 'Behaviour', f'"{behaviour}"', name)
    variant = (f'(Label="v1",Timeline="{_object_path(MOVES, timeline_name)}",State=Draft,'
               f'Note="{note}")')
    _set_text(md, 'Variants', f'({variant})', name)
    _set_text(md, 'ActiveVariant', 'v1', name)
    back = L.get_property_text(md, 'Variants')
    log(f'{name}: behaviour {L.get_property_text(md, "Behaviour")}, variants {back[:200]}')
    if timeline_name not in back:
        log(f'ERROR: {name} has no variant on {timeline_name}')
    saves.append(md)


def setup_moves(saves):
    # Bite: a copy of the jab's timeline asset, reshaped
    src = unreal.load_asset(SRC_BITE_TL)
    if not src:
        raise RuntimeError(f'no {SRC_BITE_TL} (move-as-asset phase 4 makes it)')
    tl = _duplicate(SRC_BITE_TL, MOVES, 'TL_Critter_Bite')
    text, hitboxes = _bite_text(L.get_property_text(src, 'Data'))
    if _set_text(tl, 'Data', text, 'TL_Critter_Bite'):
        back = L.get_property_text(tl, 'Data')
        log(f'TL_Critter_Bite: {BITE}, hitbox tracks {hitboxes}, space Root in text {back.count("Space=Root")}, '
            f'BakedSocket in text {back.count("BakedSocket")}')
        if 'BakedSocket' in back:
            log('WARNING: the bite has a baked-socket hitbox: its height follows the mannequin hand, not BITE z (check with the hitbox view)')
    saves.append(tl)
    _move_asset('MD_Critter_Bite', 'TL_Critter_Bite', SRC_BITE_GA, 'Morso del critter dal jab di playtest (setup_enemy_critter.py)', saves)

    # Pounce: the dropkick takes off by itself; everything that has a size is scaled to the critter
    src = unreal.load_asset(SRC_POUNCE_TL)
    if not src:
        raise RuntimeError(f'no {SRC_POUNCE_TL}')
    tl = _duplicate(SRC_POUNCE_TL, MOVES, 'TL_Critter_Pounce')
    text, scaled = _pounce_text(L.get_property_text(src, 'Data'))
    if _set_text(tl, 'Data', text, 'TL_Critter_Pounce'):
        log(f'TL_Critter_Pounce: x{POUNCE["scale"]}, damage x{POUNCE["damage"]}, tracks scaled {scaled}')
    saves.append(tl)
    _move_asset('MD_Critter_Pounce', 'TL_Critter_Pounce', SRC_POUNCE_GA, 'Balzo del critter dal dropkick (setup_enemy_critter.py)', saves)


def setup_weapon(saves):
    wpn = _duplicate(SRC_WPN, DIR, 'WPN_Enemy_Critter')
    rows = []
    for command, move, require, ignore in BINDINGS:
        rows.append(f'(Command=(TagName="{command}"),Requirements=(RequireTags={_tags(require)},IgnoreTags={_tags(ignore)}),'
                    f'Move="{_object_path(MOVES, move)}")')
    _set_text(wpn, 'Bindings', '(' + ','.join(rows) + ')', 'WPN_Enemy_Critter')
    _set_text(wpn, 'DisplayName', 'INVTEXT("CRITTER")', 'WPN_Enemy_Critter')
    back = L.get_property_text(wpn, 'Bindings')
    log(f'WPN_Enemy_Critter bindings: {[b[0] + " -> " + b[1] for b in BINDINGS]}; moves in text {back.count("MD_Critter_")} (want 2)')
    saves.append(wpn)


def setup_kit(saves):
    src = unreal.load_asset(SRC_KIT)
    kit = _duplicate(SRC_KIT, DIR, 'KIT_Enemy_Critter')
    _set_text(kit, 'DisplayName', 'INVTEXT("CRITTER")', 'kit')
    _set_text(kit, 'PrimaryWeapon', _object_path(DIR, 'WPN_Enemy_Critter'), 'kit')
    _set_text(kit, 'Stats', '(Values=(' + ','.join(f'(Stat=(TagName="{k}"),Value={_fmt(v)})' for k, v in KIT_STATS.items()) + '))', 'kit')
    # No filler moves: the critter's attacks are exactly its two bindings (the jump is a kit binding of the playtest kit)
    cs = L.get_property_text(src, 'CommandSet').replace('bFillMissingMoves=True', 'bFillMissingMoves=False')
    _set_text(kit, 'CommandSet', cs, 'kit')
    kb = L.get_property_text(kit, 'KitBindings')
    ext = L.get_property_text(kit, 'Extensions')
    ext_types = re.findall(r'/Script/[A-Za-z]+\.([A-Za-z_]+)', ext)
    log(f'KIT_Enemy_Critter: stats {KIT_STATS}; jump binding in the kit: {"Command.Movement.Jump" in kb}; extensions {ext_types}')
    if 'Command.Movement.Jump' not in kb:
        log('WARNING: KIT_Test_Playtest has no Command.Movement.Jump kit binding: the brain\'s Hop will be refused (the critter still bites and pounces)')
    if 'PartSet' in ext:
        log('WARNING: the copied kit carries a part set extension: the critter has no parts, remove it by hand')
    saves.append(kit)


# ---------------------------------------------------------------------------------------------------------------------------- Blueprints
def setup_ai_controller(saves):
    bp, cls = _bp_child(DIR, 'BP_EnemyAI_Critter', unreal.GSTN_EnemyAIController.static_class())
    cdo = unreal.get_default_object(cls)
    _set_text(cdo, 'Loadout', '(PrimaryKit=GSTN_PrimaryKit:KIT_Enemy_Critter)', 'BP_EnemyAI_Critter')
    _set_text(cdo, 'Team', '1', 'BP_EnemyAI_Critter')
    log(f'BP_EnemyAI_Critter loadout {L.get_property_text(cdo, "Loadout")[:80]} team {L.get_property_text(cdo, "Team")}')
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
        tuning.set_editor_property(re.sub(r'(?<!^)(?=[A-Z])', '_', k).lower(), v)
    tuning.set_editor_property('busy_tags', _container(BUSY))
    brain.set_editor_property('tuning', tuning)
    actions = []
    for name, cmd, lo, hi, facing, cooldown, weight in ACTIONS:
        a = unreal.GSTN_FighterBrainAction()
        a.set_editor_property('name', name)
        a.set_editor_property('command', _tag(cmd))
        a.set_editor_property('min_range_cm', float(lo))
        a.set_editor_property('max_range_cm', float(hi))
        a.set_editor_property('max_facing_error_deg', float(facing))
        a.set_editor_property('cooldown_frames', cooldown)
        a.set_editor_property('weight', weight)
        actions.append(a)
    brain.set_editor_property('actions', actions)
    return brain


def setup_pawn(ai_class, saves):
    bp, cls = _bp_child(DIR, 'BP_Enemy_Critter', EAL.load_blueprint_class(SRC_PAWN))
    sub, lib, found = _subobjects(bp)
    log(f'BP_Enemy_Critter components: {sorted(found)}')

    cap = _editable_template(bp, lib, found['Capsule'][1], 'Capsule') if 'Capsule' in found else None
    if cap:
        cap.set_editor_property('capsule_radius', CAPSULE[0])
        cap.set_editor_property('capsule_half_height', CAPSULE[1])
    else:
        log('ERROR: no Capsule component: the critter keeps the player capsule')
    mesh = _editable_template(bp, lib, found['SkeletalMesh'][1], 'SkeletalMesh') if 'SkeletalMesh' in found else None
    if mesh:
        mesh.set_editor_property('relative_location', unreal.Vector(0.0, 0.0, MESH_Z))
        mesh.set_editor_property('relative_scale3d', unreal.Vector(MESH_SCALE, MESH_SCALE, MESH_SCALE))
        mesh.set_editor_property('hidden_in_game', HIDE_MANNEQUIN)
        # Hidden is presentation only: the pose keeps ticking, so nothing that reads the skeleton notices
        try:
            mesh.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
        except Exception as e:   # noqa: BLE001
            log(f'WARNING: anim tick option not set on the hidden mannequin: {e!r}')
    combat = _editable_template(bp, lib, found['GSTN_CombatSim'][1], 'GSTN_CombatSim') if 'GSTN_CombatSim' in found else None
    if combat:
        # The override template keeps no instanced subobject of the parent's (the gorilla's first PIE logged "no context provider"): copy it
        _, plib, pfound = _subobjects(unreal.load_asset(SRC_PAWN))
        parent_combat = plib.get_object(pfound['GSTN_CombatSim'][1])
        parent_cp = parent_combat.get_editor_property('context_provider') if parent_combat else None
        if parent_cp:
            cp = unreal.new_object(parent_cp.get_class(), combat, 'ContextProvider')
            for p in L.list_properties(parent_cp):
                p = p.split(' : ')[0]
                L.set_property_text(cp, p, L.get_property_text(parent_cp, p))
            combat.set_editor_property('context_provider', cp)
            log(f'combat: context provider {parent_cp.get_class().get_name()} copied')
        else:
            log('WARNING: the parent combat component has no context provider to copy')
        _set_text(combat, 'HurtboxSet', _object_path(DIR, 'HBS_Enemy_Critter'), 'combat')
        combat.set_editor_property('input_source', _brain(combat))
        _set_text(combat, 'bAddPrecisionAim', 'False', 'combat')
        _set_text(combat, 'bAddSteerIndicator', 'False', 'combat')
        log(f'combat: hurtboxes {L.get_property_text(combat, "HurtboxSet")}, input source {L.get_property_text(combat, "InputSource")[:120]}')
    else:
        log('ERROR: no GSTN_CombatSim component: no brain, no hurtboxes')

    root_handle = found['Capsule'][0] if 'Capsule' in found else None
    cube_mesh = unreal.load_asset('/Engine/BasicShapes/Cube')
    colour = unreal.load_asset(COLOUR_MATERIAL)
    for name, loc, scale in CUBES:
        if name in found:
            c = lib.get_object(found[name][1])
        else:
            params = unreal.AddNewSubobjectParams(parent_handle=root_handle, new_class=unreal.StaticMeshComponent, blueprint_context=bp)
            handle, fail = sub.add_new_subobject(params)
            if not fail.is_empty():
                log(f'ERROR: cannot add {name}: {fail}')
                continue
            sub.rename_subobject(handle, unreal.Text(name))
            c = lib.get_object(lib.get_data(handle))
            log(f'added component {name}')
        c.set_editor_property('static_mesh', cube_mesh)
        c.set_editor_property('relative_location', unreal.Vector(*loc))
        c.set_editor_property('relative_scale3d', unreal.Vector(*scale))
        if colour:
            c.set_material(0, colour)
        c.set_collision_profile_name('NoCollision')
        c.set_editor_property('generate_overlap_events', False)
        c.set_editor_property('can_character_step_up_on', unreal.CanBeCharacterBase.ECB_NO)
    if not colour:
        log(f'WARNING: no {COLOUR_MATERIAL}: the critter is engine grey (build the hub once to make the colours)')

    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(cls)
    cdo.set_editor_property('ai_controller_class', ai_class)
    _set_text(cdo, 'AutoPossessAI', 'PlacedInWorldOrSpawned', 'pawn')
    _set_text(cdo, 'AutoPossessPlayer', 'Disabled', 'pawn')
    log(f'BP_Enemy_Critter: capsule {CAPSULE}, mannequin hidden {HIDE_MANNEQUIN}, AI {L.get_property_text(cdo, "AIControllerClass")}')
    saves.append(bp)


def run():
    del _lines[:]
    unreal.AssetRegistryHelpers.get_asset_registry().search_all_assets(True)
    saves = []
    try:
        setup_hurtboxes(saves)
        setup_moves(saves)
        setup_weapon(saves)
        setup_kit(saves)
        ai = setup_ai_controller(saves)
        setup_pawn(ai, saves)
    except Exception as e:   # report what was done so far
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
    out = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'Logs', 'enemy-critter', 'setup.log')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    bad = [line for line in _lines if 'WARNING' in line or 'ERROR' in line]
    verdict = 'ESITO: ' + ('FAIL' if any('ERROR' in line for line in bad) else 'OK')
    with open(out, 'w', encoding='utf-8') as f:
        f.write('\n'.join(_lines + [verdict]) + '\n')
    for line in bad[:6] + [_lines[-1][:300]]:
        print(line)
    unreal.log(verdict + f' ({out})')
    return saved


if __name__ == '__main__':
    run()
