# NP 60 Hz: build, test e harness sul fisso (2026-11-28)

Branch `claude/project-thread-igwt8a`, worktree `GASP_Giustino2_wt60hz` sul fisso. Il codice 60 Hz (2f5f3f5a, PATCHES.md §6) era scritto nel cloud e mai compilato.

- Build: 2 errori corretti e pushati. f5bbf3c7: UHT accetta solo un letterale come default di UFUNCTION (`GSTN_SDIMath.h`), quindi c'è un letterale 1/60 più uno static_assert uguale a `FGSTN_SimRate::StepSeconds`. 1eddcc9b: `ServerFrame` non dichiarato nella trace di NetRecv SP (`NetworkPredictionSerialization.h`). Poi `ESITO: OK` (`Saved/Logs/ci/build.log`, `Run-Timed.ps1 -Preset Build`); restano solo i vecchi warning C4996 del fork.
- Test (`Saved/Logs/ci/test.log.ue.log`, `Check-TestLog.ps1`): 1978 ok e 7 fail, tutti test con le attese a 62.5 Hz. e08a16fa (coordinatore) li aggiorna. Il rerun dei 6 gruppi dà 13/13 PASS (`Saved/Logs/ci/test2.log.ue.log`). SimClock, LagComp e Editor.Settings erano già PASS.
- Harness (`Saved/Logs/ci/harness.log`, report in `Saved/NP60/report.txt`): dedicated + 2 client, net(60,15,2), abilities / forced_rollback / server_dash / combat_spike, CMP 16/16 OK, ~1080 tick in ~18 s. Il driver `Saved/NP60/np60_driver.py` non è committato: quello di serie (`m3_suite_driver.py`) aspetta 3 pawn per mondo e col dedicated non parte. SUITE_DEFAULT completo non eseguito.
- Lezione: prima di avviare un editor si legge `_ue59/IN-USO.txt`, anche da un worktree separato. Io ho controllato solo i processi: due editor insieme hanno finito la memoria e hanno fatto crashare l'editor di jolt.

ESITO: PASS build, test e harness rete del 60 Hz esatto passano sul fisso (2 fix di compilazione)
SUBAGENTI: 0
COSTO: ~4 $ | ~25 min desktop | 0
