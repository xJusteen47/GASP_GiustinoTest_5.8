# Issue #138 F0: how a grabbed body sits today, measured in Play before the size-aware grab is written. Listen host + 1 client in L_Test_Hub,
# the host on KIT_Test_Playtest with the grab spin on (gstn.Grab.Spin 1).
#
#   Run-Timed.ps1 -Preset Capture -PlaytestLook -Log Saved\Logs\ci\grab_size.log -Script Tools\GASNPPTest\grab_size_pie.py
#
# Three cases, each held still for a while and then spun once (one stick turn = two turns of the grab spin):
#   A. the host grabs a hub dummy (player size, the "normal" class of #138)
#   B. the host grabs the gorilla after breaking both arms with F.S (the "large" class)
#   C. the gorilla grabs the host (a 1.7x grabber with the player's hold point)
# Every frame, on the server (world 0) and on the client (world 1): the grabbed's capsule (it stays where the grab began), its simulated parked
# transform (GSTN_LinkContentLibrary.GetSnapshotTransform: where its hurtboxes are), the drawn driver mesh (pelvis, neck, head, feet sockets),
# the greybox capsule's pitch / roll, the grabber's floor (its capsule bottom) and yaw. Derived: feet below the floor, the body's tilt from
# vertical, the capsules' overlap in the plane, the gap between the simulated and the drawn pelvis (#134 point 1).
# Out: Saved/GrabSizePIE/<stamp>/{log.txt, results.json, <case>_rows.jsonl, clips/<case>/f0000.png}; GRAB_SIZE_OUT overrides the folder.
# REQUIRES_ASSET: /Game/GSTN/Characters/Enemies/Gorilla/BP_Enemy_Gorilla
# Measurement only: it changes no asset and no setting outside this Play (the cvars it sets are put back at the end).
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

OUT = os.environ.get('GRAB_SIZE_OUT') or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'GrabSizePIE',
                                                       time.strftime('%Y%m%d_%H%M%S'))
CLIPS = os.environ.get('GRAB_SIZE_CLIPS', '1') == '1'
CASES = os.environ.get('GRAB_SIZE_CASES', 'dummy,gorilla,gorilla_grabs')
HOLD_FRAMES = 40
SPIN_TRACK_FRAMES = 75
CLIP_W, CLIP_H = 960, 540
TIMEOUT = 1500.0
SOCKETS = ('pelvis', 'neck_01', 'head', 'foot_l', 'foot_r')
st = {'start': time.time(), 'phase': 'boot', 't': time.time(), 'gen': None, 'frame': 0, 'clip': None, 'clip_frame': 0, 'results': {},
      'cam': None, 'rt': None, 'pair': None}


def _log(msg):
    os.makedirs(OUT, exist_ok=True)
    line = f'{time.time() - st["start"]:7.1f}s f{st["frame"]:05d} {msg}'
    with open(os.path.join(OUT, 'log.txt'), 'a', encoding='utf-8') as f:
        f.write(line + '\n')
    unreal.log(f'[grab_size] {msg}')


def _result(key, value):
    st['results'][key] = value
    _log(f'RESULT {key}: {json.dumps(value)[:1200]}')


def _safe(fn):
    try:
        return fn()
    except Exception as e:  # noqa: BLE001
        return repr(e)


def W(i=0):
    return g.worlds()[i]


def _console(cmd, world=0):
    unreal.SystemLibrary.execute_console_command(W(world), cmd, g._local_pawn(world)[0])


def _v(a):
    return [round(a.x, 1), round(a.y, 1), round(a.z, 1)]


def wait(n):
    for _ in range(n):
        yield


def _host(world=0):
    if world == 0:
        return g._local_pawn(0)[1]
    # The host's pawn as the client sees it: the pawn nearest to where the server has it
    return _nearest(world, _host(0))


def _gorilla(world=0):
    found = [a for a in unreal.GameplayStatics.get_all_actors_of_class(W(world), unreal.Pawn) if a.get_name().startswith('BP_Enemy_Gorilla')]
    return found[0] if found else None


def _nearest(world, server_actor):
    """The copy of a server actor in another world (names differ between worlds): the pawn of the same class nearest to it"""
    if server_actor is None:
        return None
    ref = server_actor.get_actor_location()
    cands = [a for a in unreal.GameplayStatics.get_all_actors_of_class(W(world), server_actor.get_class())]
    return min(cands, key=lambda a: (a.get_actor_location() - ref).length()) if cands else None


