# The minion arena /Game/GSTN/Maps/L_Test_Minions (owner 2026-12-05): one big closed room, nothing else, to fight many small enemies and watch
# launches end against the walls (wall bounce-off of a tumble, splats). The critters are not level actors (a placed Mover pawn cannot be saved in a
# map): Tools/GASNPPTest/minion_arena.py spawns them at every Play.
#
#   editor:  py "<project>/Tools/GAS/build_minion_arena_map.py"     (or: import build_minion_arena_map as m; m.run())
#
# Opens the arena (creates it the first time, a non-partitioned level), removes the actors it made before (tag MinionArena), rebuilds them and
# saves the level. Any other actor you add to the level stays. Report: Saved/MinionArena/build.txt
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_test_hub_map as hub   # noqa: E402  (box, floor, sign, lights and the colour materials of the hub)

TAG = 'MinionArena'
MAP_PATH = '/Game/GSTN/Maps/L_Test_Minions'
# Room (cm): inside HALF x HALF around the origin, walls WALL_H tall and WALL_T thick. 40 x 40 m: launches have room to fly before a wall
HALF = 2000.0
WALL_H = 800.0
WALL_T = 100.0
# Player starts: the west side of the room, facing +X (the critters spawn in front, see minion_arena.SPAWN_*)
PLAYER_STARTS = [(-1200.0, -300.0), (-1200.0, 300.0), (-1400.0, -300.0), (-1400.0, 300.0)]
BOARD = ('ARENA MINION\n'
         'al Play: minion_arena spawna i critter (console Python):\n'
         'import minion_arena as a;  a.reset()  a.spawn(20)  a.clear()\n'
         'gstn.Enemy.Debug.Passive 1 = fermi   gstn.Enemy.Debug.Brain 1 = log')

_report = []


def log(msg):
    _report.append(msg)
    unreal.log(f'[build_minion_arena_map] {msg}')


def _open_arena():
    """The arena as the open level: opened when it exists, created (empty, not partitioned) the first time"""
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if world and world.get_path_name().split('.')[0] == MAP_PATH:
        return 'already open'
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        if not les.load_level(MAP_PATH):
            raise RuntimeError(f'cannot open {MAP_PATH}')
        return 'opened'
    try:
        ok = les.new_level(MAP_PATH, False)   # (asset path, is partitioned world)
    except TypeError:
        ok = les.new_level(MAP_PATH)
    if not ok:
        raise RuntimeError(f'cannot create {MAP_PATH}: make an empty level (File > New Level > Empty Level), save it there, run again')
    return 'created'


def clear():
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    gone = [a for a in sub.get_all_level_actors() if a.actor_has_tag(TAG)]
    for a in gone:
        sub.destroy_actor(a)
    return len(gone)


def room():
    hub.floor('Arena_Floor', -HALF - WALL_T, HALF + WALL_T, -HALF - WALL_T, HALF + WALL_T, 'Blue')
    # Floor marks every 5 m (no collision): distances of a launch read at a glance
    for i in range(-3, 4):
        d = i * 500.0
        hub.box(f'Arena_MarkX_{i}', (d, 0.0, 0.5), (6.0, 2 * HALF, 1.0), 'DarkBlue', collision=False)
        hub.box(f'Arena_MarkY_{i}', (0.0, d, 0.5), (2 * HALF, 6.0, 1.0), 'DarkBlue', collision=False)
    h = WALL_H / 2.0
    side = 2 * HALF + 2 * WALL_T
    # Plain geometry: Surface.Type.Wall, the default type of unmarked colliders (setup_launch_impacts.py), so the standard impact table applies
    hub.box('Arena_Wall_N', (HALF + WALL_T / 2.0, 0.0, h), (WALL_T, side, WALL_H), 'Grey')
    hub.box('Arena_Wall_S', (-HALF - WALL_T / 2.0, 0.0, h), (WALL_T, side, WALL_H), 'Grey')
    hub.box('Arena_Wall_E', (0.0, HALF + WALL_T / 2.0, h), (side, WALL_T, WALL_H), 'Grey')
    hub.box('Arena_Wall_W', (0.0, -HALF - WALL_T / 2.0, h), (side, WALL_T, WALL_H), 'Grey')
    for i, (x, y) in enumerate(PLAYER_STARTS):
        hub._spawn(unreal.PlayerStart, (x, y, 100.0), (0.0, 0.0, 0.0), f'Arena_PlayerStart_{i}')
    hub.sign('Arena_Board', BOARD, (-HALF + 60.0, 0.0), face_to=(0.0, 0.0), size=40.0, height=450.0)


def run():
    _report.clear()
    log(f'level: {_open_arena()}')
    old_tag = hub.TAG
    hub.TAG = TAG   # the hub helpers tag what they spawn with hub.TAG
    try:
        log(f'cleared {clear()} arena actors')
        for step in (room, hub.lights):
            try:
                step()
            except Exception as e:   # noqa: BLE001
                log(f'ERROR in {step.__name__}: {e!r}')
    finally:
        hub.TAG = old_tag
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    game_mode = unreal.load_class(None, hub.GAME_MODE)
    if game_mode:
        world.get_world_settings().set_editor_property('default_game_mode', game_mode)
    else:
        log(f'WARNING: {hub.GAME_MODE} not found')
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    count = sum(1 for a in sub.get_all_level_actors() if a.actor_has_tag(TAG))
    saved = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    log(f'done: {count} arena actors, level saved: {saved} ({MAP_PATH})')
    out = os.path.join(unreal.Paths.project_saved_dir(), 'MinionArena', 'build.txt')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'w', encoding='utf-8') as f:
        f.write('\n'.join(_report) + '\n')
    problems = [r for r in _report if r.startswith(('ERROR', 'WARNING'))]
    verdict = f'ESITO: {"OK" if not problems and saved else "FAIL"} - {count} actors, {len(problems)} problems, report {out}'
    unreal.log(verdict)
    return verdict


if __name__ == '__main__':
    run()
