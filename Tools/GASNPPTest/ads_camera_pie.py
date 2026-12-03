# ADS camera check in Play (branch claude/project-thread-o3w0g9, "Put the ADS camera over the left shoulder"): L_Test_Hub, the host alone
# (listen, no client) with the playtest kit, the hub's dummies.
#
#   Run-Timed.ps1 -Preset Capture -PlaytestLook -Log Saved\Logs\ci\ads_pie.log -Script <boot that execs this file>
#
# Frame by frame under t.OverrideFPS 60 from a slate post-tick callback. The reticle toggle is pressed through its input action (the config's
# resolved IA_GSTN_AutoReticleToggle, injected with the test component's StartHoldingInput), the look through IA_Look_Gamepad, the move through
# IA_Move; the combat buttons (Interact, Strong) through the combat component's scripted buttons (gasnpp_test.combat_tap / combat_hold).
# Measured every frame: the player camera's place against the pawn (side = which side of the screen the pawn is on, + = right of the centre =
# camera over the LEFT shoulder), its distance, yaw and pitch, IsReticleToggledOn / IsReticleShown. A throw: the crosshair point (a trace
# along the camera's forward) at the release, and the thrown thing's first flight direction against the line origin -> crosshair point.
# Out: Saved/AdsPIE/<stamp>/{log.txt, results.json, rows.jsonl, clips/<clip>/f0000.png}; ADS_PIE_OUT overrides the folder.
import json
import math
import os
import sys
import time
import traceback

import unreal

_PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
sys.path.insert(0, os.path.join(_PROJ, 'Tools', 'GASNPPTest'))
import gasnpp_test as g   # noqa: E402
import test_hub as h      # noqa: E402

OUT = os.environ.get('ADS_PIE_OUT') or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'AdsPIE',
                                                     time.strftime('%Y%m%d_%H%M%S'))
CLIP_W, CLIP_H = 960, 540
TIMEOUT = 900.0
LOOK = '/Game/Input/IA_Look_Gamepad'
st = {'start': time.time(), 'phase': 'boot', 't': time.time(), 'gen': None, 'frame': 0, 'clip': None, 'clip_frame': 0, 'results': {},
      'cam': None, 'rt': None, 'toggle': None, 'tag': ''}


def _log(msg):
    os.makedirs(OUT, exist_ok=True)
    line = f'{time.time() - st["start"]:7.1f}s f{st["frame"]:05d} {msg}'
    with open(os.path.join(OUT, 'log.txt'), 'a', encoding='utf-8') as f:
        f.write(line + '\n')
    unreal.log(f'[ads_pie] {msg}')


def _result(key, value):
    st['results'][key] = value
    _log(f'RESULT {key}: {json.dumps(value)[:900]}')


def W(i=0):
    return g.worlds()[i]


def _console(cmd):
    unreal.SystemLibrary.execute_console_command(W(0), cmd, g._local_pawn(0)[0])


def _host():
    return g._local_pawn(0)[1]


def _pcm():
    return unreal.GameplayStatics.get_player_camera_manager(W(0), 0)


def _aim():
    return _host().get_component_by_class(unreal.GSTN_PrecisionAimComponent)


def _has(actor, tag):
    return bool(actor) and g._has_tag(actor, tag)


def _safe(fn):
    try:
        return fn()
    except Exception as e:  # noqa: BLE001
        return repr(e)


def _v(a):
    return [round(a.x, 1), round(a.y, 1), round(a.z, 1)]


