# Owner 2026-11-30: the Overlord's neutral special, a shockwave from a sword swing; crouch pressed during the startup makes it vertical (rising
# swing from a crouched charge). Chargeable and aimable as the F.S; the charge grows damage and size (card choice B). Design, numbers and the
# reasons: Tools/GAS/overlord_wave_special_data.py (pure Python) and docs/notes/overlord-ref-moves.md section "N.Sp".
# Greybox phase: capsule key poses made from numbers (pose language of greybox/make_capsule_clips.py), the sword shows in hand because the
# montage names contain "OverlordRef_NS" (gstn.Greybox.SwordMoves). No final animation touched.
#
# Writes (a rerun rewrites its own assets; setup_guard keeps a hand-edited timeline):
#   /Game/GSTN/Greybox/Clips/AS_GSTN_Greybox_Ref_NSpWave{H,V}   capsule clips
#   Characters/Overlord/Moves/Ref/AM_OverlordRef_NSpWave{H,V}   montages
#   Characters/Overlord/Moves/Ref/DA_OverlordRef_NSpWave{H,V}   the waves (UGSTN_ProjectileDefinition)
#   Characters/Overlord/Moves/Ref/TL_Overlord_RefNSpWave{H,V}   timelines: Charge Hold + release turn, Fire Projectile key; H also the
#                                                               Tags + Cancel windows into the vertical command
#   Characters/Overlord/Moves/Ref/GA_Overlord_RefNSpWave{H,V}   Blueprint children of UGSTN_GA_TestKitStrike
# Changes (backed up to Saved/Backups/GAS/<time>/ first): KIT_Test_Overlord and KIT_Test_Playtest (WAVE_KITS=KIT_A,KIT_B replaces the list):
#   the kit binding of Command.Special.Neutral on the ground -> H (replaced in place, or a new one first); a binding Command.Special.WaveVertical
#   requiring Overlord.State.WaveStartup -> V; the command set's slot "crouch press -> Command.Special.WaveVertical" (fall-through, so a press the
#   command cannot use stays the crouch's). ABP_GSTN_GreyboxCapsule MoveOverrides merged (WAVE_CAPSULE=0 skips that shared Blueprint).
#
# Headless (editor closed):  .\Tools\CI\Save-Assets.ps1 -Script Tools\GAS\setup_overlord_wave_special.py
# Output: Saved/OverlordRefMoves/setup_overlord_wave_special.txt, at most 5 printed lines.
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (HERE, os.path.join(HERE, 'greybox')):
    if _p not in sys.path:
        sys.path.insert(0, _p)
import setup_guard  # noqa: E402
import gstn_content as gc  # noqa: E402
import overlord_wave_special_data as W  # noqa: E402
import make_capsule_clips as mcc  # noqa: E402
import setup_overlord_ref_moves as R  # noqa: E402  (helpers only: importing it runs nothing)

DIR = gc.move_folder('Ref')
CLIP_DIR = mcc.DIR
_ENV_KITS = [k.strip() for k in os.environ.get('WAVE_KITS', '').split(',') if k.strip()]
KITS = _ENV_KITS or ['KIT_Test_Overlord', 'KIT_Test_Playtest']
CAPSULE = os.environ.get('WAVE_CAPSULE', '1') != '0'
AIRBORNE, LINKED = 'Input.Context.Airborne', 'Combat.Link.Linked'
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'OverlordRefMoves', 'setup_overlord_wave_special.txt')
_lines = []

# ---- capsule key poses (frame, pose) at 60 fps. Sword in the right hand along the forearm (the greybox blade follows lowerarm_r -> hand_r)
# H: the sword drawn back to the right side (the charge stands here, frame 6), one flat swing across the front (crossing the facing at 14,
# the wave leaves), follow-through to the left, back to idle
H_WIND = {'twist': 55, 'lean': -4, 'drop': 10, 'arm_r': 70, 'out_r': 85, 'elbow_r': 25, 'arm_l': 30, 'out_l': 20, 'elbow_l': 70,
          'leg_l': 25, 'knee_l': 20, 'leg_r': -15, 'knee_r': 25}
