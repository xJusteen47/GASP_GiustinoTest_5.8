"""Locomotion profiles as Blueprint classes (owner 2026-11-28, card answer A: kit profiles are Blueprint children of the generic one, field
by field). Runs on the OWNER'S machine only: DA_Locomotion_Default is owner-local (Tools/CI/protected-paths.json) and its values are the
owner's tuning, so no other machine may produce the converted assets.

What it does (idempotent; a class that already exists keeps its values, a kit already on a class is left alone):
  1. BP_Locomotion_Default, a Blueprint class with parent GSTN_LocomotionProfile, gets every value of DA_Locomotion_Default.
  2. Every other DA_Locomotion_<X> becomes BP_Locomotion_<X>, a child of BP_Locomotion_Default. Only the top-level groups where <X>
     differs from the default are written (RunStages, Walk, Jump...): every value equal to the default stays inherited.
  3. Every kit (GSTN_PrimaryKitDefinition under /Game/GSTN) with a locomotion entry gets ProfileClass:
       on DA_Locomotion_<X>                          -> BP_Locomotion_<X>
       on DA_Locomotion_Default, in Characters/<C>/  -> BP_Locomotion_<C>, an empty child made for it (unless DA_Locomotion_<C> exists)
       anything else                                 -> BP_Locomotion_Default
     The old Profile asset reference stays as the fallback (FGSTN_LocomotionKitExtension::ResolveProfile).
  The DA_Locomotion_* assets are not deleted.

Check of the engine's inheritance on disk (two runs, two processes: the second one loads what the first saved):
  LOCO_PHASE=check1  makes _Check/BP_LocoCheck_Parent and its child, the child overrides stage slot 1's MaxSpeed, both saved; then the parent's
                     Stages[0].MaxSpeed and Jump height change and only the parent is saved again
  LOCO_PHASE=check2  loads the child: it must show the parent's new Stages[0].MaxSpeed and height (inherited) and its own Stages[1]
                     (overridden); deletes the _Check folder
Headless (editor closed):
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<project>/Tools/GAS/locomotion_profile_classes.py"
Report: Saved/LocomotionClasses/<phase>.txt and one summary line (ESITO: OK / ESITO: FAIL).
"""
import os
import re
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gstn_content as gc  # noqa: E402

L = unreal.GSTN_PropertyTextLibrary
EAL = unreal.EditorAssetLibrary
FOLDER = gc.LOCOMOTION_DATA
CHECK_FOLDER = FOLDER + '/_Check'
DEFAULT_DA = FOLDER + '/DA_Locomotion_Default'
DEFAULT_BP = FOLDER + '/BP_Locomotion_Default'
# The profile's top-level groups (C++ names, as GSTN_PropertyTextLibrary takes them)
GROUPS = ['RunStages', 'SpeedProperties', 'AccelerationProperties', 'TurningProperties', 'BrakeProperties', 'AirSpeedProperties',
          'AirControlProperties', 'AnalogWalk', 'JumpDesigner']


def _cdo(bp):
    return unreal.get_default_object(bp.generated_class())


def _class_path(asset_path):
    name = asset_path.rsplit('/', 1)[1]
    return '%s.%s_C' % (asset_path, name)


def _make_class(asset_path, parent_class):
    """The Blueprint at asset_path, created with parent_class when missing. Returns (blueprint, created)"""
    if EAL.does_asset_exist(asset_path):
        return unreal.load_asset(asset_path), False
    folder, name = asset_path.rsplit('/', 1)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', parent_class)
    bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Blueprint, factory)
    return bp, True


def _compile_save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return EAL.save_loaded_asset(bp, False)


def _copy_groups(source, target_cdo, only_if_differs_from=None):
    """Writes source's groups on target_cdo; with only_if_differs_from, only the groups where source differs from it"""
    written = []
    for group in GROUPS:
        text = L.get_property_text(source, group)
        if only_if_differs_from is not None and text == L.get_property_text(only_if_differs_from, group):
            continue
        # Written as a Python value, never as text: the export text left out some values (Skid.MinStage 0, desktop 2026-11-29), so
        # importing it kept the C++ default of the target for those fields. A Python struct value carries every field
        snake = re.sub(r'(?<!^)(?=[A-Z])', '_', group).lower()
        target_cdo.set_editor_property(snake, source.get_editor_property(snake))
        if L.get_property_text(target_cdo, group) != text:
            raise RuntimeError('%s: %s differs from the source after the copy' % (target_cdo.get_name(), group))
        written.append(group)
    # The run stages live in fixed slots (field-by-field inheritance; a list would be saved whole). Every slot is copied: a slot equal to
    # the parent's is not saved by the child, so it stays inherited. The source asset moved its old list into the slots when it loaded
    target_cdo.copy_stages_from(source)
    if only_if_differs_from is None or any(source.get_stage(i).export_text() != only_if_differs_from.get_stage(i).export_text() for i in range(6)) \
            or source.get_editor_property('stage_count') != only_if_differs_from.get_editor_property('stage_count'):
        written.append('Stages')
    return written


