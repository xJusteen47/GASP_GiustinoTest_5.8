# M10 slice 1: a held object end to end (SUITE_HELD). The host spawns a test object near pawn 0, pawn 0 picks it up (ServerOnly pickup
# ability), every world draws it at its holder, pawn 0 throws it at pawn 1 (ServerOnly throw ability = a GSTNProjectile shot with the
# object's hit data), the shot hits pawn 1 through the projectile sweep and PostHit, the object lands, and pawn 1 picks it up again.
#
#   import held_scenarios as hs
#   hs.run_batch(report='m10/held.log')   # editor with PIE (listen + 2 by default); poll ds.defence_batch_report()
#
# Judged on the logs of the host (pickup, throw, fire, hit, landing), the victim's server inbox and damage, and the object's state and place
# in every world (HeldObjectReport). The grants are deliberate server-only changes, so reconciles are not judged.
import re

import unreal
import gasnpp_test as g
import defence_scenarios as ds

SUITE_HELD = ['held_pickup_throw_hit', 'held_drop_and_break', 'held_carry_load', 'held_throw_break', 'held_throw_explode', 'held_throw_ghost', 'held_throw_enemy', 'held_throw_windup', 'held_grant_jetbox']
_marks = {}

_HAND = re.compile(r'HeldHandReport world=(\S+) entity=(\d+) carrying=(\d) target=(\d)')
_LOAD = re.compile(r'HeldHandReport world=(\S+) entity=(\d+) carrying=(\d) target=(\d) size=(-?\d+) walk=(-?[\d.]+)')
_GRANT = re.compile(r'HeldGrantReport world=(\S+) entity=(\d+) set=(\d+) serial=(\d+) granted=(\d) airJumps=(-?[\d.]+) fall=(-?[\d.]+)')
_REPORT = re.compile(r'HeldObjectReport world=(\S+) name=(\S+) state=(\d) holderEntity=(-?\d+) holderDistCm=(-?[\d.]+) loc=(-?[\d.]+),(-?[\d.]+),(-?[\d.]+)')


def _cmd(text, wi=0):
    unreal.SystemLibrary.execute_console_command(g.worlds()[wi], text)


def _setup():
    g.hit_rules_setup()
    g._hit_logging(True)
    _marks['log'] = g.mark_log()
    return 'rules + hit log'


def _log():
    return g._read_log_since(_marks['log'])


def _reports():
    """One HeldObjectReport row per world (the object's state, holder entity, distance to the holder and location in that world)"""
    out = []
    for wi in range(len(g.worlds())):
        before = len(_REPORT.findall(_log()))
        _cmd('gstn.Held.Report', wi)
        rows = _REPORT.findall(_log())[before:]
        out.append(rows[-1] if rows else None)
    return out


def _hands(targets=None):
    """Per world: {entity id: carrying 0/1}, the projected Combat.Held.Carrying of every combat pawn (from its fragment). With a list in
    targets, also per world {entity id: Interact.Target.Pickup 0/1} (slice 3) from the same rows: one report per world, as the log reads stall
    the game thread and shift the scenario's timeline"""
    out = []
    for wi in range(len(g.worlds())):
        before = len(_HAND.findall(_log()))
        _cmd('gstn.Held.Report', wi)
        rows = _HAND.findall(_log())[before:]
        out.append({int(r[1]): int(r[2]) for r in rows})
        if targets is not None:
            targets.append({int(r[1]): int(r[3]) for r in rows})
    return out


def _victim_key(attacker):
    for key in g.comps(g.worlds()[0]):
        if any(r[1] == attacker for r in g._inbox_log(0, key)):
            return key
    return None