H_HOLD = dict(H_WIND, twist=62, drop=14, lean=-8)
H_CROSS = {'twist': 0, 'lean': 14, 'drop': 12, 'fwd': 14, 'arm_r': 90, 'out_r': 0, 'elbow_r': 0, 'arm_l': 0, 'out_l': 30, 'elbow_l': 40,
           'leg_r': 40, 'knee_r': 35, 'leg_l': -20, 'knee_l': 15}
H_FOLLOW = {'twist': -55, 'lean': 20, 'drop': 12, 'fwd': 18, 'arm_r': 85, 'out_r': -40, 'elbow_r': 0, 'arm_l': -20, 'out_l': 35,
            'leg_r': 45, 'knee_r': 40, 'leg_l': -25, 'knee_l': 15}
# V: crouched low with the sword down and back by the right foot (the charge pose that tells the two apart), then one rising swing from below
# up in front (crossing the facing at 12), the body standing up into it
V_LOW = dict(mcc.CROUCH, lean=30, arm_r=-35, out_r=25, elbow_r=0, arm_l=20, out_l=30, elbow_l=60, twist=20)
V_HOLD = dict(V_LOW, drop=46, lean=34)
V_RISE = {'twist': 0, 'lean': 4, 'drop': 10, 'fwd': 10, 'arm_r': 90, 'out_r': 0, 'elbow_r': 0, 'arm_l': -10, 'out_l': 35,
          'leg_r': 30, 'knee_r': 25, 'leg_l': -10, 'knee_l': 10}
V_UP = {'twist': -10, 'lean': -14, 'drop': 0, 'fwd': 6, 'arm_r': 165, 'out_r': 0, 'elbow_r': 0, 'arm_l': -20, 'out_l': 40, 'head': -10,
        'leg_r': 20, 'knee_r': 10, 'leg_l': -15, 'knee_l': 5}
POSES = {
    'H': [(0, mcc.IDLE), (4, H_WIND), (6, H_HOLD), (11, H_WIND), (14, H_CROSS), (18, H_FOLLOW), (28, H_FOLLOW), (42, mcc.IDLE), (50, mcc.IDLE)],
    'V': [(0, mcc.CROUCH), (3, V_LOW), (4, V_HOLD), (9, V_LOW), (12, V_RISE), (16, V_UP), (28, V_UP), (42, mcc.IDLE), (50, mcc.IDLE)],
}


def log(msg):
    _lines.append(str(msg))
    unreal.log(f'[overlord_wave_special] {msg}')


def _exists(path):
    return unreal.EditorAssetLibrary.does_asset_exist(path)


def _clip(rig, key):
    m = W.MOVES[key]
    name = f"AS_GSTN_Greybox_Ref_{m['asset']}"
    path = f'{CLIP_DIR}/{name}'
    seq = unreal.load_asset(path) if _exists(path) else None
    if not seq:
        factory = unreal.AnimSequenceFactory()
        factory.set_editor_property('target_skeleton', rig.skeleton)
        anim_settings = unreal.get_default_object(unreal.AnimationSettings)
        prev_fps = anim_settings.get_editor_property('default_frame_rate')
        anim_settings.set_editor_property('default_frame_rate', unreal.FrameRate(int(W.ANIM_FPS), 1))
        try:
            seq = R._tools().create_asset(name, CLIP_DIR, unreal.AnimSequence, factory)
        finally:
            anim_settings.set_editor_property('default_frame_rate', prev_fps)
        log(f'created {path}')
    keys, frames = POSES[key], m['total']
    ctrl = seq.get_editor_property('controller')
    ctrl.open_bracket(unreal.Text('greybox wave special clip'), False)
    if hasattr(ctrl, 'remove_all_bone_tracks'):
        ctrl.remove_all_bone_tracks(False)
    ctrl.set_frame_rate(unreal.FrameRate(int(W.ANIM_FPS), 1), False)
    ctrl.set_number_of_frames(unreal.FrameNumber(frames), False)
    samples = frames + 1
    poses = [rig.own_world(mcc.pose_at(keys, f)) for f in range(samples)]
    pelvis = [rig.pelvis_translation(mcc.pose_at(keys, f)) for f in range(samples)]
    for bone in rig.names:
        lt = rig.loc[bone]
        rots = [unreal.Quat(*rig.local_rotation(bone, poses[f][bone])) for f in range(samples)] if bone in poses[0] else [lt.rotation] * samples
        trans = pelvis if bone == 'pelvis' else [lt.translation] * samples
        if hasattr(ctrl, 'add_bone_curve'):
            ctrl.add_bone_curve(bone, False)
        ctrl.set_bone_track_keys(bone, trans, rots, [unreal.Vector(1, 1, 1)] * samples, False)
    ctrl.close_bracket(False)
    seq.set_editor_property('enable_root_motion', False)
    return seq


