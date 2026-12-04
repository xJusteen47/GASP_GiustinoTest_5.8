# TEST CONTENT ONLY (move-as-asset plan, phase 1): the kit of the network scenario move_definition_kit (Tools/GASNPPTest/same_class_scenarios.py), the
# same two moves as KIT_Test_SameClass (Tools/GAS/setup_same_class_chain_test.py, run that first) but bound as move assets. Not a real move.
# Idempotent: an asset is saved only when something changed (an existing asset is backed up to Saved/Backups/GAS first), and an asset that had
# unsaved in-memory changes when the run started is never saved (run it headless or in a fresh editor). Machine output: Saved/SameClass/setup_md.txt
#
# Writes, under /Game/GSTN/_Test/Combat:
#   MD_Test_SccJab1     Behaviour UGSTN_GA_TestAttack, variant v1 = TL_Test_SccJab1, cost UGSTN_GE_DashCost (25 stamina), owns Test.State.HitMove while it runs
#   MD_Test_SccJab2     Behaviour UGSTN_GA_TestAttack, variant v1 = TL_Test_SccJab2, cooldown UGSTN_GE_BuffCooldown (4 s)
#   KIT_Test_MoveDef    a copy of KIT_Test_SameClass made once: Command.Strong.Neutral -> MD_Test_SccJab1, Command.Special.Neutral -> MD_Test_SccJab2
#
# Headless (editor closed): UnrealEditor-Cmd <project>.uproject -run=pythonscript -script="<project>/Tools/GAS/setup_move_definition_test.py" -unattended -nullrhi
import hashlib
import os
import shutil

import unreal

FOLDER = '/Game/GSTN/_Test/Combat'
KIT = 'KIT_Test_MoveDef'
SOURCE_KIT = 'KIT_Test_SameClass'
# (move asset, timeline, cost effect, cooldown effect, owned tags, command)
MOVES = [('MD_Test_SccJab1', 'TL_Test_SccJab1', 'GSTN_GE_DashCost', None, ['Test.State.HitMove'], 'Command.Strong.Neutral'),
         ('MD_Test_SccJab2', 'TL_Test_SccJab2', None, 'GSTN_GE_BuffCooldown', [], 'Command.Special.Neutral')]
BACKUP_DIR = os.path.join(unreal.Paths.project_saved_dir(), 'Backups', 'GAS')
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'SameClass', 'setup_md.txt')
_lines = []


def log(msg):
    _lines.append(msg)
    unreal.log(f'[setup_move_definition_test] {msg}')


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


def _tags(names):
    container = unreal.GameplayTagContainer()
    if names:
        container.import_text('(GameplayTags=(' + ','.join(f'(TagName="{n}")' for n in names) + '))')
    return container


def _effect(name):
    return unreal.load_class(None, f'/Script/GASP_Giustino2.{name}') if name else None


def run():
    del _lines[:]
    dirty_at_start = {p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()}
    lib = unreal.GSTN_TestSameClassChainLibrary
    behaviour = unreal.GSTN_GA_TestAttack.static_class()

    moves = {}
    for name, timeline_name, cost, cooldown, owned, _command in MOVES:
        timeline = unreal.load_asset(f'{FOLDER}/{timeline_name}')
        if not timeline:
            log(f'ERROR: {FOLDER}/{timeline_name} is missing: run Tools/GAS/setup_same_class_chain_test.py first')
            return False
        path = f'{FOLDER}/{name}'
        move = unreal.load_asset(path)
        created = False
        if not move:
            move = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.GSTN_MoveDefinition, unreal.DataAssetFactory())
            created = True
        if not move:
            log(f'ERROR: could not create {path}')
            return False
        _save(path, move, created, lib.fill_test_move(move, behaviour, timeline, _effect(cost), _effect(cooldown), _tags(owned)), dirty_at_start)
        moves[name] = move

    path = f'{FOLDER}/{KIT}'
    created = False
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        if not unreal.EditorAssetLibrary.duplicate_asset(f'{FOLDER}/{SOURCE_KIT}', path):
            log(f'ERROR: could not copy {SOURCE_KIT} to {KIT}')
            return False
        created = True
    kit = unreal.load_asset(path)
    changed = False
    for name, _timeline, _cost, _cooldown, _owned, command in MOVES:
        changed = lib.bind_kit_command_to_move(kit, _tag(command), moves[name]) or changed
    _save(path, kit, created, changed, dirty_at_start)
    log('kit bindings: ' + lib.describe_kit_bindings(kit))

    for p in [f'{FOLDER}/{n}' for n, *_ in MOVES] + [f'{FOLDER}/{KIT}']:
        f = _file_of(p)
        log(f'hash {hashlib.sha256(open(f, "rb").read()).hexdigest()[:16] if os.path.exists(f) else "missing"} {p}')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w') as fh:
        fh.write('\n'.join(_lines) + '\n')
    return True


if __name__ == '__main__':
    run()
