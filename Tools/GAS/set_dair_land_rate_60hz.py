# One-off for the exact 60 Hz tick (owner 2026-11-28, option B "velocita' 1, frame originali a 60"): the hand-made dair landing variants
# (review rounds R2-R4, no setup script makes them) still play at 62.5 / 60 = 1.0417, the rate that showed one 60 fps clip frame per
# 62.5 Hz tick. At 60 Hz that rate is 1.0. Only rate_scale changes; a montage already at 1.0 is left untouched (not even saved).
# Run in the editor. Writes Saved/NP60/set_dair_land_rate_60hz.txt, prints at most 6 lines.
import os

import unreal

DIR = '/Game/GSTN/Characters/Overlord/Moves/DAir'
NAMES = ['AM_OverlordDAirLandHeavyR2', 'AM_OverlordDAirLandHeavyTuckR3', 'AM_OverlordDAirLandLightR2', 'AM_OverlordDAirLandLightR3',
         'AM_OverlordDAirLandLightTuckR4']
OLD_RATE = 62.5 / 60.0
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'NP60', 'set_dair_land_rate_60hz.txt')


def run():
    lines = []
    for name in NAMES:
        path = f'{DIR}/{name}'
        m = unreal.load_asset(path)
        if not m:
            lines.append(f'ERROR: {path} missing')
            continue
        rate = m.get_editor_property('rate_scale')
        if abs(rate - 1.0) < 1e-6:
            lines.append(f'{name}: already 1.0')
        elif abs(rate - OLD_RATE) < 1e-3:
            m.set_editor_property('rate_scale', 1.0)
            unreal.EditorAssetLibrary.save_loaded_asset(m, False)
            lines.append(f'{name}: {rate:.4f} -> 1.0')
        else:
            lines.append(f'SKIPPED {name}: rate {rate:.4f} is not the 62.5 Hz one, left alone')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w') as fh:
        fh.write('\n'.join(lines) + '\n')
    for line in lines:
        print(line)


if __name__ == '__main__':
    run()
