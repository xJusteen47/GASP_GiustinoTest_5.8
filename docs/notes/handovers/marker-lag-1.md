# Indicatore piedi "laggante" (marker-lag-1, 2026-12-01). Branch `claude/project-thread-gmgqgm` da main ca73d508

## Diagnosi (misura sul fisso, PIE L_Test_Hub, 69 e 98 fps; dati in `_scratch\marker-lag\` sul fisso)
- A terra il marker e' nascosto (per design): il ritardo si vede solo in aria.
- Nessun ritardo continuo: marker = radice presentata di Mover (= greybox = osso root) in 70-74 frame su 78. Ordine dei tick giusto
  (NP finalizza in OnWorldPreActorTick, il subsystem gira in OnWorldPostActorTick). Smoothing di Mover non c'entra.
- Scatti: `RefreshMarker` ramo R3 ("hits wait for the footprint"): con hit nuovi su una superficie diversa lanciava il footprint e faceva
  `return` prima di calcolare `Marker.Result`, quindi `DriveMarker` ridisegnava il risultato del frame prima. Un frame indietro a ogni cambio
  di superficie e a frame alterni sopra un bordo (EDGE_HOLD): 4-8 cm a ~90 fps, 190 cm dopo un hitch di 0,4 s.
- Non c'entra la radice unica hitbox/hurtbox (il marker legge GetPresentedTransform, non il corpo).

## Fix
Nel ramo R3 il frame non ritorna: gli hit restano in attesa del footprint e il frame gira come un frame tra due tracce (piano salvato
riproiettato sui piedi di questo frame).

## Prova sul fisso (_ue59, 7338b224)
Build OK, GSTNDepthMarker.* 71/71. In aria, partenza y 150 (bordi e cambi di piano): marker - radice presentata 0,00 cm in 75/75 e 72/72
frame (86 e 84 fps), 0 frame fermi, EDGE_HOLD e 7 cambi di superficie senza scatti laterali. Prima: max 5,9-8,1 cm, 4-11 frame fermi.
Dati in `_scratch\marker-lag\after\compare_before_after.txt` sul fisso.
Aperto (non legato alla fix): nei frame di hitch senza presentazione smussata il ripiego dell'adapter sta ~4 cm dalla radice.

ESITO: PASS indicatore sotto i piedi ogni frame, anche sui bordi e ai cambi di superficie
SUBAGENTI: 0 (sessioni Remote Control sul fisso)
COSTO: ~8 $ | ~20 min desktop | 0
