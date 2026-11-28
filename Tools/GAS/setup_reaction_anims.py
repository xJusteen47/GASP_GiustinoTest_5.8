# Wires the victim reaction animations (react-v3 clips in /Game/GSTN/Combat/Reactions) into the game, by data only. Idempotent.
# Owner 2026-11-14: "state -> animation via data, not hardcoded"; no manual Blueprint wiring.
#
# Run with the editor CLOSED (headless), after a build that contains UGSTN_ReactionAnimComponent and UGSTN_GA_GetupRoll travel:
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<project>/Tools/GAS/setup_reaction_anims.py" -unattended -nullrhi
# It prints at most 5 lines; the full log is Saved/Reaction/setup_reaction_anims.log.
#
# What it does:
#  1. DA_ReactionAnims (UGSTN_ReactionAnimSet) in the Reaction folder, one rule per state (priority high to low):
#       Knockdown (Combat.State.Knockdown): AS_React_GroundHit then AS_React_LieUp held (chained inside the component: no game pose between them)
#       Splat (Combat.State.Splat): AS_React_Splat held        Tumble (Combat.State.Tumble): AS_React_Tumble looped
#       HitStand (Combat.State.Hitstun): AS_React_HitStand held for the whole stun, restarts on Combat.Event.Hit.Received
#       Knockdown after Tumble: the mesh starts 85 cm up and falls into place over 5 frames (ENTRY_DROPS)
#  2. UGSTN_ReactionAnimComponent on /Game/Blueprints/SandboxCharacter_Mover (BP_GASNPP_TestCharacter inherits it) with that set.
#  3. Get-up abilities (/GSTNDefence/Test): GA_GetupNeutral_Test plays AM_React_GetUp, GA_GetupRoll_Test AM_React_Roll (80 cm toward the feet),
#     new GA_GetupRollBack_Test AM_React_RollBack (65 cm toward the head); timelines as long as the clips; on the end the last pose is HELD
#     while it blends out over HOLD_BLEND_FRAMES (the hunched crouch after a get-up: the game pose under it has that long to settle).
#     GA_GroundBounce_Test plays nothing (the Knockdown rule does the ground hit).
#  4. Every KIT_* under /Game/GSTN that has a get-up roll gets GA_GetupRollBack_Test as its roll back.
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import setup_defence_link_content as dl  # noqa: E402  (the shared asset helpers: _Asset, _ability, _tag)

REACT = '/Game/GSTN/Combat/Reactions'
SET_NAME = 'DA_ReactionAnims'
SANDBOX_CHAR = '/Game/Blueprints/SandboxCharacter_Mover'
DEFENCE_TEST = '/GSTNDefence/Test'
KIT_ROOT = '/Game/GSTN'
SIM_HZ = 60.0              # the fixed tick (owner 2026-11-28): one simulation frame = one 60 fps clip frame
HOLD_BLEND_FRAMES = 20      # simulation frames the held last pose of a get-up blends out over (crouch mitigation; 0-30 to tune)
TAIL_BLEND_FRAMES = 6       # getup-momentum-1: frames the get-up blends out over when the player cuts its tail (the next move takes over)

# name, required, blocked, priority, animation, then, end, blend in, chain blend, blend out, restart event (60 fps frames)
# Owner rule 2026-11-14: the first frame of a new animation/state must read as a clear change (feel): blend in 0-1 frames, never soft.
# Long blends only where a join would otherwise pop to the game pose (the end of a reaction, HOLD_BLEND_FRAMES).
RULES = [
    ('Knockdown', 'Combat.State.Knockdown', None, 40, 'AS_React_GroundHit', 'AS_React_LieUp', 'HOLD_LAST_POSE', 1, 1, 6, None),
    ('Splat', 'Combat.State.Splat', None, 30, 'AS_React_Splat', None, 'HOLD_LAST_POSE', 0, 1, 6, None),
    ('Tumble', 'Combat.State.Tumble', None, 20, 'AS_React_Tumble', None, 'LOOP', 1, 1, 6, None),
    # Held for the whole hitstun (react-hook-1 review: it blended out after 6 frames and showed idle for 30), 5 frames out when the stun ends
    ('HitStand', 'Combat.State.Hitstun', 'Combat.State.Tumble', 10, 'AS_React_HitStand', None, 'HOLD_LAST_POSE', 0, 1, 5, 'Combat.Event.Hit.Received'),
]
# Entry drop (rule name -> cm, frames, after rules): the ground hit after a tumble starts at the tumble's height and falls into place instead of
# dropping 85 cm in one frame (react-hook-1 review v61-v62). Presentation only; tune the cm on the video
ENTRY_DROPS = {'Knockdown': (85.0, 5, ['Tumble'])}