def scenario_held_pickup_throw_hit(client=1):
    """Pick up, hold, throw, hit, land, pick up again. Pawn 0 picks up the object (host log), every world shows it Held within 150 cm of its
    holder; pawn 0 throws it at pawn 1: one projectile fired and it hits pawn 1's entity, pawn 1's server inbox gets one row from pawn 0 with
    damage > 0, the damage is equal in every world; the object lands (host log) and rests at the same place in every world (5 cm); pawn 1
    then picks it up (host log, Held by pawn 1's entity on the server). On DefaultLevel_Harness with listen + 2 the third pawn stands in the
    line of fire and takes the hit: the hit is judged on whichever entity the log names"""
    run = g._Run('held_pickup_throw_hit', client, judge_reconciles=False, sample=False)
    st = {}

    def capture(name):
        st[name] = _reports()
        return f'{name} {st[name]}'

    def thrower():
        m = re.findall(r'HeldPickup entity (\d+) holds object (\d+)', _log())
        return int(m[0][0]) if m else None

    def hits():
        return re.findall(r'Projectile (\d+) hit (\d+) at frame (\d+)', _log())

    def held_everywhere():
        rows = st.get('held', [])
        ok = rows and all(r is not None and r[2] == '1' and 0.0 <= float(r[4]) < 150.0 for r in rows) and int(rows[0][3]) == thrower()
        return ok, f'thrower {thrower()} rows {rows}'

    def hit_target():
        text = _log()
        fired = re.findall(r'Projectile (\d+) fired by (-?\d+)', text)
        h = hits()
        st['target'] = int(h[0][1]) if h else None
        ok = len(re.findall(r'HeldObject \d+ thrown by', text)) == 1 and len(fired) == 1 and int(fired[0][1]) == thrower() and len(h) == 1
        return ok, f'fired {fired} hits {h}'

    def thrown_source():
        # M10 G3: the hit is posted as a thrown-object hit, credited to the thrower's pawn (the event's instigator if its id stops resolving)
        src = re.findall(r'Projectile \d+ hit \d+ at frame \d+ \(hurtbox -?\d+\) source=(\S+) credit=(\S+)', _log())
        held = re.findall(r'HeldObject \d+ thrown by (\S+) at frame', _log())
        ok = len(src) == 1 and src[0][0] == 'Combat.Source.Thrown' and bool(held) and src[0][1] == held[0]
        return ok, f'source {src} thrower {held}'

    def inbox():
        key = _victim_key(thrower())
        st['key'] = key
        rows = [r for r in g._inbox_log(0, key) if r[1] == thrower()] if key else []
        return key is not None and len(rows) == 1 and rows[0][7] > 0, f'key {key} rows {rows}'

    def damage_equal():
        key = st.get('key')
        d = [round(g.damage_of(wi, key), 2) for wi in range(len(g.worlds()))] if key else []
        return bool(d) and d[0] > 0 and max(d) - min(d) < 0.51, f'damage per world {d}'

    def landed_equal():
        rows = st.get('landed', [])
        if not rows or any(r is None or r[2] != '0' for r in rows):
            return False, f'rows {rows}'
        locs = [tuple(float(x) for x in r[5:8]) for r in rows]
        err = max(max(abs(a - b) for a, b in zip(locs[0], loc)) for loc in locs)
        return 'landed at frame' in _log() and err < 5.0, f'max delta {err:.2f} cm, rows {rows}'

    def repicked():
        m = re.findall(r'HeldPickup entity (\d+) holds object (\d+)', _log())
        rows = st.get('repick', [])
        # Pawn 1 picks it up where it landed (the shot may have hit another pawn standing in the line of fire: the harness map's spawns)
        other = int(m[1][0]) if len(m) == 2 else None
        return (other is not None and other != thrower() and rows and rows[0] is not None and rows[0][2] == '1' and int(rows[0][3]) == other,
                f'pickups {m} hit entity {st.get("target")} server row {rows[0] if rows else None}')

    steps = [
        (0.0, lambda: ('setup', _setup())),
        (0.5, lambda: ('spawn', _cmd('gstn.Held.Spawn 0 120'))),
        (1.0, lambda: ('pickup', _cmd('gstn.Held.Pickup 0'))),
        (2.0, lambda: ('held', capture('held'))),
        (2.1, run.at('pawn 0 holds the object; every world draws it Held near its holder', held_everywhere)),
        (2.5, lambda: ('throw', _cmd('gstn.Held.Throw 0 1'))),
        (5.0, run.at('one throw, one projectile from the thrower, one hit on the target entity', hit_target)),
        (5.0, run.at('target inbox (server): one row from the thrower, damage > 0', inbox)),
        (5.0, run.at('the hit is a thrown-object hit (Combat.Source.Thrown) credited to the thrower', thrown_source)),
        (5.1, run.at('damage percent equal on every world', damage_equal)),
        (5.2, lambda: ('landed', capture('landed'))),
        (5.3, run.at('the object landed and rests at the same place in every world', landed_equal)),
        (5.5, lambda: ('repick', _cmd('gstn.Held.Pickup 1'))),
        (6.5, lambda: ('repick', capture('repick'))),
        (6.6, run.at('pawn 1 picks the landed object up again', repicked)),
        (6.7, run.finish()),
    ]
    run.run(steps)