def _has(actor, tag):
    return bool(actor) and g._has_tag(actor, tag)


# ------------------------------------------------------------------------------------------------------------------------------------ measure
def _snapshot_transform(actor):
    r = _safe(lambda: unreal.GSTN_LinkContentLibrary.get_snapshot_transform(actor))
    if isinstance(r, unreal.Transform):
        return r
    if isinstance(r, tuple):
        if any(x is False for x in r if isinstance(x, bool)):
            return None
        return next((x for x in r if isinstance(x, unreal.Transform)), None)
    return None


def _meshes(actor):
    """(driver mesh, greybox capsule mesh): the greybox one is the skeletal mesh whose asset name says Greybox"""
    driver, grey = None, None
    for c in actor.get_components_by_class(unreal.SkeletalMeshComponent):
        asset = _safe(lambda c=c: c.get_skeletal_mesh_asset())
        name = asset.get_name() if asset and not isinstance(asset, str) else ''
        if 'Greybox' in name:
            grey = c
        elif driver is None:
            driver = c
    return driver, grey


def _half_height(actor):
    root = actor.get_editor_property('root_component')
    cap = root if isinstance(root, unreal.CapsuleComponent) else actor.get_component_by_class(unreal.CapsuleComponent)
    return (cap.get_scaled_capsule_half_height(), cap.get_scaled_capsule_radius()) if cap else (None, None)


def _tilt_deg(top, bottom):
    d = top - bottom
    n = math.sqrt(d.x * d.x + d.y * d.y + d.z * d.z)
    return round(math.degrees(math.acos(max(-1.0, min(1.0, d.z / n)))), 1) if n > 1e-3 else None


def measure(world, grabber, grabbed):
    try:
        return _measure(world, grabber, grabbed)
    except Exception:  # noqa: BLE001
        # One bad read must not end the case: keep the row with the error (run 2 lost every case to one missing method)
        return {'w': world, 'missing': True, 'error': traceback.format_exc()[-400:]}


def _measure(world, grabber, grabbed):
    """One row: where the grabbed is simulated, drawn and parked, against the grabber's floor"""
    if not grabber or not grabbed:
        return {'w': world, 'missing': True}
    row = {'w': world}
    ghh, grad = _half_height(grabber)
    bhh, brad = _half_height(grabbed)
    floor = grabber.get_actor_location().z - (ghh or 0.0)
    row['floor_z'] = round(floor, 1)
    row['grabber_yaw'] = round(grabber.get_actor_rotation().yaw, 1)
    row['grabbed_capsule'] = _v(grabbed.get_actor_location())
    snap = _snapshot_transform(grabbed)
    if snap is not None:
        t = snap.translation
        row['parked'] = _v(t)
        r = snap.rotation.rotator()
        row['parked_rot'] = [round(r.pitch, 1), round(r.yaw, 1), round(r.roll, 1)]
        row['parked_feet_vs_floor'] = round(t.z - (bhh or 0.0) - floor, 1)
        # The capsule axis' vertical component from the rotator (UE: up.z = cos(pitch) cos(roll)), no Quat API needed
        up_z = math.cos(math.radians(r.pitch)) * math.cos(math.radians(r.roll))
        row['parked_up_z'] = round(up_z, 3)   # 1 = upright, -1 = upside down, 0 = horizontal
        ends = [t.z + up_z * (bhh or 0.0) * k for k in (-1.0, 1.0)]
        row['parked_lowest_vs_floor'] = round(min(ends) - floor, 1)
        row['parked_highest_vs_floor'] = round(max(ends) - floor, 1)
        ga = grabber.get_actor_location()
        row['overlap_cm'] = round((grad or 0.0) + (brad or 0.0) - math.hypot(t.x - ga.x, t.y - ga.y), 1)
    driver, grey = _meshes(grabbed)
    if driver:
        socks = {s: driver.get_socket_location(s) for s in SOCKETS}
        row['mesh'] = {s: _v(v) for s, v in socks.items()}
        row['mesh_feet_vs_floor'] = round(min(socks['foot_l'].z, socks['foot_r'].z) - floor, 1)
        row['mesh_tilt_deg'] = _tilt_deg(socks['head'], socks['pelvis'])
        if snap is not None:
            p = socks['pelvis']
            row['pelvis_minus_parked'] = _v(p - snap.translation)
    if grey:
        gr = grey.get_world_rotation()
        row['greybox_rot'] = [round(gr.pitch, 1), round(gr.yaw, 1), round(gr.roll, 1)]
        row['greybox_tilt_deg'] = _tilt_deg(grey.get_socket_location('head'), grey.get_socket_location('pelvis'))
    row['grabbed_tags'] = [t for t in ('Combat.Link.Role.Grabbed', 'Combat.State.Spinning') if _has(grabbed, t)]
    row['grabber_spinning'] = _safe(lambda: any(_has(grabber, t) for t in ('Combat.State.Spinning',)))
    row['grabber_role'] = _has(grabber, 'Combat.Link.Role.Grabber')
    return row