def _montage(key, clip):
    name = f"AM_OverlordRef_{W.MOVES[key]['asset']}"
    path = f'{DIR}/{name}'
    montage = unreal.load_asset(path) if _exists(path) else None
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', clip)
        factory.set_editor_property('target_skeleton', clip.get_editor_property('skeleton'))
        montage = R._tools().create_asset(name, DIR, unreal.AnimMontage, factory)
        log(f'created {path}')
    for prop, seconds in (('blend_in', 0.0), ('blend_out', R.BLEND_OUT_SECONDS)):
        blend = montage.get_editor_property(prop)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(prop, blend)
    return montage


def _wave(key):
    """The projectile definition: a thin box flying along the facing, piercing, growing, carrying the move's charge"""
    m = W.MOVES[key]
    name = f"DA_OverlordRef_{m['asset']}"
    path = f'{DIR}/{name}'
    asset = unreal.load_asset(path) if _exists(path) else None
    if not asset:
        asset = R._tools().create_asset(name, DIR, unreal.GSTN_ProjectileDefinition, unreal.DataAssetFactory())
        log(f'created {path}')
    spec = asset.get_editor_property('shot')
    params = spec.get_editor_property('projectile')
    shape = params.get_editor_property('shape')
    shape.set_editor_property('type', unreal.GSTN_ShapeType.BOX)
    shape.set_editor_property('extent', unreal.Vector(*m['extent']))
    shape.set_editor_property('local', unreal.Transform())
    n = W.hit_numbers(key)
    hit = params.get_editor_property('hit')
    for prop, value in (('damage', n['damage']), ('base_knockback', n['bkb_cms']), ('knockback_growth', float(n['kbg'])),
                        ('angle_deg', float(n['angle'])), ('special_angle', unreal.GSTN_SpecialAngle.NONE),
                        ('hitstop_mode', unreal.GSTN_HitstopMode.OVERRIDE), ('hitstop_frames_override', n['hitstop']),
                        ('attacker_hitstop_frames_override', 0)):
        hit.set_editor_property(prop, value)
    if hasattr(unreal, 'GSTN_PartHitData'):
        inst = unreal.InstancedStruct()
        inst.import_text(f'/Script/GSTNPartsCore.GSTN_PartHitData(Penetration={n["penetration"]})')
        hit.set_editor_property('extension_data', [inst])
    for prop, value in (('shape', shape), ('hit', hit), ('speed', W.SPEED), ('gravity_accel', unreal.Vector(0, 0, 0)),
                        ('lifetime_frames', W.LIFETIME), ('max_hits', W.MAX_HITS), ('shape_scale', 1.0), ('shape_end_scale', W.GROWTH)):
        params.set_editor_property(prop, value)
    for prop, value in (('projectile', params), ('muzzle_offset', unreal.Vector(*m['muzzle'])), ('aim', unreal.GSTN_ProjectileAim.FACING),
                        ('launch_pitch_deg', 0.0), ('apply_move_charge', True), ('full_charge_size_scale', W.CHARGE_SIZE_SCALE)):
        spec.set_editor_property(prop, value)
    asset.set_editor_property('shot', spec)
    log(f"{name}: box {m['extent']} grows x{W.GROWTH}, {W.SPEED} cm/s, {W.LIFETIME} f, pierces {W.MAX_HITS}, {n}")
    return asset