# ------------------------------------------------------------------------------------------------------------------------------------ measure
def _view():
    pcm = _pcm()
    loc, rot = pcm.get_camera_location(), pcm.get_camera_rotation()
    pawn = _host().get_actor_location()
    right, fwd = rot.get_right_vector(), rot.get_forward_vector()
    d = pawn - loc
    aim = _aim()
    row = {'f': st['frame'], 'tag': st['tag'], 'side': round(d.x * right.x + d.y * right.y + d.z * right.z, 1),
           'depth': round(d.x * fwd.x + d.y * fwd.y + d.z * fwd.z, 1), 'dist': round(math.sqrt(d.x * d.x + d.y * d.y + d.z * d.z), 1),
           'yaw': round(rot.yaw, 2), 'pitch': round(rot.pitch, 2), 'fov': round(pcm.get_fov_angle(), 1), 'cam': _v(loc), 'pawn': _v(pawn),
           'pawn_yaw': round(_host().get_actor_rotation().yaw, 1),
           'toggled': bool(aim.is_reticle_toggled_on()) if aim else None, 'shown': bool(aim.is_reticle_shown()) if aim else None}
    return row


def _row():
    r = _view()
    with open(os.path.join(OUT, 'rows.jsonl'), 'a', encoding='utf-8') as f:
        f.write(json.dumps(r) + '\n')
    st['last'] = r
    return r


def _crosshair():
    """The point under the screen centre: a trace along the camera's forward, ignoring the host"""
    pcm = _pcm()
    loc, fwd = pcm.get_camera_location(), pcm.get_camera_rotation().get_forward_vector()
    end = loc + fwd * 20000.0
    hit = unreal.SystemLibrary.line_trace_single(W(0), loc, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [_host()],
                                                 unreal.DrawDebugTrace.NONE, True)
    try:
        t = hit.to_tuple()
        if t[0]:
            return t[5] if t[5] else t[4], True
    except Exception:  # noqa: BLE001
        pass
    return end, False


def _dir(a, b):
    dx, dy, dz = b.x - a.x, b.y - a.y, b.z - a.z
    return round(math.degrees(math.atan2(dy, dx)), 1), round(math.degrees(math.atan2(dz, math.hypot(dx, dy))), 1)


def _wrap(d):
    return (d + 180.0) % 360.0 - 180.0


def _stats(rows, key):
    vals = [r[key] for r in rows]
    if not vals:
        return None
    jumps = [abs(vals[i + 1] - vals[i]) for i in range(len(vals) - 1)]
    return {'min': min(vals), 'max': max(vals), 'last': vals[-1], 'max_step': round(max(jumps), 2) if jumps else 0.0}