def _sizes(grabber, grabbed):
    ghh, grad = _half_height(grabber)
    bhh, brad = _half_height(grabbed)
    caps = {a.get_name(): [[c.get_name(), round(c.get_scaled_capsule_radius(), 1), round(c.get_scaled_capsule_half_height(), 1)]
                           for c in a.get_components_by_class(unreal.CapsuleComponent)] for a in (grabber, grabbed)}
    meshes = {a.get_name(): [[c.get_name(), _v(c.get_world_scale())] for c in a.get_components_by_class(unreal.SkeletalMeshComponent)]
              for a in (grabber, grabbed)}
    return {'grabber': grabber.get_name(), 'grabber_capsule': [grad, ghh], 'grabbed': grabbed.get_name(), 'grabbed_capsule': [brad, bhh],
            'all_capsules': caps, 'mesh_scales': meshes}


def _summary(rows, phase):
    srv = [r for r in rows if r.get('phase') == phase and r.get('w') == 0 and not r.get('missing')]
    cli = [r for r in rows if r.get('phase') == phase and r.get('w') == 1 and not r.get('missing')]

    def span(rs, key):
        vals = [r[key] for r in rs if isinstance(r.get(key), (int, float))]
        return [round(min(vals), 1), round(max(vals), 1)] if vals else None
    out = {}
    for name, rs in (('srv', srv), ('cli', cli)):
        out[name] = {k: span(rs, k) for k in ('parked_feet_vs_floor', 'parked_up_z', 'parked_lowest_vs_floor', 'parked_highest_vs_floor',
                                              'mesh_feet_vs_floor', 'mesh_tilt_deg', 'greybox_tilt_deg', 'overlap_cm')}
        linked = [r for r in rs if 'Combat.Link.Role.Grabbed' in (r.get('grabbed_tags') or [])]
        out[name]['frames_linked'] = [len(linked), len(rs)]
        gaps = [math.sqrt(sum(c * c for c in r['pelvis_minus_parked'])) for r in rs if r.get('pelvis_minus_parked')]
        out[name]['pelvis_vs_parked_cm'] = [round(min(gaps), 1), round(max(gaps), 1)] if gaps else None
        yaws = [r['grabber_yaw'] for r in rs if 'grabber_yaw' in r]
        out[name]['grabber_yaw_first_last'] = [yaws[0], yaws[-1]] if yaws else None
    return out


# ------------------------------------------------------------------------------------------------------------------------------------ camera
def _camera_ready():
    if st['cam'] or not CLIPS:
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
    """Every 2nd frame of the running clip: a side camera on the grabber, low enough to see the floor line"""
    if not st['clip'] or not st['cam'] or not st['pair'] or st['frame'] % 2:
        return
    grabber, _grabbed = st['pair']
    if not grabber:
        return
    a = grabber.get_actor_location()
    yaw = math.radians(st.get('cam_yaw', 0.0))
    loc = unreal.Vector(a.x + 520.0 * math.cos(yaw), a.y + 520.0 * math.sin(yaw), a.z + 90.0)
    rot = unreal.MathLibrary.find_look_at_rotation(loc, unreal.Vector(a.x, a.y, a.z - 10.0))
    st['cam'].set_actor_location_and_rotation(loc, rot, False, False)
    st['cam'].capture_component2d.capture_scene()
    folder = os.path.join(OUT, 'clips', st['clip'])
    os.makedirs(folder, exist_ok=True)
    unreal.RenderingLibrary.export_render_target(W(0), st['rt'], folder, f'f{st["clip_frame"]:04d}.png')
    st['clip_frame'] += 1


def _clip(name, grabber, grabbed):
    st['clip'], st['clip_frame'], st['pair'] = name, 0, (grabber, grabbed)
    # Side view: 90 degrees off the grabber's facing, fixed for the whole clip so the spin reads
    st['cam_yaw'] = grabber.get_actor_rotation().yaw + 90.0
    _log(f'clip {name} start')