def scenario_held_drop_and_break(client=1):
    """Slice 2, the hold as a link. Every pawn picks up its own object; every world sees each holder carrying (Combat.Held.Carrying projected
    from the holder's synced fragment, so a client sees it by correction). Pawn 0 puts its object down (drop command): HeldBreak reason
    Dropped, its hand empty in every world, the others still carrying. Pawn 0 picks it up again and throws it at pawn 1: the entity the shot
    hits (pawn 1 or a pawn in the line of fire) loses its object (HeldBreak reason HolderState, its hitstun), its hand empty in every world;
    a holder that was not hit keeps its object"""
    run = g._Run('held_drop_and_break', client, judge_reconciles=False, sample=False)
    st = {}

    def npawns():
        return len(g.comps(g.worlds()[0]))

    def capture(name):
        st[name + '_t'] = []
        st[name] = _hands(st[name + '_t'])
        return f'{name} {st[name]} targets {st[name + "_t"]}'

    def targets_free():
        # Slice 3: an object at rest in reach and an empty hand project Interact.Target.Pickup, in every world
        rows = st.get('free_t', [])
        ok = bool(rows) and all(sum(w.values()) >= npawns() for w in rows)
        return ok, f'targets {rows}'

    def targets_carry():
        # A full hand projects no pickup target, in every world
        rows = st.get('carry_t', [])
        ok = bool(rows) and all(w and all(v == 0 for v in w.values()) for w in rows)
        return ok, f'targets {rows}'

    def holders():
        # entity -> object, the first pickup of each entity
        out = {}
        for e, o in re.findall(r'HeldPickup entity (\d+) holds object (\d+)', _log()):
            out.setdefault(int(e), int(o))
        return out

    def all_carry():
        h = holders()
        rows = st.get('carry', [])
        ok = len(h) == npawns() and rows and all(all(w.get(e) == 1 for e in h) for w in rows)
        return ok, f'holders {h} hands {rows}'

    def dropped():
        h = holders()
        first = min(h) if h else None
        rows = st.get('dropped', [])
        breaks = re.findall(r'HeldBreak object=(\d+) entity=(-?\d+) reason=(\w+)', _log())
        st['first'] = first
        ok = (first is not None and [b for b in breaks if b[2] == 'Dropped'] == [(str(h[first]), str(first), 'Dropped')]
              and rows and all(w.get(first) == 0 and all(w.get(e) == 1 for e in h if e != first) for w in rows))
        return ok, f'breaks {breaks} hands {rows}'

    def broke_on_hit():
        hits = re.findall(r'Projectile (\d+) hit (\d+) at frame (\d+)', _log())
        breaks = re.findall(r'HeldBreak object=(\d+) entity=(-?\d+) reason=(\w+) frame=(\d+) (.*)', _log())
        hit = int(hits[0][1]) if hits else None
        state = [b for b in breaks if b[2] == 'HolderState']
        rows = st.get('after', [])
        others = [e for e in holders() if e not in (st.get('first'), hit)]
        ok = (len(hits) == 1 and len(state) == 1 and int(state[0][1]) == hit and 'Hitstun' in state[0][4]
              and rows and all(w.get(hit) == 0 and all(w.get(e) == 1 for e in others) for w in rows))
        return ok, f'hit {hit} breaks {breaks} others {others} hands {rows}'

    steps = [
        (0.0, lambda: ('setup', _setup())),
        (0.5, lambda: ('spawn', [_cmd(f'gstn.Held.Spawn {i} 120') for i in range(npawns())])),
        # M10 G2: an object's pickup record is live 40 frames (the interact rules' MinAgeFrames, 0.64 s) after it comes to rest
        (1.4, lambda: ('free', capture('free'))),
        (1.45, run.at('an object in reach, hand empty: every world projects Interact.Target.Pickup for every pawn', targets_free)),
        (1.6, lambda: ('pickup', [_cmd(f'gstn.Held.Pickup {i}') for i in range(npawns())])),
        (3.1, lambda: ('carry', capture('carry'))),
        (3.2, run.at('every pawn holds its object; every world projects Carrying for each holder', all_carry)),
        (3.25, run.at('holding: no pawn projects a pickup target in any world', targets_carry)),
        (3.3, lambda: ('drop', _cmd('gstn.Held.Drop 0'))),
        (4.6, lambda: ('dropped', capture('dropped'))),
        (4.7, run.at('pawn 0 put it down (Dropped); its hand empty everywhere, the others still carry', dropped)),
        (4.8, lambda: ('repick', _cmd('gstn.Held.Pickup 0'))),
        (5.8, lambda: ('throw', _cmd('gstn.Held.Throw 0 1'))),
        (8.6, lambda: ('after', capture('after'))),
        (8.7, run.at('the hit holder dropped its object (HolderState, hitstun); its hand empty everywhere; others keep theirs', broke_on_hit)),
        (8.8, run.finish()),
    ]
    run.run(steps)


def _loads():
    """Per world: {entity id: (carrying, size class index, walk speed)} from one hand report per world (M10 G6)"""
    out = []
    for wi in range(len(g.worlds())):
        before = len(_LOAD.findall(_log()))
        _cmd('gstn.Held.Report', wi)
        rows = _LOAD.findall(_log())[before:]
        out.append({int(r[1]): (int(r[2]), int(r[4]), float(r[5])) for r in rows})
    return out


