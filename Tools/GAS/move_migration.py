# Move-as-asset phase 4: the migration tool of the editor module (UGSTN_MoveMigrationLibrary), headless.
#   MM_MODE    Inventory | FrameTable | Migrate
#   MM_OUT     the report / CSV to write (default Saved/MoveMigration/<mode>.txt)
#   MM_PLAN    Migrate: the plan (default Tools/GAS/move_migration_plan.json)
#   MM_DRYRUN  1 = Migrate saves nothing and writes what it would do
# UnrealEditor-Cmd <project>.uproject -run=pythonscript -script=<project>/Tools/GAS/move_migration.py -unattended -nullrhi
# Inventory: the facts of every GA_ under /Game/GSTN/Characters. FrameTable: what every binding of every kit under Characters and _Sandbox plays
# (frames, cancels, hitboxes, the hash of the data) and each kit's compiled table checksum: run it before and after a migration and compare.
import os

import unreal

mode = os.environ.get('MM_MODE', 'Inventory')
out = os.environ.get('MM_OUT') or os.path.join(unreal.Paths.project_saved_dir(), 'MoveMigration', mode + '.txt')
plan = os.environ.get('MM_PLAN') or os.path.join(unreal.Paths.project_dir(), 'Tools', 'GAS', 'move_migration_plan.json')
dry = os.environ.get('MM_DRYRUN', '1') == '1'
os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
unreal.AssetRegistryHelpers.get_asset_registry().search_all_assets(True)
result = unreal.GSTN_MoveMigrationLibrary.run_migration_tool(mode, os.path.abspath(out), os.path.abspath(plan), dry)
unreal.log(f'[move_migration] {mode} -> {out} result {result}')