def _fire_action(wave):
    action = unreal.GSTN_MoveAction_FireProjectile()
    action.set_editor_property('definition', wave)
    return '/Script/GSTNProjectileNP.GSTN_MoveAction_FireProjectile' + action.export_text()


def _timeline(key, montage, wave, guard):
    m = W.MOVES[key]
    data = unreal.GSTN_CombatTimelineData()
    for prop, value in (('total_frames', m['total']), ('first_actionable_frame', m['faf']), ('montage', montage),
                        ('montage_play_rate', W.SIM_HZ / W.ANIM_FPS), ('ground_rule', unreal.GSTN_MoveGroundRule.GROUND)):
        data.set_editor_property(prop, value)
    tracks = [f'/Script/GSTNCombatCore.GSTN_TimelineTrack_Event(StartFrame={m["fire"]},EndFrame={m["fire"] + 1},'
              f'KeyTag=(TagName="{W.KEY_FIRE}"),Actions=({_fire_action(wave)}))']
    window = W.switch_window(key)
    if window:
        c0, c1 = window
        tracks.append(f'/Script/GSTNCombatCore.GSTN_TimelineTrack_Tags(StartFrame={c0},EndFrame={c1},'
                      f'Tags=(GameplayTags=((TagName="{W.WAVE_STARTUP_TAG}"))))')
        query = unreal.GameplayTagLibrary.make_gameplay_tag_query_match_any_tags(R._container([W.COMMAND_V])).export_text()
        # Progress carry into V (owner 2026-11-30): the option (bCarryProgress) and the grace that carries anyway early in H
        tracks.append(f'/Script/GSTNCombatCore.GSTN_TimelineTrack_CancelWindow(StartFrame={c0},EndFrame={c1},IntoCommands={query},Condition=Always,'
                      f'bCarryProgress={"True" if W.CARRY_PROGRESS else "False"},CarryGraceFrames={W.CARRY_GRACE_FRAMES})')
    # The active frame is the fire frame: an EMPTY hitbox track there (it counts as active and hits no one: the wave is the only hit), so the
    # start aim, the reverse window, the steering and the Charge Hold check all end at the swing like on a melee move
    data = unreal.GSTN_TimelineUtils.add_hitbox_track(data, m['fire'], m['fire'] + 1, unreal.GSTN_PartSelector(), [])
    R._append_tracks(data, tracks)
    # The charge (special button) and its aim, as the F.S (setup_overlord_ref_moves._charge, owner 17:33): not locked, the move stick turns it at
    # CHARGE_TURN_RATE while it charges, and the RateScale curve lets one CHARGE_STEER step through on the release frame
    data = unreal.GSTN_TimelineUtils.set_charge_hold_track(data, m['hold'], R._tag(W.SPECIAL_BUTTON), W.SPECIAL_LAYOUT, W.CHARGE_MAX_HOLD,
                                                           W.CHARGE_DAMAGE_SCALE, False, 'None')
    s0, s1 = W.steer(key)
    rate, keys = W.release_turn_curve(key)
    steer = data.get_editor_property('steer')
    steer.import_text('(RateScale=(EditorCurveData=(Keys=(' + ','.join(f'(Time={t:.4f},Value={v:.4f})' for t, v in keys) + '))))')
    steer.set_editor_property('source', unreal.GSTN_SteerSource.MOVE_STICK)
    steer.set_editor_property('start_frame', s0)
    steer.set_editor_property('end_frame', s1)
    data.set_editor_property('steer', steer)
    data.set_editor_property('max_steer_degrees', W.CHARGE_CONE)
    data.set_editor_property('steer_rate_deg_per_second', rate)
    if 'RateScale' not in data.export_text():
        raise RuntimeError(f'{key}: the steer RateScale curve did not import')
    first = unreal.GSTN_TimelineUtils.get_first_active_frame(data)
    if first != m['fire']:
        raise RuntimeError(f"{key}: first active frame {first}, expected the fire frame {m['fire']}")
    text = data.export_text()
    want = ['GSTN_TimelineTrack_Event(', 'GSTN_MoveAction_FireProjectile', 'GSTN_TimelineTrack_ChargeHold('] + \
           (['GSTN_TimelineTrack_Tags(', 'GSTN_TimelineTrack_CancelWindow('] if window else [])
    if window:
        want.append(f'CarryGraceFrames={W.CARRY_GRACE_FRAMES}' if W.CARRY_GRACE_FRAMES else 'GSTN_TimelineTrack_CancelWindow(')
    missing = [w for w in want if w not in text]
    if missing:
        raise RuntimeError(f'{key}: {missing} missing after the text import: {text[:400]}')
    name = f"TL_Overlord_Ref{m['asset']}"
    path = f'{DIR}/{name}'
    asset = unreal.load_asset(path) if _exists(path) else None
    if not asset:
        asset = R._tools().create_asset(name, DIR, unreal.GSTN_CombatTimeline, unreal.DataAssetFactory())
        log(f'created {path}')
    if not guard.may_write(path):
        guard.relink_montage(path, asset, montage)
        return asset
    asset.set_editor_property('data', data)
    log(f"{m['name']}: total {m['total']}, FAF {m['faf']}, hold {m['hold']} (max {W.CHARGE_MAX_HOLD}, x{W.CHARGE_DAMAGE_SCALE}), turn "
        f"{rate:g} deg/s while charging then {W.CHARGE_STEER:g} deg on the release, window {s0}..{s1}, fire {m['fire']}, switch window {window}")
    return asset


