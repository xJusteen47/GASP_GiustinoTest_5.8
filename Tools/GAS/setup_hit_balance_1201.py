# Hardness and knockback balance of 2026-12-01 (data and reasons: Tools/GAS/hit_balance_1201_data.py). Data only, idempotent, saves .uasset only.
#   - Every melee move of the playable kits gets a penetration (jab 1, tilt 2, heavy kick 3) and a StrikeKind, so the hardness rule applies to
#     it and a ricochet plays a recoil (Swing: finish then the 30 f recoil; Stab: recoil at once, 24 f; Config/DefaultGSTNCombat.ini).
#   - The gorilla's arms go from hardness 0 to 2 (its design: hardness = the tilts' penetration, jabs ricochet).
#   - Preset A (default): the melee moves take their Ganondorf Ultimate counterpart (damage, BKB, KBG), the scale the sword moves already use.
#     Preset B (--preset B): damage and the knockback at 0 % stay as they are (the 2A hop), only the growth becomes the counterpart's.
#     Preset none (--preset none): knockback untouched, only penetration, strike kind and hardness.
# Kits searched: every KIT_* in the Overlord kits folder and the gorilla folder (the dump of Tools/GAS/dump_kit_hits.py), every binding.
# Headless (editor closed):
#   UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<proj>/Tools/GAS/setup_hit_balance_1201.py [--preset A|B|none] [--revert]" -unattended -nullrhi
# --revert writes back damage, base, growth and strike kind from Saved/HitBalance1201/before.json and the arms' hardness 0 (a written
# penetration stays: at 0 it would equal no entry, and it is what the hardness rule needs).
# Out: Saved/HitBalance1201/setup.log (every hitbox before -> after); prints at most 3 lines.
import json
import os
import re
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hit_balance_1201_data as B  # noqa: E402
import knockback_smash_data as D  # noqa: E402

KIT_DIRS = ['/Game/GSTN/Characters/Overlord/Kits', '/Game/GSTN/Characters/Enemies/Gorilla']
PART_SET = '/Game/GSTN/Characters/Enemies/Gorilla/PS_Enemy_Gorilla'
ARMS = ('ArmL', 'ArmR')
K = unreal.GSTN_TestKitContentLibrary
P = unreal.GSTN_PropertyTextLibrary
SAVED = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'HitBalance1201')
HIT_RE = re.compile(r'\[([\d.]+)% b([\d.]+) g([\d.]+) f(-?[\d.]+) a(-?[\d.]+)\]')
_lines = []


def log(msg):
    _lines.append(str(msg))
    unreal.log(f'[hit_balance_1201] {msg}')


def _kits():
    for d in KIT_DIRS:
        for path in unreal.EditorAssetLibrary.list_assets(d, recursive=False, include_folder=False):
            if path.rsplit('/', 1)[-1].split('.')[0].startswith('KIT_'):
                kit = unreal.load_asset(path)
                if kit and hasattr(kit, 'get_editor_property'):
                    yield kit


def _classes(kit):
    owners = [(kit, 'kit_bindings')]
    for prop in ('primary_weapon', 'secondary_weapon'):
        try:
            w = kit.get_editor_property(prop)
        except Exception:
            w = None
        if w:
            owners.append((w, 'bindings'))
    for owner, prop in owners:
        try:
            bindings = owner.get_editor_property(prop)
        except Exception:
            continue
        for b in bindings:
            cls = b.get_editor_property('ability')
            if cls:
                yield cls


def _pen(value):
    inst = unreal.InstancedStruct()
    inst.import_text(f'/Script/GSTNPartsCore.GSTN_PartHitData(Penetration={int(value)})')
    return inst


def _target(preset, rule, dmg, bkb, kbg, top):
    """(damage, bkb, kbg) to write, or None"""
    if preset == 'none' or not rule['hit']:
        return None
    a = rule['hit'](dmg, top)
    if preset == 'A':
        return a
    # B: damage kept, K at 0 % kept, the counterpart's growth
    new_kbg = a[2]
    return dmg, round(D.bkb_for(D.k_new(bkb, kbg, dmg, 0), 0, dmg, new_kbg)), new_kbg


def _split_top(inner):
    out, depth, start = [], 0, 0
    for i, c in enumerate(inner):
        depth += (c == '(') - (c == ')')
        if c == ',' and depth == 0:
            out.append(inner[start:i])
            start = i + 1
    out.append(inner[start:])
    return out


def set_arm_hardness(value):
    ps = unreal.load_asset(PART_SET)
    if not ps:
        log(f'WARNING: no {PART_SET}')
        return None
    text = P.get_property_text(ps, 'Parts')
    items = _split_top(text[1:-1])
    changed = []
    for i, item in enumerate(items):
        m = re.search(r'Name="([^"]+)"', item)
        if not m or m.group(1) not in ARMS:
            continue
        new = re.sub(r'\bHardness=\d+', f'Hardness={value}', item, count=1) if re.search(r'\bHardness=\d+', item) else \
            '(' + f'Hardness={value},' + item[1:]
        if value == 0:
            new = re.sub(r',?\bHardness=0\b', '', new).replace('(,', '(')
        if new != item:
            items[i] = new
            changed.append(m.group(1))
    if changed:
        if not P.set_property_text(ps, 'Parts', '(' + ','.join(items) + ')'):
            log('ERROR: PS_Enemy_Gorilla refused the Parts text')
            return None
        back = P.get_property_text(ps, 'Parts')
        log(f'PS_Enemy_Gorilla {changed} hardness -> {value}; text has Hardness={value}: {back.count(f"Hardness={value}")}')
        return ps
    log(f'PS_Enemy_Gorilla arms already at hardness {value}')
    return None