# ability, parent class, montage, travel cm, direction, keys (simulation frames, fraction): roll-travel.md's clip frames as they are (60 Hz tick)
# then FAF (clip frame at 60 fps) and exit speed (cm/s), getup-momentum-1: FAF = first frame the pelvis stays >= 85 % of its standing
# height with both feet planted (Tools/AnimPipeline/cards/reaction/getup_faf_measure_ue.py -> Saved/Getup/faf_measure.txt: f20 in all three)
# getup-momentum-2 (owner 2026-11-23): every get-up hands on the SAME speed; in game gstn.Getup.ExitSpeed (default the same value) overrides it
GETUP_EXIT_SPEED = 160.0
GETUPS = [
    ('GA_GetupNeutral_Test', 'GSTN_GA_GetupNeutral', 'AM_React_GetUp', 0.0, None, [], 20, GETUP_EXIT_SPEED),
    ('GA_GetupRoll_Test', 'GSTN_GA_GetupRoll', 'AM_React_Roll', 80.0, 'FACING', [(0, 0.0), (6, 0.0), (10, 0.7), (15, 1.0)], 20, GETUP_EXIT_SPEED),
    ('GA_GetupRollBack_Test', 'GSTN_GA_GetupRoll', 'AM_React_RollBack', 65.0, 'AGAINST_FACING',
     [(0, 0.0), (5, 0.0), (8, 0.17), (10, 0.68), (12, 0.97), (13, 1.0)], 20, GETUP_EXIT_SPEED),
]

_lines = []


def log(msg):
    _lines.append(msg)
    unreal.log(f'[setup_reaction_anims] {msg}')


def _container(names):
    return unreal.GameplayTagLibrary.make_gameplay_tag_container_from_array([dl._tag(n) for n in names])


def _anim(name):
    return unreal.load_asset(f'{REACT}/{name}') if name else None


def reaction_set():
    entry = dl._data_asset(REACT, SET_NAME, unreal.GSTN_ReactionAnimSet)
    rules = []
    for name, req, blocked, prio, anim, then, end, bin_, chain, bout, restart in RULES:
        r = unreal.GSTN_ReactionAnimRule()
        r.set_editor_property('name', name)
        r.set_editor_property('required_tags', _container([req]))
        r.set_editor_property('blocked_tags', _container([blocked] if blocked else []))
        r.set_editor_property('priority', prio)
        r.set_editor_property('animation', _anim(anim))
        if then:
            r.set_editor_property('then_animation', _anim(then))
        r.set_editor_property('end_behaviour', getattr(unreal.GSTN_ReactionAnimEnd, end))
        r.set_editor_property('blend_in_frames', bin_)
        r.set_editor_property('chain_blend_frames', chain)
        r.set_editor_property('blend_out_frames', bout)
        if restart:
            r.set_editor_property('restart_event', dl._tag(restart))
        drop_cm, drop_frames, drop_after = ENTRY_DROPS.get(name, (0.0, 5, []))
        r.set_editor_property('entry_drop_cm', drop_cm)
        r.set_editor_property('entry_drop_frames', drop_frames)
        r.set_editor_property('entry_drop_after_rules', drop_after)
        rules.append(r)
    # Rules other scripts own (setup_air_crouch.py's AirCrouch) are kept, after these: this script rewrites only its own
    own = {spec[0] for spec in RULES}
    rules += [r for r in entry.asset.get_editor_property('rules') if str(r.get_editor_property('name')) not in own]
    entry.array('rules', rules)
    entry.save()
    log(f'{SET_NAME}: {len(rules)} rules')
    directional_hits(entry.asset)
    return entry.asset


