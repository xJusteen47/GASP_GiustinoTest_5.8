# Golden replays (roadmap #139, P1): record or play one short input-only match of Tools/GASNPPTest/golden/golden.json and judge it.
# Boot driver for Tools/CI/Run-Golden.ps1 (which copies it to a path without spaces and runs it through Run-Timed.ps1 -Preset Capture).
#
# GOLDEN_MODE=record|play, GOLDEN_NAME (an entry of golden.json), GOLDEN_FILE (the .gstnrep; default Tools/GASNPPTest/golden/<name>.gstnrep),
# GOLDEN_OUT (summary json; default Saved/Golden/<name>-<mode>.json).
#
# Both modes: listen host + 2 clients on the golden's map, gstn.Replay.WaitForGo 1, the recording/playback armed before PIE starts.
# When every pawn exists the server's clock is still held: the driver gives every player its kit (server writes no state carries, so they
# must happen before frame 1, identically in both runs), waits for the loadouts to settle on every world, sets the net emulation and sends
# gstn.Replay.Go. Then:
#   record: plays the golden's choreography (inputs, plus server teleports that the recording keeps as end states), then Stop and Info.
#           ESITO OK when the file is saved with 0 unreplayable writes and the choreography reached its end.
#   play:   no action at all after the go (any would be an outside write of the playback), stays in game for the recorded frames plus a margin,
#           then reads its own log: ESITO OK only on "GSTN Replay: RESULT OK". The per-stream mismatch lines go in the summary, so a refactor
#           that changes one model's state layout on purpose (GOLDEN_ALLOW=CombatSim) can still be judged on every other stream.
# Every line of this driver starts with "GOLDEN ".
import json
import os
import re
import shutil
import struct
import sys
import time

import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
HERE = os.path.join(PROJ, 'Tools', 'GASNPPTest')
sys.path.insert(0, HERE)
import gasnpp_test as g  # noqa: E402

MODE = os.environ.get('GOLDEN_MODE', 'play')
NAME = os.environ.get('GOLDEN_NAME', 'movimento')
MANIFEST = json.load(open(os.path.join(HERE, 'golden', 'golden.json'), encoding='utf-8'))
SPEC = next(s for s in MANIFEST['goldens'] if s['name'] == NAME)
FILE = os.environ.get('GOLDEN_FILE') or os.path.join(HERE, 'golden', f'{NAME}.gstnrep')
OUT = os.environ.get('GOLDEN_OUT') or os.path.join(PROJ, 'Saved', 'Golden', f'{NAME}-{MODE}.json')
ALLOW = [m for m in os.environ.get('GOLDEN_ALLOW', '').split(',') if m]
# The console splits its arguments on spaces and the project folder has one ("Unreal Projects"): the replay runs on a name under
# Saved/GSTNReplay and the file is copied from / to the versioned golden folder
REC_NAME = f'golden_{NAME}'
SAVED_FILE = os.path.join(PROJ, 'Saved', 'GSTNReplay', f'{REC_NAME}.gstnrep')
MAP = SPEC.get('map', '/Game/Levels/DefaultLevel')
PLAYERS = int(SPEC.get('players', 3))
MARGIN = float(os.environ.get('GOLDEN_MARGIN', '10'))
summary = {'name': NAME, 'mode': MODE, 'file': FILE, 'map': MAP}


def log(msg):
    unreal.log('GOLDEN ' + msg)


def cmd(c):
    log(c)
    unreal.SystemLibrary.execute_console_command(None, c)


def finish(ok, why):
    summary['esito'] = 'OK' if ok else 'FAIL'
    summary['why'] = why
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as fh:
        json.dump(summary, fh, indent=1)
    # plain unreal.log: Run-Timed.ps1 reads "LogPython: ESITO: ..." (a log_error line has "Error: " in between)
    unreal.log(f"ESITO: {summary['esito']} golden {NAME} {MODE}: {why}")
    st['phase'] = 'quit'