def scenario_held_carry_load(client=1):
    """M10 G6. Pawn 0 lifts a Medium object of 50 kg (the default capacity: full load), pawn 1 tries a Huge one of 100 kg (needs capacity: refused,
    nothing else in reach = a fumble). In every world pawn 0 projects Carrying and the Medium class and walks at the class's full-load speed
    (WalkSpeed x (1 - SpeedLossAtFullLoad), 0.7 with the test values) from the carry load effect the Held link applies; after the drop every
    world is back to the speed before the pickup (the effect is removed with the link)"""
    run = g._Run('held_carry_load', client, judge_reconciles=False, sample=False)
    st = {}

    def capture(name):
        st[name] = _loads()
        return f'{name} {st[name]}'

    def holder():
        m = re.findall(r'HeldPickup entity (\d+) holds object (\d+)', _log())
        return int(m[0][0]) if m else None

    def loaded():
        h = holder()
        refused = re.findall(r'HeldPickup refused for entity (\d+)', _log())
        base, rows = st.get('base', []), st.get('carry', [])
        loads = re.findall(r'HeldLink hold entity=(\d+) object=\d+ serial=\d+ stamp=-?\d+ posted=1 load=(\d+)', _log())
        ok = (h is not None and len(refused) == 1 and int(refused[0]) != h and len(loads) == 1 and int(loads[0][1]) == (1 << 6 | 63)
              and len(rows) == len(base) and all(
                  w.get(h, (0, -1, 0))[0] == 1 and w[h][1] == 1 and abs(w[h][2] - 0.7 * b[h][2]) < 1.0 for w, b in zip(rows, base) if h in b))
        return ok, f'holder {h} refused {refused} loads {loads} base {base} carry {rows}'

    def unloaded():
        h = holder()
        base, rows = st.get('base', []), st.get('dropped', [])
        ok = h is not None and len(rows) == len(base) and all(
            w.get(h, (1, 0, 0))[0] == 0 and w[h][1] == -1 and abs(w[h][2] - b[h][2]) < 0.5 for w, b in zip(rows, base) if h in b)
        return ok, f'holder {h} base {base} dropped {rows}'

    steps = [
        (0.0, lambda: ('setup', _setup())),
        (0.5, lambda: ('spawn', [_cmd('gstn.Held.Spawn 0 120 Medium 50'), _cmd('gstn.Held.Spawn 1 120 Huge 100')])),
        (1.2, lambda: ('base', capture('base'))),
        (1.6, lambda: ('pickup', [_cmd('gstn.Held.Pickup 0'), _cmd('gstn.Held.Pickup 1')])),
        (3.1, lambda: ('carry', capture('carry'))),
        (3.2, run.at('pawn 0 carries the Medium object at full load in every world (size 1, walk x0.7); the Huge one is refused to pawn 1', loaded)),
        (3.3, lambda: ('drop', _cmd('gstn.Held.Drop 0'))),
        (4.6, lambda: ('dropped', capture('dropped'))),
        (4.7, run.at('after the drop every world walks at the speed before the pickup, no size class', unloaded)),
        (4.8, run.finish()),
    ]
    run.run(steps)


def scenario_held_throw_break(client=1):
    """M10 G7. Pawn 0 throws a Break object (Light, 5 kg) at pawn 1: on the hit (or the world, if it misses) the host breaks it (HeldImpact
    behaviour=Break): hidden in every world (state 3, Broken); after its respawn time (3 s, TEST VALUE) it is back at rest at its home (state 0)
    in every world, within a few cm of where it first came to rest"""
    run = g._Run('held_throw_break', client, judge_reconciles=False, sample=False)
    st = {}

    def capture(name):
        st[name] = _reports()
        return f'{name} {st[name]}'

    def broken():
        rows = st.get('broken', [])
        breaks = re.findall(r'HeldImpact object=(\d+) behaviour=Break frame=(\d+) on=(\S+) respawn=(-?\d+)', _log())
        ok = len(breaks) == 1 and int(breaks[0][3]) > int(breaks[0][1]) and rows and all(r and r[2] == '3' for r in rows)
        return ok, f'breaks {breaks} reports {rows}'

    def respawned():
        home, rows = st.get('home', []), st.get('back', [])
        again = re.findall(r'HeldImpact object=(\d+) respawned frame=(\d+)', _log())
        def near(a, b):
            return a and b and sum((float(a[i]) - float(b[i])) ** 2 for i in (5, 6, 7)) ** 0.5 < 5.0
        ok = len(again) == 1 and rows and all(r and r[2] == '0' for r in rows) and all(near(r, h) for r, h in zip(rows, home))
        return ok, f'respawned {again} home {home} back {rows}'

    steps = [
        (0.0, lambda: ('setup', _setup())),
        (0.5, lambda: ('spawn', _cmd('gstn.Held.Spawn 0 120 Light 5 Break'))),
        (1.2, lambda: ('home', capture('home'))),
        (1.4, lambda: ('pickup', _cmd('gstn.Held.Pickup 0'))),
        (2.4, lambda: ('throw', _cmd('gstn.Held.Throw 0 1'))),
        (4.4, lambda: ('broken', capture('broken'))),
        (4.5, run.at('the object broke once (hit or world) and is hidden, Broken, in every world', broken)),
        (7.6, lambda: ('back', capture('back'))),
        (7.7, run.at('after its respawn time it is at rest at its home in every world', respawned)),
        (7.8, run.finish()),
    ]
    run.run(steps)



