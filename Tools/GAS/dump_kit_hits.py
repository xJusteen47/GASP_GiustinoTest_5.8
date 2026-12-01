# Read-only dump of every hit the playable kits carry (thread "Bilanciare durezza e knockback spada", 2026-12-01): damage, knockback base and
# growth, fixed knockback, angle, GSTNParts penetration, the move's StrikeKind and ricochet response, and the kit/weapon ricochet fallback.
# It answers "does every move carry a penetration, and what does a ricochet play" and gives the real numbers for the knockback table, from
# the assets as they are (owner hand edits included), not from the setup scripts. Saves nothing.
#
# Headless (editor closed):
#   UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<proj>/Tools/GAS/dump_kit_hits.py" -unattended -nullrhi
# Out: Saved/HardnessKB/dump.json and dump.txt (one line per hitbox); prints at most 3 lines.
import json
import os
import re

import unreal

KIT_DIRS = ['/Game/GSTN/Characters/Overlord/Kits', '/Game/GSTN/Characters/Enemies/Gorilla']
P = unreal.GSTN_PropertyTextLibrary
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'HardnessKB')
NUM = r'(-?[\d.]+(?:e-?\d+)?)'
_lines = []


def _f(text, field, default=None):
    m = re.search(r'\b' + field + r'=' + NUM, text)
    return float(m.group(1)) if m else default


def _s(text, field):
    m = re.search(r'\b' + field + r'=([A-Za-z_]+)', text)
    return m.group(1) if m else None


def _timeline_text(cls):
    cdo = unreal.get_default_object(cls)
    asset_text = ''
    try:
        asset_text = P.get_property_text(cdo, 'TimelineAsset')
    except Exception:
        pass
    if asset_text and asset_text not in ('None', '""'):
        path = asset_text.split("'")[1] if "'" in asset_text else asset_text.strip('"')
        asset = unreal.load_asset(path.split(':')[0] if ':' in path and not path.startswith('/') else path)
        if asset:
            return 'asset ' + asset.get_name(), P.get_property_text(asset, 'Data')
    try:
        return 'inline', P.get_property_text(cdo, 'Timeline')
    except Exception:
        return 'none', ''


def _outside_tracks(text):
    """The timeline text without its Tracks=(...) list: the move-level fields (a hitbox track has its own StrikeKind override)"""
    m = re.search(r'(?<![A-Za-z])Tracks=\(', text)
    if not m:
        return text
    depth, i = 0, m.end() - 1
    while i < len(text):
        depth += (text[i] == '(') - (text[i] == ')')
        if depth == 0:
            break
        i += 1
    return text[:m.start()] + text[i + 1:]


def _hits(text):
    """Every FGSTN_HitData in the text, in order: the chunk from one '(Damage=' to the next"""
    starts = [m.start() for m in re.finditer(r'\(Damage=', text)]
    out = []
    for i, s in enumerate(starts):
        chunk = text[s:starts[i + 1] if i + 1 < len(starts) else len(text)]
        pen = re.search(r'GSTN_PartHitData\(([^)]*)\)', chunk)
        out.append({'damage': _f(chunk, 'Damage', 0.0), 'bkb': _f(chunk, 'BaseKnockback', 0.0), 'kbg': _f(chunk, 'KnockbackGrowth', 0.0),
                    'fixed': _f(chunk, 'FixedKnockback', -1.0), 'angle': _f(chunk, 'AngleDeg', 45.0),
                    'special_angle': _s(chunk, 'SpecialAngle'), 'priority': _f(chunk, 'Priority', 0.0),
                    'penetration': (_f(pen.group(1), 'Penetration', 0.0) if pen else None),
                    'stagger_mode': _s(chunk, 'StaggerForceMode')})
    return out


def _bindings(kit):
    owners = [(kit.get_name(), kit, 'kit_bindings')]
    for prop in ('primary_weapon', 'secondary_weapon'):
        try:
            w = kit.get_editor_property(prop)
        except Exception:
            w = None
        if w:
            owners.append((w.get_name(), w, 'bindings'))
    for owner_name, owner, prop in owners:
        try:
            bindings = owner.get_editor_property(prop)
        except Exception:
            continue
        for b in bindings:
            yield owner_name, b


def _ricochet_fallback(obj):
    try:
        text = P.get_property_text(obj, 'RicochetFallback')
        flag = P.get_property_text(obj, 'bHasRicochetFallback')
    except Exception:
        return None
    return {'has': flag, 'frames': _f(text, 'RecoilFrames', 0.0)}


def run():
    os.makedirs(OUT, exist_ok=True)
    kits, moves = [], {}
    for d in KIT_DIRS:
        for path in unreal.EditorAssetLibrary.list_assets(d, recursive=False, include_folder=False):
            if path.rsplit('/', 1)[-1].split('.')[0].startswith('KIT_'):
                kit = unreal.load_asset(path)
                if not kit or not hasattr(kit, 'get_editor_property'):
                    continue
                entry = {'kit': kit.get_name(), 'ricochet_fallback': _ricochet_fallback(kit), 'bindings': []}
                for owner_name, b in _bindings(kit):
                    ability = b.get_editor_property('ability')
                    if not ability:
                        continue
                    req = b.get_editor_property('requirements')
                    req_tags = [str(t.get_editor_property('tag_name')) for t in
                                req.get_editor_property('require_tags').get_editor_property('gameplay_tags')] if req else []
                    name = ability.get_name()
                    entry['bindings'].append({'owner': owner_name, 'command': str(b.get_editor_property('command').get_editor_property('tag_name')),
                                              'require': req_tags, 'ability': name})
                    if name not in moves:
                        where, text = _timeline_text(ability)
                        top = _outside_tracks(text)
                        moves[name] = {'timeline': where, 'strike_kind': _s(top, 'StrikeKind') or 'Unspecified',
                                       'hard_surface': _s(top, 'HardSurfaceBehaviour') or 'Auto',
                                       'has_ricochet_response': _s(text, 'bHasRicochetResponse'),
                                       'ricochet_frames': _f(text, 'RecoilFrames'), 'total': _f(text, 'TotalFrames'),
                                       'hits': _hits(text)}
                kits.append(entry)
    json.dump({'kits': kits, 'moves': moves}, open(os.path.join(OUT, 'dump.json'), 'w'), indent=1, sort_keys=True)
    for name, m in sorted(moves.items()):
        for i, h in enumerate(m['hits']):
            _lines.append(f"{name} #{i} {h['damage']}% b{h['bkb']:.0f} g{h['kbg']:.0f} f{h['fixed']:.0f} a{h['angle']:.0f} pen {h['penetration']} "
                          f"kind {m['strike_kind']} ricochet {m['has_ricochet_response']}/{m['ricochet_frames']} ({m['timeline']})")
        if not m['hits']:
            _lines.append(f"{name}: no hitbox in its timeline ({m['timeline']})")
    with open(os.path.join(OUT, 'dump.txt'), 'w') as f:
        f.write('\n'.join(_lines) + '\n')
    print(f'{len(kits)} kits, {len(moves)} moves -> Saved/HardnessKB/dump.json, dump.txt')


if __name__ == '__main__':
    run()
