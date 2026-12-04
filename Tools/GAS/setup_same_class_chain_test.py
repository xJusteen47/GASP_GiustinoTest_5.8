# TEST CONTENT ONLY (move-as-asset plan, phase 0): two "data only" moves on ONE ability class, for the network scenario same_class_chain
# (Tools/GASNPPTest/same_class_scenarios.py). Not a real move, no design value.
# Idempotent: an asset is saved only when something changed (an existing asset is backed up to Saved/Backups/GAS first), and an asset that had
# unsaved in-memory changes when the run started is never saved (run it headless or in a fresh editor). Machine output: Saved/SameClass/setup.txt
#
# Writes, under /Game/GSTN/_Test/Combat:
#   TL_Test_SccJab1     40 frames, a cancel window [8, 36) into Command.Special, montage shove F_A (UGSTN_TestSameClassChainLibrary::FillJabTimeline)
#   TL_Test_SccJab2     40 frames, no cancel window, montage shove F_V
#   KIT_Test_SameClass  a copy of KIT_Test_Hits made once: Command.Strong.Neutral -> UGSTN_GA_TestAttack with TL_Test_SccJab1 as its TimelineOverride,
#                       Command.Special.Neutral -> UGSTN_GA_TestAttack with TL_Test_SccJab2: the compiled registry holds two entries of that class
#
# Headless (editor closed):  Tools/CI/Save-Assets.ps1 -Script Tools\GAS\setup_same_class_chain_test.py
import hashlib
import os
import shutil

import unreal

FOLDER = '/Game/GSTN/_Test/Combat'
KIT = 'KIT_Test_SameClass'
SOURCE_KIT = 'KIT_Test_Hits'
SHOVES = '/Game/Characters/UEFN_Mannequin/Animations/Interactions/Shoves'
# (asset, variant, montage, command)
JABS = [('TL_Test_SccJab1', 1, f'{SHOVES}/M_relaxed_ragdoll_shove_stand_F_A__Montage', 'Command.Strong.Neutral'),
        ('TL_Test_SccJab2', 2, f'{SHOVES}/M_relaxed_ragdoll_shove_stand_F_V__Montage', 'Command.Special.Neutral')]
CANCEL_INTO = 'Command.Special'
BACKUP_DIR = os.path.join(unreal.Paths.project_saved_dir(), 'Backups', 'GAS')
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'SameClass', 'setup.txt')
_lines = []


def log(msg):
    _lines.append(msg)
    unreal.log(f'[setup_same_class_chain_test] {msg}')


def _file_of(path):
    return os.path.normpath(unreal.Paths.convert_relative_path_to_full(os.path.join(unreal.Paths.project_content_dir(), path.split('/', 2)[2] + '.uasset')))


def _save(path, asset, created, changed, dirty_at_start):
    if path in dirty_at_start:
        log(f'NOT saved {path}: it had unsaved in-memory changes before this run')
        return
    if not (created or changed):
        log(f'unchanged {path}')
        return
    f = _file_of(path)
    if not created and os.path.exists(f):
        os.makedirs(BACKUP_DIR, exist_ok=True)
        shutil.copy2(f, os.path.join(BACKUP_DIR, os.path.basename(f) + '.bak'))
    unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
    log(f'{"created" if created else "wrote"} {path}')


def _tag(name):
    tag = unreal.GameplayTag()
    tag.import_text(f'(TagName="{name}")')
    return tag


def run():
    del _lines[:]
    dirty_at_start = {p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()}
    lib = unreal.GSTN_TestSameClassChainLibrary
    ok = True

    timelines = {}
    for name, variant, montage_path, _command in JABS:
        path = f'{FOLDER}/{name}'
        montage = unreal.load_asset(montage_path)
        if not montage:
            log(f'ERROR: montage {montage_path} not found (sample content missing in this checkout?)')
            ok = False
        timeline = unreal.load_asset(path)
        created = False
        if not timeline:
            timeline = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.GSTN_CombatTimeline, unreal.DataAssetFactory())
            created = True
        if not timeline:
            log(f'ERROR: could not create {path}')
            return False
        _save(path, timeline, created, lib.fill_jab_timeline(timeline, variant, montage, _tag(CANCEL_INTO)), dirty_at_start)
        timelines[name] = timeline

    path = f'{FOLDER}/{KIT}'
    created = False
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        if not unreal.EditorAssetLibrary.duplicate_asset(f'{FOLDER}/{SOURCE_KIT}', path):
            log(f'ERROR: could not copy {SOURCE_KIT} to {KIT}')
            return False
        created = True
    kit = unreal.load_asset(path)
    ability = unreal.GSTN_GA_TestAttack.static_class()
    changed = False
    for name, _variant, _montage, command in JABS:
        changed = lib.bind_kit_command_with_timeline(kit, _tag(command), ability, timelines[name]) or changed
    _save(path, kit, created, changed, dirty_at_start)
    log('kit bindings: ' + lib.describe_kit_bindings(kit))

    for p in [f'{FOLDER}/{n}' for n, *_ in JABS] + [f'{FOLDER}/{KIT}']:
        f = _file_of(p)
        log(f'hash {hashlib.sha256(open(f, "rb").read()).hexdigest()[:16] if os.path.exists(f) else "missing"} {p}')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w') as fh:
        fh.write('\n'.join(_lines) + '\n')
    return ok


if __name__ == '__main__':
    run()
