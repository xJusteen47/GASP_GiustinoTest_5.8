# Rollback plan F8: record or replay a short harness match (input-only replay, Plugins/GSTNWorldSim/README.md).
# Boot driver for Tools/CI/Run-Timed.ps1 -Preset Capture -Script <copy of this file without spaces in the path>.
#
# REPLAY_MODE=record|play, REPLAY_NAME (default f8a), REPLAY_SCENARIOS (default dash,hit_basic: movement and an attack).
# Runs m3_suite_driver.py (listen host + 2 clients, DefaultLevel, net 60/15/0) on those scenarios. gstn.Replay.Record|Play <name> is
# issued here, before the driver starts PIE, so it binds to the host world at its first authority tick. When the suite ends (before
# the driver quits the editor): gstn.Replay.Stop, then gstn.Replay.Info <name> (record) or the playback's RESULT line (play).
# Every line of this driver starts with "F8 ".
import os, sys, runpy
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


# REPLAY_WORLD=1 (default): the world sim entity and the SimQuery frame hash too, so the replay also compares the "world" stream (type 4)
if os.environ.get('REPLAY_WORLD', '1') == '1':
    cmd('gstn.SimQuery.Hash 1')
    cmd('gstn.WorldSim.Spawn 1')
if os.environ.get('REPLAY_MAXLOGS'):
    cmd(f'gstn.Replay.MaxMismatchLogs {os.environ["REPLAY_MAXLOGS"]}')
cmd(f'gstn.Replay.{"Record" if MODE == "record" else "Play"} {NAME}')

import gasnpp_test as g
_orig = g.suite_report


def _report():
    cmd('gstn.Replay.Status')
    cmd('gstn.Replay.Stop')
    cmd(f'gstn.Replay.Info {NAME}')
    return _orig()


g.suite_report = _report
runpy.run_path(os.path.join(here, 'm3_suite_driver.py'), run_name='m3_suite_driver')