def _ability(key, timeline):
    name = f"GA_Overlord_Ref{W.MOVES[key]['asset']}"
    path = f'{DIR}/{name}'
    bp = unreal.load_asset(path) if _exists(path) else None
    if not bp:
        factory = unreal.GameplayAbilitiesBlueprintFactory() if hasattr(unreal, 'GameplayAbilitiesBlueprintFactory') else unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.GSTN_GA_TestKitStrike.static_class())
        asset_class = unreal.GameplayAbilityBlueprint if hasattr(unreal, 'GameplayAbilityBlueprint') else unreal.Blueprint
        bp = R._tools().create_asset(name, DIR, asset_class, factory)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        log(f'created {path}')
    cls = unreal.EditorAssetLibrary.load_blueprint_class(path)
    unreal.get_default_object(cls).set_editor_property('timeline_asset', timeline)
    return bp, cls


def _command(b):
    return str(b.get_editor_property('command').get_editor_property('tag_name'))


def _bind(kit_name, cls_h, cls_v):
    path = gc.path(kit_name)
    kit = unreal.load_asset(path) if _exists(path) else None
    if not kit:
        log(f'WARNING: {kit_name} not found, not bound')
        return None
    R._backup(path)
    bindings = list(kit.get_editor_property('kit_bindings'))
    log(f'{kit_name} kit bindings before: ' + ('; '.join(R._describe(b) for b in bindings) or 'none'))
    template = bindings[0] if bindings else None
    if template is None:
        weapon = kit.get_editor_property('primary_weapon')
        template = list(weapon.get_editor_property('bindings'))[0] if weapon and weapon.get_editor_property('bindings') else None
    if template is None:
        log(f'ERROR: {kit_name} has no binding to copy the struct from')
        return None

    def make(command, cls, require, ignore):
        b = template.copy()
        req = b.get_editor_property('requirements')
        req.set_editor_property('require_tags', R._container(require))
        req.set_editor_property('ignore_tags', R._container(ignore))
        b.set_editor_property('requirements', req)
        b.set_editor_property('command', R._tag(command))
        b.set_editor_property('ability', cls)
        b.set_editor_property('timeline_override', None)
        return b

    front = []
    # H: the grounded neutral special, in place of the kit's own when it has one
    same = [i for i, b in enumerate(bindings) if _command(b) == W.COMMAND_H and R._context_of(b) == 'ground']
    for i in same:
        b = bindings[i].copy()
        b.set_editor_property('ability', cls_h)
        b.set_editor_property('timeline_override', None)
        bindings[i] = b
    if not same:
        front.append(make(W.COMMAND_H, cls_h, [], [AIRBORNE, LINKED]))
    # V: only while the horizontal wave's startup tag is up (a rerun replaces the one it made)
    bindings = [b for b in bindings if _command(b) != W.COMMAND_V]
    front.append(make(W.COMMAND_V, cls_v, [W.WAVE_STARTUP_TAG], [LINKED]))
    bindings = front + bindings
    kit.set_editor_property('kit_bindings', bindings)

    # The command set: crouch press -> Command.Special.WaveVertical (fall-through: a press the command cannot use is left to lower slots)
    cs = kit.get_editor_property('command_set')
    slots = [s for s in cs.get_editor_property('added_slots')
             if str(s.get_editor_property('inline').get_editor_property('command').get_editor_property('tag_name')) != W.COMMAND_V]
    slots.append(unreal.GSTN_TestSlotUtils.make_slot_entry(R._tag(W.COMMAND_V), [R._tag(W.CROUCH_BUTTON)], False, True, 0))
    cs.set_editor_property('added_slots', slots)
    kit.set_editor_property('command_set', cs)
    log(f'{kit_name} kit bindings after: ' + '; '.join(R._describe(b) for b in bindings) + f'; added slots {len(slots)}')
    return kit


