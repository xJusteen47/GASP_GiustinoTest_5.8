# RT throw of a lifted dummy in Play, dedicated server + 1 client (RT_MODE=client, default) or the listen host alone (RT_MODE=listen).
# Issue #132: in NetMode Client the owner saw only a black ball leave on RT, never the dummy's body.
#
#   Run-Timed.ps1 -Preset Capture -PlaytestLook -Log Saved\Logs\ci\rt_throw.log -Script Tools\GASNPPTest\rt_throw_pie.py
#
# L_Test_Hub, KIT_Test_Playtest on the player, the hub's dummies (the hub watcher summons them in both modes). Twice: B (Interact) grabs the dummy placed 95 cm ahead, then RT (Strong) tapped, then
# RT held 60 frames. Frame by frame under t.OverrideFPS 60 after the release: the dummy as the server and the player's world see it (location,
# Mover mode, velocity), the dummy's drawn mesh on the client, every projectile actor in both worlds (location, ball drawn), and the log lines of the throw (HeldThrow, HeldEnemyThrow,
# HeldWindup, Projectile, Link). With RT_CLIPS=1 (default) the player's view is captured every 3rd frame of the flight (console Shot on a client:
# Saved/Screenshots). Listen only: a held object is thrown too, as the control (it must still leave the hand with its ball drawn).
# Needs the unversioned Content folders (Characters, Audio, ...): in a worktree, junctions to the main checkout's.
# Out: Saved/RtThrowPIE/<stamp>/{log.txt, results.json, clips/<clip>/f0000.png}; RT_OUT overrides the folder. Ends with ESITO: OK|FAIL.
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

MODE = os.environ.get('RT_MODE', 'client')
P = 1 if MODE == 'client' else 0   # world of the player that throws
OUT = os.environ.get('RT_OUT') or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'RtThrowPIE',
                                              time.strftime('%Y%m%d_%H%M%S') + '_' + MODE)
CLIPS = os.environ.get('RT_CLIPS', '1') == '1'
TRACK = int(os.environ.get('RT_TRACK_FRAMES', 90))
HOLD = int(os.environ.get('RT_HOLD_FRAMES', 60))
TIMEOUT = 600.0
CLIP_W, CLIP_H = 960, 540
st = {'start': time.time(), 'phase': 'boot', 't': time.time(), 'gen': None, 'frame': 0, 'results': {}, 'cam': None, 'rt': None,
      'clip': None, 'clip_frame': 0}
KEYS = ('HeldThrow', 'HeldEnemyThrow', 'HeldWindup', 'Projectile', 'Link break', 'LinkExit', 'Link ', 'ThrownFlight', 'Ghost', 'ghost')


def _log(msg):
    os.makedirs(OUT, exist_ok=True)
    line = f'{time.time() - st["start"]:7.1f}s f{st["frame"]:05d} {msg}'
    with open(os.path.join(OUT, 'log.txt'), 'a', encoding='utf-8') as f:
        f.write(line + '\n')
    unreal.log(f'[rt_pie] {msg}')


def _result(key, value):
    st['results'][key] = value
    _log(f'RESULT {key}: {json.dumps(value)[:1500]}')


def W(i):
    return g.worlds()[i]


def _safe(fn):
    try:
        return fn()
    except Exception as e:  # noqa: BLE001
        return repr(e)


def _v(a):
    return [round(a.x, 1), round(a.y, 1), round(a.z, 1)]


def wait(n):
    for _ in range(n):
        yield


def _player():
    return g._local_pawn(P)[1]


def _pkey():
    return h._key(P)


def _dummy(world_index):
    """The dummy being thrown as world `world_index` sees it: the server's by its key; on a client the dummy nearest to where the server's
    stood when it was picked (actor names differ between worlds)"""
    comps = g.comps(W(world_index))
    if world_index == 0:
        c = comps.get(st.get('dkey')) or next((c for k, c in comps.items() if not k.startswith('P') and c), None)
        return c.get_owner() if c else None
    if st.get('cli_dummy') is not None:
        return st['cli_dummy']
    ref = st.get('dref')
    cands = [c.get_owner() for k, c in comps.items() if not k.startswith('P') and c]
    if not cands or ref is None:
        return None
    return min(cands, key=lambda a: (a.get_actor_location() - ref).length())