# Directional hit additives (hit-react-directional, owner option B 2026-11-16): one additive clip per side (front, back, left, right) for
# the ground base (HitStand) and the air base (Tumble). None = the anim node draws its PLACEHOLDER spine bend (not a pose: the owner
# supervises the real poses). Fill with additive AnimSequence names in REACT when they exist.
DIRECTIONAL_CLIPS = {
    'ground': {'front': None, 'back': None, 'left': None, 'right': None},
    'air': {'front': None, 'back': None, 'left': None, 'right': None},
}
DIRECTIONAL_AIR_TAGS = ['Combat.State.Tumble']
DIRECTIONAL_BLOCKED_TAGS = ['Combat.State.Knockdown', 'Combat.State.Splat']


def directional_hits(asset):
    settings = asset.get_editor_property('directional_hits')
    for key in ('ground', 'air'):
        adds = settings.get_editor_property(key)
        for side, clip in DIRECTIONAL_CLIPS[key].items():
            adds.set_editor_property(side, _anim(clip) if clip else None)
        settings.set_editor_property(key, adds)
    settings.set_editor_property('air_tags', _container(DIRECTIONAL_AIR_TAGS))
    settings.set_editor_property('blocked_tags', _container(DIRECTIONAL_BLOCKED_TAGS))
    asset.set_editor_property('directional_hits', settings)
    unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
    clips = sum(1 for k in DIRECTIONAL_CLIPS.values() for c in k.values() if c)
    log(f'{SET_NAME}: directional hits on, {clips}/8 clips, the rest PLACEHOLDER bend')


def character_component(rset):
    import setup_traversal_presentation as tp
    bp = unreal.load_asset(SANDBOX_CHAR)
    comp, added = tp.add_component(bp, unreal.GSTN_ReactionAnimComponent, 'GSTN_ReactionAnim')
    if not comp:
        log('ERROR: could not add the reaction component')
        return
    # Only an empty slot gets this script's set: the character may run another one on purpose (DA_ReactionAnims_HitAdd from
    # set_hit_additives_only.py), which a re-run must not swap back (60 Hz regeneration, 2026-11-28)
    current = comp.get_editor_property('reaction_set')
    if current is None:
        comp.set_editor_property('reaction_set', rset)
        added = True
    elif current != rset:
        log(f'SandboxCharacter_Mover keeps its reaction set {current.get_name()} (not {SET_NAME})')
    if added:
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
    log(f'SandboxCharacter_Mover reaction component: {"written" if added else "unchanged"}')