def scenario_held_throw_explode(client=1):
    """M10 G7 slice 8. Pawn 0 throws an Explode object (Light, 5 kg) at pawn 1: on the hit (or the world, if it misses) the host logs one
    HeldImpact behaviour=Explode with its blast fired (a one-step shot of ExplodeRadiusCm), the blast hits at least one fighter with the
    thrown source and the object is hidden, Broken, in every world (it respawns as a Break object does)"""
    run = g._Run('held_throw_explode', client, judge_reconciles=False, sample=False)
    st = {}

    def capture(name):
        st[name] = _reports()
        return f'{name} {st[name]}'

    def exploded():
        rows = st.get('broken', [])
        blasts = re.findall(r'HeldImpact object=(\d+) behaviour=Explode frame=(\d+) on=(\S+) at=(\S+) radius=(\d+) blast=(\d)', _log())
        hits = re.findall(r'Projectile \d+ hit (\d+) at frame \d+ \(hurtbox -?\d+\) source=Combat.Source.Thrown', _log())
        ok = len(blasts) == 1 and blasts[0][5] == '1' and len(hits) >= 1 and rows and all(r and r[2] == '3' for r in rows)
        return ok, f'blasts {blasts} thrown hits {hits} reports {rows}'

    steps = [
        (0.0, lambda: ('setup', _setup())),
        (0.5, lambda: ('spawn', _cmd('gstn.Held.Spawn 0 120 Light 5 Explode'))),
        (1.4, lambda: ('pickup', _cmd('gstn.Held.Pickup 0'))),
        (2.4, lambda: ('throw', _cmd('gstn.Held.Throw 0 1'))),
        (4.4, lambda: ('broken', capture('broken'))),
        (4.5, run.at('one explosion with its blast fired, at least one thrown-source hit, the object Broken in every world', exploded)),
        (4.6, run.finish()),
    ]
    run.run(steps)


_GHOST = re.compile(r'HeldGhostReport world=(\S+) predicted=(\d+) handed=(\d+) snapped=(\d+) expired=(\d+) lastErrorCm=([\d.]+) maxHandedErrorCm=([\d.]+)')


def scenario_held_throw_ghost(client=1):
    """M10 G8 slice 8. Every pawn picks up a test object; the client's pawn throws its own through gstn.Held.GhostThrow (the stand-in for a
    predicted throw: the ghost on the client at its next frame, the same throw on the host at that frame). On that client the object is drawn
    at the ghost at once, then handed to the host's projectile: one predicted, one handed, none snapped or expired, handover error <= 25 cm
    (plan §16). The host logs the throw fired"""
    run = g._Run('held_throw_ghost', client, judge_reconciles=False, sample=False)
    st = {}

    def report():
        _cmd('gstn.Held.GhostReport', client)
        rows = _GHOST.findall(_log())
        st['report'] = rows[-1] if rows else None
        return f"report {st['report']}"

    steps = [
        (0.0, lambda: ('setup', _setup())),
        (0.5, lambda: ('spawn', [_cmd(f'gstn.Held.Spawn {i} 120') for i in range(3)])),
        (1.4, lambda: ('pickup', [_cmd(f'gstn.Held.Pickup {i}') for i in range(3)])),
        (2.6, lambda: ('ghost throw', _cmd('gstn.Held.GhostThrow', client))),
        (4.6, lambda: ('report', report())),
        (4.7, run.at('the client ghost-threw what it held and the host fired the same throw', lambda: (
            len(f := re.findall(r'HeldGhostThrow player=\S+ start=(-?\d+) ghost=(\d) fired=(\d)', _log())) == 1 and f[0][1:] == ('1', '1'), f'{f}'))),
        (4.7, run.at('client object ghost: 1 predicted, 1 handed, 0 snapped, 0 expired, handover error <= 25 cm', lambda: (
            st['report'] is not None and st['report'][1:5] == ('1', '1', '0', '0') and float(st['report'][6]) <= 25.0, f"{st['report']}"))),
        (4.8, run.finish()),
    ]
    run.run(steps)


