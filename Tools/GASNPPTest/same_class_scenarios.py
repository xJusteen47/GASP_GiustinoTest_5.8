# Move-as-asset plan, phase 0: two "data only" moves on ONE ability class, chained over the network. Content: Tools/GAS/setup_same_class_chain_test.py
# (KIT_Test_SameClass: Strong -> UGSTN_GA_TestAttack + TL_Test_SccJab1, Special -> UGSTN_GA_TestAttack + TL_Test_SccJab2). Run in the one-PIE suite driver
# (listen host + 2 clients on DefaultLevel), in a PIE of its own (it applies a loadout, which stays until PIE ends):
#   R31_IMPORT=same_class_scenarios R31_ONLY=same_class_chain, then Tools/GASNPPTest/m3_suite_driver.py
# Every check reads the simulation ticks of the authority's copy and the owner's copy of the client's pawn, keyed by frame as each copy finally simulated
# them (the test component's per-tick history: running entry, its class, its evaluated frame, the synced montage on the slot, hitstop).
import unreal
import gasnpp_test as g

KIT = 'KIT_Test_SameClass'
CLASS = 'GSTN_GA_TestAttack'
_SHOVES = '/Game/Characters/UEFN_Mannequin/Animations/Interactions/Shoves'
# The montages the setup script put on the two timelines, by the name of the object they load as (the shove assets resolve to AM_M_... objects)
JAB1 = unreal.load_asset(f'{_SHOVES}/M_relaxed_ragdoll_shove_stand_F_A__Montage').get_name()
JAB2 = unreal.load_asset(f'{_SHOVES}/M_relaxed_ragdoll_shove_stand_F_V__Montage').get_name()
HITSTOP_FRAMES = 30
SIDES = (('srv', 'authority'), ('cli', 'owner'))


def _frames(run, side, t0, t1):
    fb = run.final_by_frame(side, t0, t1)
    return [(f, fb[f]) for f in sorted(fb)]


def _entries(frames, montage):
    return sorted({e['tl'] for _, e in frames if e['tl'] >= 0 and e['mont'] == montage})


def _seen(frames):
    """Distinct (entry, class, montage) of the frames, for a failure's detail"""
    return sorted({(e['tl'], e['tlc'], e['mont']) for _, e in frames})[:8]


def _chain(frames):
    """(entry of Jab1, entry of Jab2, first frame of Jab2) read off the frames, or None when either move is missing or ambiguous"""
    e1, e2 = _entries(frames, JAB1), _entries(frames, JAB2)
    if len(e1) != 1 or len(e2) != 1:
        return None
    first2 = next((f for f, e in frames if e['tl'] == e2[0]), None)
    return e1[0], e2[0], first2