def read_header(path):
    """(step ms, last relative frame, frame count) of a .gstnrep (layout: FGSTN_ReplayFile::Serialize, as replay_f8_driver.read_header)."""
    data = open(path, 'rb').read()
    pos = [4]

    def i32():
        v = struct.unpack_from('<i', data, pos[0])[0]
        pos[0] += 4
        return v

    def fstr():
        n = i32()
        pos[0] += n if n >= 0 else -2 * n
    version = i32()
    fstr()
    step, _start = i32(), i32()
    if version >= 2:
        i32()
    for _ in range(i32()):
        fstr(); fstr(); i32()
    frames, last = i32(), 0
    for _ in range(frames):
        last, records = i32(), i32()
        for _ in range(records):
            _s, _t, bits = struct.unpack_from('<HBI', data, pos[0])
            pos[0] += 7 + (bits + 7) // 8
    return step, last, frames


def keys_by_player():
    return {i: g.key_of_player(i) for i in range(PLAYERS)}


def apply_kits():
    """Gives each player the golden's kit on the authority (before frame 1). Returns {player: result}."""
    kits = SPEC.get('kits') or {}
    res = {}
    for p, key in keys_by_player().items():
        kit = kits.get(str(p), kits.get('*'))
        if kit:
            res[p] = g._apply_loadout(key, kit)
    return res


def kits_settled():
    """Every world sees every pawn with the kit the golden gave it (an empty kit entry: no loadout)."""
    kits = SPEC.get('kits') or {}
    bad = []
    for p, key in keys_by_player().items():
        want = kits.get(str(p), kits.get('*'))
        for wi in range(len(g.worlds())):
            got = str((g._loadout_view(wi, key)[0] or {}).get('kit') or '')
            if (want or '') not in got or (want and not got):
                bad.append(f'w{wi} {key}: {got!r} want {want!r}')
    return not bad, bad


def commit_setup():
    """Writes each authority pawn's live ability system into the state frame 1 starts from. The kits' abilities, effects and stats are
    given while the clock is held, only on the live objects: the replay's first tick starts by restoring the frame state, which
    did not have them (0 abilities at frame 1, no move could start). Returns {player: written}."""
    out = {}
    for p, key in keys_by_player().items():
        actor = g.comps(g.worlds()[0])[key].get_owner()
        asc = actor.get_component_by_class(unreal.NpAbilitySystemComponent)
        out[p] = bool(asc and asc.commit_live_state_to_pending_frame())
    return out


# ---- the choreography: [t, op, args...] from golden.json; t in seconds after the go
def masks(names):
    m = 0
    for n in names.split('+'):
        m |= g.button_mask(n)
    return m


def run_step(step):
    op, a = step[1], step[2:]
    if op == 'lanes':
        return g.reset_lanes()
    if op == 'place':       # place, attacker player, victim player, x ahead, y left (in the attacker's frame)
        return g._place_near(a[0], g.key_of_player(a[1]), (float(a[2]), float(a[3])))
    if op == 'move':        # move, player, x, y (stick, relative to the camera: (0, 1) is forward)
        return g.hold(a[0], 'move', (float(a[1]), float(a[2]), 0.0))
    if op == 'stop':
        return g.release(a[0], 'move')
    if op == 'tap':         # tap, player, 'Attack+Strong'
        return g.combat_tap(a[0], masks(a[1]))
    if op == 'hold':        # hold, player, 'Shield'
        return g.combat_hold(a[0], masks(a[1]))
    if op == 'clear':
        return g.combat_clear(a[0])
    if op == 'note':
        return a[0]
    raise RuntimeError(f'unknown golden op {op}')


def coverage():
    """What the match did, for the summary: per pawn the damage percent, the Mover mode and the kit on the authority."""
    out = {}
    for p, key in keys_by_player().items():
        v = g._view(0, key) or {}
        try:
            dmg = g.damage_of(0, key)
        except Exception:
            dmg = None
        out[f'P{p}'] = {'damage': dmg, 'mode': v.get('mode'), 'kit': str(((v.get('loadout') or {}).get('kit')) or ''),
                        'location': [round(x) for x in v.get('location', [0, 0, 0])]}
    return out


