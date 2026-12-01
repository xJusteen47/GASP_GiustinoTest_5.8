r"""spin-presa-tarature (owner 2026-12-01): capsule clips and montages for the grab, the grab spin and the throws of the playtest kits.

Until now the grab (GA_Ganon_Playtest_Grab), the grab spin (native UGSTN_GA_LinkGrabSpinClockwise / CounterClockwise) and the throws
(GA_Ganon_Playtest_Throw{Forward,Up,Down,Neutral,CrouchForward}, on KIT_Test_Playtest and KIT_Test_Overlord) had no montage: the greybox
capsule stayed rigid and only turned. This script makes one blocking clip per move with the pose language of make_capsule_clips.py (60 Hz,
as long as the move's timeline, key frames on the timeline's own frames read from the asset), a montage that plays it, and links them:
  GA_Ganon_Playtest_*            Timeline.Montage (the CDO's inline timeline; only the Montage field and its play rate are written, and only
                                 when the field is empty or already one of ours: a montage chosen by hand is reported, never replaced)
  Project Settings > GSTN Link   GrabSpinMontage (Config/DefaultGSTNLink.ini; the two native spin classes read it at startup)
  ABP_GSTN_GreyboxCapsule        MoveOverrides montage -> clip, merged (the capsule shows the clip; without an entry it stays rigid)
Hitboxes are untouched. Greybox phase (project rule 6): placeholders judged by the owner in game, no level 2 review.

Writes (setup_guard: a clip or montage saved by hand since this script made it is KEPT; SETUP_FORCE=<names> overwrites after a backup):
  /Game/GSTN/Greybox/Clips/AS_GSTN_Greybox_Link_<Move>                    clip, rebuilt in place
  /Game/GSTN/Characters/Overlord/Moves/Playtest/AM_Greybox_Link_<Move>    montage of the clip (no blend in, 4 frame blend out)
Dry run unless GSTN_SAVE=1 (Tools/CI/Save-Assets.ps1). Rerun-safe: same numbers, same assets.
  & .\Tools\CI\Save-Assets.ps1 -Script Tools\GAS\greybox\make_grab_capsule_clips.py -Tag grab-capsule      (editor closed)
Report: Saved/Greybox/make_grab_capsule_clips.txt
"""
import os
import re
import sys
import time

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (HERE, os.path.dirname(HERE)):
    if _p not in sys.path:
        sys.path.insert(0, _p)
import gstn_content as gc  # noqa: E402
import make_capsule_clips as mcc  # noqa: E402  (pose language and rig; importing it runs nothing)
import setup_guard  # noqa: E402

SAVE = os.environ.get('GSTN_SAVE') == '1'
FPS = 60
CLIP_DIR = mcc.DIR
MONTAGE_DIR = gc.move_folder('Playtest')
PLAYTEST_DIR = gc.move_folder('Playtest')
BLEND_OUT_SECONDS = 4.0 / 60.0
INI = os.path.join(os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_config_dir())), 'DefaultGSTNLink.ini')
INI_SECTION = '[/Script/GSTNLinkCore.GSTN_LinkSettings]'
OUT = unreal.Paths.project_saved_dir() + 'Greybox/make_grab_capsule_clips.txt'

lines = []
errors = []


def p(*a):
    lines.append(' '.join(str(x) for x in a))


def fail(msg):
    errors.append(msg)
    p('ERROR', msg)


# ------------------------------------------------------------------------------------------------------------------------ key poses
# Pose language of make_capsule_clips (lean + forward, arm + hand forward, elbow + bend, drop cm down, fwd cm forward, twist + chest right,
# out + arm away from the body, leg + knee forward, knee + foot back, head + pitch down).
IDLE = mcc.IDLE
# Grab: arms and chest stretch toward the target, a short step and a lower stance in the active frames; then the arms close and pull back
GRAB_SET = {'lean': 6, 'drop': 4, 'arm_l': 20, 'arm_r': 20, 'elbow_l': 50, 'elbow_r': 50, 'head': -4}
GRAB_REACH = {'lean': 20, 'drop': 8, 'fwd': 8, 'arm_l': 70, 'arm_r': 70, 'elbow_l': 8, 'elbow_r': 8, 'out_l': -6, 'out_r': -6, 'head': -6,
              'leg_l': 28, 'knee_l': 22, 'leg_r': -12, 'knee_r': 12}
GRAB_PULL = {'lean': -5, 'drop': 4, 'arm_l': 45, 'arm_r': 45, 'elbow_l': 60, 'elbow_r': 60, 'out_l': -4, 'out_r': -4, 'head': -2,
             'leg_l': 10, 'knee_l': 12, 'leg_r': -6, 'knee_r': 8}
