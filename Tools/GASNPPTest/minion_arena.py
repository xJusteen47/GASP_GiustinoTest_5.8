# The minion arena at Play (L_Test_Minions, Tools/GAS/build_minion_arena_map.py): many small four-legged enemies (BP_Enemy_Critter,
# Tools/GAS/setup_enemy_critter.py) around the players in one big room. Python only, saves nothing.
#
# Automatic: the project's startup script (hub_startup.py) starts the watcher; every Play in L_Test_Minions gets, 4 s after it starts, the hit
# rules of the hub (damage, launches, the defence steps: tumble landings and wall bounce-off) and the start kit, then COUNT critters.
# By hand, during Play (Output Log, Python):
#   import minion_arena as a
#   a.reset()        clear the critters and spawn COUNT new ones        a.spawn(20)   add 20        a.clear()   remove every AI pawn
#   a.kit('KIT_Example_Impacts')   the players' kit (X ground bounce, RT wall splat)                a.count()   critters alive on the authority
# Console: gstn.Enemy.Debug.Passive 1 (they only turn), gstn.Enemy.Debug.NoWalk 1, gstn.Enemy.Debug.Freeze 1, gstn.Enemy.Debug.Brain 1 (log).
#
# World 0 is the authority (listen host or the PIE dedicated server of NetMode Client); the critters are spawned there and replicate.
import math
import os
import sys
import time

import unreal

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(os.path.dirname(_HERE), 'GAS')):
    if _p not in sys.path:
        sys.path.insert(0, _p)
import gasnpp_test as g   # noqa: E402

MAP_NAME = 'L_Test_Minions'
CRITTER = '/Game/GSTN/Characters/Enemies/Critter/BP_Enemy_Critter'
# How many at every Play. Each critter is a full fighter (Network Prediction, Mover, GAS): 12 is a comfortable start on the desktop; raise it with
# a.spawn(n) and watch stat unit
COUNT = 12
# Where they appear: a spiral around SPAWN_CENTRE between SPAWN_MIN and SPAWN_MAX cm (inside the 40 x 40 m room), standing on the floor
SPAWN_CENTRE = (300.0, 0.0)
SPAWN_MIN, SPAWN_MAX = 500.0, 1500.0
ROOM_HALF = 1800.0
SPAWN_Z = 55.0            # capsule centre: half height 40 + a short drop
SPAWN_SPACING_S = 0.15    # one critter per this many seconds: a pawn is teleported before the next one appears on the same spot
PLAYER_KIT = 'KIT_Test_Hits'   # when gstn.Debug.KitAtStart is empty (the hub's rule)

_watch = {'handle': None, 'pie': False, 'since': 0.0, 'ready': False, 'spawned': False}
_jobs = []


def _pie_worlds():
    try:
        return g.worlds()
    except Exception:   # noqa: BLE001
        return []


def _is_arena():
    worlds = _pie_worlds()
    return bool(worlds) and worlds[0].get_name().endswith(MAP_NAME)


def _authority():
    worlds = _pie_worlds()
    if not worlds:
        raise RuntimeError('press Play first')
    return worlds[0]


def _critter_class():
    bp = unreal.load_asset(CRITTER)
    if not bp:
        raise RuntimeError(f'no {CRITTER}: run Tools/GAS/setup_enemy_critter.py first')
    return bp.generated_class()


def _critters(world=None):
    return list(unreal.GameplayStatics.get_all_actors_of_class(world or _authority(), _critter_class()))


def count():
    return len(_critters())


def _spot(i, n):
    """i-th of n spots: a golden-angle spiral, so any n fills the ring evenly"""
    r = SPAWN_MIN + (SPAWN_MAX - SPAWN_MIN) * math.sqrt((i + 0.5) / max(n, 1))
    a = math.radians(i * 137.508)
    x = max(-ROOM_HALF, min(ROOM_HALF, SPAWN_CENTRE[0] + r * math.cos(a)))
    y = max(-ROOM_HALF, min(ROOM_HALF, SPAWN_CENTRE[1] + r * math.sin(a)))
    return x, y


def _run(steps):
    """[(seconds from now, callable)] on editor ticks, non-blocking (as test_hub._run)"""
    start, pending, handle = time.time(), sorted(steps, key=lambda s: s[0]), []

    def tick(_dt):
        now = time.time() - start
        while pending and pending[0][0] <= now:
            _, fn = pending.pop(0)
            try:
                fn()
            except Exception as e:   # noqa: BLE001
                unreal.log_warning(f'[minion_arena] step failed: {e!r}')
        if not pending and handle:
            unreal.unregister_slate_post_tick_callback(handle.pop())
            if handle in _jobs:
                _jobs.remove(handle)

    handle.append(unreal.register_slate_post_tick_callback(tick))
    _jobs.append(handle)