def scenario_same_class_chain(client=1):
    """Jab1 and Jab2 are two registry entries of UGSTN_GA_TestAttack (two kit bindings, each with its own TimelineOverride). Judged on the authority and
    the owner, frame by frame:
      A  Jab1 (Strong), the debug hitstop (30 frames) opened ~14 frames in, Jab2 (Special) pressed inside the hitstop, a reconcile forced right after:
         the running entry goes Jab1 -> Jab2 (two entries, one class); Jab2 starts on a hitstop frame and its clock stands until the hitstop is over;
         from Jab2's first frame the slot plays Jab2's montage and Jab1's never comes back
      B  Jab1 played to its end (its montage is released and plays on), then Jab2 from Actionable: the released Jab1 montage gives way to Jab2's
    Also: the owner and the authority agree on every common frame (entry, class, timeline frame, montage, hitstop), the forced reconcile happened,
    no unexplained reconcile after the loadout change, CMP OK at the end."""
    run = g._Run('same_class_chain', client, judge_reconciles=False)
    key = run.key
    strong, special, stop = g.button_mask('Strong'), g.button_mask('Special'), 1 << 20
    st = {}

    def apply():
        st['apply'] = g._apply_loadout(key, KIT)
        return 'loadout', st['apply']

    def kit_everywhere():
        kits = [str((g._loadout_view(i, key)[0] or {}).get('kit')) for i in (0, client)]
        return st.get('apply') == 'OK' and all(KIT in k for k in kits), f'apply {st.get("apply")}, kits (authority, owner) {kits}'

    def arm():
        g._set_hitstop_debug(client, HITSTOP_FRAMES, None)
        st['mark'] = g.mark_log()
        return 'hitstop debug frames', HITSTOP_FRAMES

    def forced():
        st['rb_before'] = g._total_rollbacks()
        return 'force reconcile', g.force_reconcile(client, 20)

    def forced_happened():
        gained = g._total_rollbacks() - st.get('rb_before', 0)
        return gained > 0, f'+{gained} rollbacks after the forced reconcile (np.ForceReconcile is one global cvar)'

    def chain_a(side, label):
        def f():
            frames = _frames(run, side, A0 - 0.1, A1)
            c = _chain(frames)
            if c is None:
                return False, f'{label}: Jab1 entries {_entries(frames, JAB1)}, Jab2 entries {_entries(frames, JAB2)} (want one each), seen {_seen(frames)}'
            e1, e2, first2 = c
            classes = sorted({e['tlc'] for _, e in frames if e['tl'] in (e1, e2)})
            last1 = max(f for f, e in frames if e['tl'] == e1)
            ok = e1 != e2 and classes == [CLASS] and last1 < first2
            return ok, f'{label}: entries {e1} -> {e2}, classes {classes} (want one: {CLASS}), Jab1 last frame {last1}, Jab2 first frame {first2}'
        return f

    def hitstop_a(side, label):
        def f():
            frames = _frames(run, side, A0 - 0.1, A1)
            c = _chain(frames)
            if c is None:
                return False, f'{label}: no chain, seen {_seen(frames)}'
            _, e2, first2 = c
            by = dict(frames)
            start = by[first2]
            held = [by[x]['tlf'] for x in sorted(by) if x >= first2 and by[x]['hs'] and by[x]['tl'] == e2]
            after = [by[x]['tlf'] for x in sorted(by) if x > first2 and not by[x]['hs'] and by[x]['tl'] == e2]
            ok = start['hs'] and len(held) >= 3 and len(set(held)) == 1 and bool(after) and after[0] > held[0]
            return ok, f'{label}: Jab2 starts on a hitstop frame {start["hs"]}, its frame through {len(held)} hitstop frames {sorted(set(held))}, then {after[:3]}'
        return f

    def slot(side, label, t0, t1, need_release):
        def f():
            frames = _frames(run, side, t0, t1)
            c = _chain(frames)
            if c is None:
                return False, f'{label}: no chain (Jab1 {_entries(frames, JAB1)}, Jab2 {_entries(frames, JAB2)}), seen {_seen(frames)}'
            _, e2, first2 = c
            jab2 = [(x, e['mont']) for x, e in frames if e['tl'] == e2]
            wrong = [x for x, m in jab2 if m != JAB2]
            back = [x for x, e in frames if x >= first2 and e['mont'] == JAB1]
            ok = bool(jab2) and not wrong and not back
            detail = f'{label}: {len(jab2)} Jab2 frames, {len(wrong)} without its montage {wrong[:4]}, Jab1 montage after the change on {back[:4]}'
            if need_release:
                # The positive half first: Jab1 ended by itself and its montage was still playing when Jab2 came
                before = [e for x, e in frames if x < first2]
                released = bool(before) and before[-1]['tl'] == -1 and before[-1]['mont'] == JAB1
                ok = ok and released
                detail += f', the frame before Jab2: entry {before[-1]["tl"] if before else None} montage {before[-1]["mont"] if before else None} (want -1 and Jab1: released)'
            return ok, detail
        return f

    def resimulated_across():
        """The owner re-simulated ticks around Jab2's first frame (the forced reconcile rolled back across the change, not somewhere else)"""
        c = _chain(_frames(run, 'cli', A0 - 0.1, A1))
        if c is None:
            return False, 'no chain'
        first2 = c[2]
        rs = sorted({s['fr'] for s in run._win('cli', A0 - 0.1, A1, sim=True) if s.get('rs') and s.get('fr') is not None})
        near = [x for x in rs if first2 - 10 <= x <= first2 + 30]
        return bool(near), f'owner re-simulated frames {rs[:3]}..{rs[-3:] if rs else []} ({len(rs)}), {len(near)} of them within [-10, +30] of Jab2 first frame {first2}'
    def agree(t0, t1, label):
        def f():
            a, o = run.final_by_frame('srv', t0, t1), run.final_by_frame('cli', t0, t1)
            common = sorted(set(a) & set(o))
            fields = ('tl', 'tlc', 'tlf', 'mont', 'hs')
            diff = [(x, {k: (a[x][k], o[x][k]) for k in fields if a[x][k] != o[x][k]}) for x in common if any(a[x][k] != o[x][k] for k in fields)]
            return len(common) >= 30 and not diff, f'{label}: {len(common)} common frames, {len(diff)} different {diff[:3]}'
        return f

    def reconciles():
        r = g.report_reconciles(st['mark']) if st.get('mark') is not None else None
        if r is None:
            return False, 'the log was not readable'
        return r['unexplained_ours'] == 0, f"{r['unexplained_ours']} unexplained {r['unexplained_by_model']} {r['unexplained_lines']}, forced={r['forced']}"

    def cmp_ok():
        last = g.report().splitlines()[-1]
        parts = last.replace('CMP RESULT:', '').replace('OK', '').strip().split('/')
        return len(parts) == 2 and parts[0] == parts[1], last

    A0, B0 = 2.0, 4.6
    A1, B1 = B0 - 0.2, B0 + 2.0
    steps = [
        (0.3, apply),
        (1.5, run.at('the client carries KIT_Test_SameClass on the authority and the owner', kit_everywhere)),
        (1.6, arm),
        # A: chain inside a hitstop, reconcile across the change
        (A0, lambda: ('A: Jab1 (Strong)', g.combat_tap(client, strong))),
        (A0 + 14 / 60.0, lambda: ('A: hitstop', g.combat_tap(client, stop))),
        (A0 + 22 / 60.0, lambda: ('A: Jab2 (Special) inside the hitstop', g.combat_tap(client, special))),
        (A0 + 26 / 60.0, forced),
        (A0 + 40 / 60.0, run.at('A: the forced reconcile happened', forced_happened)),
        # B: Jab1 to its end (40 frames), its montage released, then Jab2 from Actionable
        (B0, lambda: ('B: Jab1 (Strong)', g.combat_tap(client, strong))),
        (B0 + 48 / 60.0, lambda: ('B: Jab2 (Special) after Jab1 ended', g.combat_tap(client, special))),
    ]
    for side, label in SIDES:
        steps += [
            (A1, run.at(f'A {label}: Jab1 -> Jab2, two entries of one class', chain_a(side, label))),
            (A1, run.at(f'A {label}: Jab2 starts inside the hitstop and its clock stands there', hitstop_a(side, label))),
            (A1, run.at(f'A {label}: the slot plays Jab2 from its first frame, Jab1 never again', slot(side, label, A0 - 0.1, A1, False))),
            (B1, run.at(f'B {label}: the released Jab1 montage gives way to Jab2', slot(side, label, B0 - 0.1, B1, True))),
        ]
    steps += [
        (A1 + 0.04, run.at('A: the owner re-simulated across the change (the forced reconcile)', resimulated_across)),
        (A1 + 0.05, run.at('A: owner and authority agree frame by frame after the forced reconcile', agree(A0 - 0.1, A1, 'A'))),
        (B1 + 0.05, run.at('B: owner and authority agree frame by frame', agree(B0 - 0.1, B1, 'B'))),
        (B1 + 0.1, run.at('no unexplained reconciles after the loadout change', reconciles)),
        (B1 + 0.6, run.at('CMP: every copy agrees with the authority at the end', cmp_ok)),
        (B1 + 0.7, lambda: ('restore', g._set_hitstop_debug(client, 8, None))),
        (B1 + 0.8, run.finish()),
    ]
    run.run(sorted(steps, key=lambda s: s[0]))