def run(force=False):
    del _lines[:]
    ok = False
    try:
        W.check()
        guard = setup_guard.Guard.for_unreal('setup_overlord_wave_special', force=force, log=log)
        guard.precheck([f"{DIR}/TL_Overlord_Ref{m['asset']}" for m in W.MOVES.values()])
        for folder in (DIR, CLIP_DIR):
            if not unreal.EditorAssetLibrary.does_directory_exist(folder):
                unreal.EditorAssetLibrary.make_directory(folder)
        rig = mcc.Rig(unreal.load_asset(mcc.MANNEQUIN).get_editor_property('skeleton'))
        saves, classes, overrides = [], {}, {}
        for key in W.MOVES:
            clip = _clip(rig, key)
            montage = _montage(key, clip)
            wave = _wave(key)
            timeline = _timeline(key, montage, wave, guard)
            bp, classes[key] = _ability(key, timeline)
            overrides[montage] = clip
            saves += [clip, montage, wave, timeline, bp]
        kits = [k for k in (_bind(name, classes['H'], classes['V']) for name in KITS) if k]
        capsule = R._capsule_overrides(overrides) if CAPSULE else None
        guard.save_and_record(saves + kits + ([capsule] if capsule else []), unreal.EditorAssetLibrary.save_loaded_asset)
        log(f"saved {len(saves)} move assets, kits {[k.get_name() for k in kits]}{', capsule ABP' if capsule else ''}; {guard.summary()}; "
            f'backups in {R.BACKUP}')
        ok = True
    except Exception as e:
        import traceback
        log(f'ERROR: {e!r}')
        log(traceback.format_exc())
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as f:
        f.write('\n'.join(_lines) + '\n')
    for line in [l for l in _lines if any(w in l for w in ('WARNING', 'ERROR', 'KEPT'))][:4] + [_lines[-1][:300] if _lines else 'no output']:
        print(line)
    print('ESITO: ' + ('OK' if ok else 'FAIL') + ' (Saved/OverlordRefMoves/setup_overlord_wave_special.txt)')
    return ok


if __name__ != 'setup_overlord_wave_special':   # run as a script; imported, it waits for run()
    run()
