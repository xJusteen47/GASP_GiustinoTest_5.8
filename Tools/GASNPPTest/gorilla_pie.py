# The gorilla medium enemy in Play (docs/notes/nemico-medio-gorilla.md, "Prova"): listen host + 1 client in L_Test_Hub, the host has the
# playtest kit, gstn.Enemy.Spawn Gorilla, then the checks of the design doc one after the other, with game-camera clips for the owner.
#
#   Run-Timed.ps1 -Preset Capture -PlaytestLook -Log Saved\Logs\ci\gorilla_pie.log -Script Tools\GASNPPTest\gorilla_pie.py
#
# Everything runs frame by frame under t.OverrideFPS 60 (one editor frame = one 60 Hz game frame), from a slate post-tick callback. Inputs go
# through the harness: the host's stick by Enhanced Input injection (gasnpp_test.hold), its buttons through the combat component's scripted
# buttons (gasnpp_test.combat_tap). Facts come from the server world and the client world (tags on the gorilla's ability system, the hit
# logs of the combat components, positions and yaw) and from the editor log (brain decisions, reconciles).
# Out: Saved/GorillaPIE/<stamp>/{log.txt, results.json, clips/<clip>/f0000.png...}; GORILLA_PIE_OUT overrides the folder.
# The mp4s are made outside the editor (Tools/GASNPPTest/gorilla_clips.ps1).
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

OUT = os.environ.get('GORILLA_PIE_OUT') or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'GorillaPIE',
                                                         time.strftime('%Y%m%d_%H%M%S'))
GORILLA = '/Game/GSTN/Characters/Enemies/Gorilla/BP_Enemy_Gorilla'
CLIP_W, CLIP_H = 960, 540
TIMEOUT = 1150.0
HURTBOX = {0: 'ArmL', 1: 'ArmR', 2: 'Head', 3: 'Torso'}
st = {'start': time.time(), 'phase': 'boot', 't': time.time(), 'gen': None, 'frame': 0, 'clip': None, 'clip_frame': 0, 'results': {},
      'seen_hits': set(), 'cam': None, 'rt': None}


def _log(msg):
    os.makedirs(OUT, exist_ok=True)
    line = f'{time.time() - st["start"]:7.1f}s f{st["frame"]:05d} {msg}'
    with open(os.path.join(OUT, 'log.txt'), 'a', encoding='utf-8') as f:
        f.write(line + '\n')
    unreal.log(f'[gorilla_pie] {msg}')


def _result(key, value):
    st['results'][key] = value
    _log(f'RESULT {key}: {json.dumps(value)[:600]}')


def W(i=0):
    return g.worlds()[i]


def _console(cmd, world=0):
    unreal.SystemLibrary.execute_console_command(W(world), cmd, g._local_pawn(world)[0])


def _host():
    return g._local_pawn(0)[1]


def _gorilla(world=0):
    found = [a for a in unreal.GameplayStatics.get_all_actors_of_class(W(world), unreal.Pawn) if a.get_name().startswith('BP_Enemy_Gorilla')]
    return found[0] if found else None


def _has(actor, tag):
    return bool(actor) and g._has_tag(actor, tag)


def _flat(v):
    return (v.x, v.y)


def _dist(a, b):
    pa, pb = a.get_actor_location(), b.get_actor_location()
    return math.hypot(pa.x - pb.x, pa.y - pb.y)


def _yaw(a):
    return a.get_actor_rotation().yaw


def _yaw_to(a, b):
    pa, pb = a.get_actor_location(), b.get_actor_location()
    return math.degrees(math.atan2(pb.y - pa.y, pb.x - pa.x))


def _wrap(d):
    return (d + 180.0) % 360.0 - 180.0


