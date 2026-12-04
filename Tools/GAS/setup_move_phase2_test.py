# TEST CONTENT ONLY (move-as-asset plan, phase 2): a stance and a charged move for the network scenario move_phase2
# (Tools/GASNPPTest/same_class_scenarios.py). Not real moves. Idempotent: an asset is saved only when something changed (an existing asset is
# backed up to Saved/Backups/GAS first), and an asset that had unsaved in-memory changes when the run started is never saved (run it headless or
# in a fresh editor). Machine output: Saved/SameClass/setup_p2.txt
#
# Writes, under /Game/GSTN/_Test/Combat:
#   TL_Test_P2Main, TL_Test_P2Carica (120 f), TL_Test_P2Rilascio (24 f), TL_Test_P2RilascioPieno (30 f), TL_Test_P2Entra (10 f), TL_Test_P2Loop (30 f),
#   TL_Test_P2Counter (24 f): plain timelines, each with its own shove montage so the scenario sees which one plays
#   MD_Test_Charge        Kind Phased, Behaviour UGSTN_GA_TestCharge (C++ test graph), phases Carica / Rilascio / RilascioPieno, ChargeFrames 30,
#                         FullChargeDamageMul 1.4, variables Charged, DamagePct, Released
#   MD_Test_StanceCounter Behaviour UGSTN_GA_TestAttack, TL_Test_P2Counter
#   MD_Test_Stance        Kind Stance, Behaviour UGSTN_GA_StanceBase, phases Entra / Loop, stance move Command.Attack.Neutral -> MD_Test_StanceCounter,
#                         exit on release of its button, 240 frames at most, exit when hit
#   KIT_Test_Phase2       a copy of KIT_Test_Hits made once: Command.Strong.Neutral -> MD_Test_Charge, Command.Special.Neutral -> MD_Test_Stance
#                         (the weapon WPN_Test_Hits keeps Command.Attack.Neutral -> GSTN_GA_TestHitMove: outside the stance Attack is the kit's)
#
# Headless (editor closed): UnrealEditor-Cmd <project>.uproject -run=pythonscript -script="<project>/Tools/GAS/setup_move_phase2_test.py" -unattended -nullrhi
import hashlib
import os
import shutil

import unreal

FOLDER = '/Game/GSTN/_Test/Combat'
KIT = 'KIT_Test_Phase2'
SOURCE_KIT = 'KIT_Test_Hits'
SHOVES = '/Game/Characters/UEFN_Mannequin/Animations/Interactions/Shoves'
# (timeline, frames, montage)
TIMELINES = [('TL_Test_P2Main', 10, 'M_relaxed_ragdoll_shove_stand_F_A__Montage'),
             ('TL_Test_P2Carica', 120, 'M_relaxed_ragdoll_shove_stand_L_A__Montage'),
             ('TL_Test_P2Rilascio', 24, 'M_relaxed_ragdoll_shove_stand_R_A__Montage'),
             ('TL_Test_P2RilascioPieno', 30, 'M_relaxed_ragdoll_shove_stand_R_V__Montage'),
             ('TL_Test_P2Entra', 10, 'M_relaxed_ragdoll_shove_stand_B_A__Montage'),
             ('TL_Test_P2Loop', 30, 'M_relaxed_ragdoll_shove_stand_L_V__Montage'),
             ('TL_Test_P2Counter', 24, 'M_relaxed_ragdoll_shove_stand_F_V__Montage')]
BACKUP_DIR = os.path.join(unreal.Paths.project_saved_dir(), 'Backups', 'GAS')
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'SameClass', 'setup_p2.txt')
_lines = []


def log(msg):
    _lines.append(msg)
    unreal.log(f'[setup_move_phase2_test] {msg}')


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


def _asset(name, cls):
    """(asset, created) of /Game/GSTN/_Test/Combat/<name>, created as a data asset of cls when missing"""
    path = f'{FOLDER}/{name}'
    asset = unreal.load_asset(path)
    if asset:
        return asset, False
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, cls, unreal.DataAssetFactory())
    if not asset:
        raise RuntimeError(f'could not create {path}')
    return asset, True


def run():
    del _lines[:]
    dirty_at_start = {p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()}
    lib = unreal.GSTN_TestMovePhase2Library
    try:
        tl = {}
        for name, frames, montage in TIMELINES:
            asset, created = _asset(name, unreal.GSTN_CombatTimeline)
            m = unreal.load_asset(f'{SHOVES}/{montage}')
            if not m:
                log(f'ERROR: montage {montage} not found (sample content missing in this checkout?)')
                return False
            _save(f'{FOLDER}/{name}', asset, created, lib.fill_phase_timeline(asset, frames, m), dirty_at_start)
            tl[name] = asset

        counter, created = _asset('MD_Test_StanceCounter', unreal.GSTN_MoveDefinition)
        _save(f'{FOLDER}/MD_Test_StanceCounter', counter, created,
              lib.fill_simple_move(counter, unreal.GSTN_GA_TestAttack.static_class(), tl['TL_Test_P2Counter']), dirty_at_start)

        charge, created = _asset('MD_Test_Charge', unreal.GSTN_MoveDefinition)
        _save(f'{FOLDER}/MD_Test_Charge', charge, created,
              lib.fill_charge_move(charge, unreal.GSTN_GA_TestCharge.static_class(), tl['TL_Test_P2Main'], tl['TL_Test_P2Carica'],
                                   tl['TL_Test_P2Rilascio'], tl['TL_Test_P2RilascioPieno'], 30.0, 1.4), dirty_at_start)

        stance, created = _asset('MD_Test_Stance', unreal.GSTN_MoveDefinition)
        _save(f'{FOLDER}/MD_Test_Stance', stance, created,
              lib.fill_stance_move(stance, tl['TL_Test_P2Main'], tl['TL_Test_P2Entra'], tl['TL_Test_P2Loop'], _tag('Command.Attack.Neutral'), counter, 240),
              dirty_at_start)
    except RuntimeError as e:
        log(f'ERROR: {e}')
        return False

    path = f'{FOLDER}/{KIT}'
    created = False
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        if not unreal.EditorAssetLibrary.duplicate_asset(f'{FOLDER}/{SOURCE_KIT}', path):
            log(f'ERROR: could not copy {SOURCE_KIT} to {KIT}')
            return False
        created = True
    kit = unreal.load_asset(path)
    same = unreal.GSTN_TestSameClassChainLibrary
    changed = same.bind_kit_command_to_move(kit, _tag('Command.Strong.Neutral'), charge)
    changed = same.bind_kit_command_to_move(kit, _tag('Command.Special.Neutral'), stance) or changed
    _save(path, kit, created, changed, dirty_at_start)
    log('kit bindings: ' + same.describe_kit_bindings(kit))

    for p in [f'{FOLDER}/{n}' for n, _f, _m in TIMELINES] + [f'{FOLDER}/{n}' for n in ('MD_Test_StanceCounter', 'MD_Test_Charge', 'MD_Test_Stance', KIT)]:
        f = _file_of(p)
        log(f'hash {hashlib.sha256(open(f, "rb").read()).hexdigest()[:16] if os.path.exists(f) else "missing"} {p}')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w') as fh:
        fh.write('\n'.join(_lines) + '\n')
    return True


if __name__ == '__main__':
    run()