def _clip_end():
    if st['clip']:
        _log(f'clip {st["clip"]} end: {st["clip_frame"]} frames')
    st['clip'], st['pair'] = None, None


# ------------------------------------------------------------------------------------------------------------------------------------ steps
def spin_stick(client=0, clockwise=True, step_frames=3):
    """One stick turn (the grab spin input: 360 degrees within 30 frames), starting up, then let go"""
    sense = -1.0 if clockwise else 1.0
    for k in range(9):
        a = math.pi / 2 + sense * k * math.pi / 4
        g.hold(client, 'move', (math.cos(a), math.sin(a), 0.0))
        yield from wait(step_frames)
    g.release(client, 'move')


def track(case, rows, phase, frames, grabber_fn, grabbed_fn):
    for _ in range(frames):
        for wi in (0, 1):
            r = measure(wi, grabber_fn(wi), grabbed_fn(wi))
            r.update(case=case, phase=phase, f=st['frame'])
            rows.append(r)
        yield


def hold_and_spin(case, grabber_fn, grabbed_fn, spin_by_host):
    rows = []
    _clip(case, grabber_fn(0), grabbed_fn(0))
    yield from track(case, rows, 'hold', HOLD_FRAMES, grabber_fn, grabbed_fn)
    if spin_by_host:
        mark = g.mark_log()
        gen = spin_stick(0)
        for _ in range(27):
            try:
                next(gen)
            except StopIteration:
                pass
            for wi in (0, 1):
                r = measure(wi, grabber_fn(wi), grabbed_fn(wi))
                r.update(case=case, phase='spin', f=st['frame'])
                rows.append(r)
            yield
        yield from track(case, rows, 'spin', SPIN_TRACK_FRAMES - 27, grabber_fn, grabbed_fn)
        spun = [l[-200:] for l in g._read_log_since(mark).splitlines() if 'Spin' in l or 'Link' in l][:16]
    else:
        spun = None
    _clip_end()
    with open(os.path.join(OUT, f'{case}_rows.jsonl'), 'w', encoding='utf-8') as f:
        for r in rows:
            f.write(json.dumps(r) + '\n')
    out = {'sizes': _safe(lambda: _sizes(grabber_fn(0), grabbed_fn(0))), 'hold': _summary(rows, 'hold')}
    if spin_by_host:
        out['spin'] = _summary(rows, 'spin')
        out['spin_log'] = spun
    out['first_server_row'] = next((r for r in rows if r.get('w') == 0 and not r.get('missing')), None)
    _result(case, out)


def release_hold():
    """Put-down: the grabber's Release (Interact while grabbing), then a pause"""
    g.combat_tap(0, g.button_mask('Interact'))
    yield from wait(90)


def grab_tap(limit=60):
    g.combat_tap(0, g.button_mask('Interact'))
    for _ in range(limit):
        yield
        if _has(_host(0), 'Combat.Link.Role.Grabber'):
            return True
    return False


def case_dummy():
    dkey = next(iter(h.dummies()), None)
    if not dkey:
        _result('dummy', {'ok': False, 'why': 'no hub dummy on the server'})
        return
    _log(f'dummy {dkey} placed at {h._place_ahead(0, dkey, 95.0)}')
    _log(f'dummy long hold: {long_hold(g.comps(W(0))[dkey].get_owner())}')
    yield from wait(40)
    grabbed = yield from grab_tap()
    if not grabbed:
        _result('dummy', {'ok': False, 'why': 'grab did not form', 'probe': _safe(lambda: unreal.GSTN_LinkContentLibrary.describe_grab_probe(_host(0)))})
        return
    yield from wait(45)   # the playtest grab move ends ~38 frames after the Grabber tag
    dummy0 = g.comps(W(0))[dkey].get_owner()
    yield from hold_and_spin('dummy', lambda wi: _host(wi), lambda wi: dummy0 if wi == 0 else _nearest(wi, dummy0), True)
    yield from release_hold()