def _projectiles(world_index):
    out = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(W(world_index), unreal.Actor):
        if 'Projectile' in a.get_class().get_name():
            vis = [c.is_visible() for c in a.get_components_by_class(unreal.StaticMeshComponent)]
            out.append({'n': a.get_name(), 'loc': _v(a.get_actor_location()), 'drawn': any(vis)})
    return out


def _mover(a):
    m = a.get_component_by_class(unreal.MoverComponent) if a else None
    if not m:
        return None
    mesh = a.get_component_by_class(unreal.SkeletalMeshComponent)
    return {'mode': _safe(lambda: str(m.get_movement_mode_name())), 'vel': _safe(lambda: _v(m.get_velocity())), 'loc': _v(a.get_actor_location()),
            'mesh': _safe(lambda: _v(mesh.get_world_location())) if mesh else None, 'mesh_visible': _safe(lambda: bool(mesh.is_visible())) if mesh else None}


# ------------------------------------------------------------------------------------------------------------------------------------ camera
def _console(cmd):
    unreal.SystemLibrary.execute_console_command(W(P), cmd, g._local_pawn(P)[0])


def _camera_ready():
    if st['cam'] or not CLIPS:
        return True
    found = list(unreal.GameplayStatics.get_all_actors_of_class(W(P), unreal.SceneCapture2D))
    if not found:
        if P:
            # A client has no cheat manager for Summon (and Python cannot spawn into a PIE world): the back buffer instead (console Shot)
            st['cam'] = 'shot'
            return True
        _console('Summon SceneCapture2D')
        return False
    cam = found[0]
    comp = cam.capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(W(P), CLIP_W, CLIP_H, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    for prop, value in (('capture_every_frame', False), ('capture_on_movement', False), ('always_persist_rendering_state', True),
                        ('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR), ('texture_target', rt)):
        comp.set_editor_property(prop, value)
    st['cam'], st['rt'] = cam, rt
    return True


def _shoot():
    if not st['clip'] or not st['cam'] or st['frame'] % 3:
        return
    if st['cam'] == 'shot':
        _console('Shot')
        _log(f'shot {st["clip"]} {st["clip_frame"]}')
        st['clip_frame'] += 1
        return
    pcm = unreal.GameplayStatics.get_player_camera_manager(W(P), 0)
    st['cam'].set_actor_location_and_rotation(pcm.get_camera_location(), pcm.get_camera_rotation(), False, False)
    comp = st['cam'].capture_component2d
    comp.set_editor_property('fov_angle', pcm.get_fov_angle())
    comp.capture_scene()
    folder = os.path.join(OUT, 'clips', st['clip'])
    os.makedirs(folder, exist_ok=True)
    unreal.RenderingLibrary.export_render_target(W(P), st['rt'], folder, f'f{st["clip_frame"]:04d}.png')
    st['clip_frame'] += 1


# ------------------------------------------------------------------------------------------------------------------------------------ setup
def _spawn_server_dummy():
    """The hub watcher summons the dummies through the first player controller of world 0, which on a dedicated server is the remote client's
    (2026-12-05: 10 dummies, as in listen). Python cannot spawn into a PIE world: a missing dummy is asked of the hub again"""
    if _dummy(0):
        return 'already there'
    return h.spawn_dummies()


def setup():
    import link_scenarios as ls
    out = {}
    if MODE == 'client':
        out['dummy'] = _safe(_spawn_server_dummy)
        out['hit_rules'] = _safe(g.hit_rules_setup)
        out['link'] = _safe(ls.link_setup)
    out['kit'] = _safe(lambda: h.kit(P, 'KIT_Test_Playtest'))
    return out


# ------------------------------------------------------------------------------------------------------------------------------------ scenario
def _grabbing():
    return g._has_tag(_player(), 'Combat.Link.Role.Grabber')


def _row(i, p0s, p0c):
    ds, dc = _dummy(0), _dummy(P)
    row = {'i': i, 'srv': _mover(ds), 'cli': _mover(dc) if P else None, 'shots_srv': _projectiles(0), 'shots_cli': _projectiles(P) if P else None}
    if ds and p0s:
        row['srv_moved'] = round((ds.get_actor_location() - p0s).length(), 1)
    if dc and p0c and P:
        row['cli_moved'] = round((dc.get_actor_location() - p0c).length(), 1)
    return row


def throw(kind):
    dkey = next((k for k in g.comps(W(0)) if not k.startswith('P')), None)
    st['dkey'], st['cli_dummy'] = dkey, None
    if not dkey:
        _result(f'{kind}', {'ok': False, 'why': 'no dummy on the server'})
        return
    srv = g.comps(W(0))
    srv[_pkey()].server_teleport_exact(unreal.Vector(*st['home']))
    yield from wait(30)
    _log(f'dummy {dkey} placed at {h._place_ahead(P, dkey, 95.0)}')
    yield from wait(40)
    mark = g.mark_log()
    g.combat_tap(P, g.button_mask('Interact'))
    grabbed = False
    for _ in range(60):
        yield
        if _grabbing():
            grabbed = True
            break
    # The playtest grab move runs ~38 frames after the Grabber tag shows
    yield from wait(45)
    _log(f'grab {kind}: {grabbed}')
    if not grabbed:
        text = g._read_log_since(mark)
        _result(kind, {'grabbed': False, 'log': [l[-220:] for l in text.splitlines() if any(k in l for k in KEYS)][:30]})
        return
    ds = _dummy(0)
    st['dref'], st['cli_dummy'] = ds.get_actor_location(), None
    dc = _dummy(P)
    st['cli_dummy'] = dc
    p0s, p0c = (ds.get_actor_location() if ds else None), (dc.get_actor_location() if dc else None)
    # A level aim (a held RT aims with the camera: pointed at the floor the throw goes into the ground)
    pc = g._local_pawn(P)[0]
    r = pc.get_control_rotation()
    pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=6.0, yaw=r.yaw))
    _log(f'before RT: srv={_mover(ds)} cli={_mover(dc) if P else None}')
    mark = g.mark_log()
    _clip = f'{kind}'
    st['clip'], st['clip_frame'] = _clip, 0
    rows = []
    strong = g.button_mask('Strong')
    if kind == 'tap':
        g.combat_tap(P, strong)
    else:
        g.combat_hold(P, strong)
        for i in range(HOLD):
            yield
            if i % 10 == 0:
                rows.append(_row(-HOLD + i, p0s, p0c))
        g.combat_clear(P)
    for i in range(TRACK):
        yield
        if i < 30 or i % 5 == 0:
            rows.append(_row(i, p0s, p0c))
    st['clip'] = None
    text = g._read_log_since(mark)
    lines = [l[-260:] for l in text.splitlines() if any(k in l for k in KEYS)]
    with open(os.path.join(OUT, f'{kind}_rows.jsonl'), 'w', encoding='utf-8') as f:
        for r in rows:
            f.write(json.dumps(r) + '\n')
    srv_max = max((r.get('srv_moved') or 0.0) for r in rows) if rows else None
    cli_max = max((r.get('cli_moved') or 0.0) for r in rows) if rows else None
    modes = sorted(set(str((r.get('srv') or {}).get('mode')) for r in rows))
    shots_srv = sorted(set(s['n'] for r in rows for s in (r.get('shots_srv') or [])))
    shots_cli = sorted(set(s['n'] for r in rows for s in (r.get('shots_cli') or [])))
    visible_cli = sorted(set(s['n'] for r in rows for s in (r.get('shots_cli') or []) if s['drawn']))
    mesh_cli = [((r.get('cli') or {}).get('mesh'), (r.get('cli') or {}).get('loc')) for r in rows if r['i'] in (0, 5, 10, 20, 30, 45)]
    _result(kind, {'grabbed': True, 'body_moved_srv_cm': srv_max, 'body_moved_cli_cm': cli_max, 'srv_modes': modes,
                   'shots_srv': shots_srv, 'shots_cli': shots_cli, 'shots_cli_drawn': visible_cli, 'cli_mesh_vs_actor': mesh_cli, 'log': lines[:60]})
    yield from wait(60)


def scenario():
    yield from wait(30)
    st['home'] = tuple(g.snap(W(0))[_pkey()]['location'][i] + (2.0 if i == 2 else 0.0) for i in range(3))
    _result('setup', setup())
    yield from wait(90)
    _result('dummy', {'srv': _safe(lambda: _dummy(0).get_name()), 'cli': _safe(lambda: _dummy(P).get_name()), 'mode': MODE})
    for kind in ('tap', 'held'):
        yield from throw(kind)
    if MODE == 'listen':
        yield from object_throw()


def object_throw():
    """Control: a held object (gstn.Held.Spawn, listen host only) still leaves from the hand with its drawn ball"""
    g.comps(W(0))[_pkey()].server_teleport_exact(unreal.Vector(*st['home']))
    yield from wait(30)
    _console('gstn.Held.Spawn 0 110')
    yield from wait(90)
    mark = g.mark_log()
    g.combat_tap(P, g.button_mask('Interact'))
    yield from wait(40)
    carrying = g._has_tag(_player(), 'Combat.Held.Carrying')
    if not carrying:
        _result('object', {'carrying': False, 'log': [l[-200:] for l in g._read_log_since(mark).splitlines() if 'Held' in l][:8]})
        return
    mark = g.mark_log()
    g.combat_tap(P, g.button_mask('Strong'))
    drawn = []
    for _ in range(30):
        yield
        drawn += [s['drawn'] for s in _projectiles(0)]
    lines = [l[-220:] for l in g._read_log_since(mark).splitlines() if any(k in l for k in KEYS)]
    _result('object', {'carrying': True, 'shot_drawn_frames': sum(1 for d in drawn if d), 'shot_hidden_frames': sum(1 for d in drawn if not d),
                       'player': _v(_player().get_actor_location()), 'log': lines[:10]})


# ------------------------------------------------------------------------------------------------------------------------------------ driver
def _finish(status):
    st['clip'] = None
    st['phase'] = 'ending'
    st['status'] = status
    _log(f'finish: {status}')
    with open(os.path.join(OUT, 'results.json'), 'w', encoding='utf-8') as f:
        json.dump(st['results'], f, indent=1)
    try:
        unreal.SystemLibrary.execute_console_command(None, 't.OverrideFPS 0')
    except Exception:  # noqa: BLE001
        pass
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


def _diag():
    out = []
    for i, w in enumerate(g.worlds()):
        pc = unreal.GameplayStatics.get_player_controller(w, 0)
        pawn = pc.get_controlled_pawn() if pc else None
        pawns = [(a.get_name(), a.get_class().get_name(), bool(a.get_component_by_class(unreal.GSTN_GASNPPTestComponent)))
                 for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Pawn)]
        comps = [f'{c.get_name()}:{c.get_class().get_name()}' for c in pawn.get_components_by_class(unreal.ActorComponent)] if pawn else []
        out.append({'w': i, 'name': w.get_name(), 'pc': bool(pc), 'pawn': pawn.get_name() if pawn else None, 'pawns': pawns[:2], 'comps': comps,
                    'test_cls': str(unreal.GSTN_GASNPPTestComponent.static_class().get_path_name())})
    return out