def scenario_held_throw_enemy(pairing='client_grabs_client'):
    """M10 G9 slice 9. A grabs B with the real grab (link rig), then the held throw fires on the host (gstn.Held.Throw from every pawn: only the
    one lifting an enemy throws). The host logs HeldEnemyThrow with both breaks posted and a shot with the thrown-enemy source; the grab is gone
    on every world, B left the parked mode and flew more than 1 m from where it was held, and B took no damage from its own shot"""
    import link_scenarios as ls
    rig = ls._GrabRig('held_throw_enemy', pairing)
    run = rig.run
    st = {}

    def before():
        st['log'] = g.mark_log()
        st['pos'] = tuple(g.snap(g.worlds()[0])[rig.bkey]['location'])
        st['dmg'] = g.damage_of(0, rig.bkey)
        return f"B at {st['pos']} dmg {st['dmg']}"

    def throw():
        n = len(g.comps(g.worlds()[0]))
        return [_cmd(f'gstn.Held.Throw {i} {(i + 1) % n}') for i in range(n)]

    def thrown():
        log = g._read_log_since(st['log'])
        rows = re.findall(r'HeldEnemyThrow holder=(\d+) enemy=(\d+) serial=(\d+) speed=(\d+) posted=(\d)(\d)', log)
        fired = re.findall(r'source=Combat.Source.Thrown.Enemy', log)
        return len(rows) == 1 and rows[0][4:] == ('1', '1'), f'throws {rows} thrown-enemy source lines {len(fired)}'

    def flew():
        pos, start = tuple(g.snap(g.worlds()[0])[rig.bkey]['location']), st.get('pos')
        dist = sum((a - b) ** 2 for a, b in zip(pos, start)) ** 0.5 if pos and start else -1
        return dist > 100.0, f'B moved {dist:.0f} cm (from {start} to {pos})'

    steps = [(0.2, rig.setup())]
    grab, t = rig.grab_steps()
    steps += grab
    steps += [(t + 0.2, rig.formed()), (t + 0.25, lambda: ('before', before())), (t + 0.3, lambda: ('throw', throw())),
              (t + 1.6, run.at('the host threw the lifted enemy: one HeldEnemyThrow, the breaks of both sides posted', thrown)),
              (t + 1.6, rig.gone('the throw ended the grab on every world')),
              (t + 1.6, run.at('B left the parked mode everywhere', lambda: (all(ls.mover_mode(wi, rig.bkey) != ls.LINKED_MODE for wi in range(len(g.worlds()))),
                                                                           {wi: ls.mover_mode(wi, rig.bkey) for wi in range(len(g.worlds()))}))),
              (t + 1.6, run.at('B flew more than 1 m from where it was held', flew)),
              (t + 1.6, run.at('B took no damage from its own shot', lambda: (abs(g.damage_of(0, rig.bkey) - st['dmg']) < 0.5, f"{st['dmg']} -> {g.damage_of(0, rig.bkey)}")))]
    steps += rig.end(t + 1.8)
    run.run(steps)


_WINDUP = re.compile(r'HeldWindup phase=(\w+) thrower=(\S+) start=(-?\d+) clock=(-?\d+) frames=(\d+) montage=(\S+)')
_ROWS = re.compile(r'HeldObjectReport world=(\S+) name=(\S+) state=(\d) holderEntity=(-?\d+)')


def scenario_held_throw_windup(client=1):
    """Slice 10, the throw's wind-up. A: pawn 0 picks up an object with its own wind-up of 60 frames and throws it at pawn 2: 15 frames in,
    the object is still Held by pawn 0 in every world; the host logs the start (with the placeholder montage) and the release exactly 60
    combat frames later, then the object flies. B: pawn 0 picks up an object again (a new one with 120 frames, or the first one: the interact
    focus picks) and starts throwing it at pawn 2; a test projectile from pawn 2 hits pawn 0 during the wind-up: the wind-up stops (no
    release), pawn 0 drops its object (HolderState). Pawn 2 is the partner because on DefaultLevel_Harness it stands between pawns 0 and 1"""
    run = g._Run('held_throw_windup', client, judge_reconciles=False, sample=False)
    st = {}

    def windups():
        return _WINDUP.findall(_log())

    def holder0():
        m = re.findall(r'HeldPickup entity (\d+) holds object (\d+)', _log())
        return min(int(e) for e, _ in m) if m else None

    def rows_of(entity, worlds=None):
        # Each report stalls the game thread a few hundred ms: the host alone where the clients are not judged
        out = []
        for wi in (worlds if worlds is not None else range(len(g.worlds()))):
            before = len(_ROWS.findall(_log()))
            _cmd('gstn.Held.Report', wi)
            out.append([r for r in _ROWS.findall(_log())[before:] if int(r[3]) == entity])
        return out

    def capture(name, worlds=None):
        st[name] = rows_of(holder0(), worlds)
        return f'{name} {st[name]}'

    def held_in_windup():
        rows = st.get('mid', [])
        ok = bool(rows) and all(len(w) == 1 and w[0][2] == '1' for w in rows)
        return ok, f'holder {holder0()} rows {rows} windups {windups()}'

    def released_on_time():
        w = windups()
        start = [r for r in w if r[0] == 'start']
        rel = [r for r in w if r[0] == 'release']
        st['thrower'] = start[0][1] if start else None
        ok = (len(start) == 1 and len(rel) == 1 and start[0][4] == '60' and start[0][5] != 'None'
              and int(rel[0][3]) - int(rel[0][2]) == 60 and not any(r[2] == '1' for r in (st.get('after') or [[]])[0]))
        return ok, f'windups {w} rows after {st.get("after")}'

    def stopped_by_hit():
        w = [r for r in windups() if r[1] == st.get('thrower')]
        starts = [r for r in w if r[0] == 'start']
        stops = [r for r in w if r[0] == 'stop']
        rels = [r for r in w if r[0] == 'release']
        e0 = holder0()
        breaks = re.findall(r'HeldBreak object=(\d+) entity=(-?\d+) reason=(\w+)', _log())
        hits = re.findall(r'Projectile (\d+) hit (\d+) at frame (\d+)', _log())
        flying = [r for wr in st.get('late', []) for r in wr if r[2] == '2']
        ok = (len(starts) == 2 and starts[1][4] in ('60', '120') and len(stops) == 1 and len(rels) == 1
              and any(int(b[1]) == e0 and b[2] == 'HolderState' for b in breaks) and not flying)
        return ok, f'pawn0 {e0} windups {w} breaks {breaks} hits {hits} rows {st.get("late")}'

    steps = [
        (0.0, lambda: ('setup', _setup())),
        (0.5, lambda: ('spawn', _cmd('gstn.Held.Spawn 0 120 Windup=60'))),
        (1.6, lambda: ('pickup', _cmd('gstn.Held.Pickup 0'))),
        (2.8, lambda: ('throw', _cmd('gstn.Held.Throw 0 2'))),
        (3.05, lambda: ('mid', capture('mid'))),
        (3.1, run.at('15 frames into a 60-frame wind-up the object is still in the hand of pawn 0 in every world', held_in_windup)),
        (5.0, lambda: ('after', capture('after', [0]))),
        (5.1, run.at('the host started the wind-up with its montage and released the object exactly 60 frames later; then it left the hand on the host (clients follow by replication)', released_on_time)),
        (5.4, lambda: ('spawn2', _cmd('gstn.Held.Spawn 0 120 Windup=120'))),
        (6.4, lambda: ('pickup2', _cmd('gstn.Held.Pickup 0'))),
        (7.6, lambda: ('windup2', _cmd('gstn.Held.Throw 0 2'))),
        (7.8, lambda: ('hit pawn 0', _cmd('gstn.Projectile.Ability 2 0'))),
        (10.4, lambda: ('late', capture('late', [0]))),
        (10.5, run.at('hit during the wind-up: it stopped (no release), pawn 0 dropped its object (HolderState), nothing of pawn 0 flew', stopped_by_hit)),
        (10.6, run.finish()),
    ]
    run.run(steps)


