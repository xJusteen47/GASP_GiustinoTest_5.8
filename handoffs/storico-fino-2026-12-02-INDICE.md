# Indice dei thread (handoffs/INDICE.md)

> GENERATO da `Tools/CI/Build-Indice.py` dagli handover (`ESITO:` / `SUBAGENTI:` / `COSTO:`). Non modificare a mano: la modifica va nell'handover e il file si rigenera.

## Totale settimanale (USD stimati, solo handover con costo)

| Settimana | Thread con costo | USD |
|---|---|---|
| 2026-W49 | 13 | 71.0 |
| 2026-W48 | 120 | 638.4 |
| 2026-W47 | 68 | 692.8 |
| 2026-W45 | 1 | 6.0 |

## Thread (dal più recente)

| Data | Thread | Branch | Commit | Esito | Obiettivo | USD | Min desktop | Schema |
|---|---|---|---|---|---|---|---|---|
| 2026-12-04 | ux1-ux2-locomotion-timeline |  | 4b9266db | OK | (Editor Build + Automation Tests 13/13 PASS) | 4 |  | ERRORE |
| 2026-12-04 | m4-plugins-shipping |  | 0cda7afe | OK | (Editor Build + Shipping Build + Test mirati PASS) | 4 |  | ERRORE |
| 2026-12-04 | m3c-m42-hub-content |  | 56d58a10 | OK | (Build _ue59 + Reorg M3c/M4.2 + Test 37/37 PASS) | 4 |  | ERRORE |
| 2026-12-03 | audit-m3-debug-enemy |  | ea94912b | OK | (Build + Automation Tests 2/2 Debug + 2/2 Enemy PASS) | 4 |  | ERRORE |
| 2026-12-03 | audit-bp-arch-m1-m2 |  | 499488d3 | OK | (Build + Automation Tests 5/5 NP + 1/1 Editor PASS) | 4 |  | ERRORE |
| 2026-12-01 | wall-locomotion-1 |  | 8ec8701d | PASS | impostazioni wall nel profilo, squat e coyote del wall jump, compilati e provati in rete sul fisso | 6 | 75 | ok |
| 2026-12-01 | spin-presa-tarature |  | 16628664 | OK | build, test, asset, clip e prova in gioco; giudizio delle pose all'owner | 6 | 75 | ok |
| 2026-12-01 | marker-lag-1 |  | 7338b224 | PASS | indicatore sotto i piedi ogni frame, anche sui bordi e ai cambi di superficie | 8 | 20 | ok |
| 2026-12-01 | hit-balance-1201 |  | bde73919 | done, built and proven on the desktop. Melee moves on Ganondorf's Ultimate numbers (owner card A), every move carries a penetration | , built and proven on the desktop. Melee moves on Ganondorf's Ultimate numbers (owner card A), every move carries a penetration |  |  | ERRORE |
| 2026-12-01 | charge-coil-desktop |  | 864ad8d2 | OK | variante V9Charge creata, legata come Cr.L Aerial in KIT_Test_Playtest, coil verificato in PIE, tap uguale alla V9 | 4 | 35 | ok |
| 2026-12-01 | ads-mira-presa |  | 2f120bbb | PARZIALE | right shoulder setting done and tested; body follows the shot and crosshair fade built and PIE-run, their headless tests not run yet (stopped: owner at the desktop) |  |  | ERRORE |
| 2026-11-30 | onda-urto-j0ki75 |  | 80dd9a5c | OK | . PR #90 (contiene la PR #89 del F.Strong: unire prima la #89). Build OK sul fisso, test 12/12 (GSTNProjectile.*, GSTNCombat.Core.ChargeHold.*), setup_overlord_wave_special.py ESITO OK, asset in 84810 |  |  | ERRORE |
| 2026-11-30 | jab-crouch-stance-1 |  | 66afcd6a | jab fix written (built/tested on the desktop: see below); combat root refactor proposed, waiting for the owner. | fix written (built/tested on the desktop: see below); combat root refactor proposed, waiting for the owner. |  |  | ERRORE |
| 2026-11-30 | hitbox-tune-jab-dropkick |  | 7a762352 | PASS | hitbox di jab (Playtest, Jab1, Jab2) e dropkick tarate su base Smash, numeri del colpo invariati, test 769/769, colpi verificati in cattura | 18 |  | ERRORE |
| 2026-11-30 | gorilla-1 |  | 4a184080 | OK | , compilato e provato in PIE (listen host + 1 client, L_Test_Hub, giro finale Saved/GorillaPIE/20261130_120248). 6 punti su 7 visti, | 2 |  | ERRORE |
| 2026-11-30 | fs-overlord-k7xp3p-desktop |  | 13969804 | PASS | build, asset, test e PIE fatti; carica e spada in mano funzionano, allineamento lama/hitbox da giudicare dall'owner | 4 | 35 | ok |
| 2026-11-30 | crouch-jab-4la8p0-test |  | a9714308 | PASS | build OK, GSTNCombat 781/781, crouched-jab hitbox Z = standing 128.1, body crouches between jabs | 3 | 45 | ok |
| 2026-11-30 | combat-root-1 |  | 437affee | survey done, no code yet. SUBAGENTI: none. COSTO: small (cloud reading only). | done, no code yet. SUBAGENTI: none. COSTO: small (cloud reading only). |  |  | ERRORE |
| 2026-11-29 | salto-attacco-48pxt1-desktop |  | b4bd94f8 | OK | (build, tests, PIE and network harness all pass) | 2 |  | ERRORE |
| 2026-11-29 | jump-forgiveness-1 |  | 7ebd0330 | PARZIALE | compilato e testato sul fisso (767/768, il fail non è di questo branch), manca la prova del feel in gioco dell'owner | 5 | 25 | ok |
| 2026-11-29 | jolt-j1j2-backend |  | bcdecc3e | PASS | J1/J2 built and tested on the desktop (11/11, compare mode 0 differences on hit_basic); landscape not copied yet | 12 | 15 | ok |
| 2026-11-29 | grant-set-wr3uau |  | bef4f9b9 | PASS | grant set G1-G3 compilati, 809 test verdi, JetBox provato in rete; zaino senza prova PIE (crash preesistente) | 25 | 90 | ok |
| 2026-11-29 | flicker-lag-2 |  | 2d426267 | PASS | ring della storia combat (-12 % combat per step), resto dell'audit rimandato con motivo; harness da ripetere sul fisso | 8 | 100 | ok |
| 2026-11-29 | f8-replay-48dcuh |  | 520c8b07 | input-only replay of a 3-player listen match (DefaultLevel, 4 input-only scenarios) is bit-exact on the laptop: 8 of 8 plays OK on the final code (rounds 17-18), including frames where the old engine-frame-boundary bug triggered; tests PASS 5/5. Causes found and fixed along the way: queries outside the fixed tick (engine-frame sweep), client join offset (early and late), harness resets through Mover queued effects, end-state read-back hash, state restore through RestoreFrame, ASC grants outside the tick (unreplayable marker), BP slide transition reading the double-buffered component state, the walking Blueprint's JustLanded timer (PR #73) and the trajectory prediction writing the walking mode's MaxSpeedOverride. Open: scenarios that need server-side kits/loadouts are not replayable yet (unreplayable grants); the 1-step cap shows a separate spawn-placement difference; hit_basic and the four input-only scenarios fail their own harness checks without a loadout. | only replay of a 3-player listen match (DefaultLevel, 4 input-only scenarios) is bit-exact on the laptop: 8 of 8 plays OK on the final code (rounds 17-18), including frames where the old engine-frame- | 18 |  | ERRORE |
| 2026-11-29 | diag-reconcile-burst |  | b5c44498 | PARZIALE | root cause found and verified on the desktop (spawn on one PlayerStart; throttled offset log), fix on the branch, reset_starts still to run in PIE | 12 | 15 | ok |
| 2026-11-29 | config-audit-cleanup |  | c1638a1a | PASS | Pulizia configurazioni repo e Claude completata su claude/config-audit-cleanup senza toccare skill o regole animazione. | 0.3 |  | ERRORE |
| 2026-11-28 | render-interp-1 |  | 8eda4d9e | PASS | posa e oggetti interpolati a ogni frame (0 % frame fermi a ~100 fps); la raffica di riconciliazioni Mover in combat_spike c'e' anche su main | 30 | 3 | ok |
| 2026-11-28 | regressioni-impatti-26hd7a |  | 2defe2a2 | PARZIALE | di, spike_stats e trampolino risolti (JustLanded GASP e limite di caduta su stato simulato), 1 rollback per colpo; aperti impact_wall_mode e hit_on_wall_hit (tempismo harness) | 80 | 9 | ok |
| 2026-11-28 | np-60hz-desktop |  | 64a8b259 | PASS | build, test e harness rete del 60 Hz esatto passano sul fisso (2 fix di compilazione) | 4 | 25 | ok |
| 2026-11-28 | locomotion-ereditarieta-1 |  | 81fb1c50 | PARZIALE | codice compilato e provato sul portatile (255/255, eredità su disco OK); manca la conversione sul fisso dell'owner | 6 | 0 | ok |
| 2026-11-28 | jolt-j0-spike |  | 9cb3541a | PASS | J0 built and tested on laptop and desktop, the same hashes bit for bit | 8 | 55 | ok |
| 2026-11-28 | jolt-a1a2-lagcomp-4a |  | f3a186b6 | PASS | A1, A2, 4A built and tested on the desktop, no new reds; minion_lagcomp flaky also before 4A | 25 | 150 | ok |
| 2026-11-28 | grab-b-overlord |  | 9b5653fd | PASS | presa con B su KIT_Test_Overlord (PIE 12/12), build OK, GSTNLink 133/133 | 6 | 16 | ok |
| 2026-11-28 | flicker-lag-1 |  | 48ef19a9 | PASS | flicker spiegato (monitor HDR) e lag corretto nel fork: 52 -> 108 fps in PIE, deriva eliminata, harness senza regressioni | 25 | 240 | ok |
| 2026-11-28 | faerial-capsule-1 |  | 73a2efa7 | PASS | rotolata di rialzata del tuffo senza rimbalzo, dropkick e jab invariati | 4 | 20 | ok |
| 2026-11-28 | dash-per-stage-1128 |  | 700c5e5f | PASS | build OK, test 20/20, dash in gioco a ogni stadio; da camminata (1A) picco 59-86 % della crociera, nessun overshoot | 7 | 45 | ok |
| 2026-11-28 | aggiorna-compila-1 |  | 14dc2ff5 | PASS | script aggiorna+build scritto e provato sul fisso (clone di prova 3/3, progetto vero aggiornato e compilato) | 2 | 10 | ok |
| 2026-11-27 | docs-bibliotecario-2026-11-27 | claude/docs-bibliotecario-2026-11-27 | 2fa7edda | OK | indice, stato e rapporto aggiornati; una riga GRAVE (dair v9 pubblicata cambiata dopo il tag) e 3 decisioni per l'owner | 2.8 | 0 | ok |
| 2026-11-26 | rollback-f1-f0-1 |  | 783f7255 | PARZIALE | (F1, F0, F0b written; first build fixed; tests and F0 measures not run yet) | 20 |  | ERRORE |
| 2026-11-26 | debug-wall-switch-1 |  | 3ac89e38 | OK | compilato, test PASS, provato in PIE sul muro (spento / acceso / spento) | 2 | 0 | ok |
| 2026-11-25 | mmo-scalabilita-piano |  | a0cd976c | PASS | piano scritto, in attesa di lettura dell'owner; nessuna decisione richiesta ora | 2 | 0 | ok |
| 2026-11-25 | grab-ganon | claude/project-thread-h46ltf | f674efce | PASS | build (build-m3-c5cd.log), test GSTNLink (133/133)/GSTNSpinDrill (33/33)/GSTNInput (139/139), fix C5c/C5d (Opzione A+C), C5b documentato, e 10/10 prove PIE L_Test_Hub verificati su claude/project-thre | 13 | 32 | ok |
| 2026-11-25 | dropkick-bounce-window |  | 0b72632c | PARZIALE | build, 24/24 test e PIE OK per regola F, rimbalzo A e gradino; colpo vicino al suolo con hitstop non riprodotto; B niente da fare | 6 | 20 | ok |
| 2026-11-25 | dodge-dive-roll-1125 |  | ff90198d | PASS | schivata dive/pancia/roll-out OK, crouch+salto anche da accovacciato in corsa, IMC salvati | 9 | 30 | ok |
| 2026-11-25 | doc-tag-verbi-rollback |  | 598ad437 | OK | documento scritto e verificato sul codice di main e dei branch aperti | 4 | 0 | ok |
| 2026-11-25 | default-capsula-loco-1 |  | 4dbd0a54 | PASS | PR #52 verificata: build 1249s, GSTNCombat 735/0, PIE -PlaytestLook gstn.Greybox=1/gstn.Loco.Base=2, Debug Options nasconde i 25 kit _Test/Test (22 Overlord/_Examples visibili) con toggle UI ShowTestK | 3 | 26 | ok |
| 2026-11-25 | aerial-charge-1 |  | 539ab5ba | PARZIALE | carica in main e provata in rete, fix del montage all'atterraggio in carica scritto ma non compilato | 4 | 25 | ok |
| 2026-11-24 | t0-inventario-approvate-2026-11-24 |  | f29fac5b | ? | T0 inventario clip approvate (2026-11-24) | 0.3 | 6 | legacy |
| 2026-11-24 | slowmo-jab-ftilt |  | 205e29a1 | ? | slowmo-jab-ftilt (cloud, 2026-11-24, Opus high) - jab v12 e ftilt v3.1 guardati frame per frame, nessuna modifica | 1.6 | 0 | legacy |
| 2026-11-24 | skill-anim-unica-t4 |  | d822ce90 | ? | T4 taratura vita (fisso, 2026-11-24, Opus; nota coordinatore, budget ~3 $) - branch claude/anim-skill-t3 | 3 | 5 | legacy |
| 2026-11-24 | skill-anim-unica-t3 |  | 5477d63a | ? | T3 skill animazione unica - integrazione (fisso, 2026-11-24, Opus; brief handoffs/skill-anim-unica-brief-2026-11-24.md) | 6 | 40 | legacy |
| 2026-11-24 | skill-anim-unica-t1 |  | 1a194c6c | ? | Handover T1 skill di animazione unica (2026-11-24, cloud, Opus medium; brief handoffs/skill-anim-unica-brief-2026-11-24.md) | 5.5 | 0 | legacy |
| 2026-11-24 | skill-anim-unica-brief |  | ada7ae12 | ? | conversazione diretta con l'owner su principi e skill; brief della skill di animazione unica (opzione A). | 10 | 0 | legacy |
| 2026-11-24 | run-sway-1 |  | 555d04de | PARTIAL code built, tested and captured on the desktop; owner verdict on the sway pending | code built, tested and captured on the desktop; owner verdict on the sway pending |  |  | legacy |
| 2026-11-24 | riordino-riferimenti-2026-11-24 |  | 16b60607 | OK | . 237 file sciolti della radice dei file di progetto spostati in `catture/<mossa>/` (nostre) e `riferimenti/<mossa>/` (owner); | 2 |  | legacy |
| 2026-11-24 | review-invarianti-1 |  | 7cc5d7f4 | ? | review-invarianti-1 (cloud, 2026-11-24, Opus medium, budget 6 $): INVARIANTI, test, pacchetto livello 2, ereditati bloccanti | 4.5 | 0 | legacy |
| 2026-11-24 | pulizia-repo-harness-piano |  | ada7ae12 | piano approvato, PR #38 aperta, brief C1-C5 consegnati al coordinatore | approvato, PR #38 aperta, brief C1-C5 consegnati al coordinatore | 3 | 0 | legacy |
| 2026-11-24 | pulizia-c2 | claude/project-thread-09d2lx | 0684f59d | PARZIALE | Item 1-8 fatti e provati offline in Python; gli script PowerShell non sono stati eseguiti (nessun pwsh) | 3.5 | 0 | ok |
| 2026-11-24 | principi-review-1 |  | af9ccde2 | ? | principi di animazione, note picchiaduro e di Sakurai della OG controllati DAVVERO nella review finale. | 3.5 | 0 | legacy |
| 2026-11-24 | pipeline-spline-1 |  | 276709b1 | ? | pipeline-spline-1 (cloud, 2026-11-24, Opus medium) - build senza stop-and-go per tutte le mosse da carta | 2.5 | 0 | legacy |
| 2026-11-24 | pannello-locomotion-1 |  | a76e0856 | PASS | pannello riordinato, 3 opzioni tolte (1A), legacy marcati (2A); build, 20 test e valori verificati sul laptop | 10 | 0 | ok |
| 2026-11-24 | marker-smooth-1 |  | c1e93360 | PARZIALE | compilato e testato, marker nel dropkick verificato a video; lancio greybox e scatto del marker da confermare in gioco | 9 | 0 | ok |
| 2026-11-24 | life-metrics-og |  | 1018a4fb | ? | life-metrics-og (cloud, 2026-11-24, Opus medium) - metriche di vita della OG di nuovo in animpipe check | 4 | 0 | legacy |
| 2026-11-24 | life-calib-run |  | 908ebe99 | ? | life-calib-run (fisso, 2026-11-24, Sonnet medium) - taratura life + audit stop | 1.2 | 12 | legacy |
| 2026-11-24 | lanci-handover-2026-11-24 |  | 16a357f6 | 1A/2A/3A + launch threshold 750 + balloon ON are on the branch, built and unit-tested on the desktop. In-game check found a BLOCKING | Handover: launches (thread "Find gameplay gaps and fix launch feel"), 2026-11-24 17:05 Rome |  |  | legacy |
| 2026-11-24 | lanci-fix-orizzontale-2026-11-24 |  | f2dd7157 | lanci di nuovo orizzontali su un giocatore (40/80/100/120 % = 6 / 15 / 21 / 28 m all'atterraggio, come il dummy) e rimbalzo a muro al 100 % che si stacca dal muro (anche il secondo rimbalzo). Build e test 268/268 sul fisso; freccia vista sul rimbalzo che esce dall'inquadratura. | di nuovo orizzontali su un giocatore (40/80/100/120 % = 6 / 15 / 21 / 28 m all'atterraggio, come il dummy) e rimbalzo a muro al 100 % che si stacca dal muro (anche il secondo rimbalzo). Build e test 2 | 1 |  | legacy |
| 2026-11-24 | lanci-diagnosi-2026-11-24 |  | ab07f6a4 | diagnosi fatta, 6 cause nel codice con file e righe; nessun fix applicato (serve decisione owner). | fatta, 6 cause nel codice con file e righe; nessun fix applicato (serve decisione owner). | 3 | 0 | legacy |
| 2026-11-24 | import-veloce-1 |  | 458b470f | ? | animpipe + import (6 min giro 2 K8, 12 giro 1, 15 K7) più corto a qualità OG: solo automazione, nessun passo tolto. Codice NON provato in UE. | 3 | 0 | legacy |
| 2026-11-24 | greybox-capsula-2 |  | d590583b | PASS | capsule approved by the owner for now; rounds 3-6 built, tested and seen in game on the desktop. |  |  | legacy |
| 2026-11-24 | fthrow-capture-fix-1 |  | 5f13e8d9 | ? | la sequenza fthrow_hit forma la presa e Attack + avanti gioca GA_Overlord_FThrowV1 (v1r2: nessuna presa, jab, ASSERT FAIL). | 1.5 | 0 | legacy |
| 2026-11-24 | fix-stop-checks |  | 16f0d916 | ? | fix-stop-checks (cloud, 2026-11-24, Sonnet medium) - 4 correzioni ai controlli delle fermate, nessuna soglia ammorbidita | 2.5 | 0 | legacy |
| 2026-11-24 | fast-capture-1 |  | 159949b6 | ? | giro di cattura da ~9 min a ~1 min (~30 s a editor aperto), sempre in-game (regola 10). Codice NON compilato (fisso e portatile occupati). | 7 | 0 | legacy |
| 2026-11-24 | dropkick-k8-4-piano-r3 |  | 3f950a23 | ? | dropkick-k8-4-piano-r3 (portatile, offline, 2026-11-24, Opus medium) - piano e carte del giro 3 di K8 (variante K8R3, K7 bloccata) | 1.2 | 0 | legacy |
| 2026-11-24 | dropkick-k8-3-diagnosi |  | 50f3a529 | ? | dropkick-k8-3-diagnosi (portatile, offline, 2026-11-24, Opus medium) - perche' K7 e K8 sono "scattosi e per niente naturali" | 0.8 | 0 | legacy |
| 2026-11-24 | deepseek-smoke-test |  | ada7ae12 | ? | Handover: deepseek-smoke-test (M0 + M1_CODE + EULA guard) | 0.6 | 3 | legacy |
| 2026-11-24 | dair-v9-stops-review |  | 49998c49 | ? | dair-v9-stops-review (fisso, 2026-11-24, Opus; nota coordinatore, owner scelta B, budget ~4 $) - branch claude/dair-v9-stops-review | 4.5 | 8 | legacy |
| 2026-11-24 | content-reorg-2b |  | 1cb3b2b8 | OK | spostamento 2b fatto e provato (build, 1937 test, smoke), gate dair v9 con prova ossa (B), DA_Locomotion_Default spostato con l'owner; PR #43 unita | 5 | 60 | ok |
| 2026-11-24 | consulto-review-finale |  | ada7ae12 | ? | consulto-review-finale (cloud, sola lettura, 2026-11-24, Opus high, budget 4 $) - perché gli snellimenti tolgono la review finale | 2.5 | 0 | legacy |
| 2026-11-24 | character-kits-1 |  | 31de19ab | PASS | colori dei collari giusti su capsula greybox e manichino | 2 | 10 | ok |
| 2026-11-24 | capsula-a-terra-1 |  | a73cec4f | PASS | built and tested (19/19 Greybox + Defence Landing) on desktop and laptop, round 8 seen in game; owner review in game pending. |  |  | legacy |
| 2026-11-24 | c5-sessione |  | ec279e54 | OK | giro editor K8 191,7 s -> 107,2 s (sessione unica + K7 dalla cache); cattura resa deterministica (catena fastcap-2): traiettoria 0,0 cm e pose <= 0,71 cm in f118-228 fra due editor nuovi, editor nuovo | 8 | 55 | ok |
| 2026-11-24 | c4-integrazione | claude/integ-2026-11-24 | (da | OK | merge gruppi 0-6 tutti compilati, script C2 provati, jab v12 / ftilt v3.1 / dair v9 pubblicati e bloccati in LFS | 4 | 12 | ok |
| 2026-11-24 | c3-registro-stopsync |  | 9ce1051f | OK | (1-3 fatti; stop_sync BLOCCANTE dopo la scelta owner A, life_gate.json scritto con CALIB OK 12/12) | 3.5 | 0 | ok |
| 2026-11-24 | c1-fastcapture |  | ada7ae12 | OK | (build al 1o tentativo, cattura al 1o tentativo, ASSERT: OK) | 1.5 | 7 | ok |
| 2026-11-24 | blender-preview-1 |  | bd605e32 | ? | blender-preview-1 (2026-11-24, cloud, Sonnet medium budget 5 $) - anteprima pose in Blender, PROTO | 2 | 0 | legacy |
| 2026-11-24 | audit-stop-2026-11-24 |  | 2d8af574 | ? | audit-stop-2026-11-24 (cloud, sola lettura, 2026-11-24) - audit stop-and-go di tutte le clip | 1.6 | 0 | legacy |
| 2026-11-24 | anim-layer-t2 |  | 5fbdfba0 | ? | l'agente scrive l'intento ("gomito destro 10 gradi piu' fuori a f13, morbido su f1-f21"), lo strumento fa | 4.5 | 0 | legacy |
| 2026-11-23 | turnaround-w3-diagnosi |  | ada7ae12 | ? | Diagnosi di sistema: turnaround del run start sul w3 (cloud, Opus high, sola lettura, 2026-11-23) | 2 | 0 | legacy |
| 2026-11-23 | turnaround-all-c2 |  | 5cf1604e | ? | turnaround-all-c2 (2026-11-23): 180R, 090L, 090R (2 round, ASSERT OK, Review Pro r2 FAIL) | 0 |  | legacy |
| 2026-11-23 | turnaround-all-c1 |  | 03d32bab | ? | turnaround-all-c1 (2026-11-23): 180R, 090L, 090R (GATES OK, ASSERT OK, Neon High FAIL r1) | 0 |  | legacy |
| 2026-11-23 | turnaround-180l-c3 |  | 24d2dcfa | ? | turnaround-180l-c3 (2026-11-23): Turnaround 180L agile platform / Link-OoT + 29 w3 -> PASS | 0 |  | legacy |
| 2026-11-23 | turnaround-180l-c2 |  | 902430ea | ? | turnaround-180l-c2 (2026-11-23): Turnaround 180L da base 27 (w2t180Lp) + fisica 29 w3 (3 round, Regola 10) | 0 |  | legacy |
| 2026-11-23 | turnaround-180l-c1 |  | fbb5754b | ? | turnaround-180l-c1 (2026-11-23): Turnaround 180L (variante 28, AS_GSTN_RunStart_Generic_w2t180Ls) | 0.21 |  | legacy |
| 2026-11-23 | tempi-import-cattura-1 |  | ada7ae12 | ? | tempi-import-cattura-1 (cloud, 2026-11-23, Opus medium, sola lettura) | 1 | 0 | legacy |
| 2026-11-23 | skin-lyra-confronto |  | ada7ae12 | ? | Handover: Lyra vs skin (2026-11-23) | 1.5 | 0 | legacy |
| 2026-11-23 | skin-cosmetici-ricerca |  | ada7ae12 | ? | Handover skin-cosmetici-ricerca: temi 3D modulari per armi e oggetti (2026-11-23) | 3.5 | 0 | legacy |
| 2026-11-23 | skin-cosmetici-f1 |  | 3deefefb | ? | Skin cosmetiche, fase 1 (codice cloud) — handover 2026-11-23 | 5 | 0 | legacy |
| 2026-11-23 | skill-vita-velocita-1 |  | 891c65de | ? | Skill animazione: misura della vita e della velocita' (opzione A, 2026-11-23, cloud, Sonnet->Opus 5.5, budget 4 $) | 3.5 | 0 | legacy |
| 2026-11-23 | skill-og-vs-oggi |  | ada7ae12 | ? | skill-og-vs-oggi (cloud, sola lettura, 2026-11-23, Opus high, budget 3 $) - buchi della skill animazione rispetto alla OG | 2 | 0 | legacy |
| 2026-11-23 | skill-k8-fix-1 |  | 7af96c4a | ? | skill-k8-fix-1 (cloud, 2026-11-23, Opus medium, budget 2 $) - skill di animazione: 5 miglioramenti dal giro 1 di K8 | 1.8 | 0 | legacy |
| 2026-11-23 | runstart-turn-foot |  | 77b15874 | ? | runstart-turn-foot (cloud, 2026-11-23): P5, the turnaround entry hides the R foot spin - cause narrowed, capture ready, no fix yet | 2 | 0 | legacy |
| 2026-11-23 | runstart-lock-2026-11-23 |  | ada7ae12 | ? | Handover: blocco run start 29w3 e v4r5 (2026-11-23) | 0.05 | 0 | legacy |
| 2026-11-23 | ricerca-server-dedicato |  | ada7ae12 | docs/notes/server-dedicato-ricerca.md` (riassunto 10 righe, §1 prove con file e righe, §6 tre decisioni). | /notes/server-dedicato-ricerca.md` (riassunto 10 righe, §1 prove con file e righe, §6 tre decisioni). | 2.5 | 0 | legacy |
| 2026-11-23 | net-grab-test |  | c9b28b9a | ? | presa/lanci di grab-link in sync tra server e 2 client (predizione locale, avversario interpolato). Branch `claude/net-grab-test-2026-11-23` da integ e0fcf520. | 5 | 55 | legacy |
| 2026-11-23 | neck-hold-desync-2 |  | 3e6ca296 | ? | campo del Mover che riconcilia con la presa al collo, causa, fix. Branch `claude/project-thread-5kb8vz` (+ merge locale content-reorg), worktree `GASP_Giustino2_netgrab`. | 7.5 | 26 | legacy |
| 2026-11-23 | neck-hold-desync |  | 05c859e0 | ? | causa e fix di `link_spike_client_grabs_host` (22-25 rollback con gstn.Grab.HoldByNeck), poi i 3 rossi vecchi; aggiornare `grab_throw`. | 9 | 30 | legacy |
| 2026-11-23 | m12-g7-g8 |  | c164fde0 | ? | M12 G7 + G8 handover (branch claude/m12-g7-g8, build OK, GSTNMode_Levels 11/11 PASS) | 1.59 |  | legacy |
| 2026-11-23 | m12-g6 |  | b9dbfe7e | compilato su UE 5.9 (`ESITO: OK`, dopo fix `UENUM(BlueprintType)` su `EGSTN_GoalState`) e test `GSTNMode_Levels` PASS (`ok=6 fail=0`)**. | su UE 5.9 (`ESITO: OK`, dopo fix `UENUM(BlueprintType)` su `EGSTN_GoalState`) e test `GSTNMode_Levels` PASS (`ok=6 fail=0`)**. | 0.75 |  | legacy |
| 2026-11-23 | integ-2026-11-23 |  | 1de1e3e7 | ? | Integrazione 2026-11-23 (portatile, UE 5.9, branch claude/integ-2026-11-23) | 4 | 0 | legacy |
| 2026-11-23 | input-azioni-mappa |  | ada7ae12 | fatto. Documento `docs/notes/input-azioni-mappa.md` (riassunto 10 righe, tabella, letture dirette, analisi, piano P0-P5, 3 decisioni). | . Documento `docs/notes/input-azioni-mappa.md` (riassunto 10 righe, tabella, letture dirette, analisi, piano P0-P5, 3 decisioni). | 3 | 0 | legacy |
| 2026-11-23 | indice-progetto |  | 4406d561 | ? | Handover: indice del progetto e audit del codice (2026-11-23) | 4.5 | 0 | legacy |
| 2026-11-23 | harness-deepseek-fix |  | 22cfb953 | ? | Handover — harness-deepseek-fix (2026-11-23) | 0 |  | legacy |
| 2026-11-23 | harness-anim-mcp-v2 |  | 3402d00f | ? | Handoff harness-anim-mcp-v2 (2026-11-23): upgrade da turnaround-all-c2 | 0 |  | legacy |
| 2026-11-23 | harness-anim-mcp-2026-11-23 |  | 03d32bab | ? | Handoff Harness, Skill & Anim-MCP (2026-11-23) | 0 |  | legacy |
| 2026-11-23 | grab-link |  | b26ef5ed | ? | presa al collo con camminata/salto e lanci N./F./Cr./Cr.F. per l'Overlord su manichino, solo codice, dati e hook. | 7 | 0 | legacy |
| 2026-11-23 | getup-momentum-2 |  | 592cfb74 | ? | getup-momentum-2 handover: stick cuts the get-up tail, one exit speed, directional roll (cloud, 2026-11-23). CODE DONE, NOT COMPILED | 2 | 15 | legacy |
| 2026-11-23 | fthrow-overlord-1 |  | daf8068d | ? | F. throw (presa a due mani + testata) dal piano Zetterburn, owner 1C 2A 3A. Riuso: animpipe author/build/check, Poser, | 10 | 75 | legacy |
| 2026-11-23 | dropkick-k8-review-2 |  | ada7ae12 | ? | dropkick-k8-review-2 (cloud, 2026-11-23, Opus high) - review regola 10 giro 2 di 3 di K8 | 2 | 0 | legacy |
| 2026-11-23 | dropkick-k8-review-1 |  | ada7ae12 | ? | dropkick-k8-review-1 (cloud, 2026-11-23, Opus high) - review regola 10 di K8 su claude/project-thread-6blrlz d36f3a7b | 2.5 | 0 | legacy |
| 2026-11-23 | dropkick-k8-2 |  | 44a40810 | ? | dropkick-k8-2 (portatile, 2026-11-23, Opus medium) - giro 2 di K8 dopo la review cloud 1 (FAIL posa) | 2.5 | 25 | legacy |
| 2026-11-23 | dropkick-k8-1 |  | d36f3a7b | ? | dropkick-k8-1 (portatile, 2026-11-23, Opus medium) - K8 = K7 + tutte le proposte Doom; K7 approvata e bloccata | 8 | 35 | legacy |
| 2026-11-23 | dropkick-k7-skill-test |  | 3f9e271a | ? | dropkick-k7-skill-test (portatile, 2026-11-23, Opus medium) - giro 3 di K6 come test della skill | 7 | 55 | legacy |
| 2026-11-23 | dropkick-k7-k8-sguardo-slowmo |  | ada7ae12 | ? | dropkick-k7-k8-sguardo-slowmo (cloud, sola lettura, 2026-11-23, Opus high) - cosa si VEDE nello slowmo di K7 e K8 | 1.5 | 0 | legacy |
| 2026-11-23 | dropkick-k6-critica-opus |  | bccbae9c | ? | dropkick-k6-critica-opus (cloud, 2026-11-23, Opus high, sola lettura) | 2 | 0 | legacy |
| 2026-11-23 | docs-bibliotecario-2026-11-23 |  | a8ca04b6 | ? | Bibliotecario della documentazione, primo giro (2026-11-23) | 3.5 | 0 | legacy |
| 2026-11-23 | docs-archivio-2026-11-23 |  | 316d065c | ? | Handover: archivio doc, artefatti e regole (2026-11-23) | 4 | 0 | legacy |
| 2026-11-23 | dair-hitbounce-code-1 |  | 6017ee2e | ? | Cr.L Aerial (dair stomp): Hit Bounce, codice 1 (2026-11-23) | 6 | 0 | legacy |
| 2026-11-23 | content-riorganizzazione |  | ada7ae12 | ? | Handover: riorganizzazione Content/, fase 1 (solo lettura) | 1.5 | 0 | legacy |
| 2026-11-23 | content-reorg-apply |  | 50c8fc56 | ? | Handover: riorganizzazione Content, fase 2 (i 55 file nostri fuori da GASP) | 9 | 55 | legacy |
| 2026-11-23 | cattura-rapida-2026-11-23 |  | ada7ae12 | ? | Cattura rapida: valutazione (2026-11-23, cloud, sola lettura, Opus medium) | 1.5 | 0 | legacy |
| 2026-11-23 | capdet-2 |  | f36db6ac | ? | capdet-2: montaggio A/B, cache a hash, regressione pose approvate (punti 5-7 delle "7 aggiunte") | 2 | 0 | legacy |
| 2026-11-23 | capdet-1 |  | 93f823b2 | ? | capdet-1: cattura deterministica, parte 1 (punti 1-4 delle "7 aggiunte") | 1.5 | 0 | legacy |
| 2026-11-23 | camera-floor-anchor |  | ae1a1a66 | ? | Camera: altezza dal pavimento, mai dalla capsula (2026-11-23, cloud, Opus medium) | 5 | 0 | legacy |
| 2026-11-23 | audit-hit-generici |  | ada7ae12 | ? | Handover AUDIT-HIT-GENERICI (cloud, sola lettura, 2026-11-23, Opus medium) | 2 | 0 | legacy |
| 2026-11-23 | anim-skill-t0 |  | 1a941d65 | ? | Handover anim-skill-t0 (2026-11-23, cloud, Opus high + 1 subagente Sonnet). Branch claude/project-thread-k9d2l7 | 6 | 0 | legacy |
| 2026-11-23 | anim-skill-gaps-k7 |  | acd08238 | ? | anim-skill-gaps-k7 (cloud, 2026-11-23, Opus medium) - i 6 buchi della skill trovati dalla review K7 (owner 2A) | 3.5 | 0 | legacy |
| 2026-11-23 | anim-skill-audit-1 |  | dfa58311 | ? | Handover anim-skill-audit-1 (2026-11-23, cloud, Opus high, sola lettura). Branch claude/project-thread-k9d2l7 | 2.5 | 0 | legacy |
| 2026-11-23 | anim-mcp-v2-verify-1 |  | 627f07c3 | ? | Handover anim-mcp-v2-verify-1 (2026-11-23, desktop, Sonnet medium) | 2 | 55 | legacy |
| 2026-11-23 | anim-mcp-v2-turn4 |  | 4842bacf | ? | Handover anim-mcp-v2-turn4 (2026-11-23, desktop, Sonnet medium). Branch claude/anim-mcp-v2-turn4 | 2.2 | 50 | legacy |
| 2026-11-23 | anim-mcp-follow-through-1 |  | caa82e56 | ? | Handover anim-mcp-follow-through-1 (2026-11-23, cloud, Sonnet medium). Branch claude/anim-mcp-followthrough (base claude/anim-mcp-v2-turn4 1243e7ee) | 1.6 | 0 | legacy |
| 2026-11-23 | anim-mcp-cheap-1 |  | 25594ac7 | ? | anim-mcp cheap actions 1 (cloud, Sonnet medium) — branch claude/anim-mcp-v2-turn4 | 1.8 | 0 | legacy |
| 2026-11-23 | anim-inventario |  | ada7ae12 | ? | Handover: inventario animazioni (cloud, Sonnet medium, 2026-11-23) | 3.5 | 0 | legacy |
| 2026-11-22 | turnarounds-4-style-desktop |  | fa443341 | ? | turnarounds-4 style (desktop, 2026-11-22): 180 L style pass in Cascadeur = variant 28; gates OK after round A, captured, ASSERT OK | 18 | 30 | legacy |
| 2026-11-22 | runstart-w3-cheap-skill |  | 230ad65a | ? | runstart-w3 + gstn-anim-cycle-cheap (desktop, 2026-11-22): w3 5/6 SI + skill cheap | 0 | 45 | legacy |
| 2026-11-22 | m12-g5 |  | c82c2363 | ? | Handover M12 G5 (2026-11-22), branch claude/m12-g5 (after M12 G2 3158a8a6) | 2.09 |  | legacy |
| 2026-11-22 | m12-g2 |  | 3158a8a6 | compilato su UE 5.9 (`ESITO: OK`) e test `GSTNModeVerbs` PASS (`ok=3 fail=0`)**. | su UE 5.9 (`ESITO: OK`) e test `GSTNModeVerbs` PASS (`ok=3 fail=0`)**. | 1.2 |  | legacy |
| 2026-11-22 | m12-g0-g1 |  | e6648eec | codice, config, test e doc scritti, **compilato su UE 5.9 (`ESITO: OK`) e test `GSTNExperience` PASS (`ok=7 fail=0`)**. G4 vero in PIE (host+2 client): da misurare. | , config, test e doc scritti, **compilato su UE 5.9 (`ESITO: OK`) e test `GSTNExperience` PASS (`ok=7 fail=0`)**. G4 vero in PIE (host+2 client): da misurare. | 0.46 |  | legacy |
| 2026-11-22 | integ-playtest-2026-11-22 |  | 7d5e36dd | ? | Handover: integ-playtest-2026-11-22 (pulizia disco 1A+2A + merge integrazione 3A) | 0 | 15 | legacy |
| 2026-11-22 | harness-v2 |  | 52256143 | ? | Handover: harness-v2 checkpoint (hook _ue59 attivi, calibrazione 2C 1/4, memoria AGENTS.md) | 0 | 7 | legacy |
| 2026-11-21 | turnarounds-3-desktop |  | 231afdb4 | ? | turnarounds-3 (desktop, 2026-11-21): variant 27 = pivot step then w2 rev; 180 L built, review r1 FAIL, game blocker found | 5 | 15 | legacy |
| 2026-11-21 | turnarounds-2-desktop |  | b2c7d5f5 | ? | turnarounds-2 + capture speed (desktop, 2026-11-21): captures 4x faster per variant, Cascadeur ~25x, turnarounds v26 ASSERT OK x4 | 13 | 25 | legacy |
| 2026-11-21 | surface-feedback-1 |  | 8ff53b1a | ? | surface feedback 1 (cloud, 2026-11-21): haptics + footwear x floor footsteps, C++/data side done, editor steps listed | 5 | 0 | legacy |
| 2026-11-21 | skid-physics-1 |  | 588b378e | ? | skid-physics-1 (cloud, 2026-11-21, Opus high) - skid con velocità fisica (frena, passa per zero, riparte), NON compilato | 5 | 0 | legacy |
| 2026-11-21 | runstart-variant-diag |  | 13824ee2 | ? | runstart-variant-diag: "variant 2 looks like stock" = gstn.Loco.Base was 0 (desktop, 2026-11-21) | 0.5 | 0 | legacy |
| 2026-11-21 | runstart-v8c-desktop |  | 82b2c4d6 | ? | runstart-v8c-desktop: run start variants c, a, b built, switchable, captured (ASSERT OK); reviews pending (desktop, 2026-11-21) | 16 | 45 | legacy |
| 2026-11-21 | runstart-v23-desktop |  | b2230ff1 | ? | runstart v23 (desktop, 2026-11-21): Variant 23 = 22 + agile "vita", ASSERT OK, A/B 22 vs 23 to the owner | 16 | 45 | legacy |
| 2026-11-21 | runstart-turnaround-desktop |  | b9371f8d | ? | runstart turnaround (desktop, 2026-11-21): 180/90 L/R turnaround starts of the w2 family, ASSERT OK x4, Fable PASS (round 2) | 14 | 30 | legacy |
| 2026-11-21 | runstart-turnaround-brief |  | 27947255 | ? | Brief: generic run start turnarounds (B / LL / RL) on the w1 standard (owner 2026-11-21 14:35Z: "poi fai i turn around") |  |  | legacy |
| 2026-11-21 | runstart-stancewidth-desktop |  | e44b6692 | ? | runstart stance width (desktop, 2026-11-21): w2 wide = variant 22, ASSERT OK, A/B to the owner; crouch pop r1 PASS | 8 | 30 | legacy |
| 2026-11-21 | runstart-sprinter-s2-desktop |  | 4618a789 | ? | runstart sprinter s2 + footstep foley + debug menu (desktop, 2026-11-21): s2 built, ASSERT OK, Fable PASS -> owner | 6 | 9 | legacy |
| 2026-11-21 | runstart-sprinter-s2-brief |  | 7dd89674 | ? | Brief: sprinter run start polish s2 (owner 2026-11-21 13:32: "anche la 8 non è male. Fai il giro di rifinitura") |  |  | legacy |
| 2026-11-21 | runstart-phase-desktop |  | 7902f7c8 | ? | runstart-phase-desktop: run start entry/exit fix (systemic, switchable); hand-off PASS, entry FAIL (desktop, 2026-11-21) | 18 | 25 | legacy |
| 2026-11-21 | runstart-generic-w2-desktop |  | 27947255 | ? | runstart generic w2 + w1 locked + debug menu (desktop, 2026-11-21): w2 built, ASSERT OK, Fable PASS -> owner | 7 | 9 | legacy |
| 2026-11-21 | runstart-generic-w1-desktop |  | 1c1c4ab0 | ? | runstart generic w1 (desktop, 2026-11-21): sprinter weight transfer + frantic limbs, built, ASSERT OK, Fable PASS -> owner | 4.5 | 4 | legacy |
| 2026-11-21 | runstart-generic-g3-desktop |  | 2d8e41b3 | ? | runstart-generic g3 + sprinter s1 (desktop, 2026-11-21): both built, captured ASSERT OK, Fable PASS (narrow) -> owner | 11 | 8 | legacy |
| 2026-11-21 | runstart-generic-desktop |  | c6bb1668 | ? | runstart-generic-desktop: generic frantic run start g1/g2 built, switchable, captured; both reviews FAIL (posa round 2 of 3) (desktop, 2026-11-21) | 14 | 20 | legacy |
| 2026-11-21 | runstart-entry-desktop |  | fd2d1bc4 | ? | runstart-entry-desktop: run start ENTRY fix (desktop, 2026-11-21) - entry PASS on v4r7h, a/b/c left with clip-data pops | 11 | 15 | legacy |
| 2026-11-21 | runloop-desktop |  | fbb7f5a5 | ? | runloop-desktop: run start v4r9 paused, generic (stock GASP) run start switchable and captured, run loop prep (desktop, 2026-11-21) | 9 | 6 | legacy |
| 2026-11-21 | run-stages-s1 |  | 88e3424c | ? | Handover run-stages-s1 (cloud, Opus, 2026-11-21) - stadi di corsa leggibili, S1 codice + dati | 4 | 0 | legacy |
| 2026-11-21 | pivot-overlord-1 |  | c1b49823 | ? | pivot-overlord-1 (portatile, 2026-11-21, Opus medium) - pivot di corsa Overlord ritimato a 0,3 s + mirror, review PASS (tempi/dati) | 14 | 0 | legacy |
| 2026-11-21 | m12-parte1-cloud |  | 04a766c5 | ? | vite condivise, checkpoint, niente revive, logica missioni, senza dipendere da D5. ESITO: codice scritto, **NON compilato** (cloud senza UE). | 7 | 0 | legacy |
| 2026-11-21 | m10-m11-leftovers |  | ca4b2e8a | ? | M10 + M11 code leftovers (cloud, no editor, 2026-11-21) | 6 | 0 | legacy |
| 2026-11-21 | getup-momentum-brief |  | df01401b | ? | Brief: knockdown get-ups keep momentum, tail after FAF (getup-momentum-1, 2026-11-21) |  |  | legacy |
| 2026-11-21 | getup-momentum-1 |  | 5c3f3470 | ? | getup-momentum-1 handover: knockdown get-ups with FAF tail and exit momentum (laptop, 2026-11-21/23). PARTIAL | 24 | 0 | legacy |
| 2026-11-21 | dropkick-tb-4 |  | 18ad9e24 | ? | dropkick-tb-4 (portatile, notte 2026-11-21, Opus) - tech bounce del dropkick rifatto (r4): Fable PASS al giro di posa 2 | 35 | 0 | legacy |
| 2026-11-21 | dropkick-k6-review-2 |  | f6adaef8 | ? | dropkick-k6-review-2 (cloud, 2026-11-21, Fable) - review regola 10 di K6 giro 2 (pack k6r2b) | 3 | 0 | legacy |
| 2026-11-21 | dropkick-k6-2-start |  | d3d47d18 | ? | dropkick-k6-2 start notes (from the K6 round-1 thread jx1fv2, 2026-11-21): technical tips for pose round 2 of 3 |  |  | legacy |
| 2026-11-21 | dropkick-k6-2 |  | 84b7c354 | ? | dropkick-k6-2 (portatile, 2026-11-21, Opus) - K6 giro di posa 2 di 3 | 6 | 0 | legacy |
| 2026-11-21 | dropkick-k6-1 |  | 5a821c53 | ? | dropkick-k6-1 (portatile, 2026-11-21, Opus) - variante K6 del calcio: peso, braccia che stringono, overshoot dopo il colpo, linea Big Band | 7 | 0 | legacy |
| 2026-11-21 | dropkick-k5-review-1 |  | e332fb64 | ? | dropkick-k5-review-1 (cloud, 2026-11-21, Fable high) - review regola 10 del calcio K5, pacchetto k5b: FAIL (posa), giro 1 | 3 | 0 | legacy |
| 2026-11-21 | dropkick-k5-3-start |  | 79631bd6 | ? | dropkick-k5-3 start notes (from the round-2 thread, 2026-11-21): technical tips for the LAST pose round. Read with review k5r2b/review.md (di23qw 7213d9c2) |  |  | legacy |
| 2026-11-21 | dropkick-k5-3 |  | 82d09c64 | ? | dropkick-k5-3 (portatile, 2026-11-21, Opus) - giro di posa 3 di 3 del calcio: braccia sdraiate basse + testa smug. Pack pronto, review cloud da fare | 5 | 0 | legacy |
| 2026-11-21 | dropkick-k5-2 |  | 7f70af2b | ? | dropkick-k5-2 (portatile, 2026-11-21, Opus) - giro di posa 2 del calcio: braccia conserte "a piega". Build + catture fatte, review cloud da fare | 7 | 0 | legacy |
| 2026-11-21 | dropkick-k5-1 |  | cbd7a758 | ? | dropkick-k5-1 (portatile, 2026-11-21, Opus) - calcio del dropkick: braccia conserte, scatto, caduta compiaciuta. build + catture fatte, review da fare | 11 | 0 | legacy |
| 2026-11-21 | crouch-mesh-pop-1 |  | 9828bca5 | ? | crouch-mesh-pop-1 (cloud, Opus, 2026-11-21) — mesh flash on ZL crouch / stand | 3 | 0 | legacy |
| 2026-11-21 | camera-shift-p1a |  | 5a83eb4b | ? | Handover camera-shift-p1a (fisso, Opus medium, 2026-11-21) | 6 | 35 | legacy |
| 2026-11-21 | camera-p1a-pitch-lock |  | ea5e13fb | ? | Handover: camera P1a pitch lock (cloud diagnosis, 2026-11-21) | 4 | 0 | legacy |
| 2026-11-21 | camera-p1a |  | 5509f341 | ? | Handover camera-p1a (cloud, Opus high, 2026-11-21) | 11 | 0 | legacy |
| 2026-11-21 | camera-mario-research |  | 03afc437 | ? | Handover camera-mario-research (desktop senza editor, Opus high, 2026-11-21) | 5 | 0 | legacy |
| 2026-11-20 | skid-walkturn-3 |  | 657bd3a1 | ? | skid-walkturn-3 (portatile, 2026-11-20, Opus medium) - PivotSet costruito, variante walk turn FAIL in review | 14 | 0 | legacy |
| 2026-11-20 | skid-walkturn-2 |  | 1681355e | ? | skid-walkturn-2 (portatile, 2026-11-20, Opus medium) - FERMO: UE 5.9 del portatile troppo vecchio per gli asset | 6 | 0 | legacy |
| 2026-11-20 | skid-walkturn-1 |  | ad43d876 | ? | skid-walkturn-1: Mixamo walk turn 180 converted for the run pivot (desktop, 2026-11-20) | 12 | 4 | legacy |
| 2026-11-20 | skid-reversal-1 |  | 126a8a6b | ? | skid-reversal-1 (portatile, 2026-11-20, Opus high) - inversione stick -> corsa da 0,576 s a ~0,3 s, regolabile nel DA | 10 | 0 | legacy |
| 2026-11-20 | runstart-v8-desktop |  | 11735fcd | ? | runstart-v8-desktop: run start v4r8 (Luigi rev-up) applied, captured; review pending (desktop, 2026-11-20/21) | 12 | 15 | legacy |
| 2026-11-20 | runstart-v8-cloud |  | 83aabc3a | ? | runstart-v8-cloud: Luigi run start measured, v4r8 retime prepared (cloud, 2026-11-20) | 4 | 0 | legacy |
| 2026-11-20 | runstart-v7-desktop |  | 83e6f1f3 | ? | runstart-v7-desktop: run start v4r7 (braccia a riposo) + build camera-jitter-3 (desktop, 2026-11-20) | 15 | 20 | legacy |
| 2026-11-20 | runstart-v6-desktop |  | 0c487b54 | ? | runstart-v6-desktop: run start v4r6 (più dritto) + curve stock A/B (desktop, 2026-11-20) | 17 | 25 | legacy |
| 2026-11-20 | runstart-v5-desktop |  | 0eb36c96 | ? | runstart-v5-desktop: run start freeze fix, v4r5 (no planted step), accel ramp (desktop, 2026-11-20) | 18 | 12 | legacy |
| 2026-11-20 | runstart-v4r4-elbows |  | ee7d799b | ? | runstart-v4r4-elbows: Overlord run start, extra pose round 4 (desktop, 2026-11-20) | 6 | 5 | legacy |
| 2026-11-20 | runstart-v3-review-1 |  | c5797b02 | ? | runstart-v3-review-1: run start v3 Overlord, recapture + Fable review (desktop, 2026-11-20) | 11 | 10 | legacy |
| 2026-11-20 | runstart-v3-pose-2 |  | e8cc43aa | ? | runstart-v3-pose-2: Overlord run start, pose round 3 of 3 (desktop, 2026-11-20) | 16 | 8 | legacy |
| 2026-11-20 | runstart-v3-pose-1 |  | 52d88705 | ? | runstart-v3-pose-1: Overlord run start, pose rounds 1-2 after review FAIL (desktop, 2026-11-20) | 22 | 14 | legacy |
| 2026-11-20 | runstart-accel-1 |  | bdd06da8 | ? | runstart-accel-1 (cloud + desktop, 2026-11-20): run start acceleration ramp, no standstill | 7 | 6 | legacy |
| 2026-11-20 | render-forward-1 |  | 651bba78 | ? | Handover render-forward-1 (cloud, 2026-11-20) | 4 | 0 | legacy |
| 2026-11-20 | playtest-integration-1120 |  | 52b8f50e | ? | Playtest integration 11-20 (fisso, 2026-11-20 ~21:15-21:40 UTC) | 6 | 15 | legacy |
| 2026-11-20 | phase3-batch3-1 |  | 1c063de7 | ? | phase3-batch3-1: skid, run start, jump squat, land v2 (orchestratore desktop, 2026-11-20) | 66 | 180 | legacy |
| 2026-11-20 | phase3-batch2-1 |  | e1e32287 | ? | phase3-batch2-1 (2026-11-20, fisso, Opus high) - jump squat + land: base stock, brief, land v1 (pareggio -> stock) | 16 | 9 | legacy |
| 2026-11-20 | phase3-batch1-1 |  | f59255ac | ? | phase3-batch1-1 (2026-11-20, fisso, Opus high) - run stop v3 (pilota fase 3) + basi stock di skid e run start | 22 | 6 | legacy |
| 2026-11-20 | loco-runstop-2 |  | 021780b0 | ? | loco-runstop-2 (2026-11-20, fisso, Opus high) - restyle Cascadeur dello sprint stop GASP | 16 | 0 | legacy |
| 2026-11-20 | loco-runstop-1 |  | d893501b | Step A FATTO. Step B PARZIALE: catture base fatte, variante non ancora (checkpoint al limite di contesto, regola 2). | A FATTO. Step B PARZIALE: catture base fatte, variante non ancora (checkpoint al limite di contesto, regola 2). | 12 | 20 | legacy |
| 2026-11-20 | loco-base-1 |  | 90d31bf9 | fatto. Base pulita in `/Game/GSTN/Locomotion/StockBase/`, interruttore `gstn.Loco.Base` (0 = attuale, default; 1 = pulita). | . Base pulita in `/Game/GSTN/Locomotion/StockBase/`, interruttore `gstn.Loco.Base` (0 = attuale, default; 1 = pulita). | 9 | 25 | legacy |
| 2026-11-20 | guard-scripts-1 |  | 7eb0af44 | ? | guard-scripts-1 (rebuild phase 1, cloud, Opus): audit gates. Branch claude/project-thread-gz06ss from k3vjuh b5843bdf; no ABP/content | 9 | 0 | legacy |
| 2026-11-20 | gasp-structure-1 |  | c70beb46 | ? | Handover gasp-structure-1 (2026-11-20, research only, desktop, no asset changed) |  |  | legacy |
| 2026-11-20 | camera-jitter-3 |  | c4314bbb | ? | Camera jitter 3: capsule changes must not move the camera (cloud, Opus high, 2026-11-20 23:15-23:45 local) — NOT COMPILED | 5 | 0 | legacy |
| 2026-11-20 | camera-jitter-2 |  | bf8cc00f | ? | Camera jitter 2: system diagnosis (desktop, Opus medium, 2026-11-20 22:45-23:20 local) — NOT REPRODUCED by script | 4 | 21 | legacy |
| 2026-11-20 | camera-jitter-1 |  | bfe20c46 | ? | Camera jitter 1 (cloud, Opus high, 2026-11-20) — NOT COMPILED | 8 | 0 | legacy |
| 2026-11-19 | vfx-v3-r5 |  | c758e929 | ? | Handover VFX v3 r5 (2026-11-19, laptop, Opus; captures r8 + r9) |  |  | legacy |
| 2026-11-19 | vfx-v3-r4 |  | f847529a | ? | Handover VFX v3 r4 (2026-11-19, laptop, Opus, brief ~45 min editor + ~4 $ review) |  |  | legacy |
| 2026-11-19 | vfx-v3-hd1 |  | db4a1c47 | ? | Handover VFX v3 hd1: owner 1080p videos + DK Bananza comparison (2026-11-19, laptop, Opus) |  |  | legacy |
| 2026-11-19 | vfx-teoria |  | f577d7ca | ? | Handover: teoria e principi VFX (2026-11-19) |  |  | legacy |
| 2026-11-19 | ue59-adoption-1 |  | fa56d6ab | ? | Handover ue59-adoption-1 (2026-11-19, desktop, no editor, worktree GASP_Giustino2_m11v, branch claude/ue59-adoption-1 from 7f6c441c) |  |  | legacy |
| 2026-11-19 | skills-split |  | a7b6da71 | ? | Handover: skill anim/VFX divise in nucleo generico + strato di progetto (2026-11-19) |  |  | legacy |
| 2026-11-19 | run-stop-2 |  | 301ec0e0 | ? | Run stop 2: pose-based Ganondorf stop clip - desktop, 2026-11-19 - clip DONE, in-game FAIL (gioco), stopped at 2 attempts (rule 5) |  |  | legacy |
| 2026-11-19 | run-start-handoff-1 |  | e1d4e798 | ? | Run start hand-off 1 (desktop _ue59, Opus, 2026-11-19 21:00-21:35 UTC) - partial fix, then owner: restart from stock GASP Mover |  |  | legacy |
| 2026-11-19 | run-start-frantic-2 |  | 7a7ceb68 | ? | Run start frantic 2 + crouch r2 + skid/run stop review (desktop _ue59, Opus, 2026-11-19) - all FAIL, nothing to the owner |  |  | legacy |
| 2026-11-19 | run-start-frantic-1 |  | af31cb56 | ? | Handover: frantic run start 1 (cloud + desktop no-editor, 2026-11-19) - branch claude/project-thread-96rsau |  |  | legacy |
| 2026-11-19 | routing-fix-1 |  | bd75e014 | ? | Routing fix 1: our ABP states reach the visible pose (desktop _ue59, Opus, 2026-11-19) - DONE for Skid / Run Stop, crouch clips empty |  |  | legacy |
| 2026-11-19 | pie-mp-perf-1 |  | 89249740 | ? | pie-mp-perf-1 — PIE listen server, 3 players: 15 fps + warning spam |  |  | legacy |
| 2026-11-19 | locomotion-finish-4 |  | fcbed236 | ? | Locomotion finish 4 (desktop _ue59, Opus, 2026-11-19 17:02-18:10 UTC) - dash PASS, perf numbers, run stop + skid causes found |  |  | legacy |
| 2026-11-19 | locomotion-finish-3 |  | 3b168685 | ? | Locomotion finish 3 (desktop _ue59, Opus, 2026-11-19) - run stop V4 + skid 4 FAIL, 2 attempts each used; next thread |  |  | legacy |
| 2026-11-19 | locomotion-finish-2 |  | 68975a98 | ? | Locomotion finish 2: run stop V2, skid attempt 2, hitstop 2A (desktop _ue59, Opus, 2026-11-19) - context near limit, handed back |  |  | legacy |
| 2026-11-19 | locomotion-finish-1 |  | 6f8c25f1 | ? | Locomotion finish 1: run start, skid, run stop (desktop _ue59, Opus, 2026-11-19) - context limit reached, handed back |  |  | legacy |
| 2026-11-19 | landing-sync-1 |  | cdacfc0d | ? | Landing sync 1 (desktop _ue59, Opus, 2026-11-19 15:35-16:55 UTC) - landing PASS, satin + hub look done, run stop/skid/dash stopped |  |  | legacy |
| 2026-11-19 | dossier-riferimento-2026-11-19 |  | 76fe6244 | ? | Handover: dossier del riferimento + setup review aggiornato (anim + VFX) — 2026-11-19 |  |  | legacy |
| 2026-11-19 | dash-ganon-1 |  | ad1771bd | ? | Dash Ganon 1: L3 boost dash clip authored offline (cloud, Opus, 2026-11-19) - r3 ready to import; Fable offline PASS on r2 |  |  | legacy |
| 2026-11-19 | crouch-veloce-5-air |  | 7af98e3c | ? | Crouch veloce 5: air crouch (desktop _ue59, Opus, 2026-11-19) - pose PASS on all 3 traits, landing transition FAIL (stopped, 2 attempts) |  |  | legacy |
| 2026-11-19 | crouch-veloce-4 |  | 4162c5ea | ? | Crouch veloce 4: ground round 3 (desktop _ue59, Opus, 2026-11-19) - GROUND Fable PASS (narrow), sent to the owner |  |  | legacy |
| 2026-11-19 | crouch-veloce-3 |  | 8478060a | ? | Crouch veloce, checkpoint 3 (desktop _ue59, Opus, 2026-11-19) - GROUND visible and in review, AIR stopped (2 attempts) |  |  | legacy |
| 2026-11-19 | crouch-veloce-2 |  | 67a2348b | ? | Crouch veloce, checkpoint 2 (desktop _ue59, Opus, 2026-11-19) - STOPPED: ground clips not visible, air pose FAIL (own check) |  |  | legacy |
| 2026-11-19 | critico-estetico |  | ae7ab3c9 | ? | Handover: critico estetico nelle review (anim + VFX) — 2026-11-19 |  |  | legacy |
| 2026-11-19 | clip-isolation-1 |  | 22e53000 | ? | Clip isolation 1 (cloud, Opus, 2026-11-19 19:03-19:50 UTC) - offline clip-in-isolation gate + first results |  |  | legacy |
| 2026-11-19 | anim-setup-4 |  | cb72849c | ? | Anim setup 4 (desktop _ue59, Opus, 2026-11-19 19:55-21:00 UTC) - clip fixes saved, slide marker, slopes, review |  |  | legacy |
| 2026-11-19 | anim-setup-3 |  | 7c46884a | ? | Anim setup 3 (desktop _ue59, Opus, 2026-11-19 19:20-20:00 UTC) - clip gate calibrated, generic clip fixes, skid guard follow-ups |  |  | legacy |
| 2026-11-19 | anim-setup-2 |  | 5a0e2cd9 | ? | Anim setup 2 (desktop _ue59, Opus, 2026-11-19 18:40-~19:40 UTC) - skid foot pop: turn follows the clip + pop guard |  |  | legacy |
| 2026-11-19 | anim-setup-1 |  | 7f6c441c | ? | Anim setup 1 (desktop _ue59, Opus, 2026-11-19 18:13-18:45 UTC) - audit + run stop hand-off PASS + skid turn side PASS |  |  | legacy |
| 2026-11-18 | vfx-v3-r3 |  | 6610b32b | ? | Handover VFX v3 r3 (2026-11-18, laptop, Opus, coordinator extension +5-8 $) |  |  | legacy |
| 2026-11-18 | vfx-v3-r2 |  | 57138b7c | ? | Handover VFX v3 r2 (2026-11-18, laptop, Opus, budget ~15 $) |  |  | legacy |
| 2026-11-18 | vfx-v3-r1 |  | 6984be39 | ? | Handover VFX v3 "Astro Bot semi-realistic" r1 (2026-11-18, desktop _ue59, Opus medium) |  |  | legacy |
| 2026-11-18 | vfx-v2-r1 |  | 9bc3d6d3 | ? | Handover VFX v2 "Astro Bot" (2026-11-18, laptop + UE 5.9 editor, Opus medium, Fable 5.2 high review) |  |  | legacy |
| 2026-11-18 | skid-ss180turn2-2 |  | 3eecfcea | ? | Skid SS_180_Turn2_Src run + capture (desktop, Opus medium, 2026-11-18) - PASS on facing and pelvis |  |  | legacy |
| 2026-11-18 | skid-root-1 |  | 83a98a6a | ? | Skid root 180 exact (desktop, Opus medium, 2026-11-18) - clip and layer done, capture BLOCKED |  |  | legacy |
| 2026-11-18 | skid-main-graph-1 |  | 97d893ef | ? | Skid in ABP_GSTN_Locomotion (desktop, 2026-11-18) - wiring DONE, review Fable FAIL (gioco) |  |  | legacy |
| 2026-11-18 | run-stop-1 |  | 6c22563e | ? | Run stop (Ganondorf-style) - desktop, 2026-11-18/19 - wiring DONE, clip review FAIL (posa) |  |  | legacy |
| 2026-11-18 | run-start-stop-skid-1 |  | d5759018 | ? | Handover: run start / stop / skid 1 (desktop, 2026-11-18) |  |  | legacy |
| 2026-11-18 | playtest-bugs-1118 |  | 650953d6 | ? | Playtest bugs 2026-11-18 (fisso, Opus medium, _ue59) — handover |  |  | legacy |
| 2026-11-18 | merge-skid-camera-jump-1 |  | 2c0726bc | ? | Merge skid/camera/jump on _ue59 (desktop, Opus medium, 2026-11-18) — setup DONE (06:30Z run), skid capture NOT done |  |  | legacy |
| 2026-11-18 | locomotion-fix-1 |  | c97c39f4 | ? | Locomotion fix from the owner's playtest (desktop, 2026-11-18) - commit 9f65c7fb, branch claude/desktop-jab-fk |  |  | legacy |
| 2026-11-18 | jab-fk-3 |  | da26dfb3 | ? | Handover: Overlord jab round 3 (desktop, 2026-11-18). Jab 1 Fable PASS (pose), jab 2 still PASS |  |  | legacy |
| 2026-11-18 | jab-fk-2 |  | e405d981 | ? | Handover: Overlord jab round 2 (desktop, 2026-11-18). Jab 2 Fable PASS, jab 1 Fable FAIL (narrow, posa only) |  |  | legacy |
| 2026-11-18 | jab-fk-1 |  | 496eb8c9 | ? | Handover: Overlord jab, owner keys copied bone for bone (FK), round 1 built + captured, Fable FAIL x2 (desktop, 2026-11-18) |  |  | legacy |
| 2026-11-18 | hitstop-sakurai-1 |  | 2530da9a | build+test OK, capture done, no code change. SUBAGENTI: none. COSTO: n/a (laptop thread). | +test OK, capture done, no code change. SUBAGENTI: none. COSTO: n/a (laptop thread). |  |  | legacy |
| 2026-11-18 | hit-reactions-1 |  | 3e88c938 | ? | Handover HIT-REACTIONS-1: additive di colpo direzionali (fisso, _ue59, 2026-11-18) |  |  | legacy |
| 2026-11-18 | f4-crash-fix |  | 72d1afaf | ? | F4 crash fix (desktop, _ue59, 2026-11-18), branch claude/project-thread-98dml5 |  |  | legacy |
| 2026-11-18 | enginewire-eval |  | e02924b6 | ? | Valutazione ChiR24/Unreal_mcp (EngineWire) per AnimBP — 2026-11-18 |  |  | legacy |
| 2026-11-18 | crouch-veloce-1 |  | 4006ec25 | ? | Crouch veloce, checkpoint 1 (cloud, Opus, 2026-11-18) |  |  | legacy |
| 2026-11-18 | camera-tiltshift-1 |  | 142f577e | ? | Handover camera-tiltshift-1 (cloud, Opus medium, 2026-11-18) |  |  | legacy |
| 2026-11-18 | anim-toolsets |  | ca107e13 | ? | Toolset MCP per AnimBP e Chooser (GSTNAnimToolsets) — 2026-11-18 |  |  | legacy |
| 2026-11-18 | air-momentum-1 |  | 82d8e0e3 | ? | Air momentum 1 (thread vbnr9g, cloud, 2026-11-18) — code only, NOT compiled |  |  | legacy |
| 2026-11-18 | additive-lean-1 |  | a0971254 | ? | Handover: additive lean 1 (cloud, 2026-11-18) |  |  | legacy |
| 2026-11-17 | wall-ceiling-bounce-1 |  | 3c274346 | ? | Wall + ceiling default bounce (cloud code, desktop build/test, Opus medium, 2026-11-17). Branch `claude/project-thread-h2hlp5` from `claude/playtest-fixes-1117c` 23fb94a |  |  | legacy |
| 2026-11-17 | wall-bounce-ue59-check-1 |  | 6c0f60e3 | ? | Wall bounce: _ue59 build, test, bump reaction rules, PIE check (fisso, Opus, 2026-11-17) |  |  | legacy |
| 2026-11-17 | qa-movement-1117 |  | 180164f3 | ? | QA movimento 1117 (laptop, Opus, UE 5.9). Branch `claude/qa-movement-1117` from `claude/playtest-fixes-1117` c2a2c1d6 |  |  | legacy |
| 2026-11-17 | polish-m4a |  | a41f5bac | ? | Polish M4a: run rules from the owner (L3 middle stage, resume after skid). Cloud, Opus, NOT compiled |  |  | legacy |
| 2026-11-17 | polish-m2-r4 |  | e7757181 | ? | Handover polish M2 r4: giro mirato su palline, anello e bump (2026-11-17, portatile + editor UE 5.9, Opus medium) |  |  | legacy |
| 2026-11-17 | polish-m2-r3 |  | c9ab7eeb | ? | Handover polish M2 r3: kit VFX, giro 3 (ultimo) (2026-11-17, portatile + editor UE 5.9, Opus) |  |  | legacy |
| 2026-11-17 | polish-m2-r2 |  | 69ddff1e | ? | Handover polish M2 r2: kit VFX, giro 2 (2026-11-17, portatile + editor UE 5.9, Opus) |  |  | legacy |
| 2026-11-17 | polish-m2 |  | b30b7110 | ? | Handover polish M2 r1: kit VFX v1 (2026-11-17, portatile + editor UE 5.9, Opus, budget alzato dall'owner questa settimana) |  |  | legacy |
| 2026-11-17 | polish-m1 |  | 9a702cc9 | ? | Handover M1: import skid/180/wall slide + reaction bones + depth marker holo (2026-11-17) |  |  | legacy |
| 2026-11-17 | polish-m0 |  | 4e60a407 | ? | Handover polish M0: fondamenta di presentazione (2026-11-17, cloud, Opus high, budget 13 $, costo stimato ~10 $) |  |  | legacy |
| 2026-11-17 | playtest-fixes-1117c |  | a1ef771f | ? | Playtest fixes 1117c (fisso, _ue59, Opus, 2026-11-17 01:15-~04:00Z). Branch `claude/playtest-fixes-1117c` da `claude/playtest-fixes-1117` c2a2c1d6 |  |  | legacy |
| 2026-11-17 | playtest-fixes-1117b |  | c2a2c1d6 | ? | Playtest fixes 1117b (desktop, _ue59, Opus, 2026-11-17 ~02:10). Branch `claude/playtest-fixes-1117` (on 87aa5bc4). Budget reached: stopped here. |  |  | legacy |
| 2026-11-17 | playtest-fixes-1117 |  | 87aa5bc4 | ? | Playtest fixes 2026-11-17 (desktop, _ue59, Opus). Branch `claude/playtest-fixes-1117` from `claude/kit-playtest-1116` 9658b271 |  |  | legacy |
| 2026-11-17 | m3-air-turn |  | 0c177109 | ? | M3 air turn fix (cloud, Opus, NOT compiled). Branch `claude/project-thread-1d70rm` from `claude/qa-movement-1117` 180164f3 |  |  | legacy |
| 2026-11-17 | landing-capsule-bounce-fixes |  | 615bd9a5 | ? | Landing, capsule and bounce fixes (cloud, 2026-11-17), branch claude/project-thread-z9mi0s |  |  | legacy |
| 2026-11-17 | jump-hold-gravity |  | bcddd1d8 | ? | Jump: owner's hold-gravity model (cloud, Opus high, NOT compiled). Branch `claude/project-thread-qaz1xr` from `claude/project-thread-98dml5` 72d1afaf |  |  | legacy |
| 2026-11-17 | hitstop-downed-jab-1 |  | cc7edf10 | ? | Hitstop gravity, downed dodge buffer, Overlord jab walk, dair landing feet, skid clip diagnosis (cloud, Opus high, 2026-11-17) |  |  | legacy |
| 2026-11-17 | ground-contact-fix-1 |  | f57c552f | ? | Ground contact fix 1 (cloud, Opus high, 2026-11-17, branch claude/project-thread-27htqa from 98dml5 164975b1) |  |  | legacy |
| 2026-11-17 | feel-f4-desktop |  | c47517d6 | ? | F4 desktop: dropkick recheck, F4 build, Overlord kit (desktop, _ue59, Opus, 2026-11-17), branch claude/project-thread-98dml5 |  |  | legacy |
| 2026-11-17 | feel-f2-knockback-smash |  | 736f9942 | ? | F2 handover: knockback with the Smash formula (2026-11-17, cloud, Opus high, not compiled) |  |  | legacy |
| 2026-11-17 | feel-f1-dodge-lag |  | 207ddd28 | ? | F1 dodge ending lag + re-dodge lock (cloud, Opus, 2026-11-17). Branch `claude/project-thread-kfq87p` from `claude/project-thread-v94blx` 721c9b9c |  |  | legacy |
| 2026-11-17 | dodge-fallback-1117 |  | 7d7b4f20 | ? | Dodge long jump, downed roll, move fallback (cloud + desktop build, Opus, 2026-11-17). Branch `claude/project-thread-v94blx` from `claude/playtest-fixes-1117c` 23fb94a4 |  |  | legacy |
| 2026-11-17 | depth-marker-smoothing-1 |  | 16131b6c | ? | Depth marker + debug shapes follow the smoothed mesh (thread rwaob2, 2026-11-17) |  |  | legacy |
| 2026-11-17 | dair-v10-dropkick-bounce-4 |  | 76a9b6c3 | ? | dair V10 R4 (LightTuck) + shared defence rules, thread dair-dropkick-anim (desktop, _ue59, 2026-11-17), branch claude/project-thread-98dml5 |  |  | legacy |
| 2026-11-17 | dair-v10-dropkick-bounce-3 |  | 97d7aabe | ? | dair V10 + dropkick bounce, ROUND 3 (last pose round), thread dair-dropkick-anim (desktop, _ue59, 2026-11-17), branch claude/project-thread-98dml5 |  |  | legacy |
| 2026-11-17 | dair-v10-dropkick-bounce-2 |  | 716d492c | ? | dair V10 + dropkick bounce, ROUND 2 (pose round 1/3), thread dair-dropkick-anim (desktop, _ue59, 2026-11-17), branch claude/project-thread-98dml5 |  |  | legacy |
| 2026-11-17 | dair-v10-dropkick-bounce-1 |  | a78cec35 | ? | dair V10 + dropkick tech bounce, thread dair-dropkick-anim (desktop, _ue59, 2026-11-17), branch claude/project-thread-98dml5 from 9a702cc9 |  |  | legacy |
| 2026-11-17 | camera-anchor-1 |  | 8f28c410 | ? | Camera anchor 1 (cloud, Opus, 2026-11-17) — NOT COMPILED |  |  | legacy |
| 2026-11-17 | brief-dair-v9-charge-jitter |  | a1ef771f | ? | Brief: DAir V9, scatto della testa nella carica (diagnosi 2026-11-17, thread playtest-fixes-1117c) |  |  | legacy |
| 2026-11-17 | bounce-vfx-capture-1 |  | 3fd73243 | ? | Bounces missing in the M2 VFX capture (cloud, Opus medium, 2026-11-17). Branch `claude/project-thread-cocsel` from `claude/project-thread-lrogpg` 69ddff1e |  |  | legacy |
| 2026-11-16 | yaw-offset-1 |  | 45ab53f8 | ? | Handover yaw-offset-1: sideways launch angle per hitbox (2026-11-16) |  |  | legacy |
| 2026-11-16 | tumble-recovery-1 |  | 8d4b21e5 | ? | Tumble air recovery (B) + balloon knockback — 2026-11-16 |  |  | legacy |
| 2026-11-16 | timeline-nodes-2 |  | 466fc1ae | ? | Handover: timeline nodes, checkpoint 2 (2A Wait Command + 3A Wait Combat Frames task + validator hints) |  |  | legacy |
| 2026-11-16 | timeline-nodes-1 |  | 118afe21 | ? | Handover: timeline nodes, checkpoint 1 (1A Play Combat Timeline And Wait + 1B Start Combat Move) |  |  | legacy |
| 2026-11-16 | stance-offset |  | d67011e4 | ? | STANCE-OFFSET handover: upper-body stance offset after moves, option A (desktop, 2026-11-16) |  |  | legacy |
| 2026-11-16 | pushbox-p5 |  | c28a5777 | ? | PUSHBOX-P5 handover: minion core + pushbox, owner PIE bug (desktop, 2026-11-16). DONE (code, tests, 3 captures) |  |  | legacy |
| 2026-11-16 | pushbox-p4 |  | 0f94b163 | ? | PUSHBOX-P4 handover: rigid core + stronger soft pushbox (desktop, 2026-11-16). DONE (code, tests, 2 captures) |  |  | legacy |
| 2026-11-16 | pushbox-p3 |  | bb582dcb | ? | PUSHBOX-P3 handover: pushbox P2 in game, high-percent dair + dropkick 275 cm (desktop, 2026-11-16). DONE (captures), knockdown still not seen |  |  | legacy |
| 2026-11-16 | night-root |  | fb4e8327 | ? | NIGHT-ROOT handover: montage root lock tried, measured WRONG, reverted (desktop, 2026-11-16) |  |  | legacy |
| 2026-11-16 | night-knockdown |  | 9307e910 | ? | NIGHT-KD-1 handover: the dummy stays down after a knockdown (desktop, 2026-11-16). DONE |  |  | legacy |
| 2026-11-16 | night-footlock-brief |  | b7dd49f9 | ? | BRIEF night-footlock: keep the feet planted while a montage blends back to idle (owner 2026-11-16: option B, blend-out only) |  |  | legacy |
| 2026-11-16 | night-footlock |  | c64d0471 | ? | NIGHT-FOOTLOCK handover: feet planted while a montage blends back to idle, then a step (desktop, 2026-11-16) |  |  | legacy |
| 2026-11-16 | night-abp |  | 8301cf41 | ? | NIGHT-ABP handover: feet creep + crouch after reactions, DIAGNOSIS ONLY (desktop, 2026-11-16) |  |  | legacy |
| 2026-11-16 | ledge-check-1 |  | 9a2f4736 | ? | Ledge Check track (A) + design of tumble air recovery (B) and balloon knockback — 2026-11-16 |  |  | legacy |
| 2026-11-16 | launch-light-kit-1 |  | 102da424 | ? | Lancio delle mosse del kit LEGGERO a ~20% — 2026-11-16 (cloud, Opus, ~3 $) |  |  | legacy |
| 2026-11-16 | kit-playtest-1116 |  | 9658b271 | ? | Kit di playtest, L3, stick analogico, partenza/rotazioni — 2026-11-16 (fisso, Opus, _ue59) |  |  | legacy |
| 2026-11-16 | integ-playtest-1116 |  | b528f9a8 | ? | Integrazione playtest 1116 — 2026-11-16 |  |  | legacy |
| 2026-11-16 | integ-night-1116 |  | c6a0beaf | ? | Handover: integration night 2026-11-16 (desktop, Opus medium) |  |  | legacy |
| 2026-11-16 | hurtbox-follow-bones |  | 6bfba81b | ? | Hurtboxes follow the bones per move (cloud, 2026-11-16) |  |  | legacy |
| 2026-11-16 | hitbox-editor-native |  | 50a91a0c | ? | Hitbox editor: native feel, Details per hitbox, rename, parenting (cloud, 2026-11-16) |  |  | legacy |
| 2026-11-16 | hit-react-int-and-mario-p1 |  | 4313f43d | ? | Handover: hit-react captures + Mario run P1 integration (desktop, _ue59, 2026-11-16, Sonnet) |  |  | legacy |
| 2026-11-16 | hit-react-directional |  | 8a490734 | ? | HIT-REACT-DIRECTIONAL handover: 4 directional additives on the torso, ground and air (desktop, worktree, 2026-11-16) |  |  | legacy |
| 2026-11-16 | ground-crouch-1 |  | 6c9d7c1d | ? | Ground crouch, checkpoint 1 (cloud, 2026-11-16) |  |  | legacy |
| 2026-11-16 | ground-bounce-1 |  | f0ca95c3 | ? | Ground bounce: hard bounce by speed + tunable tech bounce (cloud, 2026-11-16). NOT COMPILED |  |  | legacy |
| 2026-11-16 | gravita-audit-1 |  | 8f7901ac | ? | Gravità: audit di tutte le meccaniche (thread cloud, sola lettura, 2026-11-16) |  |  | legacy |
| 2026-11-16 | gravita-a-1 |  | d3b642ce | ? | Gravità A: sim corretto a gravità inclinata (2026-11-16, cloud, NON compilato) |  |  | legacy |
| 2026-11-16 | dropkick-air-timeout-1 |  | 487134a6 | ? | Dropkick air timeout + landing lag / coyote report (2026-11-16) |  |  | legacy |
| 2026-11-16 | debug-options-window-1 |  | b654ebc8 | ? | Debug Options window (editor tab) — handover 1 |  |  | legacy |
| 2026-11-16 | debug-hitbox-hub-1 |  | 6d0ab431 | ? | DEBUG-HITBOX-HUB-1 handover (desktop, _ue59, 2026-11-16). PARTIAL: code done and tested, in-game debug draw still not seen |  |  | legacy |
| 2026-11-16 | corsa-mario-p2-p3 |  | 45e8b326 | ? | Handover: Mario run P2 + P3 + jump cut ramp (2026-11-16, cloud, Opus, branch claude/project-thread-33ixjz from claude/integ-playtest-1116 b528f9a8) |  |  | legacy |
| 2026-11-16 | corsa-mario-p1 |  | 1a5c7cb5 | ? | Handover: Mario run P1 (2026-11-16, cloud, Opus, branch claude/project-thread-dru892 from feature d258c41c) |  |  | legacy |
| 2026-11-16 | ci-runner-2026-11-16 |  | 6640acbc | ? | Handover: CI sul portatile, push senza prompt, pulizia branch (2026-11-16) |  |  | legacy |
| 2026-11-16 | bp-state-events-p1 |  | 873700d6 | ? | Handover — BP state queries + typed events (bp-exposure P1), 2026-11-16 |  |  | legacy |
| 2026-11-16 | attacchi-stick-reverse-1 |  | 31a1a93a | ? | Attacchi verso lo stick + finestra di reverse (thread 3j0pgk, 2026-11-16) |  |  | legacy |
| 2026-11-16 | air-crouch-1 |  | d35a3874 | ? | Air crouch, checkpoint 1 (cloud, 2026-11-16) |  |  | legacy |
| 2026-11-15 | pushbox-p2 |  | 4f81e809 | ? | PUSHBOX-P2 handover: pushbox per state tag + dair/dropkick captures (desktop, 2026-11-15). DONE (code), knockdown not seen in game |  |  | legacy |
| 2026-11-15 | pushbox-p1 |  | d50bfbd4 | ? | PUSHBOX-P1 handover: ECB ignores fighters + soft capped pushbox (desktop, 2026-11-15). DONE (P1), P2 not started |  |  | legacy |
| 2026-11-15 | montage-half-rate |  | 53a3bfe2 | ? | MONTAGE-HALF-RATE handover: cp5 review game-side bugs 1-3 (cloud, NOT BUILT, 2026-11-15) |  |  | legacy |
| 2026-11-15 | montage-exit-1 |  | b925ea44 | ? | MONTAGE-EXIT-1 handover: jab squat and down-air cut (laptop, UE 5.9, 2026-11-15) |  |  | legacy |
| 2026-11-15 | jab-dropkick-r1 |  | d8c1046f | ? | Handover: jab arc + dropkick r0 restore, round 1 (desktop, UE 5.9, 2026-11-15) — built, awaiting rule-10 review |  |  | legacy |
| 2026-11-15 | jab-dropkick-diagnosis |  | 54b061aa | ? | Handover: jab arc + dropkick pose diagnosis (cloud, no editor, read-only, 2026-11-15, ~$5 est.) |  |  | legacy |
| 2026-11-15 | integ-cp3 |  | 9ffeb7b8 | ? | INTEG-CP3 handover (desktop, 2026-11-15) |  |  | legacy |
| 2026-11-15 | hitbox-editor-h1 |  | b9deccc5 | ? | Hitbox editor H1: setup scripts never overwrite hand edits (cloud, 2026-11-15) |  |  | legacy |
| 2026-11-15 | dropkick-land-1 |  | 964bc877 | ? | DROPKICK-LAND-1 handover: dropkick held until landing, first-frame jitter (cloud, NOT BUILT, 2026-11-15) |  |  | legacy |
| 2026-11-15 | dropkick-capsule-3 |  | a95e17d4 | ? | DROPKICK-CAPSULE-3 handover: the two Body Capsule code bugs fixed (desktop, 2026-11-15). DONE, 1 attempt |  |  | legacy |
| 2026-11-15 | dropkick-capsule-2 |  | 6df6404f | ? | DROPKICK-CAPSULE-2 handover: desktop build + verify of the Body Capsule track, hold window 2A (desktop, 2026-11-15) — PARTIAL: 2 code bugs left |  |  | legacy |
| 2026-11-15 | dropkick-capsule-1 |  | 82f2a007 | ? | DROPKICK-CAPSULE-1 handover: movement capsule on the torso, per-move capsule track (cloud, NOT BUILT, 2026-11-15) |  |  | legacy |
| 2026-11-15 | desktop-integ-cp6 |  | 3d9567e5 | ? | Desktop handover: integ-cp3 PIE harness + rule-10 captures (2026-11-15, _ue59, Sonnet, ~$5 est.) |  |  | legacy |
| 2026-11-15 | desktop-integ-cp5 |  | 0a77b8d3 | ? | Desktop handover: integ-cp3 with CP4 + CP5 (2026-11-15, _ue59, Sonnet, ~$3 est.) |  |  | legacy |
| 2026-11-15 | desktop-integ-cp3-montage-merge |  | 069287f7 | ? | Desktop handover: integ-cp3 + montage half-rate fix (2026-11-15, _ue59, Sonnet, ~$5 est.) |  |  | legacy |
| 2026-11-15 | desktop-double-shot-fix |  | e9188b6b | ? | Desktop handover: CP3 double-shot "no projectile" (2026-11-15, _ue59, Opus, ~$12 est.) |  |  | legacy |
| 2026-11-15 | cp5b-rule10-review |  | 9d956124 | ? | Handover: rule-10 review of cp5b recaptures (cloud, read-only, 2026-11-15, ~$6 est.) |  |  | legacy |
| 2026-11-15 | cp5-rule10-review |  | 697b17bf | ? | Handover: rule-10 cloud review of the cp5 captures (2026-11-15, cloud, Fable, ~$18 est., not measured) |  |  | legacy |
| 2026-11-15 | combat-plugin-bp-cp5 |  | 77661813 | ? | COMBAT-PLUGIN-BP CP5 handover (cloud, 2026-11-15) |  |  | legacy |
| 2026-11-15 | combat-plugin-bp-cp4 |  | deb4c840 | ? | COMBAT-PLUGIN-BP CP4 handover (cloud, 2026-11-15) |  |  | legacy |
| 2026-11-15 | combat-plugin-bp-cp3 |  | 1d1b0d5d | ? | COMBAT-PLUGIN-BP CP3 handover (cloud, 2026-11-15) |  |  | legacy |
| 2026-11-15 | combat-plugin-bp-cp2 |  | e2ab23e7 | ? | COMBAT-PLUGIN-BP CP2 handover (cloud, 2026-11-15) |  |  | legacy |
| 2026-11-15 | capsule-moves-1 |  | c2a3f3be | ? | CAPSULE-MOVES-1 handover: Body Capsule data for dair v9; knockdown and crouch need decisions (desktop, 2026-11-15). PARTIAL |  |  | legacy |
| 2026-11-15 | anim-skill-revisore-esecutore |  | 71884822 | ? | Handover: skill revisore + esecutore e contratto comune (2026-11-15, cloud, doc + 1 script) |  |  | legacy |
| 2026-11-15 | anim-round-2-postmerge |  | d311d243 | ? | ANIM ROUND 2 post-merge + CP2 desktop build (overnight desktop, UE 5.9, 2026-11-15) |  |  | legacy |
| 2026-11-15 | anim-round-2 |  | 58625edb | ? | ANIM ROUND 2 handover: jab v3 r2, dropkick r1 built, down-air waits for the code fix (desktop, UE 5.9, 2026-11-15) |  |  | legacy |
| 2026-11-14 | react-hook-6-review |  | 27ded15a | ? | Handover: react-hook-6 rule-10 review (back hits after the hit-turn fix), 2026-11-14 |  |  | legacy |
| 2026-11-14 | react-hook-5-capture |  | fce696c8 | ? | react-hook-5 capture (desktop, _ue59): handover |  |  | legacy |
| 2026-11-14 | react-hook-4-review |  | 31d2f686 | ? | react-hook-4 rule-10 review (cloud): handover |  |  | legacy |
| 2026-11-14 | react-hook-4-capture |  | 06481cb2 | ? | react-hook-4 capture (desktop, _ue59): handover |  |  | legacy |
| 2026-11-14 | react-hook-4 |  | b3cf4505 | ? | react-hook-4 (desktop, _ue59): handover |  |  | legacy |
| 2026-11-14 | react-hook-3 |  | d27c77f5 | ? | REACT-HOOK-3 handover: playtest of the GroundBounce/Tech input fix (2026-11-14) |  |  | legacy |
| 2026-11-14 | react-hook-2 |  | 8393925f | ? | REACT-HOOK-2 handover: game-side fixes of the react-hook-1 review (2026-11-14) |  |  | legacy |
| 2026-11-14 | react-hook-1 |  | 8097648f | ? | REACT-HOOK-1 handover: victim reaction hook, get-up roll travel, crouch mitigation (cloud, 2026-11-14) |  |  | legacy |
| 2026-11-14 | launch-impacts |  | 7ee2d5a3 | ? | Launch, ground bounce, wall splat, knockdown (laptop, UE 5.9, 2026-11-14) |  |  | legacy |
| 2026-11-14 | combined-ue59-build |  | 867f2b39 | ? | Combined branch for the owner's playtest (desktop _ue59, 2026-11-14) |  |  | legacy |
| 2026-11-14 | combat-plugin-docs |  | 6704f8e4 | ? | COMBAT-PLUGIN-DOCS handover (cloud, solo documentazione, 2026-11-14) |  |  | legacy |
| 2026-11-14 | combat-plugin-bp-plan |  | d7851d36 | ? | Piano: plugin di combattimento estendibile da Blueprint (CP0, solo piano, 2026-11-14) |  |  | legacy |
| 2026-11-14 | combat-plugin-bp-cp1 |  | 57301f8f | ? | COMBAT-PLUGIN-BP CP1 handover (cloud, 2026-11-14) |  |  | legacy |
| 2026-11-14 | combat-plugin-bp-cp0 |  | d7851d36 | ? | COMBAT-PLUGIN-BP CP0 handover (cloud, solo piano, 2026-11-14) |  |  | legacy |
| 2026-11-14 | back-hit-turn |  | dbbd9ab3 | ? | Back-hit turn (thread "Turn victim on back hits"): handover, 2026-11-14 ~22:45Z |  |  | legacy |
| 2026-11-14 | attack-aiming |  | 3ad9b085 | ? | Attack aiming in startup: per-move steering (laptop, UE 5.9, 2026-11-14) |  |  | legacy |
| 2026-11-14 | anim-finish-brief |  | bf61354c | ? | Brief: finire le mosse dell'Overlord e pose di reazione dei manichini (ANIM-FINISH-1, 2026-11-14) |  |  | legacy |
| 2026-11-14 | anim-finish-4-review |  | f5377ba2 | ? | ANIM-FINISH-4 rule-10 review handover: jab v3 r1 and down-air v9 blend-out (cloud, 2026-11-14) |  |  | legacy |
| 2026-11-14 | anim-finish-4 |  | cb0756fb | ? | ANIM-FINISH-4 handover: down-air blend-out, jab v3 round 1, dropkick poses (desktop, UE 5.9, 2026-11-14) |  |  | legacy |
| 2026-11-14 | anim-finish-3 |  | 25550923 | ? | ANIM-FINISH-3 handover: reaction fixes and first Play captures (desktop, UE 5.9, 2026-11-14) |  |  | legacy |
| 2026-11-14 | anim-finish-2 |  | 624286d8 | ? | ANIM-FINISH-2 handover: forward roll, back roll over a shoulder (desktop, UE 5.9, 2026-11-14) |  |  | legacy |
| 2026-11-14 | anim-finish-1 |  | 66967408 | ? | ANIM-FINISH-1 handover: victim reactions, first pass (desktop, UE 5.9, 2026-11-14) |  |  | legacy |
| 2026-11-13 | timeline-crash-outliner |  | e1f7e8e9 | ? | Timeline editor crash, montage end, hitbox outliner (cloud, 2026-11-13) |  |  | legacy |
| 2026-11-13 | playtest-desktop-1 |  | 6e62254b | ? | First owner playtest on the desktop, L_Test_Hub (desktop, UE 5.9, 2026-11-13) |  |  | legacy |
| 2026-11-13 | pad-menu-1 |  | 7c0e6cdb | ? | Loadout screen on the pad, GASP input conflicts, loadout debug pad (laptop, UE 5.9, 2026-11-13) |  |  | legacy |
| 2026-11-13 | momentum-slide |  | ba86b6ff | ? | Momentum slide on ground attacks (cloud, 2026-11-13/14) |  |  | legacy |
| 2026-11-13 | m11-slice20 |  | cc69ab5c | ? | M11 slice 20: pre-mission loadout screen (laptop, 2026-11-13) |  |  | legacy |
| 2026-11-13 | m11-slice19 |  | fbf98070 | ? | M11 slice 19: L7d the dome pushes back whoever hits it from outside (laptop, 2026-11-13) |  |  | legacy |
| 2026-11-13 | m11-slice18 |  | e7a0b136 | ? | M11 slice 18: L7c the shield-backpack dome blocks hits (laptop, 2026-11-13) |  |  | legacy |
| 2026-11-13 | m11-slice17 |  | 8d6ade33 | ? | M11 slice 17: L10 first mod, first aimed move, kit swap scenarios (laptop, 2026-11-13) |  |  | legacy |
| 2026-11-13 | m11-slice16 |  | 732a64c0 | ? | M11 slice 16: L7b backpack move slots, memory, jetpack, dome state (laptop, 2026-11-13) |  |  | legacy |
| 2026-11-13 | m11-merge-ue59 |  | 61086557 | ? | M11 chain on UE 5.9 + L_Test_Hub as startup map (desktop, 2026-11-13) |  |  | legacy |
| 2026-11-13 | m11-loadout-ue59 |  | 5cd4f426 | ? | M11 loadout screen merged onto the UE 5.9 line (laptop, 2026-11-13) |  |  | legacy |
| 2026-11-13 | designer-examples |  | dc3a7602 | ? | Designer examples: four moves made only of data (laptop, UE 5.9, 2026-11-13) |  |  | legacy |
| 2026-11-13 | backpack-look |  | fde5585f | ? | Worn backpacks visible on the back (laptop, UE 5.9, 2026-11-13) |  |  | legacy |
| 2026-11-13 | backpack-back |  | 2d505953 | ? | Backpack on the back follows the body (laptop, UE 5.9, 2026-11-13) |  |  | legacy |
| 2026-11-13 | anim-dair-10 |  | 5eb74224 | ? | Handover: down-air dell'Overlord v9, ultimo giro di pose; resta un difetto lato gioco (ANIM-DAIR-10, 2026-11-13) |  |  | legacy |
| 2026-11-12 | ue59-1 |  | 5860e8fc | ? | UE 5.9 trial and cut (2026-11-12/13) |  |  | legacy |
| 2026-11-12 | m11-verify-1 |  | 7c6c441f | ? | M11 verify 1: laptop slices L1-L8 on the desktop (2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice9 |  | c4207dbb | ? | M11 slice L6: equipment look (implants, connector, cosmetic mods) (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice8 |  | 01173a47 | ? | M11 slice L4: reach scaling on ReachAxis, sweet/sour follow the blade (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice7 |  | 319aad5a | ? | M11 slice L3: support weapon stats rule, in-match special swap (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice6 |  | 971c85a4 | ? | M11 slice L2: ground pickups, plugin GSTNPickups (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice5 |  | 759372df | ? | M11 slice L1 (thread "K5"): loadout seams (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice15 |  | 9e2ee9ce | ? | M11 slice 15: L9 aimed ranged moves (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice14 |  | 69318471 | ? | M11 slice 14: kit swap rules, owner answers M11.2/3/4/6 (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice13 |  | 095da6f3 | ? | M11 slice L8: mod editor (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice12 |  | 73682872 | ? | M11 slice L7: backpacks (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice11 |  | ff4eac17 | ? | M11 slice L5b: modded moves run their own timeline in the simulation (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | m11-slice10 |  | d9c1abec | ? | M11 slice L5: kit mods (moveset and stats mods, special unlocks, registry cap) (laptop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | io-2d |  | b00a916e | ? | IO-2d: editor exit crash fixed, final gate (desktop, 2026-11-12) |  |  | legacy |
| 2026-11-12 | combat-sync-1 |  | d95fe747 | ? | combat-sync-1: synced montage ~2 frames ahead, capsule at z 88.1 (desktop, 2026-11-12/13) |  |  | legacy |
| 2026-11-12 | anim-jab-5 |  | 8dd8537d | ? | Handover: jab Overlord v3 costruiti e visti in gioco, verdetto FAIL (ANIM-JAB-5, 2026-11-12) |  |  | legacy |
| 2026-11-12 | anim-jab-4 |  | b46421c8 | ? | Handover: Jab 2 dell'Overlord sul colpo, correzione di sincronizzazione come dato (ANIM-JAB-4, 2026-11-12) |  |  | legacy |
| 2026-11-12 | anim-jab-3 |  | a04830ad | ? | Handover: jab Overlord visto in gioco, kit di test e cattura PIE (ANIM-JAB-3, 2026-11-12) |  |  | legacy |
| 2026-11-12 | anim-dair-9 |  | 17bb8400 | ? | Handover: down-air dell'Overlord v8 costruito e visto in gioco, verdetto FAIL (ANIM-DAIR-9, 2026-11-12) |  |  | legacy |
| 2026-11-12 | anim-dair-8 |  | 393baa0b | ? | Handover: down-air dell'Overlord v8, parte senza editor (ANIM-DAIR-8, 2026-11-12) |  |  | legacy |
| 2026-11-11 | m11-slice4 |  | 614a0cff | ? | M11 slice K4: pre-playtest network check of the kit work (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | m11-slice3b |  | 0d8803e9 | ? | M11 slice 3b: held and kit swap buttons as data (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | m11-slice3 |  | 48fe6528 | ? | M11 slice 3 (K3): three test kit archetypes (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | m11-slice2 |  | 7d6e4b9c | ? | M11 slice 2 (K2): Smash-style kit throws (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | m11-slice1 |  | f5cd6c3b | ? | M11 slice 1 (K1): kit swap on the grab button (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | m11-plan |  | 5b52f024 | ? | Handover: piano a fette M11 "Kit in gioco" (portatile, solo doc, 2026-11-11) |  |  | legacy |
| 2026-11-11 | m10-slice9 |  | 4114f108 | ? | M10 slice 9: SUITE_DEFAULT in one PIE, G9 thrown enemies (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | m10-slice8 |  | 3cb19a4f | ? | M10 slice 8: G7 shoulder aim and Explode, G8 object ghost (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | m10-slice10 |  | 5dab832b | ? | M10 slice 10: throw wind-up, G12-G13 (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | io-2c |  | 9f9589b1 | ? | IO-2c: slot sets follow the button layout (laptop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | io-2b |  | 86ff24c9 | ? | IO-2b: rest of the single button layout (laptop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | io-2 |  | 4ef5cdb6 | ? | IO-2: single button layout (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | io-1 |  | 769b1fe8 | ? | IO-1: per local player key bindings (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-11 | gr-1 |  | b934f808 | ? | GR-1: GameRules with the Held piece (desktop, 2026-11-11) |  |  | legacy |
| 2026-11-10 | weakpoint-code-3b |  | ceb9d1c2 | ? | Weak point precision, code slice 3b (laptop, 2026-11-10) |  |  | legacy |
| 2026-11-10 | weakpoint-code-3 |  | 7487fa51 | ? | Weak point precision, code slice 3 (desktop, 2026-11-10) |  |  | legacy |
| 2026-11-10 | m10-slice7 |  | fbfc551b | ? | M10 slice 7: G7 hit ring and friendly fire by source, owner's pickup settings (desktop, 2026-11-10, 30 min window) |  |  | legacy |
| 2026-11-10 | m10-slice6 |  | 15472093 | ? | M10 slice 6: carry load and size classes (G6), impact behaviours (part of G7) (desktop, 2026-11-10) |  |  | legacy |
| 2026-11-10 | m10-slice5 |  | 182f64d6 | ? | M10 slice 5: the hold as a GSTNLink Hand link (G1), pickup by focus, minion thrown credit (desktop, 2026-11-10) |  |  | legacy |
| 2026-11-10 | m10-slice4 |  | 2a343957 | ? | M10 slice 4: pickup records in the interact probe (G2) and thrown-hit credit (G3) (desktop, 2026-11-10) |  |  | legacy |
| 2026-11-10 | m10-slice3 |  | 82bf38b2 | ? | M10 slice 3: held buttons in the kits, pickup target and prompt (desktop, 2026-11-10) |  |  | legacy |
| 2026-11-10 | m10-slice2 |  | 880f8c7b | ? | M10 slice 2: the hold as a link, default buttons (desktop, 2026-11-10) |  |  | legacy |
| 2026-11-10 | m10-slice1 |  | 1bbfa0c8 | ? | M10 slice 1: held objects end to end (desktop, 2026-11-10) |  |  | legacy |
| 2026-11-09 | weakpoint-code-2b |  | 92e9b029 | ? | Weak point precision, code slice 2b (laptop, 2026-11-09) |  |  | legacy |
| 2026-11-09 | weakpoint-code-2 |  | 35f15178 | ? | Weak point precision, code slice 2 (desktop, 2026-11-09) |  |  | legacy |
| 2026-11-09 | weakpoint-code-1 |  | 8cd88880 | ? | Weak point precision, code slice 1 (desktop, 2026-11-09) |  |  | legacy |
| 2026-11-09 | projectile-slice3 |  | dbda3046 | ? | Projectile slice 3: predicted ghost, compact spawn, bytes at scale (desktop, 2026-11-09) |  |  | legacy |
| 2026-11-09 | projectile-slice2 |  | 5ca91ce8 | ? | Projectile slice 2: fire ability, arc aim, world path verified (desktop, 2026-11-09) |  |  | legacy |
| 2026-11-09 | projectile-slice1 |  | 642f5165 | ? | Projectile slice 1: GSTNProjectile skeleton (desktop, 2026-11-09) |  |  | legacy |
| 2026-11-09 | netcode-step3 |  | 34ee78cd | ? | Netcode step 3: proxy send dividers + gates + hover soak (desktop, 2026-11-09) |  |  | legacy |
| 2026-11-09 | netcode-lever1 |  | 0ceec02b | ? | Netcode lever 1: players' replication traffic (desktop, 2026-11-09) |  |  | legacy |
| 2026-11-09 | m8-netcode-34 |  | d27bc868 | ? | M8 netcode levers 3 + 4 — laptop, 2026-11-09, branch claude/laptop-netcode-34 from 8cb155f7 |  |  | legacy |
| 2026-11-09 | m8-hover-oodle |  | 8cb155f7 | ? | M8 hover repro + netcode lever 2 (Oodle) — laptop, 2026-11-09, branch claude/laptop-hover2 from feature 90b60851 |  |  | legacy |
| 2026-11-08 | parts-rest |  | 44e71dac | ? | Parts leftovers (M4b P15-P19) handovers |  |  | legacy |
| 2026-11-08 | merge-feature-2026-11-08 |  | e4ac5b35 | ? | Merge to feature, 2026-11-08 (laptop) |  |  | legacy |
| 2026-11-08 | fwd-prediction |  | d23ffc36 | ? | Forward prediction (FP) handovers |  |  | legacy |
| 2026-11-07 | suite-default-diag |  | 5555a234 | ? | SUITE_DEFAULT failures on L_Test_Combat: diagnosis (desktop, 2026-11-07) |  |  | legacy |
| 2026-11-07 | merge-feature-2026-11-07 |  | d193f961 | ? | Handover: integration branch merge-feature-2026-11-07 |  |  | legacy |
| 2026-11-07 | anim-theory |  | 3f6fc068 | ? | Handover: guida di teoria dell'animazione (2026-11-07) |  |  | legacy |
| 2026-11-06 | traversal-rest |  | de3cb912 | ? | Traversal leftovers: T2 close-out (laptop, 2026-11-06) |  |  | legacy |
| 2026-11-06 | th-1b-kit-pickup |  | 584f1c6b | ? | Handover TH-1b: kit a terra (portatile, headless, 2026-11-06) |  |  | legacy |
| 2026-11-06 | test-level-brief |  | df63556e | ? | Brief TH-1: livello di test giocabile `L_Test_Hub` (fisso, RC con l'editor dell'owner, Sonnet, ~$5-8) |  |  | legacy |
| 2026-11-06 | test-hub |  | 45bfeedf | ? | Handover TH-2: crash del Play, kit a terra, cubo per kit (portatile, 2026-11-06) |  |  | legacy |
| 2026-11-06 | pianificazione-restante |  | b79771cc | ? | Handover: pianificazione delle milestone restanti (cloud, solo doc, 2026-11-06) |  |  | legacy |
| 2026-11-06 | pianificazione-2026-11-06 |  | df63556e | ? | Handover: pianificazione 2026-11-06 (cloud, Opus medium, solo doc) |  |  | legacy |
| 2026-11-06 | movimento |  | b72c608e | ? | Handover MOV-1: salto, rimbalzo, pad Xbox, slide (portatile, 2026-11-06) |  |  | legacy |
| 2026-11-06 | m8-minion |  | 3c149066 | ? | Handover M8 minion |  |  | legacy |
| 2026-11-06 | m8-g0b-brief |  | df63556e | ? | Brief M8-G0b: spike 1, baseline fighter AI (fisso, Sonnet, ~$5-8) |  |  | legacy |
| 2026-11-06 | m8-g0a-brief |  | df63556e | ? | Brief M8-G0a: audit S0 + spike 2 (portatile, Opus medium, ~$4-7) |  |  | legacy |
| 2026-11-06 | m5-rest |  | 90fcc9f8 | ? | M5 leftovers: E15 Gameplay Debugger category, E16 BakeCheck (laptop, 2026-11-06) |  |  | legacy |
| 2026-11-06 | m3-suite |  | be6ff01b | ? | R3-1 M3 suite stability (laptop, 2026-11-06) |  |  | legacy |
| 2026-11-03 | cp2-cp4-desktop-brief |  | 8511e0c8 | ? | Brief: passi desktop rimasti della pipeline (CP2 e CP4), 2026-11-03 |  |  | legacy |
| 2026-11-03 | casc-spacing-brief |  | bc539381 | ? | Brief: Cascadeur curves that match the Unreal build, then the physics panel switches (owner go 2026-11-03) |  |  | legacy |
| 2026-11-02 | spin-drill |  | 2c3ff009 | OK | grace e spin fino a terra verificati in gioco sul fisso, manca il feel dell'owner | 6 | 1 | ok |
| 2026-11-02 | m7-piggyback |  | dc87cec8 | ? | M7 piggyback handovers (per-thread file, from 2026-11-02) |  |  | legacy |
| 2026-11-02 | anim-pipeline-refinement-brief |  | f8ea2565 | ? | Brief: rifinitura pipeline animazione, punti senza editor (2026-11-02, owner approva PR #24) |  |  | legacy |
| 2026-11-02 | anim-pipeline |  | 64d642a3 | ? | Handover anim pipeline: fase B, jab v12 e Ganondorf v3.1 sul rig (2026-11-02, branch claude/project-thread-s125cq) |  |  | legacy |