# Grab spin: the body leans BACK as a counterweight to the held partner, arms straight out toward it, legs wide and bent, a slight twist
SPIN = {'lean': -18, 'drop': 10, 'arm_l': 80, 'arm_r': 80, 'elbow_l': 10, 'elbow_r': 10, 'out_l': 8, 'out_r': 8, 'twist': 10, 'head': 6,
        'leg_l': 22, 'knee_l': 28, 'leg_r': -22, 'knee_r': 26}
SPIN_B = dict(SPIN, lean=-20, twist=14, drop=11)
SPIN_SETTLE = dict(GRAB_PULL, lean=6, arm_l=55, arm_r=55, elbow_l=40, elbow_r=40, drop=5, twist=-6)   # the overshoot past the grab pose
# Throws: a wind-up (twist and lean back) then the release toward the throw's direction
WIND = {'twist': 30, 'lean': -12, 'drop': 6, 'arm_l': 40, 'arm_r': 40, 'elbow_l': 50, 'elbow_r': 50, 'leg_l': 15, 'knee_l': 20, 'head': 4}
FWD_REL = {'lean': 25, 'fwd': 10, 'drop': 8, 'twist': -10, 'arm_l': 80, 'arm_r': 80, 'elbow_l': 5, 'elbow_r': 5, 'head': -6,
           'leg_l': 40, 'knee_l': 30, 'leg_r': -25, 'knee_r': 15}
CROUCH_UP = {'drop': 22, 'lean': 10, 'twist': 12, 'arm_l': 30, 'arm_r': 30, 'elbow_l': 70, 'elbow_r': 70, 'leg_l': 50, 'knee_l': 80,
             'leg_r': 50, 'knee_r': 80, 'head': 8}
UP_REL = {'drop': -6, 'lean': -10, 'arm_l': 165, 'arm_r': 165, 'elbow_l': 10, 'elbow_r': 10, 'out_l': -8, 'out_r': -8, 'head': -15}
RAISE = {'lean': -12, 'drop': 2, 'twist': 10, 'arm_l': 160, 'arm_r': 160, 'elbow_l': 20, 'elbow_r': 20, 'head': -10}
SLAM = {'lean': 35, 'drop': 20, 'fwd': 10, 'arm_l': 40, 'arm_r': 40, 'elbow_l': 5, 'elbow_r': 5, 'head': 10,
        'leg_l': 45, 'knee_l': 60, 'leg_r': -20, 'knee_r': 40}


def soft(pose, k=0.75):
    return {n: v * k for n, v in pose.items()}


def grab_keys(total, first, last):
    """first / last: the grab hitbox's active frames (from the timeline)"""
    reach_end = min(total - 2, last + 2)
    pull = min(total - 1, reach_end + 10)
    return [(0, IDLE), (max(1, first - 4), GRAB_SET), (first, GRAB_REACH), (reach_end, GRAB_REACH), (pull, GRAB_PULL), (total, GRAB_PULL)]


def spin_keys(total, turn):
    """turn: the frames of the turns (48 of 60 by default); the rest settles back to the grab pose with a small overshoot"""
    settle = total - turn
    return [(0, GRAB_PULL), (5, SPIN), (turn // 2, SPIN_B), (turn, SPIN), (turn + max(1, settle // 2), SPIN_SETTLE), (total, GRAB_PULL)]


def throw_keys(kind, total, release):
    """The release pose stands ON the timeline's throw frame"""
    wind_at = max(2, release - 6)
    hold = min(total - 4, release + 7)
    if kind == 'forward':
        load, rel = WIND, FWD_REL
    elif kind == 'up':
        load, rel = CROUCH_UP, UP_REL
    else:
        load, rel = RAISE, SLAM
    return [(0, GRAB_PULL), (wind_at, load), (release, rel), (hold, soft(rel, 0.85)), (total, IDLE)]


# (asset suffix, GA name under Playtest or None for the native grab spin, kind)
MOVES = [
    ('Grab', 'GA_Ganon_Playtest_Grab', 'grab'),
    ('GrabSpin', None, 'spin'),
    ('ThrowForward', 'GA_Ganon_Playtest_ThrowForward', 'forward'),
    ('ThrowUp', 'GA_Ganon_Playtest_ThrowUp', 'up'),
    ('ThrowNeutral', 'GA_Ganon_Playtest_ThrowNeutral', 'up'),
    ('ThrowDown', 'GA_Ganon_Playtest_ThrowDown', 'down'),
    ('ThrowCrouchForward', 'GA_Ganon_Playtest_ThrowCrouchForward', 'down'),
]


# ------------------------------------------------------------------------------------------------------------------------ timelines
def ability_cdo(ga_name):
    if ga_name is None:
        return unreal.get_default_object(unreal.GSTN_GA_LinkGrabSpinClockwise.static_class())
    path = f'{PLAYTEST_DIR}/{ga_name}'
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        return None
    return unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))