def _spawn_one(x, y, seed):
    world = _authority()
    cls = _critter_class()
    before = set(a.get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(world, cls))
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    # Python cannot spawn into a PIE world: the authority's `summon` cheat does it (test_hub.spawn_dummies), gstn.Enemy.Spawn if that made nothing
    unreal.SystemLibrary.execute_console_command(world, f'summon {CRITTER}.{CRITTER.rsplit("/", 1)[1]}_C', pc)
    new = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, cls) if a.get_name() not in before]
    if not new:
        unreal.SystemLibrary.execute_console_command(world, f'gstn.Enemy.Spawn {CRITTER} 300')
        new = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, cls) if a.get_name() not in before]
    if not new:
        unreal.log_warning('[minion_arena] no critter spawned (summon and gstn.Enemy.Spawn made nothing)')
        return False
    pawn = new[0]
    if pawn.get_controller() is None:
        pawn.spawn_default_controller()
    # Face the players' side, then stand on the spot
    yaw = math.degrees(math.atan2(-y, -1200.0 - x))
    pawn.set_actor_rotation(unreal.Rotator(0.0, 0.0, yaw), True)
    test = pawn.get_component_by_class(unreal.GSTN_GASNPPTestComponent)
    if test:
        test.server_teleport_exact(unreal.Vector(x, y, SPAWN_Z))
    # A seed of its own: with one seed every critter would pick the same action sequence
    try:
        combat = pawn.get_component_by_class(unreal.GSTN_CombatSimComponent)
        brain = combat.get_editor_property('input_source') if combat else None
        if brain:
            tuning = brain.get_editor_property('tuning')
            tuning.set_editor_property('random_seed', seed)
            brain.set_editor_property('tuning', tuning)
    except Exception as e:   # noqa: BLE001
        unreal.log_warning(f'[minion_arena] seed not set: {e!r}')
    return True


def spawn(n=COUNT):
    """n critters on the spiral, one every SPAWN_SPACING_S seconds"""
    _critter_class()
    first = count()
    total = first + n
    steps = [(k * SPAWN_SPACING_S, (lambda i=i: _spawn_one(*_spot(i, total), seed=1000 + i))) for k, i in enumerate(range(first, total))]
    steps.append((n * SPAWN_SPACING_S + 0.5, lambda: unreal.log(f'[minion_arena] critters alive: {count()}')))
    _run(steps)
    return f'spawning {n} critters'


def clear():
    """Every AI-controlled pawn of the authority (gstn.Enemy.Clear)"""
    unreal.SystemLibrary.execute_console_command(_authority(), 'gstn.Enemy.Clear')
    return f'critters left: {count()}'


def reset(n=COUNT):
    clear()
    return spawn(n)


def _player_keys():
    out = []
    for key, comp in g.comps(_authority()).items():
        pawn = comp.get_owner()
        if pawn.is_player_controlled():
            out.append(key)
    return out


def kit(name=None):
    """The players' kit (default: gstn.Debug.KitAtStart, else PLAYER_KIT)"""
    if not name:
        try:
            name = (unreal.SystemLibrary.get_console_variable_string_value('gstn.Debug.KitAtStart') or '').strip()
        except Exception:   # noqa: BLE001
            name = ''
        name = name or PLAYER_KIT
    return {k: g._apply_loadout(k, name) for k in _player_keys()}


def setup():
    """What the hub does at Play, for this room: hit rules in memory (damage, launches), the defence steps (tumble landings, wall bounce-off,
    tech) and the players' start kit"""
    out = [g.hit_rules_setup()]
    try:
        import defence_scenarios as ds
        if not ds._has_steps_saved():
            ds.Lib.add_defence_steps_to_rules(g.hit_rules())
            out.append('defence steps added')
    except Exception as e:   # noqa: BLE001
        out.append(f'defence steps not added: {e!r}')
    out.append(kit())
    return out


def _watch_tick(_dt):
    now = time.time()
    running = bool(_pie_worlds())
    if not running:
        if _watch['pie']:
            _watch.update(pie=False, ready=False, spawned=False)
        return
    if not _watch['pie']:
        _watch.update(pie=True, since=now)
        return
    if not _is_arena():
        return
    try:
        # 4 s, as the hub: earlier the clients of a Play may not have joined yet
        if not _watch['ready'] and now - _watch['since'] > 4.0:
            _watch['ready'] = True
            unreal.log(f'[minion_arena] play setup: {setup()}')
        if _watch['ready'] and not _watch['spawned'] and now - _watch['since'] > 5.0:
            _watch['spawned'] = True
            unreal.log(f'[minion_arena] {spawn(COUNT)}')
    except Exception as e:   # noqa: BLE001
        unreal.log_warning(f'[minion_arena] watcher: {e!r}')


def auto_start():
    """Called by hub_startup.py: every Play in L_Test_Minions sets up the room and spawns the critters. Other levels are not touched"""
    if _watch['handle'] is None:
        _watch['handle'] = unreal.register_slate_post_tick_callback(_watch_tick)
    return 'minion arena watcher on'
