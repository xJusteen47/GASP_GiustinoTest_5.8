# PLAYTEST DAIR V9 CHARGE (owner 2026-12-01, decision card "Variante V9 con carica"): the crouched light aerial of KIT_Test_Playtest is a VARIANT of the
# approved dair V9 (Cr.L Aerial / Cr.N.L Aerial stomp) with a Charge Hold track. V9 is locked (docs/notes/anim-approvate.md, CHARGE_SKIP in
# setup_aerial_charge_hold.py): this script only READS TL_Overlord_DAirV9, GA_Overlord_DAirV9 and WPN_Test_OverlordDAirV9 and never saves them.
# Data only: no C++, no input mapping, no project setting, no map.
#   TL_Overlord_DAirV9Charge  DUPLICATE of TL_Overlord_DAirV9 (montage, hit data, hitbox, body capsule, landing tracks: everything V9 has), plus the
#                             Charge Hold track written by setup_aerial_charge_hold.run(only=[...]) (hold ~1/3 of the startup, max 60, damage x1,
#                             direction locked, layout Combat.Attack; steering cone 15 deg only if V9 has none)
#   GA_Overlord_DAirV9Charge  DUPLICATE of GA_Overlord_DAirV9 (same parent and defaults) whose TimelineAsset is the timeline above
#   KIT_Test_Playtest         ONE kit binding: V9's own airborne binding (Command.Attack.CrouchNeutral + Input.Context.Airborne, copied from
#                             WPN_Test_OverlordDAirV9, the binding KIT_Test_Overlord uses) with the ability above. The shared weapon
#                             WPN_Test_OverlordDropkick is not touched: the dropkick stays the F.L / neutral aerial
# Idempotent: the duplicates are made once (a rerun keeps them and only rewrites the timeline link and the Charge Hold track); the kit binding with
# this ability (or any kit binding on the same command and requirements) is replaced, never added twice.
# DRY RUN by default; GSTN_SAVE=1 (Tools/CI/Save-Assets.ps1) or run(apply=True) writes.
# Editor:   import sys; sys.path.insert(0, r"<project>/Tools/GAS"); import setup_playtest_dair_v9_charge as s; s.run(apply=True)
# Output:   Saved/AerialCharge/setup_playtest_dair_v9_charge.txt, at most 5 printed lines.
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import setup_guard  # noqa: E402
import gstn_content as gc  # noqa: E402
import setup_aerial_charge_hold as charge  # noqa: E402

DIR = gc.move_folder('DAir')
LABEL = 'V9Charge'
SRC_TL, SRC_GA = f'{DIR}/TL_Overlord_DAirV9', f'{DIR}/GA_Overlord_DAirV9'
NEW_TL, NEW_GA = f'{DIR}/TL_Overlord_DAir{LABEL}', f'{DIR}/GA_Overlord_DAir{LABEL}'
SRC_WEAPON = gc.path('WPN_Test_OverlordDAirV9')
KIT = gc.path('KIT_Test_Playtest')
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'AerialCharge', 'setup_playtest_dair_v9_charge.txt')
_lines = []


def log(msg):
    _lines.append(str(msg))
    unreal.log(f'[playtest_dair_v9_charge] {msg}')


def _describe(b):
    a = b.get_editor_property('ability')
    req = b.get_editor_property('requirements')
    return (f"{b.get_editor_property('command').get_editor_property('tag_name')} +{charge._tag_names(req.get_editor_property('require_tags'))} "
            f"-> {a.get_name() if a else None}")


def _duplicate(src, dst, apply):
    lib = unreal.EditorAssetLibrary
    if lib.does_asset_exist(dst):
        return unreal.load_asset(dst), False
    if not apply:
        log(f'would duplicate {src} -> {dst}')
        return None, True
    if not lib.duplicate_asset(src, dst):
        raise RuntimeError(f'could not duplicate {src} -> {dst}')
    log(f'created {dst} (duplicate of {src})')
    return unreal.load_asset(dst), True