def _ready():
    ws = g.worlds()
    if len(ws) < P + 1:
        return False
    pawn = _player()
    if pawn is None:
        return False
    c = pawn.get_component_by_class(unreal.GSTN_GASNPPTestComponent)
    return bool(c) and json.loads(c.get_state_snapshot()).get('inputReady')


def _tick(_dt):
    try:
        now, phase = time.time(), st['phase']
        les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if phase != 'ending' and now - st['start'] > TIMEOUT:
            return _finish(f'timeout in phase {phase}')
        if phase == 'boot' and now - st['t'] > 8:
            _log(f'setup_editor: {g.setup_editor(True, "dedicated" if MODE == "client" else "listen", 1 if MODE == "client" else 0)}')
            les.editor_request_begin_play()
            st.update(phase='wait_ready', t=now)
        elif phase == 'wait_ready':
            ok = _safe(_ready) if les.is_in_play_in_editor() else 'no pie'
            if ok is True:
                st.update(phase='settle', t=now)
            elif now - st.get('diag', 0) > 5:
                st['diag'] = now
                _log(f'not ready: {ok} {_safe(_diag)}')
            elif now - st['t'] > 60:
                _finish('pawn not ready after 60 s')
        elif phase == 'settle' and now - st['t'] > 12:
            _log(f'worlds: {[w.get_name() for w in g.worlds()]} player key {_pkey()}')
            st.update(phase='camera', t=now)
        elif phase == 'camera':
            if _camera_ready():
                unreal.SystemLibrary.execute_console_command(None, 't.OverrideFPS 60')
                st['gen'] = scenario()
                st.update(phase='run', t=now)
            elif now - st['t'] > 10:
                _log('no scene capture: clips off')
                st['cam'] = None
                globals()['CLIPS'] = False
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


_log(f'driver loaded, mode {MODE}, out {OUT}')
st['handle'] = unreal.register_slate_post_tick_callback(_tick)
