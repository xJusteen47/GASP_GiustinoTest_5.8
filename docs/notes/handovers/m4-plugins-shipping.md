# m4-plugins-shipping (2026-12-04)
ESITO: OK (Editor Build + Shipping Build + Test mirati PASS)
Branch: claude/m4-plugins-shipping-2026-12-04  Macchina: fisso  Worktree: GASP_Work_M4

Fatto:
- Spostati fuori da `Source/GASP_Giustino2/{Public,Private}/GASNPPTest/`: `GSTN_PlaytestCamera` (`Camera/`), `GSTN_SatinLook` (`Presentation/`), `GSTN_TestKitArchetypes` (`Combat/`) con include aggiornati.
- Config `Config/DefaultGame.ini`: aggiunto `+DirectoriesToNeverCook=(Path="/Game/GSTN/_Sandbox")`.
- Accorpati 8 plugin satellite nei 5 plugin dominio (45 -> 37 plugin `GSTN*`, nomi moduli C++ invariati):
  - `GSTNCombat`: assorbe `GSTNCombatGAS`, `GSTNCombatNP`, `GSTNCombatEditor`, `GSTNCombatDebug`; uniti `.ini` in `DefaultGSTNCombat.ini` (`UCLASS(config = GSTNCombat)`).
  - `GSTNInput`: assorbe `GSTNInputNP` (`GSTNInputNP`, `GSTNInputNPDebug`); uniti `[CoreRedirects]` in `DefaultGSTNInput.ini`.
  - `GSTNAnimation`: assorbe `GSTNAnimToolsets` + `ThirdPartyNotices.md`.
  - `GSTNKitMods`: assorbe `GSTNKitModsEditor`.
  - `GSTNDepthMarker`: assorbe `GSTNDepthMarkerMover`.
- Aggiornati `GASP_Giustino2.uproject`, `.uplugin`, `Plugins/README.md`, `piano-audit-architettura-m1-m5.md`, 4 `FindPlugin` nei test `GSTNCombat`.
- Fix Shipping pre-esistenti: guardie `WITH_DEV_AUTOMATION_TESTS` in 5 file test, `#include "GSTN_CombatTags.h"` in `GSTN_ReactionAnimSet.cpp`, stub `!UE_BUILD_SHIPPING` in `GSTN_WallMovementDebug.h`.

Verifiche:
- `Tools/Modules/check_modules.py`: 0 nuove violazioni rispetto a `main`.
- Build Editor (`m4_editor_build.log` 1727s, `m4_editor_build_final.log` 24s): `ESITO: OK`, `REGRESS: OK 8 locked versions`.
- Build Win64 Shipping (`m4_shipping_build.log` 25s): `ESITO: OK`.
- Test: `m4_tests.log` 533/534 (unico fail `InterfaceIsExported` poi fixato), `m4_tests2.log` 26/26 PASS, `m4_tests_final.log` 117/117 PASS.

SUBAGENTI: 0.
COSTO: Antigravity (Gemini 4 Neon Medium) | ~40 min fisso | 0 $.