def getup(name, parent, montage_name, distance, direction, keys, faf_clip=None, exit_speed=0.0):
    """faf_clip (getup-momentum-1, owner 2026-11-21): the clip frame (60 fps) control returns on; the rest of the clip is the cancellable
    tail, cut when the player acts, played to the end otherwise. exit_speed: cm/s handed to the next move when the tail is cut"""
    cls = dl._ability(DEFENCE_TEST, name, parent)
    cdo = unreal.get_default_object(cls)
    montage = unreal.load_asset(f'{REACT}/{montage_name}')
    if not montage:
        log(f'ERROR: {montage_name} missing, {name} left alone')
        return cls
    before = cdo.get_editor_property('timeline').export_text()
    frames = max(1, math.ceil(montage.get_play_length() * SIM_HZ))
    cdo.set_editor_property('total_frames', frames)
    tl = cdo.get_editor_property('timeline')
    tl.set_editor_property('total_frames', frames)
    faf = frames if faf_clip is None else min(frames, max(1, math.ceil(faf_clip / 60.0 * SIM_HZ)))
    # The class property is what survives a save (an FAF only in the timeline struct came back as the end after a reload); the
    # ability rebuilds the timeline's FAF and tail from it on init, load and edit
    cdo.set_editor_property('actionable_frame', faf if faf < frames else 0)
    tl.set_editor_property('first_actionable_frame', faf)
    tail = tl.get_editor_property('tail')
    tail.set_editor_property('has_tail', faf < frames)
    tail.set_editor_property('start_frame', -1)                    # = FAF
    tail.set_editor_property('blend_out_frames', TAIL_BLEND_FRAMES)
    tl.set_editor_property('tail', tail)
    tl.set_editor_property('montage', montage)
    tl.set_editor_property('end_blend_out_frames', HOLD_BLEND_FRAMES)
    tl.set_editor_property('hold_pose_on_end', True)
    tl.set_editor_property('ignore_move_input', True)   # the stick neither walks nor turns a get-up (react-hook-1 review)
    cdo.set_editor_property('timeline', tl)
    cdo.set_editor_property('exit_speed', float(exit_speed))
    if direction:
        cdo.set_editor_property('travel_distance_cm', distance)
        cdo.set_editor_property('travel_direction', getattr(unreal.GSTN_GetupTravelDirection, direction))
        tk = []
        for f, frac in keys:
            k = unreal.GSTN_GetupTravelKey()
            k.set_editor_property('frame', f)
            k.set_editor_property('fraction', frac)
            tk.append(k)
        cdo.set_editor_property('travel_keys', tk)
    path = f'{DEFENCE_TEST}/{name}'
    if os.environ.get('REACTION_NO_SAVE') != '1':   # getup-momentum-1: in memory only for a capture before the owner OKs the Blueprints
        unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    log(f'{name}: {frames} frames, FAF {faf} (tail cut [{faf},{frames})), exit {exit_speed:.0f} cm/s, {montage_name}, travel {distance:.0f} cm'
        + ('' if before != tl.export_text() else ' (timeline unchanged)'))
    return cls


def ground_bounce_plays_nothing():
    cls = unreal.EditorAssetLibrary.load_blueprint_class(f'{DEFENCE_TEST}/GA_GroundBounce_Test')
    if not cls:
        return
    cdo = unreal.get_default_object(cls)
    tl = cdo.get_editor_property('timeline')
    if tl.get_editor_property('montage'):
        tl.set_editor_property('montage', None)
        cdo.set_editor_property('timeline', tl)
        unreal.EditorAssetLibrary.save_asset(f'{DEFENCE_TEST}/GA_GroundBounce_Test', only_if_is_dirty=False)
        log('GA_GroundBounce_Test: montage cleared (the Knockdown rule plays the ground hit)')


def kits(rollback_cls):
    changed = []
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in reg.get_assets_by_path(KIT_ROOT, recursive=True):
        if not str(data.asset_name).startswith('KIT_'):
            continue
        kit = data.get_asset()
        if isinstance(kit, unreal.GSTN_PrimaryKitDefinition) and unreal.GSTN_DefenceContentLibrary.write_kit_getup_roll_back(kit, rollback_cls):
            unreal.EditorAssetLibrary.save_loaded_asset(kit, False)
            changed.append(str(data.asset_name))
    log(f'kits with a roll back: {", ".join(changed) if changed else "none changed"}')


def run():
    del _lines[:]
    if os.environ.get('REACTION_ONLY_GETUPS') == '1':   # getup-momentum-1: only the get-up abilities (FAF, tail, exit speed)
        for g in GETUPS:
            getup(*g)
        return _finish_log()
    rset = reaction_set()
    character_component(rset)
    classes = {g[0]: getup(*g) for g in GETUPS}
    ground_bounce_plays_nothing()
    kits(classes['GA_GetupRollBack_Test'])
    return _finish_log()


def _finish_log():
    out_dir = os.path.join(unreal.Paths.project_saved_dir(), 'Reaction')
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, 'setup_reaction_anims.log'), 'w') as f:
        f.write('\n'.join(_lines) + '\n')
    return _lines[-5:]


if __name__ == '__main__':
    for line in run():
        print(line)