def sample_activity():
    """Record mode, every editor tick of the match: per player the highest damage percent and the Body links (role, phase, serial) the authority
    showed. The end coverage comes after the closing 'lanes' reset, which clears the damage: this is what says the choreography connected."""
    seen = summary.setdefault('seen', {})
    lib = getattr(unreal, 'GSTN_LinkContentLibrary', None)
    for p, key in keys_by_player().items():
        e = seen.setdefault(f'P{p}', {'max_damage': 0.0, 'links': [], 'timeline_ticks': 0, 'timelines': []})
        try:
            v = g._view(0, key) or {}
            e.setdefault('modes', [])
            if v.get('mode') and v.get('mode') not in e['modes']:
                e['modes'].append(v.get('mode'))
            e['max_speed'] = max(e.get('max_speed', 0), round(sum(x * x for x in (v.get('velocity') or [0, 0, 0])) ** 0.5))
            co = v.get('combat') or {}
            if co.get('inTimeline'):
                e['timeline_ticks'] += 1
                name = str(co.get('timelineClass') or co.get('tlc') or co.get('timeline') or '')
                if name and name not in e['timelines']:
                    e['timelines'].append(name)
        except Exception as ex:
            summary.setdefault('sample_errors', []).append(f'combat P{p}: {ex!r}'[:160]) if len(summary.get('sample_errors', [])) < 4 else None
        try:
            d = g.damage_of(0, key)
            if d is not None and d > e['max_damage']:
                e['max_damage'] = round(float(d), 1)
        except Exception as ex:
            summary.setdefault('sample_errors', []).append(f'damage P{p}: {ex!r}'[:160]) if len(summary.get('sample_errors', [])) < 4 else None
        if lib is not None:
            try:
                r = lib.get_shown_body_link(g.comps(g.worlds()[0])[key].get_owner())
                vals = [x for x in (r if isinstance(r, tuple) else (r,)) if not isinstance(x, bool) and x is not None]
                if not (isinstance(r, tuple) and isinstance(r[0], bool) and not r[0]) and len(vals) >= 3:
                    link = [int(vals[0]), int(vals[2])]   # role, serial
                    if link not in e['links']:
                        e['links'].append(link)
            except Exception as ex:
                summary.setdefault('sample_errors', []).append(f'link P{p}: {ex!r}'[:160]) if len(summary.get('sample_errors', [])) < 4 else None


def read_result():
    """The RESULT line and the per-stream mismatch lines this process logged for the playback, from its own log."""
    try:
        g._flush_log()
    except Exception:
        pass
    txt = open(g._log_path(), encoding='utf-8', errors='replace').read()
    tail = txt[txt.rfind('GSTN Replay: playing'):] if 'GSTN Replay: playing' in txt else txt
    m = None
    for m in re.finditer(r'GSTN Replay: RESULT (OK|DIVERGED)([^\r\n]*)', tail):
        pass
    streams = re.findall(r'GSTN Replay:\s+(\S+): (\d+) mismatches', tail)
    return (m.group(1), m.group(2).strip()) if m else (None, ''), [(s, int(n)) for s, n in streams]


