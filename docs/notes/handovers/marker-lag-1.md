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

ESITO: (da compilare dopo la prova sul fisso)
SUBAGENTI: 0 (sessioni Remote Control sul fisso)
COSTO: (da compilare)