def _track_body(text, start):
    """The text of one track from its opening parenthesis to the matching one"""
    i, depth, quoted = start, 1, False
    while depth and i < len(text):
        c = text[i]
        if c == '"' and text[i - 1] != '\\':
            quoted = not quoted
        elif not quoted:
            depth += (c == '(') - (c == ')')
        i += 1
    return text[start:i - 1]


def _top_level(body, key):
    """KEY=<int> at the track's own level (not inside its hitboxes or nested structs)"""
    depth, quoted = 0, False
    for i, c in enumerate(body):
        if c == '"' and body[i - 1] != '\\':
            quoted = not quoted
        elif not quoted:
            if c == '(':
                depth += 1
            elif c == ')':
                depth -= 1
            elif depth == 0 and body.startswith(key + '=', i) and (i == 0 or body[i - 1] == ','):
                m = re.match(r'-?\d+', body[i + len(key) + 1:])
                return int(m.group(0)) if m else None
    return None


def track_frames(text, kind):
    """(track type, StartFrame, EndFrame, ThrowFrame/ReleaseFrame/Frame) of every '<kind>' track in the timeline's text form"""
    out = []
    for m in re.finditer(r'GSTN_TimelineTrack_(\w+)\(', text):
        if kind.lower() not in m.group(1).lower():
            continue
        body = _track_body(text, m.end())
        frame = next((v for v in (_top_level(body, k) for k in ('ThrowFrame', 'ReleaseFrame', 'Frame')) if v is not None), None)
        out.append((m.group(1), _top_level(body, 'StartFrame'), _top_level(body, 'EndFrame'), frame))
    return out


def release_frame(data, text):
    """The throw's release: the start of its Throw / Outcome track, else its first active frame. Every candidate is logged"""
    # The link outcome track's Throw key (GSTN_LinkOutcomeTrack(Keys=((Frame=13,Outcome=Throw,...)))) is the release
    cands = [('LinkOutcome Throw', int(m.group(1))) for m in re.finditer(r'\bFrame=(\d+),Outcome=Throw\b', text)]
    first = unreal.GSTN_TimelineUtils.get_first_active_frame(data)
    steer = data.get_editor_property('steer')
    steer_end = steer.get_editor_property('end_frame') if steer else None
    p('   release candidates: tracks', cands, 'first active', first, 'steer end', steer_end)
    for _name, frame in cands:
        if frame is not None and frame >= 0:
            return frame
    return first if first is not None and first >= 0 else steer_end


# ------------------------------------------------------------------------------------------------------------------------ assets
def make_clip(rig, guard, name, frames, keys):
    path = f'{CLIP_DIR}/{name}'
    if unreal.EditorAssetLibrary.does_asset_exist(path) and not guard.may_write(path):
        return unreal.load_asset(path), False
    seq = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not seq:
        factory = unreal.AnimSequenceFactory()
        factory.set_editor_property('target_skeleton', rig.skeleton)
        # The factory locks the sequence to AnimationSettings.DefaultFrameRate (30): set 60 around the creation (setup_overlord_ref_moves)
        anim_settings = unreal.get_default_object(unreal.AnimationSettings)
        prev_fps = anim_settings.get_editor_property('default_frame_rate')
        anim_settings.set_editor_property('default_frame_rate', unreal.FrameRate(FPS, 1))
        try:
            seq = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, CLIP_DIR, unreal.AnimSequence, factory)
        finally:
            anim_settings.set_editor_property('default_frame_rate', prev_fps)
        p('created', path)
    ctrl = seq.get_editor_property('controller')
    ctrl.open_bracket(unreal.Text('greybox link clip'), False)
    if hasattr(ctrl, 'remove_all_bone_tracks'):
        ctrl.remove_all_bone_tracks(False)
    ctrl.set_frame_rate(unreal.FrameRate(FPS, 1), False)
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
    got = seq.get_editor_property('number_of_sampled_frames') if hasattr(seq, 'number_of_sampled_frames') else None
    p(f'clip {name}: {frames} frames at {FPS} Hz, length {seq.get_play_length():.4f} s (want {frames / FPS:.4f}), keys {[f for f, _ in keys]}'
      + (f', sampled {got}' if got is not None else ''))
    if abs(seq.get_play_length() - frames / float(FPS)) > 0.5 / FPS:
        fail(f'{name}: length {seq.get_play_length():.4f} s, timeline {frames / FPS:.4f} s')
    return seq, True


