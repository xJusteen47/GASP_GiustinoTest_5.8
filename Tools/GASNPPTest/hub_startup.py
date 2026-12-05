# Project Python startup script (Config/DefaultEngine.ini, PythonScriptPluginSettings.StartupScripts): turns on the test hub's automation, so a
# designer only opens L_Test_Hub and presses Play (test_hub.auto_start). Never fails the editor start: a problem is logged as a warning.
import os
import sys

import unreal

# UX-3 flicker isolation (suspect 1): GSTN_HUB_STARTUP=0 in the environment of the editor turns the hub automation (its slate watcher, the
# Debug Options window it opens from the pad) off for that editor session
if os.environ.get('GSTN_HUB_STARTUP', '1') == '0':
    unreal.log('[hub_startup] off (GSTN_HUB_STARTUP=0)')
else:
    try:
        here = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Tools', 'GASNPPTest')
        if here not in sys.path:
            sys.path.insert(0, here)
        import test_hub
        unreal.log(f'[hub_startup] {test_hub.auto_start()}')
    except Exception as e:   # noqa: BLE001
        unreal.log_warning(f'[hub_startup] test hub automation off: {e!r}')
    # The minion arena (L_Test_Minions): its own watcher, it acts only on a Play in that level
    try:
        import minion_arena
        unreal.log(f'[hub_startup] {minion_arena.auto_start()}')
    except Exception as e:   # noqa: BLE001
        unreal.log_warning(f'[hub_startup] minion arena automation off: {e!r}')