st = {'phase': 'arm', 't': time.time(), 'h': None}
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def tick(_dt):
    try:
        now = time.time()
        el = now - st['t']
        ph = st['phase']
        if ph == 'arm' and el > 5:
            les.editor_request_begin_play()
            st.update(phase='ready', t=now, play=now)
        elif ph == 'ready':
            ws = g.worlds()
            if len(ws) >= PLAYERS and all(len(g.comps(w)) >= PLAYERS for w in ws) and el > 6:
                summary['kits_applied'] = {str(k): v for k, v in apply_kits().items()}
                log(f"players ready {now - st['play']:.1f} s after begin play; kits {summary['kits_applied']}")
                st.update(phase='kits', t=now)
            elif el > 90:
                finish(False, 'pawns not ready in 90 s')
        elif ph == 'kits':
            ok, bad = kits_settled()
            if ok and el > float(SPEC.get('settle', 3.0)):
                g.net(*MANIFEST.get('net', [60, 15, 0]))
                summary['committed'] = commit_setup()
                cmd('gstn.Replay.Go')
                st.update(phase='go', t=now, i=0)
            elif el > 20:
                finish(False, f'kits not on every world after 20 s: {bad[:4]}')
        elif ph == 'go':
            if MODE == 'record':
                sample_activity()
                steps = SPEC['steps']
                while st['i'] < len(steps) and el >= float(steps[st['i']][0]):
                    r = run_step(steps[st['i']])
                    log(f"step {st['i']} at {el:.2f} s: {steps[st['i']][1:]} -> {str(r)[:120]}")
                    st['i'] += 1
                if st['i'] >= len(steps) and el >= float(steps[-1][0]) + 1.0:
                    summary['coverage'] = coverage()
                    # the attacker side's hit log of every player on the authority: (frame, victim id, group, hitbox, hurtbox, ricochet, hitstop)
                    try:
                        summary['hits'] = {f'P{p}': g._hit_log(0, key) for p, key in keys_by_player().items()}
                    except Exception as ex:
                        summary['hits'] = f'n/a {ex!r}'[:160]
                    cmd('gstn.Replay.Status')
                    cmd('gstn.Replay.Stop')
                    cmd(f'gstn.Replay.Info {REC_NAME}')
                    st.update(phase='saved', t=now)
            elif el > st['in_game']:
                cmd('gstn.Replay.Status')
                cmd('gstn.Replay.Stop')
                st.update(phase='result', t=now)
        elif ph == 'saved' and el > 1.0:
            g._flush_log()
            txt = open(g._log_path(), encoding='utf-8', errors='replace').read()
            m = None
            for m in re.finditer(r'GSTN Replay: recording (saved|NOT saved) [^\r\n]*?(\d+) unreplayable writes', txt):
                pass
            summary['recording'] = m.group(0) if m else None
            ok = bool(m) and m.group(1) == 'saved' and m.group(2) == '0'
            if ok:
                os.makedirs(os.path.dirname(FILE), exist_ok=True)
                shutil.copyfile(SAVED_FILE, FILE)
                summary['bytes'] = os.path.getsize(FILE)
            finish(ok, summary['recording'] or 'no recording line in the log')
        elif ph == 'result' and el > 1.0:
            (res, detail), streams = read_result()
            summary.update(result=res, detail=detail, streams=dict(streams))
            others = [s for s, n in streams if n and not any(a in s for a in ALLOW)]
            if res == 'OK':
                finish(True, f'RESULT OK {detail}')
            elif res == 'DIVERGED' and ALLOW and not others:
                finish(True, f'RESULT DIVERGED only on the allowed models {ALLOW}: {dict(streams)}')
            else:
                finish(False, f'RESULT {res} {detail}; streams {dict(streams)}')
        elif ph == 'quit':
            unreal.unregister_slate_post_tick_callback(st['h'])
            unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
            st['phase'] = 'dead'
    except Exception as e:
        unreal.log(f'ESITO: FAIL golden {NAME} {MODE}: driver error {e!r}')
        try:
            unreal.unregister_slate_post_tick_callback(st['h'])
        except Exception:
            pass
        unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
        st['phase'] = 'dead'


# Before PIE: the world sim entity and the query hash (the "world" stream), the go gate, then arm the recorder or the player
cmd('gstn.SimQuery.Hash 1')
# the attacker side's hit log (a debug list on the combat component, outside the simulation state), on in both modes so record and play match
cmd('gstn.Combat.Debug.HitLog 1')
cmd('gstn.WorldSim.Spawn 1')
cmd('gstn.Replay.WaitForGo 1')
if MODE == 'record':
    cmd(f'gstn.Replay.Record {REC_NAME} {PLAYERS}')
else:
    os.makedirs(os.path.dirname(SAVED_FILE), exist_ok=True)
    shutil.copyfile(FILE, SAVED_FILE)
    step, last, frames = read_header(SAVED_FILE)
    st['in_game'] = (last + 1) * step / 1000.0 + MARGIN
    summary.update(step_ms=step, frames=frames, last_frame=last)
    log(f'play {FILE}: step {step} ms, {frames} frames: in game for {st["in_game"]:.1f} s after the go')
    cmd(f'gstn.Replay.Play {REC_NAME}')
if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name().split('.')[0] != MAP:
    les.load_level(MAP)
g.setup_editor(True, 'listen', PLAYERS - 1)
st['h'] = unreal.register_slate_post_tick_callback(tick)