def make_montage(guard, name, clip):
    path = f'{MONTAGE_DIR}/{name}'
    exists = unreal.EditorAssetLibrary.does_asset_exist(path)
    if exists and not guard.may_write(path):
        return unreal.load_asset(path), False
    montage = unreal.load_asset(path) if exists else None
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', clip)
        factory.set_editor_property('target_skeleton', clip.get_editor_property('skeleton'))
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MONTAGE_DIR, unreal.AnimMontage, factory)
        p('created', path)
    for prop, seconds in (('blend_in', 0.0), ('blend_out', BLEND_OUT_SECONDS)):
        blend = montage.get_editor_property(prop)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(prop, blend)
    p(f'montage {name}: length {montage.get_play_length():.4f} s')
    return montage, True


def link_ability(ga_name, montage, ours):
    """Timeline.Montage on the GA's CDO; returns the Blueprint to save, or None when nothing changed / kept"""
    path = f'{PLAYTEST_DIR}/{ga_name}'
    bp = unreal.load_asset(path)
    cdo = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    data = cdo.get_editor_property('timeline')
    current = data.get_editor_property('montage')
    current_name = current.get_name() if current else None
    if current_name and current_name != montage.get_name() and current_name not in ours:
        p(f'WARNING: {ga_name} plays {current_name}, chosen by hand: kept (set {montage.get_name()} in its timeline to use the capsule clip)')
        return None
    rate = data.get_editor_property('montage_play_rate')
    if current_name == montage.get_name() and abs(rate - 1.0) < 1e-4:
        p(f'{ga_name}: Timeline.Montage already {montage.get_name()}')
        return None
    data.set_editor_property('montage', montage)
    data.set_editor_property('montage_play_rate', 1.0)   # 60 Hz clip, 60 Hz simulation
    cdo.set_editor_property('timeline', data)
    p(f'{ga_name}: Timeline.Montage {current_name} -> {montage.get_name()} (play rate {rate:g} -> 1)')
    return bp


def link_settings():
    """The GSTN Link settings' default object (the class is not exposed to Python by name)"""
    obj = unreal.find_object(None, '/Script/GSTNLinkCore.Default__GSTN_LinkSettings')
    if not obj:
        p('WARNING: GSTN_LinkSettings default object not found')
    return obj


def set_ini_montage(montage):
    """GrabSpinMontage in the project's Config/DefaultGSTNLink.ini (made if missing), every other key kept"""
    value = f'GrabSpinMontage={montage.get_path_name()}'
    text = open(INI, encoding='utf-8').read() if os.path.exists(INI) else ''
    if value in text:
        p('DefaultGSTNLink.ini: GrabSpinMontage already set')
        return False
    if INI_SECTION not in text:
        header = ('; Project overrides of the GSTN Link plugin defaults (Plugins/GSTNLink/Config/DefaultGSTNLink.ini), also edited in\n'
                  '; Project Settings > Plugins > GSTN Link.\n\n') if not text else '\n'
        text = text + header + INI_SECTION + '\n'
    out, done, in_section = [], False, False
    for line in text.splitlines():
        if line.startswith('['):
            if in_section and not done:
                out.append(value)
                done = True
            in_section = line.strip() == INI_SECTION
        if in_section and line.startswith('GrabSpinMontage='):
            if not done:
                out.append(value)
                done = True
            continue
        out.append(line)
    if not done:
        out.append(value)
    if SAVE:
        with open(INI, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(out).rstrip('\n') + '\n')
    p(f'DefaultGSTNLink.ini: {value}' + ('' if SAVE else ' (dry run, not written)'))
    # The running editor (and this commandlet) read it at the next start; the CDO is set too so a Play in this session sees it
    settings = link_settings()
    try:
        if settings:
            settings.set_editor_property('grab_spin_montage', montage)
    except Exception as exc:  # noqa: BLE001
        p(f'   GrabSpinMontage not set in memory ({exc}): the ini is read at the next start')
    return True


def capsule_overrides(pairs):
    bp = unreal.load_asset(mcc.CAPSULE_ABP)
    if not bp:
        fail(f'{mcc.CAPSULE_ABP} missing: the capsule will not show the clips')
        return None
    cdo = unreal.get_default_object(unreal.BlueprintEditorLibrary.generated_class(bp))
    current = {k: v for k, v in cdo.get_editor_property('move_overrides').items()}
    current.update(pairs)
    cdo.set_editor_property('move_overrides', current)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    p(f'capsule ABP: {len(pairs)} move overrides merged ({len(current)} in all)')
    return bp