def _hits(actor, label):
    """New entries of the actor's attacker hit log: Frame:Victim:Group:Hitbox:Hurtbox:Ricochet:Hitstop"""
    comp = actor.get_component_by_class(unreal.GSTN_CombatSimComponent)
    out = []
    for entry in [e for e in comp.get_hit_log().split(';') if e]:
        key = (label, entry)
        if key in st['seen_hits']:
            continue
        st['seen_hits'].add(key)
        parts = entry.split(':')
        out.append({'frame': int(parts[0]), 'victim': int(parts[1]), 'hurtbox': int(parts[4]), 'ricochet': parts[5] == '1'})
    return out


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
                        ('fov_angle', 60.0), ('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR), ('texture_target', rt)):
        comp.set_editor_property(prop, value)
    st['cam'], st['rt'] = cam, rt
    return True


def _shoot():
    """One frame of the running clip: a spectator camera on the side of the host-gorilla line, framing both"""
    if not st['clip'] or not st['cam']:
        return
    host, gor = _host(), _gorilla(0)
    if not host or not gor:
        return
    a, b = host.get_actor_location(), gor.get_actor_location()
    mid = unreal.Vector((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2 + 30.0)
    dx, dy = b.x - a.x, b.y - a.y
    n = max(math.hypot(dx, dy), 1.0)
    side = st.get('cam_side', 1.0)
    span = max(n, 250.0)
    back = 0.35 * span
    px, py = -dy / n * side, dx / n * side
    loc = unreal.Vector(mid.x + px * (span * 1.15 + 350.0) - dx / n * back, mid.y + py * (span * 1.15 + 350.0) - dy / n * back, mid.z + 230.0)
    rot = unreal.MathLibrary.find_look_at_rotation(loc, mid)
    st['cam'].set_actor_location_and_rotation(loc, rot, False, False)
    comp = st['cam'].capture_component2d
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


# ------------------------------------------------------------------------------------------------------------------------------------ steps
def wait(n):
    for _ in range(n):
        yield


def face_gorilla(frames=20, stick=0.6):
    """Walks the host a few frames toward the gorilla, so its next move aims there"""
    gor = _gorilla(0)
    v = g._steer_value(0, (gor.get_actor_location().x, gor.get_actor_location().y))
    g.hold(0, 'move', (v[0] * stick, v[1] * stick, 0))
    yield from wait(frames)
    g.release(0, 'move')
    yield from wait(6)


def place_host(offset_deg, distance):
    """Server teleport of the host to `distance` cm from the gorilla, at `offset_deg` from the gorilla's facing (0 = in front)"""
    gor = _gorilla(0)
    p = gor.get_actor_location()
    yaw = math.radians(_yaw(gor) + offset_deg)
    host_key = h._key(0)
    hp = _host().get_actor_location()
    g.comps(W(0))[host_key].server_teleport_exact(unreal.Vector(p.x + distance * math.cos(yaw), p.y + distance * math.sin(yaw), hp.z + 2.0))
    yield from wait(10)


def attack(times, gap=40):
    mask = g.button_mask('Attack')
    hits = []
    for _ in range(times):
        g.combat_tap(0, mask)
        yield from wait(gap)
        hits += _hits(_host(), 'host')
    return hits


def wait_gorilla_up(limit=240):
    """Wait until the gorilla is out of hitstun, tumble and knockdown (the sword launches it): a swing at a gorilla lying down passes over it,
    and a grab on a tumbling or knocked-down target is refused (GSTN_GrabRules)"""
    for _ in range(limit):
        gor = _gorilla(0)
        if not any(_has(gor, t) for t in ('Combat.State.Hitstun', 'Combat.State.Tumble', 'Combat.State.Knockdown')):
            break
        yield
    yield from wait(10)


def strong_forward(gap=100):
    """F.S (Strong + stick forward): the sword. Owner 2026-12-01: for now the arms (hardness 2) are broken with the sword only (penetration 3);
    the playtest ground hit is a jab (penetration 1) and ricochets off them"""
    hits = []
    gor = _gorilla(0)
    v = g._steer_value(0, (gor.get_actor_location().x, gor.get_actor_location().y))   # the stick toward the gorilla = forward
    g.hold(0, 'move', (v[0], v[1], 0))
    yield from wait(2)
    g.combat_tap(0, g.button_mask('Strong'))
    yield from wait(4)
    g.release(0, 'move')
    yield from wait(gap)
    hits += _hits(_host(), 'host')
    return hits


def scenario():
    srv_g = None
    for _ in range(240):
        srv_g = _gorilla(0)
        if srv_g:
            break
        yield
    if not srv_g:
        _result('spawn', {'ok': False, 'why': 'no BP_Enemy_Gorilla after gstn.Enemy.Spawn'})
        return
    yield from wait(30)
    cli_g = _gorilla(1)
    _result('spawn', {'ok': True, 'server': srv_g.get_name(), 'client': cli_g.get_name() if cli_g else None,
                      'controller': srv_g.get_controller().get_name() if srv_g.get_controller() else None})
    host = _host()
    home = srv_g.get_actor_location()

    # 1. Approach and slow turn: the gorilla walks to the host; then the host circles it and the gorilla's yaw lags
    _clip('1_approach_turn')
    start_d = _dist(host, srv_g)
    track = []
    for i in range(300):
        track.append((st['frame'], round(_dist(host, srv_g)), round(_yaw(srv_g), 1)))
        if _dist(host, srv_g) < 230:
            break
        yield
    end_d = _dist(host, srv_g)
    _console('gstn.Enemy.Debug.Passive 1')   # it would grab or swing now: only turn while the host circles
    # circle: the host runs sideways around the gorilla for 3 s
    g.hold(0, 'move', (1.0, 0.0, 0))
    yaws, errs = [], []
    for i in range(200):
        yaws.append(_yaw(srv_g))
        errs.append(abs(_wrap(_yaw_to(srv_g, host) - _yaw(srv_g))))
        yield
    g.release(0, 'move')
    for i in range(80):
        yaws.append(_yaw(srv_g))
        errs.append(abs(_wrap(_yaw_to(srv_g, host) - _yaw(srv_g))))
        yield
    _clip_end()
    rates = [abs(_wrap(yaws[i + 1] - yaws[i])) * 60.0 for i in range(len(yaws) - 1)]
    _result('1_walk_turn', {'start_dist': round(start_d), 'end_dist': round(end_d), 'walked_in': end_d < start_d - 150,
                            'max_turn_deg_s': round(max(rates), 1), 'mean_turn_deg_s': round(sum(rates) / len(rates), 1),
                            'max_facing_error_deg': round(max(errs), 1), 'facing_error_end': round(errs[-1], 1), 'track_head': track[:4], 'track_tail': track[-3:]})

    # 2a. Front hits on the guard: the arms take them (the gorilla frozen, so it neither turns nor attacks)
    _console('gstn.Enemy.Debug.Freeze 1')
    yield from place_host(0.0, 135.0)
    yield from face_gorilla(10, 0.3)
    _clip('2_front_hits_arm')
    hits = yield from attack(3)
    yield from wait(30)
    _clip_end()
    _result('2a_front', {'hits': [HURTBOX.get(x['hurtbox'], x['hurtbox']) for x in hits], 'ricochet': [x['ricochet'] for x in hits]})

    # 2b. From behind: the torso
    yield from place_host(180.0, 110.0)
    yield from face_gorilla(10, 0.3)
    st['cam_side'] = -1.0
    _clip('3_back_hit_torso')
    hits = yield from attack(3)
    yield from wait(30)
    _clip_end()
    st['cam_side'] = 1.0
    _result('2b_back', {'hits': [HURTBOX.get(x['hurtbox'], x['hurtbox']) for x in hits], 'gorilla_yaw_error': round(abs(_wrap(_yaw_to(srv_g, _host()) - _yaw(srv_g))), 1)})

    # 2c. During an attack: the gorilla swings (passive off), the host jabs into the open guard
    # The host stands front-right: a right swing (or the two-arm smash) leaves only the torso and the head on its jab's line
    yield from place_host(25.0, 110.0)
    yield from face_gorilla(8, 0.3)
    _console('gstn.Enemy.Debug.Freeze 0')
    _console('gstn.Enemy.Debug.Passive 0')
    mark = g.mark_log()
    opened, during = 0, []
    for i in range(1800):
        gor = _gorilla(0)
        if _has(gor, 'Enemy.State.GuardOpen.Right') and opened == 0:
            opened = st['frame']
            g.combat_tap(0, g.button_mask('Attack'))
        if opened and st['frame'] - opened > 60:
            break
        yield
    yield from wait(20)
    during = _hits(_host(), 'host')
    got = _hits(srv_g, 'gorilla')
    rec = g.report_reconciles(mark)
    _console('gstn.Enemy.Debug.Freeze 1')
    _result('2c_during_attack', {'guard_open_frame': opened, 'host_hits': [HURTBOX.get(x['hurtbox'], x['hurtbox']) for x in during],
                                 'gorilla_hits_on_host': len(got), 'reconciles': rec})

    # 3. Break the left arm, then the right arm with the sword (F.S; front hits at the centre pick ArmL first: same priority, lower index)
    yield from wait(60)
    yield from place_host(0.0, 135.0)
    yield from face_gorilla(10, 0.3)
    _clip('4_arm_break')
    broke, all_hits = {}, []
    for i in range(12):
        yield from wait_gorilla_up()
        yield from place_host(0.0, 135.0)
        yield from face_gorilla(4, 0.3)
        all_hits += (yield from strong_forward())
        gor, cg = _gorilla(0), _gorilla(1)
        for side in ('Left', 'Right'):
            if side not in broke and _has(gor, f'Combat.Part.Effect.ArmLost.{side}'):
                cube = cg.get_component_by_class(unreal.StaticMeshComponent) if cg else None
                vis = {}
                for comp in (cg.get_components_by_class(unreal.StaticMeshComponent) if cg else []):
                    vis[comp.get_name()] = comp.is_visible()
                broke[side] = {'after_hits': len(all_hits), 'client_tag': _has(cg, f'Combat.Part.Effect.ArmLost.{side}'), 'client_cubes': vis}
                _log(f'arm {side} broken after {len(all_hits)} hits; client cubes {vis}')
        if len(broke) == 2:
            break
    yield from wait(40)
    _clip_end()
    gor = _gorilla(0)
    _result('3_arm_break', {'broken': broke, 'hits': [HURTBOX.get(x['hurtbox'], x['hurtbox']) for x in all_hits],
                            'grab_locked_now': _has(gor, 'Combat.Part.GrabLocked'), 'all_broken': _has(gor, 'Combat.Part.AllBroken')})

    # 4. Both arms gone: the host grabs the gorilla and throws it. The sword's last hit knocks the gorilla down (ground bounce, then getup):
    # a grab tapped before the getup ends finds no target, so wait for it first.
    yield from wait_gorilla_up()
    yield from place_host(0.0, 115.0)
    yield from face_gorilla(8, 0.3)
    _clip('5_grab_throw_gorilla')
    g.combat_tap(0, g.button_mask('Interact'))
    grabbed = False
    for i in range(40):
        yield
        if _has(_host(), 'Combat.Link.Role.Grabber'):
            grabbed = True
            break
    p0 = _gorilla(0).get_actor_location()
    if grabbed:
        yield from wait(20)
        g.hold(0, 'move', (0.0, 1.0, 0))
        yield from wait(2)
        g.combat_tap(0, g.button_mask('Attack'))
        yield from wait(10)
        g.release(0, 'move')
    peak = 0.0
    for i in range(120):
        peak = max(peak, _gorilla(0).get_actor_location().z - p0.z)
        yield
    p1 = _gorilla(0).get_actor_location()
    _clip_end()
    _result('4_grab_throw', {'grabbed': grabbed, 'gorilla_moved_cm': round(math.hypot(p1.x - p0.x, p1.y - p0.y)), 'gorilla_peak_cm': round(peak),
                             'grab_locked': _has(_gorilla(0), 'Combat.Part.GrabLocked')})

    # 4b + 5. The armless gorilla attacks (headbutt, dropkick) and grabs and throws the host
    yield from wait(90)
    # The throw can send the gorilla off the hub's floor: back to where it spawned before the last part
    _gorilla(0).get_component_by_class(unreal.GSTN_GASNPPTestComponent).server_teleport_exact(unreal.Vector(home.x, home.y, home.z + 2.0))
    yield from wait(60)
    yield from place_host(0.0, 300.0)
    mark = g.mark_log()
    _console('gstn.Enemy.Debug.Freeze 0')
    _console('gstn.Enemy.Debug.Passive 0')
    _clip('6_gorilla_armless_and_grab')
    seen = {'held': 0, 'thrown': False, 'host_hits': 0}
    for i in range(1500):
        if _has(_host(), 'Combat.Link.Role.Grabbed'):
            seen['held'] += 1
        elif seen['held'] > 0 and not seen['thrown']:
            seen['thrown'] = True
            seen['thrown_frame'] = st['frame']
        seen['host_hits'] += len(_hits(_gorilla(0), 'gorilla'))
        if seen['thrown'] and st['frame'] - seen['thrown_frame'] > 600:
            break
        if i == 899 and not seen['held']:
            _clip_end()
            _clip('6b_gorilla_grab')
        yield
    _clip_end()
    _console('gstn.Enemy.Debug.Passive 1')
    rec = g.report_reconciles(mark)
    _result('5_gorilla_grabs', {'held_frames': seen['held'], 'thrown': seen['thrown'], 'gorilla_hit_host': seen['host_hits'], 'reconciles': rec})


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
            _log(f'setup_editor: {g.setup_editor(True, "listen", 1)}')
            les.editor_request_begin_play()
            st.update(phase='wait_ready', t=now)
        elif phase == 'wait_ready':
            ws = g.worlds() if les.is_in_play_in_editor() else []
            if len(ws) >= 2 and _host() is not None and g.local_comp(ws[0]) and json.loads(g.local_comp(ws[0]).get_state_snapshot()).get('inputReady'):
                st.update(phase='settle', t=now)
            elif now - st['t'] > 180:
                _finish('pawns not ready after 180 s')
        elif phase == 'settle' and now - st['t'] > 14:
            for cmd in ('gstn.Combat.Debug.HitLog 1', 'gstn.Enemy.Debug.Brain 1', 'np.PrintReconciles 1'):
                for wi in (0, 1):
                    _console(cmd, wi)
            view = g._view(0, h._key(0)) or {}
            _log(f'host loadout: {json.dumps(view.get("loadout"))[:200]}')
            # The client parks far away (it watches, the gorilla must pick the host)
            _log(f'client parked: {h.park(1, "Z6")}')
            _console('gstn.Enemy.Spawn Gorilla 700')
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
