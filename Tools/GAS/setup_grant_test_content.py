# Grant sets G2 (docs/notes/plans/grant-set.md): the test grant set a held object gives its holder, as hub content (no Blueprint wiring).
# Run headless (editor closed): UnrealEditor-Cmd <uproject> -run=pythonscript -script="<this file>"   or   import setup_grant_test_content as g; g.run()
# Writes /Game/GSTN/_Test/Combat/GS_Test_JetBox (UGSTN_GrantSet, identity Grant.Test.JetBox, listed in DefaultGame.ini WorldGrantSets):
#   Effects   UGSTN_GE_GrantMovement with 3 extra air jumps (a quadruple jump on a kit with one) and gravity x0.5 on rise, cut and fall
#   Bindings  Command.Special.Neutral -> UGSTN_GA_AimedHitscanShot (the object shoots; +50 over the kit's special while held)
# Spawn it with: gstn.Held.Spawn 0 120 Grant=Grant.Test.JetBox. Every number is a placeholder for the playtest: change JETBOX below or the
# asset and rerun (a rerun rewrites the set's fields).
# Output: Saved/Logs/grants/setup_grant_test.log, at most 5 printed lines.
import os

import unreal

DIR = '/Game/GSTN/_Test/Combat'
NAME = 'GS_Test_JetBox'
JETBOX = {
    'tag': 'Grant.Test.JetBox',
    'air_jumps': 3.0,
    'gravity_scale': 0.5,
    'shot_command': 'Command.Special.Neutral',
}

_lines = []


def log(msg):
    _lines.append(msg)


def _tag(name):
    tag = unreal.GameplayTag()
    tag.import_text(f'(TagName="{name}")')
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        log(f'ERROR: tag {name} is not registered')
    return tag


def _asset():
    path = f'{DIR}/{NAME}'
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    if not unreal.EditorAssetLibrary.does_directory_exist(DIR):
        unreal.EditorAssetLibrary.make_directory(DIR)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, DIR, unreal.GSTN_GrantSet, unreal.DataAssetFactory())
    log(f'created {path}' if asset else f'ERROR: could not create {path}')
    return asset


def run():
    del _lines[:]
    asset = _asset()
    if asset:
        asset.set_editor_property('grant_tag', _tag(JETBOX['tag']))
        by_caller = unreal.Map(unreal.GameplayTag, float)
        by_caller[_tag('Combat.SetByCaller.Grant.AirJumps')] = JETBOX['air_jumps']
        by_caller[_tag('Combat.SetByCaller.Grant.GravityScale')] = JETBOX['gravity_scale']
        effect = unreal.GSTN_GrantEffect()
        effect.set_editor_property('effect', unreal.GSTN_GE_GrantMovement)
        effect.set_editor_property('set_by_caller', by_caller)
        asset.set_editor_property('effects', [effect])
        binding = unreal.GSTN_AbilityBinding()
        binding.set_editor_property('command', _tag(JETBOX['shot_command']))
        binding.set_editor_property('ability', unreal.GSTN_GA_AimedHitscanShot)
        asset.set_editor_property('bindings', [binding])
        unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
        log(f'{NAME}: {JETBOX}')
    path = os.path.join(unreal.Paths.project_saved_dir(), 'Logs', 'grants', 'setup_grant_test.log')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w') as f:
        f.write('\n'.join(_lines) + '\n')
    for line in [l for l in _lines if 'WARNING' in l or 'ERROR' in l][:4] + [(_lines[-1] if _lines else 'nothing done')[:300]]:
        print(line)
    return asset.get_path_name() if asset else None


if __name__ == '__main__':
    run()