def _set_kit_class(text, class_path):
    """The kit's Extensions text with ProfileClass set on its locomotion entry (None when the kit has no entry)"""
    start = text.find('GSTN_LocomotionKitExtension(')
    if start < 0:
        return None
    open_at = start + len('GSTN_LocomotionKitExtension')
    depth, end = 0, -1
    for i in range(open_at, len(text)):
        if text[i] == '(':
            depth += 1
        elif text[i] == ')':
            depth -= 1
            if depth == 0:
                end = i
                break
    if end < 0:
        return None
    inner = text[open_at + 1:end]
    inner = re.sub(r'ProfileClass=(None|"[^"]*"|[^,)]*),?', '', inner).strip(',')
    inner = 'ProfileClass="%s"' % class_path + (',' + inner if inner else '')
    return text[:open_at + 1] + inner + text[end:]


def _kit_profile_name(text):
    m = re.search(r'GSTN_LocomotionKitExtension\([^)]*?Profile="?[^"]*?/(DA_Locomotion_\w+)\.', text)
    return m.group(1) if m else None


def _has_class(text):
    m = re.search(r'GSTN_LocomotionKitExtension\([^)]*?ProfileClass=("?)([^,)"]*)', text)
    return bool(m and m.group(2) and m.group(2) != 'None')


def convert(lines):
    if not EAL.does_asset_exist(DEFAULT_DA):
        raise RuntimeError('%s is missing: run this on the owner\'s machine' % DEFAULT_DA)
    default_da = unreal.load_asset(DEFAULT_DA)
    default_bp, created = _make_class(DEFAULT_BP, unreal.GSTN_LocomotionProfile)
    if created:
        lines.append('BP_Locomotion_Default: created, groups %s' % ', '.join(_copy_groups(default_da, _cdo(default_bp))))
        lines.append('  save %s' % _compile_save(default_bp))
    else:
        lines.append('BP_Locomotion_Default: exists, left alone')
    default_class = default_bp.generated_class()

    # 2. one child per other profile asset
    targets = {}
    for path in EAL.list_assets(FOLDER, recursive=False, include_folder=False):
        name = path.rsplit('/', 1)[1].split('.')[0]
        if not name.startswith('DA_Locomotion_') or name == 'DA_Locomotion_Default':
            continue
        suffix = name[len('DA_Locomotion_'):]
        bp_path = FOLDER + '/BP_Locomotion_' + suffix
        bp, created = _make_class(bp_path, default_class)
        if created:
            written = _copy_groups(unreal.load_asset(FOLDER + '/' + name), _cdo(bp), only_if_differs_from=default_da)
            lines.append('BP_Locomotion_%s: child of the default, own groups: %s; save %s'
                         % (suffix, ', '.join(written) or 'none (all inherited)', _compile_save(bp)))
        else:
            lines.append('BP_Locomotion_%s: exists, left alone' % suffix)
        targets[name] = bp_path

    # 3. the kits
    kits = 0
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in registry.get_assets_by_path(gc.GSTN, recursive=True):
        if str(data.asset_class_path.asset_name) != 'GSTN_PrimaryKitDefinition':
            continue
        kit = data.get_asset()
        text = L.get_property_text(kit, 'Extensions')
        if 'GSTN_LocomotionKitExtension(' not in text:
            continue
        if _has_class(text):
            lines.append('%s: already on a class, left alone' % kit.get_name())
            continue
        profile = _kit_profile_name(text)
        package = str(data.package_name)
        char = re.match(r'^/Game/GSTN/Characters/(\w+)/', package)
        if profile and profile in targets:
            bp_path = targets[profile]
        elif char and 'DA_Locomotion_' + char.group(1) not in targets:
            bp_path = FOLDER + '/BP_Locomotion_' + char.group(1)
            bp, created = _make_class(bp_path, default_class)
            if created:
                lines.append('BP_Locomotion_%s: empty child of the default (every value inherited); save %s' % (char.group(1), _compile_save(bp)))
            targets['_char_' + char.group(1)] = bp_path
        else:
            bp_path = DEFAULT_BP
        new_text = _set_kit_class(text, _class_path(bp_path))
        if not new_text or not L.set_property_text(kit, 'Extensions', new_text) or not _has_class(L.get_property_text(kit, 'Extensions')):
            lines.append('%s: FAILED to set ProfileClass (text %s)' % (kit.get_name(), text[:200]))
            continue
        lines.append('%s: %s -> %s; save %s' % (kit.get_name(), profile or 'no asset', bp_path.rsplit('/', 1)[1], EAL.save_loaded_asset(kit, False)))
        kits += 1
    return 'locomotion_profile_classes: %d kits moved to profile classes' % kits