def _v9_air_binding():
    weapon = unreal.load_asset(SRC_WEAPON)
    if not weapon:
        raise RuntimeError(f'{SRC_WEAPON} missing')
    for b in weapon.get_editor_property('bindings'):
        a = b.get_editor_property('ability')
        if a and 'GA_Overlord_DAirV9' in a.get_name():
            return b
    raise RuntimeError(f'{SRC_WEAPON} has no GA_Overlord_DAirV9 binding')


def run(apply=False):
    del _lines[:]
    ok = False
    try:
        unreal.AssetRegistryHelpers.get_asset_registry().search_all_assets(True)
        guard = setup_guard.Guard.for_unreal('setup_playtest_dair_v9_charge', force=False, log=log)
        guard.precheck([NEW_TL, NEW_GA])
        for p in (NEW_TL, NEW_GA):
            if guard.state(p) not in setup_guard.WRITABLE:
                raise RuntimeError(f'{p} is {guard.state(p)} (edited by hand?): not written, rerun with SETUP_FORCE after checking')
        tl, _ = _duplicate(SRC_TL, NEW_TL, apply)
        bp, _ = _duplicate(SRC_GA, NEW_GA, apply)
        template = _v9_air_binding()
        kit = unreal.load_asset(KIT)
        old = list(kit.get_editor_property('kit_bindings'))
        log('KIT_Test_Playtest kit bindings before: ' + ('; '.join(_describe(b) for b in old) or 'none'))
        if not apply:
            log(f'dry run: would bind {_describe(template).replace("GA_Overlord_DAirV9", "GA_Overlord_DAirV9Charge")} on KIT_Test_Playtest')
            ok = True
            return ok
        cls = unreal.EditorAssetLibrary.load_blueprint_class(NEW_GA)
        cdo = unreal.get_default_object(cls)
        cdo.set_editor_property('timeline_asset', tl)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        cls = unreal.EditorAssetLibrary.load_blueprint_class(NEW_GA)
        unreal.get_default_object(cls).set_editor_property('timeline_asset', tl)
        binding = template.copy()
        binding.set_editor_property('ability', cls)
        same_slot = lambda x: (str(x.get_editor_property('command').get_editor_property('tag_name'))
                               == str(binding.get_editor_property('command').get_editor_property('tag_name'))
                               and x.get_editor_property('requirements').export_text() == binding.get_editor_property('requirements').export_text())
        new = [b for b in old if b.get_editor_property('ability') != cls and not same_slot(b)] + [binding]
        kit.set_editor_property('kit_bindings', new)
        log('KIT_Test_Playtest kit bindings after: ' + '; '.join(_describe(b) for b in new))
        guard.save_and_record([tl, bp], unreal.EditorAssetLibrary.save_loaded_asset)
        # The kit is the owner's playtest kit, edited by many scripts: saved, not recorded as script-owned
        unreal.EditorAssetLibrary.save_loaded_asset(kit, False)
        log('saved TL/GA ' + LABEL + ' and KIT_Test_Playtest; ' + guard.summary())
        # The Charge Hold track on the variant only (V9 stays in CHARGE_SKIP)
        ok = charge.run(apply=True, only=[f'TL_Overlord_DAir{LABEL}'])
        _lines.extend('  charge: ' + l for l in charge._lines)
        data = unreal.load_asset(NEW_TL).get_editor_property('data')
        log(f'TL_Overlord_DAir{LABEL}: {len(data.get_editor_property("tracks"))} tracks, total {data.get_editor_property("total_frames")}, '
            f'FAF {data.get_editor_property("first_actionable_frame")}, first active {unreal.GSTN_TimelineUtils.get_first_active_frame(data)}, '
            f'max steer {data.get_editor_property("max_steer_degrees")}')
    except Exception as e:
        log(f'ERROR: {e!r}')
    finally:
        os.makedirs(os.path.dirname(OUT), exist_ok=True)
        with open(OUT, 'w') as f:
            f.write('\n'.join(_lines) + '\n')
        for line in _lines[-5:]:
            print(line[:300])
    return ok


if __name__ == '__main__':
    run(apply=os.environ.get('GSTN_SAVE', '') == '1')