SUITE_HELD_BYTES = ['held_bytes_perf']


def scenario_held_bytes_perf(client=1):
    """M10 G13 (recorded, not judged): host wire bytes per client and frame time over three 10 s windows. A: idle (no objects).
    B: 16 objects at rest (plan: an idle object costs 0 B/s). C: 32 projectiles kept alive (bursts of 32 living 124 frames every 2 s,
    the plan's 32-active perf point). Frame time is the editor's whole frame (host and both clients in one process, -nullrhi), so only
    the difference between windows means something"""
    import time
    import projectile_scenarios as ps
    run = g._Run('held_bytes_perf', client, judge_reconciles=False, sample=False)
    st = {'perf': {}, 'active': []}

    def frames():
        try:
            return unreal.SystemLibrary.get_frame_count()
        except Exception:
            return -1

    def snap(label):
        _cmd(f'gstn.Projectile.NetReport {label}')
        st['perf'][label] = (time.time(), frames())
        return label

    def burst():
        _cmd('gstn.Projectile.Burst 32 124')
        m = re.findall(r'ProjectileBurst fired=(\d+) active=(\d+)', _log())
        if m:
            st['active'].append(int(m[-1][1]))
        return 'burst 32'

    def judge():
        rows = {r[0]: r for r in ps._NET_ROW.findall(_log())}
        out = {}
        for name, a, b in (('idle', 'a0', 'a1'), ('16 objects at rest', 'b0', 'b1'), ('32 projectiles alive', 'c0', 'c1')):
            if a not in rows or b not in rows:
                return False, f'missing window {name}'
            dt = float(rows[b][1]) - float(rows[a][1])
            ca = [int(x.split('/')[0]) for x in rows[a][4].split(',') if x]
            cb = [int(x.split('/')[0]) for x in rows[b][4].split(',') if x]
            per = [round((y - x) / dt / 1000.0, 2) for x, y in zip(ca, cb)]
            (ta, fa), (tb, fb) = st['perf'][a], st['perf'][b]
            ms = round((tb - ta) * 1000.0 / (fb - fa), 2) if fb > fa >= 0 else -1
            out[name] = (per, ms)
            unreal.log(f'HeldBytes {name}: {per} KB/s per client, {ms} ms per frame')
        run.note(f'{out}; alive after each burst {st["active"]}')
        return True, f'{out} alive {st["active"]}'

    steps = [(0.0, lambda: ('setup', _setup())), (1.0, lambda: ('snap', snap('a0'))), (11.0, lambda: ('snap', snap('a1')))]
    for k in range(16):
        steps.append((11.1 + k * 0.02, lambda k=k: ('spawn', _cmd(f'gstn.Held.Spawn {k % 3} {100 + 25 * (k // 3)}'))))
    steps += [(13.0, lambda: ('snap', snap('b0'))), (23.0, lambda: ('snap', snap('b1'))), (23.05, lambda: ('snap', snap('c0')))]
    for k in range(5):
        steps.append((23.1 + 2 * k, lambda: ('burst', burst())))
    steps += [(33.05, lambda: ('snap', snap('c1'))), (33.2, run.at('windows recorded: bytes per client and ms per frame (in the log)', judge)), (33.3, run.finish())]
    run.run(steps)


