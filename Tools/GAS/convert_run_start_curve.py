"""Run start stamp -> run start curve (owner 2026-12-04: "the stamp is unintuitive and inflexible, give me a curve").

Every locomotion profile (the BP_Locomotion_* classes and the old DA_Locomotion_* data assets under /Game/GSTN/Data/Locomotion) whose run start
still uses the legacy stamp numbers (RunStages > Legacy > Run Start Stamp > Legacy Stamp Frames > 0, no curve keys) gets the equivalent flat curve
(UGSTN_LocomotionProfile::TryConvertRunStartStampToCurve): the same frames at the same acceleration fraction, the legacy frames cleared. The
simulation runs the same start before and after; from then on the start is edited as a curve (RunStages > Start Curve).

Not needed for the game to work: a profile not converted keeps running its stamp exactly as before (FGSTN_RunStartStampTuning reads the legacy
numbers while the curve has no keys). Run it when the curve should become the thing to edit.

Order: a parent class before its children, so a child that only inherited the stamp ends up equal to its parent (nothing saved for it) and a
child with its own stamp gets its own curve. Runs on the OWNER'S machine (DA_Locomotion_Default and his tuning are owner-local).

  CURVE_MODE=dump  (default) only writes the report: which profiles have a stamp, which a curve
  CURVE_MODE=write converts and saves (or GSTN_SAVE=1, set by Tools/CI/Save-Assets.ps1)
Headless (editor closed):
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<project>/Tools/GAS/convert_run_start_curve.py" -unattended -nullrhi
Report: Saved/RunStages/convert_run_start_curve.txt and one summary line (ESITO: OK / ESITO: FAIL).
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gstn_content as gc  # noqa: E402

EAL = unreal.EditorAssetLibrary
FOLDER = gc.LOCOMOTION_DATA


def _describe(profile):
    stamp = profile.get_editor_property('run_stages').get_editor_property('start_stamp')
    keys = profile.get_run_start_curve_keys()
    if keys:
        return 'curve %s ramp_after=%s stick_min=%.2f max_start_speed=%.0f' % (
            ' '.join('(%g, %.3f)' % (k.x, k.y) for k in keys), stamp.get_editor_property('stage_ramp_after'),
            stamp.get_editor_property('stick_min'), stamp.get_editor_property('max_start_speed'))
    frames = stamp.get_editor_property('frames')
    if frames > 0:
        return 'legacy stamp frames=%d accel_fraction=%.3f' % (frames, stamp.get_editor_property('accel_fraction'))
    return 'off (no curve, no stamp)'


def _profiles():
    """(depth, name, owner to save, profile object): Blueprint classes by inheritance depth, then data assets"""
    out = []
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in registry.get_assets_by_path(FOLDER, recursive=True):
        asset = data.get_asset()
        if isinstance(asset, unreal.Blueprint):
            cls = asset.generated_class()
            if not cls or not unreal.MathLibrary.class_is_child_of(cls, unreal.GSTN_LocomotionProfile):
                continue
            name = str(data.asset_name)
            # BP_Locomotion_Default is the root of every kit's class (Tools/GAS/locomotion_profile_classes.py)
            depth = 0 if name == 'BP_Locomotion_Default' else 1
            out.append((depth, name, asset, unreal.get_default_object(cls)))
        elif isinstance(asset, unreal.GSTN_LocomotionProfile):
            out.append((2, str(data.asset_name), asset, asset))
    return sorted(out, key=lambda e: (e[0], e[1]))


def run():
    write = os.environ.get('CURVE_MODE', 'dump') == 'write' or os.environ.get('GSTN_SAVE') == '1'
    lines, converted, failed = [], 0, 0
    for _depth, name, owner, profile in _profiles():
        before = _describe(profile)
        if not write:
            lines.append('%s: %s' % (name, before))
            continue
        if profile.try_convert_run_start_stamp_to_curve():
            if isinstance(owner, unreal.Blueprint):
                unreal.BlueprintEditorLibrary.compile_blueprint(owner)
            saved = EAL.save_loaded_asset(owner, False)
            converted += 1
            failed += 0 if saved else 1
            lines.append('%s: %s -> %s; save %s' % (name, before, _describe(profile), 'ok' if saved else 'FAILED'))
        else:
            lines.append('%s: %s (left alone)' % (name, before))
    summary = 'convert_run_start_curve: %d profiles converted%s; details in Saved/RunStages/convert_run_start_curve.txt' % (
        converted, '' if write else ' (dump)')
    out_dir = os.path.join(unreal.Paths.project_saved_dir(), 'RunStages')
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, 'convert_run_start_curve.txt'), 'w') as f:
        f.write('\n'.join(lines + [summary]) + '\n')
    unreal.log(summary)
    print(summary)
    print('ESITO: %s' % ('FAIL' if failed else 'OK'))


if __name__ == '__main__':
    run()