MD_KIT = 'KIT_Test_MoveDef'
MD_OWNED = 'Test.State.HitMove'


def _shape(frames):
    """What must not change when the same two moves are bound as move assets instead of classes: the classes, the montages, whether Jab2
    started inside the hitstop, and Jab2's own run (its frames outside the hitstop and the last timeline frame it reached). None without a chain"""
    c = _chain(frames)
    if c is None:
        return None
    e1, e2, first2 = c
    by = dict(frames)
    classes = tuple(sorted({e['tlc'] for _, e in frames if e['tl'] in (e1, e2)}))
    jab2 = [by[x] for x in sorted(by) if x >= first2 and by[x]['tl'] == e2]
    return (classes, by[first2]['hs'], sum(1 for e in jab2 if not e['hs']), max(e['tlf'] for e in jab2))


def _stamina_drop(run, side, t0, t1):
    """The side's stamina before t0 minus its lowest value in [t0, t1] (editor ticks; regen only shrinks a drop)"""
    before = [s[side]['stamina'] for s in run.samples if s['t'] < t0 and s.get(side) and s[side]['stamina'] is not None]
    low = [s[side]['stamina'] for s in run.samples if t0 <= s['t'] <= t1 and s.get(side) and s[side]['stamina'] is not None]
    return (before[-1] - min(low)) if before and low else 0.0