def case_gorilla():
    gor = _gorilla(0)
    if not gor:
        _result('gorilla', {'ok': False, 'why': 'no gorilla'})
        return
    _console('gstn.Enemy.Debug.Passive 1')
    _console('gstn.Enemy.Debug.Freeze 1')
    broke = yield from break_arms()
    _result('gorilla_arms', broke)
    if not _has(_gorilla(0), 'Combat.Part.Effect.ArmLost.Left') or not _has(_gorilla(0), 'Combat.Part.Effect.ArmLost.Right'):
        _result('gorilla', {'ok': False, 'why': 'arms not broken'})
        return
    yield from wait(30)
    _log(f'gorilla home: {gorilla_home()}')
    yield from wait(60)
    yield from wait_gorilla_up()
    _log(f'gorilla long hold: {long_hold(_gorilla(0))}')
    yield from place_host(0.0, 115.0)
    yield from face_gorilla(8, 0.3)
    grabbed = yield from grab_tap()
    if not grabbed:
        _result('gorilla', {'ok': False, 'why': 'grab did not form', 'probe': _safe(lambda: unreal.GSTN_LinkContentLibrary.describe_grab_probe(_host(0)))})
        return
    yield from wait(45)
    yield from hold_and_spin('gorilla', lambda wi: _host(wi), lambda wi: _gorilla(wi), True)
    yield from release_hold()


def case_gorilla_grabs():
    gor = _gorilla(0)
    if not gor:
        _result('gorilla_grabs', {'ok': False, 'why': 'no gorilla'})
        return
    _log(f'gorilla home: {gorilla_home()}')
    yield from wait(60)
    yield from wait_gorilla_up()
    _log(f'host long hold: {long_hold(_host(0))}')
    yield from place_host(0.0, 130.0)
    st['brain_mark'] = g.mark_log()
    _console('gstn.Enemy.Debug.Brain 1')
    _console('gstn.Enemy.Debug.Freeze 0')
    _console('gstn.Enemy.Debug.Passive 0')
    for i in range(2400):
        if i and i % 400 == 0 and not _has(_host(0), 'Combat.Link.Role.Grabbed'):
            yield from place_host(0.0, 130.0)
        if _has(_host(0), 'Combat.Link.Role.Grabbed'):
            break
        yield
    if not _has(_host(0), 'Combat.Link.Role.Grabbed'):
        _console('gstn.Enemy.Debug.Passive 1')
        brain = [l[-220:] for l in g._read_log_since(st['brain_mark']).splitlines() if 'Brain' in l or 'Grab' in l][-25:]
        _result('gorilla_grabs', {'ok': False, 'why': 'the gorilla did not grab the host in 2400 frames', 'brain_log': brain,
                                  'host_tags': [t for t in ('Combat.Immunity.Grab', 'Combat.Link.Linked', 'Combat.State.Hitstun') if _has(_host(0), t)],
                                  'dist': _safe(lambda: round((_gorilla(0).get_actor_location() - _host(0).get_actor_location()).length()))})
        return
    yield from wait(20)
    yield from hold_and_spin('gorilla_grabs', lambda wi: _gorilla(wi), lambda wi: _host(wi), False)
    _console('gstn.Enemy.Debug.Passive 1')
    yield from wait(120)


# The gorilla steps, as gorilla_pie.py does them (that script registers its own driver on import, so they are repeated here)
def _yaw(a):
    return a.get_actor_rotation().yaw


def _test_comp(actor):
    return actor.get_component_by_class(unreal.GSTN_GASNPPTestComponent) if actor else None


def long_hold(actor):
    """300 % on the grabbed before the grab: Ganondorf's grab time is 90 + 1.7 x %, so ~600 frames instead of ~90 (run 3: the dummy escaped,
    reason 8, on the 5th frame of the spin; gstn.Grab.MaxHoldFrames only caps the hold, it never lengthens it)"""
    return _safe(lambda: _test_comp(actor).server_set_damage_percent(300.0))


def gorilla_home():
    """Back to where it spawned, still, at 0 %: after the arm breaks the light gorilla can fly off the hub (run 3: 350 m away, Tumble forever)"""
    home = st.get('gorilla_home')
    gor = _gorilla(0)
    if not home or not gor:
        return 'no home'
    _safe(lambda: _test_comp(gor).server_set_damage_percent(0.0))
    return _safe(lambda: _test_comp(gor).server_teleport_exact(unreal.Vector(home.x, home.y, home.z + 2.0)))


def place_host(offset_deg, distance):
    gor = _gorilla(0)
    p = gor.get_actor_location()
    yaw = math.radians(_yaw(gor) + offset_deg)
    hp = _host(0).get_actor_location()
    g.comps(W(0))[h._key(0)].server_teleport_exact(unreal.Vector(p.x + distance * math.cos(yaw), p.y + distance * math.sin(yaw), hp.z + 2.0))
    yield from wait(10)


