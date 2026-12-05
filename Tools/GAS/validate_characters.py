# Runs Data Validation (the GSTN combat validators included) on every asset under /Game/GSTN/Characters, headless, and writes the findings.
# Output: Saved/MoveMigration/validate_characters.txt ("<severity> <asset>: <message>", then the counts). Move-as-asset phase 4 runs it after the
# migration: the move assets, the extracted timelines and the rebound kits must have no error.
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
for asset in assets:
    ret = subsystem.validate_assets_with_settings([asset], settings)
    results = ret[1] if isinstance(ret, tuple) else ret
    name = str(asset.package_name)
    n_err = results.get_editor_property('num_invalid')
    n_warn = results.get_editor_property('num_warnings')
    if n_err or n_warn:
        lines.append(f'{"ERROR" if n_err else "WARN "} {name}: invalid={n_err} warnings={n_warn}')
    errors += 1 if n_err else 0
    warnings += n_warn
lines.append(f'assets {len(assets)}, with errors {errors}, warnings {warnings}')
os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, 'w', encoding='utf-8') as fh:
    fh.write('\n'.join(lines) + '\n')
unreal.log(f'[validate_characters] {lines[-1]} -> {OUT}')