def run():
    p('make_grab_capsule_clips', time.strftime('%Y-%m-%d %H:%M:%S'), 'SAVE' if SAVE else 'DRY RUN')
    guard = setup_guard.Guard.for_unreal('make_grab_capsule_clips', log=p)
    names = [n for n, _ga, _k in MOVES]
    guard.precheck([f'{CLIP_DIR}/AS_GSTN_Greybox_Link_{n}' for n in names] + [f'{MONTAGE_DIR}/AM_Greybox_Link_{n}' for n in names])
    rig = mcc.Rig(unreal.load_asset(mcc.MANNEQUIN).get_editor_property('skeleton'))
    ours = {f'AM_Greybox_Link_{n}' for n in names}
    saves, abilities, overrides, spin_montage = [], [], {}, None
    for suffix, ga_name, kind in MOVES:
        cdo = ability_cdo(ga_name)
        if cdo is None:
            fail(f'{ga_name} not found under {PLAYTEST_DIR} (run Tools/GAS/setup_grab_ganon_playtest.py)')
            continue
        try:
            shared = cdo.get_editor_property('timeline_asset')
        except Exception:  # noqa: BLE001
            shared = None
        if shared:
            fail(f'{ga_name}: plays the shared timeline {shared}, not its inline one: link the montage there by hand')
            continue
        data = cdo.get_editor_property('timeline')
        text = data.export_text()
        total = data.get_editor_property('total_frames')
        p(f'{suffix}: {ga_name or "GSTN_GA_LinkGrabSpinClockwise (native)"} total {total}, montage '
          f'{data.get_editor_property("montage")}, rate {data.get_editor_property("montage_play_rate")}')
        if kind == 'grab':
            first = unreal.GSTN_TimelineUtils.get_first_active_frame(data)
            hit = [t for t in track_frames(text, 'Hitbox') + track_frames(text, 'Grab') if t[1] is not None]
            last = max((t[2] - 1 for t in hit if t[2] is not None), default=first + 3)
            p(f'   grab active {first}..{last} (tracks {hit})')
            if os.environ.get('GRAB_CLIPS_DUMP') == '1':
                p('   timeline text: ' + text[:3000])
            keys = grab_keys(total, first, last)
        elif kind == 'spin':
            settings = link_settings()
            try:
                turn = settings.get_editor_property('grab_spin_turn_frames') if settings else total - 12
            except Exception as exc:  # noqa: BLE001  the settings' properties are not all reachable from Python
                p(f'   GrabSpinTurnFrames unreadable ({exc}): {total - 12} (the timeline minus the 12 settle frames)')
                turn = total - 12
            turn = max(8, min(turn, total - 4))
            p(f'   spin turn frames {turn} of {total} (settings)')
            keys = spin_keys(total, turn)
        else:
            if os.environ.get('GRAB_CLIPS_DUMP') == '1':
                p('   timeline text: ' + text[:3000])
            release = release_frame(data, text)
            if release is None or not (0 < release < total):
                fail(f'{suffix}: no release frame in its timeline')
                continue
            p(f'   release frame {release}')
            keys = throw_keys(kind, total, release)
        clip, wrote_clip = make_clip(rig, guard, f'AS_GSTN_Greybox_Link_{suffix}', total, keys)
        montage, wrote_montage = make_montage(guard, f'AM_Greybox_Link_{suffix}', clip)
        saves += [clip, montage]
        overrides[montage] = clip
        if ga_name is None:
            spin_montage = montage
        else:
            bp = link_ability(ga_name, montage, ours)
            if bp:
                abilities.append(bp)
    if spin_montage:
        set_ini_montage(spin_montage)
    capsule = capsule_overrides(overrides)
    if SAVE and not errors:
        guard.save_and_record(saves + abilities + ([capsule] if capsule else []), unreal.EditorAssetLibrary.save_loaded_asset)
    p(f'saved: {SAVE and not errors}; abilities changed {[a.get_name() for a in abilities]}; {guard.summary()}')
    p('RESULT:', 'PASS' if not errors else 'FAIL (%d errors)' % len(errors))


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
    for line in [l for l in lines if 'WARNING' in l or 'ERROR' in l or 'KEPT' in l][:4]:
        print(line)
    print('ESITO: %s (%s)' % ('OK' if not errors else 'FAIL %d: %s' % (len(errors), errors[0][:160]), OUT))


if __name__ != 'make_grab_capsule_clips':
    main()