def _stage_speed(cdo, index):
    return float(cdo.get_stage(index).get_editor_property('max_speed'))


def _set_stage_speed(cdo, index, value):
    stage = cdo.get_stage(index)
    stage.set_editor_property('max_speed', value)
    if not cdo.set_stage(index, stage):
        raise RuntimeError('set_stage %d refused' % index)


def _delete_check_folder():
    # Headless, delete_directory alone left the two Blueprints on disk (laptop 2026-11-29): the assets go first, child before parent
    for name in ('BP_LocoCheck_Child', 'BP_LocoCheck_Parent'):
        path = CHECK_FOLDER + '/' + name
        if EAL.does_asset_exist(path):
            EAL.delete_asset(path)
    if EAL.does_directory_exist(CHECK_FOLDER):
        EAL.delete_directory(CHECK_FOLDER)


def check1(lines):
    _delete_check_folder()
    parent, _ = _make_class(CHECK_FOLDER + '/BP_LocoCheck_Parent', unreal.GSTN_LocomotionProfile)
    _compile_save(parent)
    child, _ = _make_class(CHECK_FOLDER + '/BP_LocoCheck_Child', parent.generated_class())
    _set_stage_speed(_cdo(child), 1, 777.0)
    lines.append('child Stages[1].MaxSpeed 777 (own); save %s' % _compile_save(child))
    pcdo = _cdo(parent)
    _set_stage_speed(pcdo, 0, 333.0)
    jd = pcdo.get_editor_property('jump_designer')
    jd.set_editor_property('full_jump_height', 222.0)
    pcdo.set_editor_property('jump_designer', jd)
    lines.append('parent Stages[0].MaxSpeed 333, FullJumpHeight 222, saved alone: %s' % _compile_save(parent))
    return 'locomotion_profile_classes check1: written, now run LOCO_PHASE=check2 in a new process'


def check2(lines):
    child = unreal.load_asset(CHECK_FOLDER + '/BP_LocoCheck_Child')
    cdo = _cdo(child)
    s0, s1 = _stage_speed(cdo, 0), _stage_speed(cdo, 1)
    height = cdo.get_editor_property('jump_designer').get_editor_property('full_jump_height')
    ok = abs(s0 - 333.0) < 0.01 and abs(s1 - 777.0) < 0.01 and abs(height - 222.0) < 0.01
    lines.append('child after reload: Stages[0] %.1f (want 333, inherited), Stages[1] %.1f (want 777, own), height %.1f (want 222, inherited)'
                 % (s0, s1, height))
    _delete_check_folder()
    return 'locomotion_profile_classes check2: ' + ('inheritance on disk OK' if ok else 'INHERITANCE BROKEN')


def run():
    phase = os.environ.get('LOCO_PHASE', 'convert')
    lines = []
    ok = True
    try:
        summary = {'convert': convert, 'check1': check1, 'check2': check2}[phase](lines)
        ok = 'FAILED' not in '\n'.join(lines) and 'BROKEN' not in summary
    except Exception as e:  # noqa: BLE001 (the report must say what broke)
        summary = 'locomotion_profile_classes %s: error %s' % (phase, e)
        ok = False
    out_dir = os.path.join(unreal.Paths.project_saved_dir(), 'LocomotionClasses')
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, phase + '.txt'), 'w') as f:
        f.write('\n'.join(lines + [summary]) + '\n')
    unreal.log(summary)
    print(summary)
    print('ESITO: %s' % ('OK' if ok else 'FAIL'))


if __name__ == '__main__':
    run()