def set_wave_penetration(value):
    """The wave special's hit lives in its projectile definitions, not in a timeline"""
    out = []
    for path in B.WAVE_DEFINITIONS:
        asset = unreal.load_asset(path)
        if not asset:
            log(f'WARNING: no {path}')
            continue
        spec = asset.get_editor_property('shot')
        params = spec.get_editor_property('projectile')
        hit = params.get_editor_property('hit')
        others = [e for e in hit.get_editor_property('extension_data') if 'GSTN_PartHitData' not in e.export_text()]
        hit.set_editor_property('extension_data', others + [_pen(value)])
        params.set_editor_property('hit', hit)
        spec.set_editor_property('projectile', params)
        asset.set_editor_property('shot', spec)
        log(f'{asset.get_name()}: penetration -> {value}')
        out.append(asset)
    return out


def run(preset='A', revert=False):
    del _lines[:]
    os.makedirs(SAVED, exist_ok=True)
    before_path = os.path.join(SAVED, 'before.json')
    before = json.load(open(before_path)) if os.path.exists(before_path) else {}
    saves, done, written = [], set(), 0
    kinds = {'STAB': unreal.GSTN_StrikeKind.STAB, 'SWING': unreal.GSTN_StrikeKind.SWING}
    for kit in _kits():
        for cls in _classes(kit):
            name = cls.get_name()
            rule = B.rule_for(name)
            if name in done or not rule:
                continue
            done.add(name)
            native = name.startswith('GSTN_GA_')
            if native:
                continue
            on_asset = K.get_move_timeline_asset(cls) is not None
            hits = [tuple(float(x) for x in h[:3]) for h in HIT_RE.findall(K.describe_move_knockback(cls))]
            top = max((h[0] for h in hits), default=0.0)
            changed = False
            for i, (dmg, bkb, kbg) in enumerate(hits):
                key = f'{name}#{i}'
                if revert:
                    if key in before:
                        o = before[key]
                        changed |= K.write_move_hit_tuning(cls, i, o['damage'], o['bkb'], o['kbg'], unreal.InstancedStruct(), True)
                        written += 1
                    continue
                before.setdefault(key, {'damage': dmg, 'bkb': bkb, 'kbg': kbg})
                t = _target(preset, rule, dmg, bkb, kbg, top)
                pen = _pen(rule['pen']) if rule['pen'] is not None else unreal.InstancedStruct()
                d2, b2, g2 = t if t else (-1.0, -1.0, -1.0)
                if K.write_move_hit_tuning(cls, i, float(d2), float(b2), float(g2), pen, True):
                    changed = True
                    written += 1
                after = t if t else (dmg, bkb, kbg)
                log(f'{name} #{i}: {dmg:g}% b{bkb:.0f} g{kbg:.0f} (K 0/100 % {D.k_new(bkb, kbg, dmg, 0):.0f}/{D.k_new(bkb, kbg, dmg, 100):.0f}) -> '
                    f'{after[0]:g}% b{after[1]:.0f} g{after[2]:.0f} (K {D.k_new(after[1], after[2], after[0], 0):.0f}/'
                    f'{D.k_new(after[1], after[2], after[0], 100):.0f}), pen {rule["pen"] if rule["pen"] is not None else "kept"}')
            kind_key = f'{name}#kind'
            if revert:
                if kind_key in before:
                    changed |= K.write_move_strike_kind(cls, getattr(unreal.GSTN_StrikeKind, before[kind_key]), True)
            elif rule['kind']:
                before.setdefault(kind_key, 'UNSPECIFIED')
                if K.write_move_strike_kind(cls, kinds[rule['kind']], True):
                    changed = True
                    log(f'{name}: StrikeKind -> {rule["kind"]}')
            if changed:
                saves.append(K.get_move_timeline_asset(cls) if on_asset else unreal.load_asset(cls.get_path_name().rsplit('.', 1)[0]))
    if not revert:
        saves += set_wave_penetration(B.PEN_SWORD)
    ps = set_arm_hardness(0 if revert else B.GORILLA_ARM_HARDNESS)
    if ps:
        saves.append(ps)
    for asset in {a.get_path_name(): a for a in saves if a}.values():
        unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
    if not revert:
        json.dump(before, open(before_path, 'w'), indent=1, sort_keys=True)
    with open(os.path.join(SAVED, 'setup.log'), 'w') as f:
        f.write('\n'.join(_lines) + '\n')
    print(f'{"reverted" if revert else "preset " + preset}: {written} hitboxes on {len(done)} moves, {len(saves)} assets saved '
          f'-> Saved/HitBalance1201/setup.log')


if __name__ == '__main__':
    args = sys.argv[1:]
    preset = args[args.index('--preset') + 1] if '--preset' in args else 'A'
    run(preset=preset, revert='--revert' in args)
