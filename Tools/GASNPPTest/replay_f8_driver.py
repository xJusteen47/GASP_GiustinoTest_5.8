# Rollback plan F8: record or replay a short harness match (input-only replay, Plugins/GSTNWorldSim/README.md).
# Boot driver for Tools/CI/Run-Timed.ps1 -Preset Capture -Script <copy of this file without spaces in the path>.
#
# REPLAY_MODE=record|play, REPLAY_NAME (default f8a), REPLAY_SCENARIOS (default dash,hit_basic: movement and an attack).
# gstn.Replay.Record|Play <name> is issued here, before PIE starts, so it binds to the host world at its first authority tick.
# record: runs m3_suite_driver.py (listen host + 2 clients, DefaultLevel, net 60/15/0) on those scenarios. When the suite ends (before
#   the driver quits the editor): gstn.Replay.Stop, then gstn.Replay.Info <name>.
# play: the same PIE (same level, players, start delay, readiness wait and net emulation as m3_suite_driver.py) but NO scenario actions:
#   no reset, no harness input, no server-side command. Any of those would be an outside write the playback makes itself (liveWrites).
#   It stays in game for the recorded frames x step ms (read from the file header) plus REPLAY_MARGIN seconds (default 15); the replay
#   stops itself at the end of the recording and logs "GSTN Replay: RESULT". Then gstn.Replay.Status and Stop (no-op if already over).
# Every line of this driver starts with "F8 ".
import os, sys, struct, time, runpy
import unreal
proj = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
here = os.path.join(proj, 'Tools', 'GASNPPTest')
sys.path.insert(0, here)
MODE = os.environ.get('REPLAY_MODE', 'record')
NAME = os.environ.get('REPLAY_NAME', 'f8a')
os.environ['R31_ONLY'] = os.environ.get('REPLAY_SCENARIOS', 'dash,hit_basic')
os.environ['R31_TAG'] = f'f8_{MODE}_{NAME}'


def cmd(c):
    unreal.log('F8 ' + c)
    unreal.SystemLibrary.execute_console_command(None, c)


def read_header(path):
    """(step ms, start frame, last relative frame, frame count) of a .gstnrep (layout: FGSTN_ReplayFile::Serialize)."""
    data = open(path, 'rb').read()
    pos = [0]

    def i32():
        v = struct.unpack_from('<i', data, pos[0])[0]
        pos[0] += 4
        return v

    def fstr():
        n = i32()
        pos[0] += n if n >= 0 else -2 * n
    pos[0] = 4  # magic
    version = i32()
    fstr()  # map
    step, start = i32(), i32()
    if version >= 2:
        i32()  # players at start (the clock waits for them)
    for _ in range(i32()):
        fstr(); fstr(); i32()  # model, key, first frame
    frames, last = i32(), 0
    for _ in range(frames):
        last, records = i32(), i32()
        for _ in range(records):
            stream, typ, bits = struct.unpack_from('<HBI', data, pos[0])
            pos[0] += 7 + (bits + 7) // 8
    return step, start, last, frames


# REPLAY_WORLD=1 (default): the world sim entity and the SimQuery frame hash too, so the replay also compares the "world" stream (type 4)
if os.environ.get('REPLAY_WORLD', '1') == '1':
    cmd('gstn.SimQuery.Hash 1')
    cmd('gstn.WorldSim.Spawn 1')
if os.environ.get('REPLAY_MAXLOGS'):
    cmd(f'gstn.Replay.MaxMismatchLogs {os.environ["REPLAY_MAXLOGS"]}')
# REPLAY_LOGFRAME=F: every simulation query of world frame F (the server's frame = recorded frame + start frame)
if os.environ.get('REPLAY_LOGFRAME'):
    cmd(f'gstn.SimQuery.LogFrame {os.environ["REPLAY_LOGFRAME"]}')
    # REPLAY_LOGFRAMES=N: frames F to F+N-1 (a divergence whose first frame moves from run to run)
    if os.environ.get('REPLAY_LOGFRAMES'):
        cmd(f'gstn.SimQuery.LogFrames {os.environ["REPLAY_LOGFRAMES"]}')

# REPLAY_CMDS="cmd1;cmd2": extra console commands before PIE starts (diagnostic cvars, e.g. mover.Debug.TraceFloorCache 1)
for _c in filter(None, (s.strip() for s in os.environ.get('REPLAY_CMDS', '').split(';'))):
    cmd(_c)

import gasnpp_test as g

if MODE == 'record':
    # REPLAY_PLAYERS (default 3: host + 2 clients): the server's clock waits for every pawn, in the playback too (file header)
    cmd(f'gstn.Replay.Record {NAME} {os.environ.get("REPLAY_PLAYERS", "3")}')
    _orig = g.suite_report

    def _report():
        cmd('gstn.Replay.Status')
        cmd('gstn.Replay.Stop')
        cmd(f'gstn.Replay.Info {NAME}')
        return _orig()

    g.suite_report = _report
    runpy.run_path(os.path.join(here, 'm3_suite_driver.py'), run_name='m3_suite_driver')
else:
    path = os.path.join(proj, 'Saved', 'GSTNReplay', f'{NAME}.gstnrep')
    step, start, last, frames = read_header(path)
    MARGIN = float(os.environ.get('REPLAY_MARGIN', '15'))
    in_game = (last + 1) * step / 1000.0 + MARGIN
    unreal.log(f'F8 play {path}: step {step} ms, start frame {start}, last frame {last} ({frames} frames): in game for {in_game:.1f} s')
    cmd(f'gstn.Replay.Play {NAME}')
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    HARNESS_MAP = os.environ.get('R31_MAP', '/Game/Levels/DefaultLevel')
    if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name().split('.')[0] != HARNESS_MAP:
        les.load_level(HARNESS_MAP)
    # Same timing as m3_suite_driver.py: begin play after 5 s, then wait for the 3 worlds and their pawns, then the net emulation
    st = {'t': time.time(), 'phase': 'start'}

    def tick(_dt):
        try:
            el = time.time() - st['t']
            if st['phase'] == 'start' and el > 5:
                les.editor_request_begin_play(); st.update(phase='ready', t=time.time(), play=time.time())
            elif st['phase'] == 'ready':
                ws = g.worlds()
                if len(ws) >= 3 and all(len(g.comps(w)) >= 3 for w in ws) and el > 8:
                    g.net(60, 15, 0)
                    unreal.log(f'F8 players ready {time.time() - st["play"]:.1f} s after begin play: no scenario actions')
                    st.update(phase='play')
                elif el > 90:
                    unreal.log_error('F8 pawns not ready'); st['phase'] = 'quit'
            elif st['phase'] == 'play' and time.time() - st['play'] > in_game:
                cmd('gstn.Replay.Status')
                cmd('gstn.Replay.Stop')
                st['phase'] = 'quit'
            elif st['phase'] == 'quit':
                unreal.unregister_slate_post_tick_callback(st['h'])
                unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR'); st['phase'] = 'dead'
        except Exception as e:
            unreal.log_error(f'F8 driver error {e}'); unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')

    g.setup_editor(True, os.environ.get('R31_MODE', 'listen'), 2)
    st['h'] = unreal.register_slate_post_tick_callback(tick)
