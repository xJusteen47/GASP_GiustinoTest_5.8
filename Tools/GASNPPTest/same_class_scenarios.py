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


# The one-PIE suite looks scenarios up on gasnpp_test
g.scenario_same_class_chain = scenario_same_class_chain