def run_batch(names=None, lag=60, jitter=15, loss=0, report=None):
    """Each scenario in a fresh PIE (as the editor's play settings say); poll ds.defence_batch_report()"""
    return ds.defence_batch(names or SUITE_HELD, lag=lag, jitter=jitter, loss=loss, report=report, module=__import__(__name__))


def _grants():
    """Per world: {entity id: (set index, serial, Grant.* projected 0/1, AirJumpCount, FallGravityScale)} from HeldGrantReport"""
    out = []
    for wi in range(len(g.worlds())):
        before = len(_GRANT.findall(_log()))
        _cmd('gstn.Held.Report', wi)
        rows = _GRANT.findall(_log())[before:]
        out.append({int(r[1]): (int(r[2]), int(r[3]), int(r[4]), float(r[5]), float(r[6])) for r in rows})
    return out


def scenario_held_grant_jetbox(client=1):
    """Grant sets G2: an object whose definition names GS_Test_JetBox (Grant=Grant.Test.JetBox, Tools/GAS/setup_grant_test_content.py) gives
    its holder the set while held and nothing after. Pawn 0 picks it up: on every world the holder's Held slot names the set, Grant.* is
    projected, AirJumpCount is its base + 3 and FallGravityScale half its base; pawn 0 throws it: on every world the slot is empty, no Grant.*
    tag, both attributes back to the base. Every other pawn is untouched throughout. Reconciles are not judged (server-only pickup and throw)"""
    run = g._Run('held_grant_jetbox', client, judge_reconciles=False, sample=False)
    st = {}

    def capture(name):
        st[name] = _grants()
        return f'{name} {st[name]}'

    def holder():
        m = re.findall(r'HeldPickup entity (\d+) holds object (\d+)', _log())
        return int(m[0][0]) if m else None

    def registered():
        text = _log()
        bad = 'no registered grant set has the tag' in text or 'is not listed in the GSTN Grant Sets' in text
        return not bad and bool(holder()), f'holder {holder()} warning {bad}'

    def granted():
        base, held, h = st.get('base', []), st.get('held', []), holder()
        if not base or not held or h is None:
            return False, f'holder {h} base {base} held {held}'
        ok = True
        for b, w in zip(base, held):
            for entity, row in w.items():
                b0 = b.get(entity)
                if b0 is None:
                    ok = False
                elif entity == h:
                    ok &= row[0] > 0 and row[2] == 1 and abs(row[3] - (b0[3] + 3.0)) < 0.01 and abs(row[4] - b0[4] * 0.5) < 0.001
                else:
                    ok &= row[0] == 0 and row[2] == 0 and abs(row[3] - b0[3]) < 0.01 and abs(row[4] - b0[4]) < 0.001
        return ok, f'holder {h} base {base} held {held}'

    def ended():
        base, after = st.get('base', []), st.get('after', [])
        ok = bool(base) and bool(after) and all(
            all(row[0] == 0 and row[2] == 0 and entity in b and abs(row[3] - b[entity][3]) < 0.01 and abs(row[4] - b[entity][4]) < 0.001
                for entity, row in w.items()) for b, w in zip(base, after))
        return ok, f'base {base} after {after}'

    def kit():
        # The grant entry (FGSTN_GrantAttach) is made when a loadout compiles; the pawns' default loadout did not attach one in PIE (wr3uau
        # diagnosis 2026-11-30: slot written, entry missing, nothing applied), so compile the test kit on every pawn first, as the kit suites do
        return 'kit', [g._apply_loadout(g.key_of_player(i), g.HIT_KIT) for i in g.all_players()]

    steps = [
        (0.0, lambda: ('setup', _setup())),
        (0.1, kit),
        (1.5, lambda: ('base', capture('base'))),
        (1.6, lambda: ('spawn', _cmd('gstn.Held.Spawn 0 120 Grant=Grant.Test.JetBox'))),
        (2.0, lambda: ('pickup', _cmd('gstn.Held.Pickup 0'))),
        (3.0, lambda: ('held', capture('held'))),
        (3.1, run.at('the set is registered and pawn 0 holds the object', registered)),
        (3.1, run.at('every world: the holder has the set (slot, Grant tag, air jumps +3, fall gravity x0.5), the others nothing', granted)),
        (3.5, lambda: ('throw', _cmd('gstn.Held.Throw 0 1'))),
        (6.0, lambda: ('after', capture('after'))),
        (6.1, run.at('every world: the throw ended what the object gave (no slot, no tag, attributes at base)', ended)),
        (6.2, run.finish()),
    ]
    run.run(steps)
