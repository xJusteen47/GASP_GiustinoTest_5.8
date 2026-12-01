# Spin tuning in the editor (owner 2026-12-01: "si può aumentare il tempo in cui a terra si è nello stato di spin", "si può cambiare quanti giri o gradi
# di stick nell'editor?"). Makes the project's default spin and drill tuning asset, DA_SpinDrill_Default (UGSTN_SpinDrillTuning), with the defaults of
# the tuning structs. Config/DefaultGame.ini names it as GSTN Spin and Drill > DefaultTuning, so every kit without its own tuning plays with it: open
# it in the Content Browser and change Input (stick degrees and frames), GroundSpin (HoldFrames), AirSpin, Cancel, Dive, Bore, Launch.
# Created only when missing: once it exists it is the owner's, and a rerun never writes it again.
# Dry run unless GSTN_SAVE=1 (Tools/CI/Save-Assets.ps1 sets it).
#
#   & .\Tools\CI\Save-Assets.ps1 -Script Tools\GAS\setup_spin_drill_tuning.py -Tag spin-tuning      (editor closed)
import os

import unreal

FOLDER = '/Game/GSTN/Data/SpinDrill'
NAME = 'DA_SpinDrill_Default'
ASSET = f'{FOLDER}/{NAME}'
SAVE = os.environ.get('GSTN_SAVE') == '1'


def log(msg):
    unreal.log(f'[spin_tuning] {msg}')


def main():
    if unreal.EditorAssetLibrary.does_asset_exist(ASSET):
        tuning = unreal.load_asset(ASSET)
        log(f'{ASSET} exists, left as it is: input {tuning.get_editor_property("input").export_text()} '
            f'ground {tuning.get_editor_property("ground_spin").export_text()}')
        return
    if not SAVE:
        log(f'dry run: would create {ASSET}')
        return
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.GSTN_SpinDrillTuning)
    tuning = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.GSTN_SpinDrillTuning, factory)
    if not tuning:
        log(f'ERROR: could not create {ASSET}')
        return
    unreal.EditorAssetLibrary.save_asset(ASSET, only_if_is_dirty=False)
    log(f'created {ASSET}: input {tuning.get_editor_property("input").export_text()} ground {tuning.get_editor_property("ground_spin").export_text()}')


main()