def scenario_move_definition_kit(client=1):
    """Move-as-asset phase 1, the pass criterion: a kit with move assets plays like the old kit with classes. KIT_Test_SameClass binds Strong and Special
    to UGSTN_GA_TestAttack with a timeline override each; KIT_Test_MoveDef binds them to MD_Test_SccJab1 / MD_Test_SccJab2 (Tools/GAS/
    setup_move_definition_test.py), the same class and timelines, plus per-move data: Jab1 costs 25 stamina and owns Test.State.HitMove while it runs,
    Jab2 has a 4 s cooldown. The same sequence runs with each kit (Jab1, the debug hitstop, Jab2 inside it, a reconcile forced across the change):
      - same shape on the authority and the owner (classes, montages, Jab2 starting in the hitstop, Jab2's run)
      - only the move kit's Jab1 pays its cost and owns its tag; the old kit's pays nothing
      - C, with the move kit: Jab2 again inside its cooldown does not play; Jab1 (same class, no cooldown of its own) still does
    Also: owner and authority agree frame by frame, the forced reconciles happened, no unexplained reconcile after the second loadout change, CMP OK."""
    run = g._Run('move_definition_kit', client, judge_reconciles=False)
    key = run.key
    strong, special, stop = g.button_mask('Strong'), g.button_mask('Special'), 1 << 20
    st = {}
    A0, M0, C0 = 2.0, 5.6, 7.8
    A1, M1, C1 = A0 + 1.8, M0 + 1.8, C0 + 1.7

    def apply(kit, label):
        def f():
            st[label] = g._apply_loadout(key, kit)
            return f'loadout {kit}', st[label]
        return f

    def kit_everywhere(kit, label):
        def f():
            kits = [str((g._loadout_view(i, key)[0] or {}).get('kit')) for i in (0, client)]
            return st.get(label) == 'OK' and all(kit in k for k in kits), f'apply {st.get(label)}, kits (authority, owner) {kits}'
        return f

    def arm():
        g._set_hitstop_debug(client, HITSTOP_FRAMES, None)
        return 'hitstop debug frames', HITSTOP_FRAMES

    def mark(label):
        def f():
            st[label] = g.mark_log()
            return label, 'log marked'
        return f

    def forced(label):
        def f():
            st[label] = g._total_rollbacks()
            return 'force reconcile', g.force_reconcile(client, 20)
        return f

    def forced_happened(label):
        def f():
            gained = g._total_rollbacks() - st.get(label, 0)
            return gained > 0, f'+{gained} rollbacks after the forced reconcile'
        return f

    def chain_steps(t0, label):
        return [
            (t0, lambda: (f'{label}: Jab1 (Strong)', g.combat_tap(client, strong))),
            (t0 + 14 / 60.0, lambda: (f'{label}: hitstop', g.combat_tap(client, stop))),
            (t0 + 22 / 60.0, lambda: (f'{label}: Jab2 (Special) inside the hitstop', g.combat_tap(client, special))),
            (t0 + 26 / 60.0, forced(f'rb_{label}')),
            (t0 + 40 / 60.0, run.at(f'{label}: the forced reconcile happened', forced_happened(f'rb_{label}'))),
        ]

    def same_shape(side, label):
        def f():
            a = _shape(_frames(run, side, A0 - 0.1, A1))
            m = _shape(_frames(run, side, M0 - 0.1, M1))
            ok = a is not None and a == m and a[0] == (CLASS,) and a[1]
            return ok, f'{label}: old kit {a}, move kit {m} (classes, Jab2 starts in the hitstop, Jab2 frames out of the hitstop, Jab2 last frame)'
        return f

    def owned(side, label):
        def f():
            out = []
            for name, t0, t1 in (('old', A0 - 0.1, A1), ('move', M0 - 0.1, M1)):
                frames = _frames(run, side, t0, t1)
                c = _chain(frames)
                jab1 = [e for _, e in frames if c and e['tl'] == c[0]]
                out.append((name, len(jab1), sum(1 for e in jab1 if MD_OWNED in e['tags'])))
            (_, n_old, own_old), (_, n_md, own_md) = out
            ok = n_old > 0 and own_old == 0 and n_md > 0 and own_md >= n_md - 2
            return ok, f'{label}: Jab1 frames with {MD_OWNED} (frames, owning): old kit {n_old}/{own_old}, move kit {n_md}/{own_md} (want 0 and all but the edges)'
        return f

    def cost(side, label):
        def f():
            old, md = _stamina_drop(run, side, A0, A1), _stamina_drop(run, side, M0, M1)
            return old < 5.0 and md > 20.0, f'{label}: stamina drop old kit {old:.1f}, move kit {md:.1f} (want ~0 and ~25: only the move pays its cost)'
        return f

    def cooldown(side, label):
        def f():
            frames = _frames(run, side, C0 - 0.1, C1)
            # A running entry with Jab2's montage (the released tail of phase M's Jab2 may still be on the slot when C opens, with no entry)
            jab2 = [x for x, e in frames if e['mont'] == JAB2 and e['tl'] >= 0]
            jab1 = [x for x, e in frames if e['mont'] == JAB1 and e['tl'] >= 0]
            cd = any('Buff' in k and v > 0 for s in run._win(side, M0, C0 + 0.5) for k, v in s['cd'].items())
            ok = cd and not jab2 and bool(jab1)
            return ok, f'{label}: Jab2 cooldown seen {cd}; in C the Jab2 montage on {len(jab2)} frames (want 0), Jab1 ran on {len(jab1)} frames (want > 0)'
        return f

    def agree(t0, t1, label):
        def f():
            a, o = run.final_by_frame('srv', t0, t1), run.final_by_frame('cli', t0, t1)
            common = sorted(set(a) & set(o))
            fields = ('tl', 'tlc', 'tlf', 'mont', 'hs')
            diff = [(x, {k: (a[x][k], o[x][k]) for k in fields if a[x][k] != o[x][k]}) for x in common if any(a[x][k] != o[x][k] for k in fields)]
            return len(common) >= 30 and not diff, f'{label}: {len(common)} common frames, {len(diff)} different {diff[:3]}'
        return f

    def reconciles():
        r = g.report_reconciles(st['mark_md']) if st.get('mark_md') is not None else None
        if r is None:
            return False, 'the log was not readable'
        return r['unexplained_ours'] == 0, f"{r['unexplained_ours']} unexplained {r['unexplained_by_model']} {r['unexplained_lines']}, forced={r['forced']}"

    def cmp_ok():
        lines = g.report().splitlines()
        parts = lines[-1].replace('CMP RESULT:', '').replace('OK', '').strip().split('/')
        bad = [l for l in lines if l.startswith('CMP ') and not l.endswith(': OK') and 'RESULT' not in l]
        return len(parts) == 2 and parts[0] == parts[1], f'{lines[-1]} {bad[:2]}'

    steps = [
        (0.3, apply(KIT, 'apply_old')),
        (1.5, run.at('old kit on the authority and the owner', kit_everywhere(KIT, 'apply_old'))),
        (1.6, arm),
        *chain_steps(A0, 'old'),
        (4.0, apply(MD_KIT, 'apply_md')),
        (5.2, run.at('move kit on the authority and the owner', kit_everywhere(MD_KIT, 'apply_md'))),
        (5.3, mark('mark_md')),
        *chain_steps(M0, 'move'),
        (C0, lambda: ('C: Jab2 (Special) inside its cooldown', g.combat_tap(client, special))),
        (C0 + 0.8, lambda: ('C: Jab1 (Strong)', g.combat_tap(client, strong))),
    ]
    for side, label in SIDES:
        steps += [
            (C1, run.at(f'{label}: the move kit plays like the old kit', same_shape(side, label))),
            (C1, run.at(f'{label}: only the move kit\'s Jab1 owns its move\'s tag', owned(side, label))),
            (C1, run.at(f'{label}: only the move kit\'s Jab1 pays its move\'s cost', cost(side, label))),
            (C1, run.at(f'{label}: Jab2\'s cooldown blocks Jab2, not Jab1 (same class)', cooldown(side, label))),
        ]
    steps += [
        (C1 + 0.05, run.at('old kit: owner and authority agree frame by frame', agree(A0 - 0.1, A1, 'old'))),
        (C1 + 0.05, run.at('move kit: owner and authority agree frame by frame', agree(M0 - 0.1, M1, 'move'))),
        (C1 + 0.05, run.at('C: owner and authority agree frame by frame', agree(C0 - 0.1, C1, 'C'))),
        (C1 + 0.1, run.at('no unexplained reconciles after the move kit was applied', reconciles)),
        (C1 + 0.2, lambda: ('restore', g._set_hitstop_debug(client, 8, None))),
        # After Jab2's 4 s cooldown and the stamina regeneration: both run on each copy's clock, so a copy ahead would differ while they run
        (C1 + 3.5, run.at('CMP: every copy agrees with the authority at the end', cmp_ok)),
        (C1 + 3.6, run.finish()),
    ]
    run.run(sorted(steps, key=lambda s: s[0]))


# The one-PIE suite looks scenarios up on gasnpp_test
g.scenario_same_class_chain = scenario_same_class_chain
g.scenario_move_definition_kit = scenario_move_definition_kit