def face_gorilla(frames=20, stick=0.6):
    gor = _gorilla(0)
    v = g._steer_value(0, (gor.get_actor_location().x, gor.get_actor_location().y))
    g.hold(0, 'move', (v[0] * stick, v[1] * stick, 0))
    yield from wait(frames)
    g.release(0, 'move')
    yield from wait(6)


def wait_gorilla_up(limit=240):
    for _ in range(limit):
        gor = _gorilla(0)
        if not any(_has(gor, t) for t in ('Combat.State.Hitstun', 'Combat.State.Tumble', 'Combat.State.Knockdown')):
            break
        yield
    yield from wait(10)


def strong_forward(gap=100):
    gor = _gorilla(0)
    v = g._steer_value(0, (gor.get_actor_location().x, gor.get_actor_location().y))
    g.hold(0, 'move', (v[0], v[1], 0))
    yield from wait(2)
    g.combat_tap(0, g.button_mask('Strong'))
    yield from wait(4)
    g.release(0, 'move')
    yield from wait(gap)


def break_arms():
    broke = {}
    for i in range(30):
        yield from wait_gorilla_up()
        # Front strikes at the centre pick ArmL first; once it is gone, stand off to the gorilla's right so the sword meets ArmR
        yield from place_host(25.0 if 'Left' in broke else 0.0, 135.0)
        yield from face_gorilla(4, 0.3)
        yield from strong_forward()
        for side in ('Left', 'Right'):
            if side not in broke and _has(_gorilla(0), f'Combat.Part.Effect.ArmLost.{side}'):
                broke[side] = i + 1
        if len(broke) == 2:
            break
    return {'broken_after_strikes': broke}


def scenario():
    for _ in range(240):
        if _gorilla(0):
            break
        yield
    yield from wait(30)
    st['gorilla_home'] = _gorilla(0).get_actor_location() if _gorilla(0) else None
    _result('setup', {'kit': _safe(lambda: h.kit(0, 'KIT_Test_Playtest')), 'gorilla': _safe(lambda: _gorilla(0).get_name()),
                      'dummies': _safe(lambda: h.dummies()[:3])})
    yield from wait(60)
    cases = [c.strip() for c in CASES.split(',') if c.strip()]
    for case in cases:
        fn = {'dummy': case_dummy, 'gorilla': case_gorilla, 'gorilla_grabs': case_gorilla_grabs}.get(case)
        if fn is None:
            _log(f'unknown case {case}')
            continue
        try:
            yield from fn()
        except Exception:  # noqa: BLE001
            _result(case, {'ok': False, 'error': traceback.format_exc()[-1500:]})
            _clip_end()
        yield from wait(30)


# ------------------------------------------------------------------------------------------------------------------------------------ driver
def _finish(status):
    _clip_end()
    st['phase'] = 'ending'
    st['status'] = status
    _log(f'finish: {status}')
    with open(os.path.join(OUT, 'results.json'), 'w', encoding='utf-8') as f:
        json.dump(st['results'], f, indent=1)
    for cmd in ('t.OverrideFPS 0', 'gstn.Grab.Spin 0', 'gstn.Grab.MaxHoldFrames 0', 'gstn.Enemy.Debug.Passive 0', 'gstn.Enemy.Debug.Freeze 0'):
        try:
            unreal.SystemLibrary.execute_console_command(None, cmd)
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
            # Before Play: the kit throw fill reads gstn.Grab.Spin when the kit compiles (README "grab spin")
            unreal.SystemLibrary.execute_console_command(None, 'gstn.Grab.Spin 1')
            # Read when a grab forms: long enough for the hold and the spin (run 1: the dummy freed itself before the stick turn)
            unreal.SystemLibrary.execute_console_command(None, 'gstn.Grab.MaxHoldFrames 900')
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
            for cmd in ('gstn.Combat.Debug.Hurtboxes 1', 'gstn.Combat.Debug.Links 1', 'gstn.Combat.Debug.HitLog 1'):
                for wi in (0, 1):
                    _console(cmd, wi)
            _log(f'client parked: {h.park(1, "Z6")}')
            _console('gstn.Enemy.Spawn Gorilla 700')
            _console('gstn.Enemy.Debug.Passive 1')
            st.update(phase='camera', t=now)
        elif phase == 'camera':
            if _camera_ready():
                _console('t.OverrideFPS 60')
                st['gen'] = scenario()
                st.update(phase='run', t=now)
            elif now - st['t'] > 10:
                _log('no scene capture: clips off')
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


_log(f'driver loaded, cases {CASES}, out {OUT}')
st['handle'] = unreal.register_slate_post_tick_callback(_tick)
