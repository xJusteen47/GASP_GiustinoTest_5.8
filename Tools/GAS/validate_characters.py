# Runs Data Validation (the GSTN combat validators included) on every asset under /Game/GSTN/Characters, headless, and writes the findings.
# Output: Saved/MoveMigration/validate_characters.txt ("<severity> <asset>: <message>", then the counts). Move-as-asset phase 4 runs it after the
# migration: the move assets, the extracted timelines and the rebound kits must have no error.
# Gate (Tools/CI/Run-Timed.ps1 -Preset Validate sets VC_GATE=1, roadmap #139 P1): an asset with errors that is not listed in
# Tools/CI/validate-baseline.txt (known errors, each with its issue) fails the run; the last line is "ESITO: OK|FAIL ..." and the editor quits.
# A baseline entry whose asset is clean again is reported, so the list only shrinks.
import os

import unreal

ROOT = os.environ.get('VC_ROOT', '/Game/GSTN/Characters')
OUT = os.environ.get('VC_OUT') or os.path.join(unreal.Paths.project_saved_dir(), 'MoveMigration', 'validate_characters.txt')

registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
assets = registry.get_assets_by_path(ROOT, recursive=True)
subsystem = unreal.get_editor_subsystem(unreal.EditorValidatorSubsystem)
settings = unreal.ValidateAssetsSettings()
settings.set_editor_property('skip_excluded_directories', False)
settings.set_editor_property('show_if_no_failures', False)
settings.set_editor_property('validation_usecase', unreal.DataValidationUsecase.MANUAL)
lines = []
errors = warnings = 0
with_errors = []
for asset in assets:
    ret = subsystem.validate_assets_with_settings([asset], settings)
    results = ret[1] if isinstance(ret, tuple) else ret
    name = str(asset.package_name)
    n_err = results.get_editor_property('num_invalid')
    n_warn = results.get_editor_property('num_warnings')
    if n_err or n_warn:
        lines.append(f'{"ERROR" if n_err else "WARN "} {name}: invalid={n_err} warnings={n_warn}')
    if n_err:
        with_errors.append(name)
    errors += 1 if n_err else 0
    warnings += n_warn
lines.append(f'assets {len(assets)}, with errors {errors}, warnings {warnings}')
os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, 'w', encoding='utf-8') as fh:
    fh.write('\n'.join(lines) + '\n')
unreal.log(f'[validate_characters] {lines[-1]} -> {OUT}')

if os.environ.get('VC_GATE') == '1':
    base_path = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Tools', 'CI', 'validate-baseline.txt')
    known = set()
    if os.path.exists(base_path):
        for row in open(base_path, encoding='utf-8'):
            row = row.split('#', 1)[0].strip()
            if row:
                known.add(row)
    new = [n for n in with_errors if n not in known]
    fixed = sorted(n for n in known if n.startswith(ROOT) and n not in with_errors)
    for n in new:
        unreal.log(f'[validate_characters] NEW ERROR {n}')
    for n in fixed:
        unreal.log(f'[validate_characters] baseline entry clean again (remove it): {n}')
    verdict = 'OK' if not new else 'FAIL'
    unreal.log(f'ESITO: {verdict} validate {ROOT}: {len(with_errors)} assets with errors, {len(new)} new, {len(with_errors) - len(new)} known '
               f'(baseline {len(known)}, {len(fixed)} clean again), warnings {warnings}; report {OUT}')
    unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