# ------------------------------------------------------------------------------------------------------------------------------------ camera
def _camera_ready():
    if st['cam']:
        return True
    found = list(unreal.GameplayStatics.get_all_actors_of_class(W(0), unreal.SceneCapture2D))
    if not found:
        _console('Summon SceneCapture2D')
        return False
    cam = found[0]
    comp = cam.capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(W(0), CLIP_W, CLIP_H, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    for prop, value in (('capture_every_frame', False), ('capture_on_movement', False), ('always_persist_rendering_state', True),
                        ('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR), ('texture_target', rt)):
        comp.set_editor_property(prop, value)
    st['cam'], st['rt'] = cam, rt
    return True


def _shoot():
    """One frame of the running clip: exactly what the player's camera sees (place, rotation, FOV)"""
    if not st['clip'] or not st['cam']:
        return
    pcm = _pcm()
    st['cam'].set_actor_location_and_rotation(pcm.get_camera_location(), pcm.get_camera_rotation(), False, False)
    comp = st['cam'].capture_component2d
    comp.set_editor_property('fov_angle', pcm.get_fov_angle())
    comp.capture_scene()
    folder = os.path.join(OUT, 'clips', st['clip'])
    os.makedirs(folder, exist_ok=True)
    unreal.RenderingLibrary.export_render_target(W(0), st['rt'], folder, f'f{st["clip_frame"]:04d}.png')
    st['clip_frame'] += 1


def _clip(name):
    st['clip'], st['clip_frame'] = name, 0
    _log(f'clip {name} start')


def _clip_end():
    if st['clip']:
        _log(f'clip {st["clip"]} end: {st["clip_frame"]} frames')
    st['clip'] = None


# ------------------------------------------------------------------------------------------------------------------------------------ input
def _toggle_action():
    if st['toggle']:
        return st['toggle']
    for suffix in [''] + [f'_{i}' for i in range(12)]:
        a = unreal.find_object(None, f'/Engine/Transient.IA_GSTN_AutoReticleToggle{suffix}')
        if a:
            st['toggle'] = a
            return a
    return None


def press_toggle():
    a = _toggle_action()
    c = g._input_comp(0)
    c.start_holding_input(a, unreal.Vector(1.0, 0.0, 0.0))
    yield from wait(4)
    c.stop_holding_input(a)
    yield from wait(2)


LOOK_DEG_PER_FRAME = 2.0
AIM_PITCH = float(os.environ.get('ADS_AIM_PITCH', 6.0))   # control pitch set before an aimed throw
TRACK_FRAMES = int(os.environ.get('ADS_TRACK_FRAMES', 100))   # frames a throw (body and shot) is followed after the release
PICKUP_WAIT = int(os.environ.get('ADS_PICKUP_WAIT', 90))   # frames between an object's spawn and the pickup tap
ENEMY_AIM_FRAMES = int(os.environ.get('ADS_ENEMY_AIM_FRAMES', 130))   # RT held on a lifted enemy (the escape timer stops meanwhile)


def look(x, y, frames):
    """The right stick: the camera reads the control rotation's change (LookInputSource ControlRotation), so the look is that change, x/y deg
    per frame times LOOK_DEG_PER_FRAME (run 2 showed IA_Look_Gamepad injection through the test component barely turns it: 1.6 deg in 40 frames)"""
    pc = g._local_pawn(0)[0]
    rows = []
    for _ in range(frames):
        r = pc.get_control_rotation()
        pc.set_control_rotation(unreal.Rotator(roll=r.roll, pitch=max(-70.0, min(60.0, unreal.MathLibrary.normalize_axis(r.pitch) + y * LOOK_DEG_PER_FRAME * 0.5)),
                                               yaw=r.yaw + x * LOOK_DEG_PER_FRAME))
        yield
        rows.append(st['last'])
    return rows


def wait(n):
    for _ in range(n):
        yield


def watch(n):
    rows = []
    for _ in range(n):
        yield
        rows.append(st['last'])
        if 'aiming_tag_frames' in st and _has(_host(), 'Combat.Held.AimingEnemy'):
            st['aiming_tag_frames'] += 1
    return rows


# ------------------------------------------------------------------------------------------------------------------------------------ steps
def _held_actor():
    """The held object nearest to the host"""
    found = list(unreal.GameplayStatics.get_all_actors_of_class(W(0), unreal.GSTN_HeldObjectActor))
    p = _host().get_actor_location()
    return min(found, key=lambda a: (a.get_actor_location() - p).length()) if found else None


def _carrying(mark):
    return _has(_host(), 'Combat.Held.Carrying') or 'holds object' in g._read_log_since(mark)


def _track(actor_fn, n=30):
    pts = []
    for i in range(n):
        yield
        a = actor_fn()
        if a:
            pts.append(a.get_actor_location())
            mover = a.get_component_by_class(unreal.MoverComponent) if i < 16 else None
            if mover:
                _log(f'TRACK {a.get_name()} i={i} mode={_safe(lambda: str(mover.get_movement_mode_name()))} '
                     f'vel={_safe(lambda: _v(mover.get_velocity()))} loc={_v(a.get_actor_location())}')
    return pts


def _flight(pts):
    """First flight direction: the first point that moved > 30 cm from the first one"""
    if len(pts) < 2:
        return None
    p0 = pts[0]
    for p in pts[1:]:
        if (p - p0).length() > 30.0:
            return _dir(p0, p)
    return None


def aimed_throw(label, actor_fn, hold_frames, look_xy=None, look_frames=0):
    """Hold Strong hold_frames (looking with look_xy for look_frames of them), release; returns the measures"""
    # A level aim first (the earlier looks leave the view pointing at the floor 2 m ahead: a throw into the ground tells nothing)
    pc = g._local_pawn(0)[0]
    r = pc.get_control_rotation()
    pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=AIM_PITCH, yaw=r.yaw))
    yield from wait(10)
    strong = g.button_mask('Strong')
    g.combat_hold(0, strong)
    rows = []
    if look_xy:
        rows += (yield from look(look_xy[0], look_xy[1], look_frames))
    rows += (yield from watch(max(hold_frames - look_frames, 1)))
    _console('Shot')   # back buffer: the reticle's debug draw is in it (scene captures miss it)
    yield
    cross, blocked = _crosshair()
    origin = _host().get_actor_location() + unreal.Vector(0, 0, 40.0)
    want = _dir(origin, cross)
    at_release = dict(st['last'])
    shots_before = set(a.get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(W(0), unreal.Actor) if 'Projectile' in a.get_class().get_name())
    g.combat_clear(0)
    st['shot_track'] = []

    def shot_point():
        found = [a for a in unreal.GameplayStatics.get_all_actors_of_class(W(0), unreal.Actor)
                 if 'Projectile' in a.get_class().get_name() and a.get_name() not in shots_before]
        if found:
            st['shot_track'].append(found[0].get_actor_location())
    pts = []
    for i in range(TRACK_FRAMES):
        yield
        a = actor_fn()
        if a:
            pts.append(a.get_actor_location())
            mover = a.get_component_by_class(unreal.MoverComponent) if i < 24 and i % 2 == 0 else None
            if mover:
                _log(f'TRACK {a.get_name()} i={i} mode={_safe(lambda: str(mover.get_movement_mode_name()))} '
                     f'vel={_safe(lambda: _v(mover.get_velocity()))} loc={_v(a.get_actor_location())}')
        shot_point()
    got = _flight(pts)
    from_hand = _dir(pts[0], cross) if pts else None
    shot = st['shot_track']
    body_apex = max((p.z for p in pts), default=0.0)
    landing = next((i for i in range(1, len(pts)) if abs(pts[i].z - pts[i - 1].z) < 0.05 and pts[i].z <= pts[0].z + 1.0 and i > 2), None)
    res = {'body_apex_cm': round(body_apex - pts[0].z, 1) if pts else None,
           'body_land_frame': landing, 'body_land_point': _v(pts[landing]) if landing is not None else (_v(pts[-1]) if pts else None),
           'body_travel_cm': round(((pts[landing] if landing is not None else pts[-1]) - pts[0]).length()) if pts else None,
           'shot_start': _v(shot[0]) if shot else None, 'shot_apex_cm': round(max(p.z for p in shot) - shot[0].z, 1) if shot else None,
           'shot_last_point': _v(shot[-1]) if shot else None, 'shot_frames_seen': len(shot),
           'shot_travel_cm': round((shot[-1] - shot[0]).length()) if shot else None,
           'want_from_release_point': from_hand, 'release_point': _v(pts[0]) if pts else None,
           'yaw_error_from_release_point': round(_wrap(got[0] - from_hand[0]), 1) if got and from_hand else None,
           'pitch_error_from_release_point': round(got[1] - from_hand[1], 1) if got and from_hand else None,
           'flight_points': [_v(p) for p in pts[:TRACK_FRAMES:6]], 'shot_points': [_v(p) for p in shot[::6]], 'release_view': {k: at_release[k] for k in ('side', 'dist', 'yaw', 'pitch', 'toggled', 'shown')},
           'shown_frames': sum(1 for r in rows if r and r['shown']), 'held_frames': len(rows),
           'side_during_hold': _stats([r for r in rows if r], 'side'),
           'crosshair': _v(cross), 'crosshair_on_surface': blocked, 'want_yaw_pitch': want, 'flight_yaw_pitch': got,
           'yaw_error': round(_wrap(got[0] - want[0]), 1) if got else None, 'pitch_error': round(got[1] - want[1], 1) if got else None}
    _result(label, res)
    return res


def go_home():
    """Server teleport of the host back to where the scenario started (the dropkick can land it on a bounce pad)"""
    p = st['home']
    g.comps(W(0))[h._key(0)].server_teleport_exact(unreal.Vector(p.x, p.y, p.z + 2.0))
    yield from wait(40)
    _log(f'home: host at {_v(_host().get_actor_location())}')


def scenario():
    yield from wait(30)
    host = _host()
    st['home'] = host.get_actor_location()
    aim = _aim()
    mode = None
    try:
        mode = str(aim.resolve_match_mode())
    except Exception as e:  # noqa: BLE001
        mode = repr(e)
    bridge = host.get_component_by_class(unreal.GSTN_CameraAimBridgeComponent)
    cfg = unreal.load_asset('/Game/GSTN/Input/IC_GASNPP_Test')
    _result('setup', {'aim_component': bool(aim), 'bridge': bool(bridge), 'match_mode': mode, 'toggle_action': str(_toggle_action()),
                      'IC_GASNPP_Test.bSendCameraAim': _safe(lambda: bool(cfg.get_editor_property('send_camera_aim'))),
                      'pawn': host.get_name(), 'view_target': _safe(lambda: g._local_pawn(0)[0].get_view_target().get_name())})

    # (a) free camera, then the look orbits it
    st['tag'] = 'free'
    _clip('a_free_camera')
    rows = yield from watch(40)
    lk = yield from look(1.0, 0.0, 40)
    rows2 = yield from watch(30)
    _clip_end()
    _result('a_free', {'side': _stats(rows, 'side'), 'dist': _stats(rows, 'dist'), 'toggled': rows[-1]['toggled'],
                       'look_yaw_change': round(_wrap(lk[-1]['yaw'] - rows[-1]['yaw']), 1), 'side_after_look': _stats(rows2, 'side')})

    # (b) the reticle toggle: blend to the shoulder, look orbits it, move/jump/attack with it on, toggle off
    _clip('b_reticle_toggle')
    st['tag'] = 'toggle_on'
    yield from press_toggle()
    blend = yield from watch(60)
    st['tag'] = 'ads_idle'
    idle = yield from watch(30)
    _console('Shot')
    _result('b1_toggle_on', {'toggled': idle[-1]['toggled'], 'shown': idle[-1]['shown'], 'side': _stats(idle, 'side'), 'dist': _stats(idle, 'dist'),
                             'fov': idle[-1]['fov'], 'blend_side': [r['side'] for r in blend[::6]], 'blend_dist': [r['dist'] for r in blend[::6]]})
    # The shoulder is a player setting (owner 2026-12-01: right by default): the cvar sets it, the camera slides to the other shoulder
    st['tag'] = 'ads_setting_left'
    _console('gstn.Camera.ShoulderSide 1')
    left = yield from watch(40)
    _console('gstn.Camera.ShoulderSide 0')
    st['tag'] = 'ads_setting_right'
    right = yield from watch(40)
    _result('b1b_shoulder_setting', {'default_side_cm': idle[-1]['side'], 'after_setting_left': _stats(left[-10:], 'side'),
                                     'after_setting_right': _stats(right[-10:], 'side'), 'max_step_left': _stats(left, 'side')['max_step']})
    st['tag'] = 'ads_look'
    lr = yield from look(1.0, 0.0, 45)
    lu = yield from look(0.0, 1.0, 25)
    ld = yield from look(0.0, -1.0, 40)
    _result('b2_look', {'yaw_change_right': round(_wrap(lr[-1]['yaw'] - lr[0]['yaw']), 1), 'pitch_up': round(lu[-1]['pitch'] - lu[0]['pitch'], 1),
                        'pitch_down': round(ld[-1]['pitch'] - ld[0]['pitch'], 1), 'side': _stats(lr + lu + ld, 'side'), 'dist': _stats(lr + lu + ld, 'dist'),
                        'pawn_yaw_turned': round(_wrap(lr[-1]['pawn_yaw'] - lr[0]['pawn_yaw']), 1)})
    yield from look(0.0, 1.0, 15)
    st['tag'] = 'ads_move'
    g.hold(0, 'move', (0.0, 1.0, 0.0))
    mv = yield from watch(60)
    g.hold(0, 'move', (1.0, 0.0, 0.0))
    mv += yield from watch(50)
    g.release(0, 'move')
    st['tag'] = 'ads_jump'
    _console('gstn.Camera.Trace 1')
    _log('camera trace on')
    g.hold(0, 'jump', (1.0, 0.0, 0.0))
    jp = yield from watch(6)
    g.release(0, 'jump')
    jp += yield from watch(60)
    st['tag'] = 'ads_attack'
    at = []
    for _ in range(3):
        g.combat_tap(0, g.button_mask('Attack'))
        at += yield from watch(25)
    at += yield from watch(30)
    _console('gstn.Camera.Trace 0')
    _log('camera trace off')
    st['tag'] = 'ads_attack_ground'
    ag = yield from watch(30)
    for _ in range(3):
        g.combat_tap(0, g.button_mask('Attack'))
        ag += yield from watch(22)
    ag += yield from watch(30)
    _result('b3b_ground_attack', {'side': _stats(ag, 'side'), 'dist': _stats(ag, 'dist'), 'yaw': _stats(ag, 'yaw'), 'pawn_z': [r['pawn'][2] for r in ag[::10]],
                                  'toggled': all(r['toggled'] for r in ag)})
    _result('b3_moving', {'move': {'side': _stats(mv, 'side'), 'dist': _stats(mv, 'dist'), 'yaw': _stats(mv, 'yaw'), 'pitch': _stats(mv, 'pitch'),
                                   'toggled': all(r['toggled'] for r in mv)},
                          'jump': {'side': _stats(jp, 'side'), 'dist': _stats(jp, 'dist'), 'pitch': _stats(jp, 'pitch'), 'toggled': all(r['toggled'] for r in jp)},
                          'attack': {'side': _stats(at, 'side'), 'dist': _stats(at, 'dist'), 'yaw': _stats(at, 'yaw'), 'toggled': all(r['toggled'] for r in at)}})
    st['tag'] = 'toggle_off'
    yield from press_toggle()
    back = yield from watch(70)
    _clip_end()
    _result('b4_toggle_off', {'toggled': back[-1]['toggled'], 'shown': back[-1]['shown'], 'side': _stats(back[-20:], 'side'),
                              'dist': _stats(back[-20:], 'dist'), 'blend_side': [r['side'] for r in back[::7]]})

    # (c) an object in hand: Strong held = shoulder view, release = toward the crosshair; then a tap
    st['tag'] = 'object'
    yield from go_home()
    _console('gstn.Held.Spawn 0 110')
    # Run 8: a tap 20 frames after the spawn did nothing on the playtest kit (no HeldPickup line): give the object's interact record time
    yield from wait(PICKUP_WAIT)
    mark = g.mark_log()
    g.combat_tap(0, g.button_mask('Interact'))
    yield from wait(40)
    carrying = _carrying(mark)
    _result('c0_pickup_playtest_kit', {'object': bool(_held_actor()), 'carrying': carrying, 'wait_frames': PICKUP_WAIT,
                                       'log': [l[-170:] for l in g._read_log_since(mark).splitlines() if 'Held' in l or 'Grab' in l or 'Interact' in l][:6]})
    st['kit_switched'] = not carrying
    if not carrying:
        # KIT_Test_Playtest has no Command.Held.* rows (and is not in GSTNHeld's KitsWithDefaultBindings): the held throws run on KIT_Test_Link (held default bindings + the link grab)
        _log(f'kit KIT_Test_Link: {str(h.kit(0, "KIT_Test_Link"))[:300]}')
        yield from wait(60)
        for a in list(unreal.GameplayStatics.get_all_actors_of_class(W(0), unreal.GSTN_HeldObjectActor)):
            _log(f'old object {a.get_name()} at {_v(a.get_actor_location())}')
        _console('gstn.Held.Spawn 0 110')
        yield from wait(20)
        mark = g.mark_log()
        g.combat_tap(0, g.button_mask('Interact'))
        yield from wait(40)
        carrying = _carrying(mark)
        by_button = carrying
        if not carrying:
            mark2 = g.mark_log()
            _console('gstn.Held.Pickup 0')
            yield from wait(30)
            carrying = _carrying(mark2)
        _result('c0_pickup_link_kit', {'carrying_by_button': by_button, 'carrying': carrying,
                                        'log': [l[-160:] for l in g._read_log_since(mark).splitlines() if 'Held' in l][:4]})
    if carrying:
        _clip('c_object_aimed_throw')
        st['tag'] = 'object_aim'
        obj = _held_actor()
        yield from aimed_throw('c1_object_aimed_throw', lambda: obj, 70, (0.6, 0.5), 25)
        yield from wait(30)
        _clip_end()
        st['tag'] = 'object_tap'
        yield from look(0.0, -1.0, 10)
        _console('gstn.Held.Spawn 0 110')
        yield from wait(20)
        mark = g.mark_log()
        g.combat_tap(0, g.button_mask('Interact'))
        yield from wait(40)
        if _carrying(mark):
            _clip('c_object_tap_throw')
            g.hold(0, 'move', (0.0, 1.0, 0.0))
            yield from wait(4)
            g.combat_tap(0, g.button_mask('Strong'))
            tap = yield from watch(6)
            g.release(0, 'move')
            tap += yield from watch(40)
            _clip_end()
            _result('c2_object_tap', {'shown_frames': sum(1 for r in tap if r['shown']), 'side': _stats(tap, 'side'), 'dist': _stats(tap, 'dist')})

    # (d) a lifted dummy on the PLAYTEST kit: B grabs, Strong held = shoulder view, release = toward the crosshair; then a tap
    if st.get('kit_switched'):
        _log(f'kit back to KIT_Test_Playtest: {str(h.kit(0, "KIT_Test_Playtest"))[:200]}')
        yield from wait(60)
    for attempt, kind in enumerate(('aimed', 'tap')):
        st['tag'] = f'enemy_{kind}'
        dummies = h.dummies()
        if not dummies:
            _log(f'spawn dummies: {h.spawn_dummies()}')
            yield from wait(60)
            dummies = h.dummies()
        if not dummies:
            _result('d_enemy', {'ok': False, 'why': 'no dummy'})
            break
        dkey = dummies[0]
        yield from go_home()
        dummy = g.comps(W(0))[dkey].get_owner()
        yield from look(0.0, -1.0, 10)
        _log(f'dummy {dkey} placed at {h._place_ahead(0, dkey, 95.0)}')
        yield from wait(30)
        g.combat_tap(0, g.button_mask('Interact'))
        grabbed = False
        for _ in range(40):
            yield
            if _has(_host(), 'Combat.Link.Role.Grabber'):
                grabbed = True
                break
        st['grab_frame'] = st['frame']
        # The playtest grab move runs ~38 frames after the Grabber tag shows; a tap inside it expired in run 9 (the hold went through)
        yield from wait(5 if kind == 'aimed' else 40)
        _log(f'grab {kind}: {grabbed}')
        if not grabbed:
            _result(f'd_enemy_{kind}', {'grabbed': False})
            continue
        if kind == 'aimed':
            _clip('d_enemy_aimed_throw')
            # Run 6: a 70-frame aim lost the dummy (Link break reason Escape ~71 frames after the grab). Owner 2026-12-01 (option A): the escape
            # timer stops while RT aims, so hold ENEMY_AIM_FRAMES (130 > 120) and check the dummy is still held at the release
            mark = g.mark_log()
            st['aiming_tag_frames'] = 0
            yield from aimed_throw('d1_enemy_aimed_throw', lambda: dummy, ENEMY_AIM_FRAMES, (-0.6, 0.4), 10)
            text = g._read_log_since(mark)
            _result('d1b_escape_while_aiming', {'aim_frames': ENEMY_AIM_FRAMES, 'aiming_tag_frames': st['aiming_tag_frames'],
                                               'escape_breaks': [l[-140:] for l in text.splitlines() if 'Link break' in l],
                                               'enemy_throw': [l[-200:] for l in text.splitlines() if 'HeldEnemyThrow' in l or 'HeldThrow:' in l]})
            yield from wait(40)
            _clip_end()
        else:
            _clip('d_enemy_tap_throw')
            p0 = dummy.get_actor_location()
            g.hold(0, 'move', (0.0, 1.0, 0.0))
            yield from wait(4)
            g.combat_tap(0, g.button_mask('Strong'))
            tap = yield from watch(6)
            g.release(0, 'move')
            pts = yield from _track(lambda: dummy, 40)
            _clip_end()
            _result('d2_enemy_tap', {'shown_frames': sum(1 for r in tap if r['shown']), 'side': _stats(tap, 'side'),
                                     'moved_cm': round((pts[-1] - p0).length()) if pts else None, 'flight_yaw_pitch': _flight([p0] + pts),
                                     'pawn_yaw': round(_host().get_actor_rotation().yaw, 1)})
        yield from wait(90)


# ------------------------------------------------------------------------------------------------------------------------------------ driver
def _finish(status):
    _clip_end()
    st['phase'] = 'ending'
    st['status'] = status
    _log(f'finish: {status}')
    with open(os.path.join(OUT, 'results.json'), 'w', encoding='utf-8') as f:
        json.dump(st['results'], f, indent=1)
    try:
        _console('t.OverrideFPS 0')
    except Exception:  # noqa: BLE001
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
            _log(f'setup_editor: {g.setup_editor(True, "listen", 0)}')
            les.editor_request_begin_play()
            st.update(phase='wait_ready', t=now)
        elif phase == 'wait_ready':
            ws = g.worlds() if les.is_in_play_in_editor() else []
            if len(ws) >= 1 and _host() is not None and g.local_comp(ws[0]) and json.loads(g.local_comp(ws[0]).get_state_snapshot()).get('inputReady'):
                st.update(phase='settle', t=now)
            elif now - st['t'] > 180:
                _finish('pawn not ready after 180 s')
        elif phase == 'settle' and now - st['t'] > 12:
            view = g._view(0, h._key(0)) or {}
            _log(f'host loadout: {json.dumps(view.get("loadout"))[:200]}')
            st.update(phase='camera', t=now)
        elif phase == 'camera':
            if _camera_ready():
                _console('t.OverrideFPS 60')
                st['gen'] = scenario()
                st.update(phase='run', t=now)
            elif now - st['t'] > 10:
                _finish('no scene capture')
        elif phase == 'run':
            st['frame'] += 1
            _row()
            try:
                next(st['gen'])
            except StopIteration:
                return _finish('ok')
            _shoot()
        elif phase == 'ending' and not les.is_in_play_in_editor():
            unreal.unregister_slate_post_tick_callback(st['handle'])
            try:
                g.setup_editor(False)
            except Exception as e:  # noqa: BLE001
                _log(f'setup_editor(False) failed: {e!r}')
            with open(os.path.join(OUT, 'done.txt'), 'w') as f:
                f.write(st.get('status', '?') + '\n')
            unreal.log('ESITO: ' + ('OK' if st.get('status') == 'ok' else 'FAIL'))
            unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
    except Exception:  # noqa: BLE001
        _log('ERROR ' + traceback.format_exc())
        if st['phase'] != 'ending':
            _finish('error (see log.txt)')
        else:
            unreal.unregister_slate_post_tick_callback(st['handle'])
            unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
    return None


_log(f'driver loaded, out {OUT}')
st['handle'] = unreal.register_slate_post_tick_callback(_tick)
