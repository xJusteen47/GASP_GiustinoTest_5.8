# Hitbox tune: jab e dropkick (thread m3qy7v, 2026-11-30)

Richiesta owner (2026-11-30): "tarare dimensione e posizione delle hitbox di jab e dropkick su una base ragionevole". Brief del coordinatore in 2
fasi (inventario + cattura PRIMA, poi taratura). Branch `claude/project-thread-m3qy7v` da `origin/main` 1d91c4d4, macchina: fisso, `_ue59`.

## Cosa gioca l'owner (inventario, `Saved/HitboxTune/inventory_before.txt` sul fisso)
- `KIT_Test_Playtest` (e BirdKnight/FlameFury/Voyager/OverlordDropkick): jab = `GA_Playtest_GroundHit` (timeline inline, montage
  AM_OverlordJab1V3); niente jab 2. Dropkick = `GA_Overlord_Dropkick` -> **`TL_Overlord_Dropkick`** (non i round TBK6/K7/K8).
- Jab 1/jab 2 (`TL_Overlord_Jab1/2`) solo in `KIT_Test_Overlord`.
- Spazio Root delle hitbox = centro della capsula di movimento (Mover, `ReadOwnPose`), X = fronte; capsula r30 hh86, piedi a z -86.

## Valori (solo dimensione, posizione, finestra attiva: i numeri del colpo sono quelli di prima)
| Mossa | Prima | Dopo |
|---|---|---|
| Jab Playtest (GA_Playtest_GroundHit) | 4 tracce di test: f4-7 sfera r50 x80->170 z0; f10-13 r45 su "hand_r" finto (1.4-2.6 m di lato); f16-19 r60 WorldAtMoveStart (200,-160); f20-23 r140 sul corpo | 1 traccia f[6,9): "Pugno" r18 (45,0,40)->(65,0,40), "Braccio" r15 (25,0,40)->(35,0,40), gruppo 0, sweep; colpo = vecchia traccia 1 (8 dmg, kb 462, growth 60, 30 gradi, hitstop 8/6); cancel in Special f6-28 tenuto |
| Jab 1 (TL_Overlord_Jab1) | f[6,9) sfera r45 (60,0,30)->(110,0,30) | f[6,9) Pugno r18 (45,0,40)->(65,0,40) + Braccio r15 (25,0,40)->(35,0,40); colpo 3/150/30, hitstop 4/3 |
| Jab 2 (TL_Overlord_Jab2) | f[9,12) sfera r50 (60,0,30)->(120,0,30) | f[9,12) Pugno r20 (50,0,35)->(72,0,35) + Braccio r16 (28,0,35)->(40,0,35); colpo 7/550/35, hitstop 6/4 |
| Dropkick (TL_Overlord_Dropkick) | f[15,59) una sfera r40 fissa a (127,-4,-28): ~51 cm davanti e sotto i piedi | Strong f[15,19): Sweet r24 sui piedi DISEGNATI dalla capsula greybox (79,8,26), prio 2; Sour capsula r17 anche->caviglie del manichino, prio 1. Late f[19,59) capsula r13 ginocchia->caviglie, prio 0. Colpo copiato (10 dmg, kb 851, growth 42, 40 gradi, hitstop 6/4) |

Perché il dropkick era staccato: la traccia Body Capsule (Body, offset (51.5,-10.5,82.4), f9-59) sposta l'ATTORE sul corpo; le chiavi Root
erano misurate dalla capsula in piedi. `setup_dropkick_hitboxes.py` ora misura dall'offset della traccia (`DROPKICK_BODY_OFFSET=0` = vecchio).
Greybox: durante il loop i piedi disegnati dalla capsula (clip `AS_GSTN_Greybox_Seq_AS_OverlordDropkick_Loop`, pelvi sul driver) stanno
35-50 cm sopra quelli del manichino; la Sweet segue i piedi disegnati (`DROPKICK_SWEET_ON=mannequin` per le animazioni definitive).

## Strumenti
- `Tools/GAS/timeline_text.py` (nuovo): lettura delle tracce dal testo della timeline, copia dei dati del colpo.
- `Tools/GAS/hitbox_tune_jab.py` (nuovo): riscrive solo le tracce hitbox di Jab1/Jab2/GA_Playtest_GroundHit con `JAB_BOXES`.
- `Tools/GAS/setup_overlord_jab_kit.py`: `JAB_BOXES` + `jab_hitboxes()`, una nuova esecuzione scrive le stesse due sfere.
- `Tools/GAS/setup_dropkick_hitboxes.py`: dati del colpo copiati (tabella HITS solo con `DROPKICK_HITS_TABLE=1`), offset Body Capsule, Sweet greybox.
- Ledger `setup_guard`: TL_Overlord_Jab1/2 (hitbox_tune_jab), TL_Overlord_Dropkick (setup_dropkick_hitboxes). GA_Playtest_GroundHit resta fuori dal ledger.

## Backup (sul fisso)
- `Saved/Backups/SetupGuard/20261130-034635/` TL_Overlord_Jab1, TL_Overlord_Jab2 (prima)
- `Saved/Backups/SetupGuard/20261130-034645/` TL_Overlord_Dropkick (prima)
- `Saved/Backups/HitboxTune/GA_Playtest_GroundHit.uasset` (prima)
- Stash `m3qy7v-ue59-partial-main-2026-11-30` (5e2c292b): file di config già uguali a main, messi da parte per cambiare branch; lasciato com'è.

## Prove
- Build: `Run-Timed -Preset Build` ESITO OK 146 s (`Saved/Logs/ci/build_hb.log`).
- Test: `Run-Timed -Preset Test -Tests GSTNCombat` -> `Check-TestLog.ps1`: **PASS ok=769 fail=0** (`Saved/Logs/ci/hb_test.log`).
- Catture (L_Test_Hub, `gstn.Greybox 1`, debug hitbox/hurtbox, 960, `pie_capture_move.py` con PIE_CAPTURE_RUNS: kit Playtest
  jab1_jab2_hit/dropkick_hit/dropkick_sweet_hit + kit Overlord jab1_jab2_hit). ASSERT "FAIL no expectations": i runs non hanno righe expect,
  non è un errore del video. Colpi letti dalla % del dummy in `frames.jsonl`:
  | Sequenza | Prima | Dopo |
  |---|---|---|
  | jab Playtest (dummy a 97 cm) | v26 +8 | v30 +8 (finestra attiva ora f6-8 invece di f4) |
  | jab 1 Overlord (95 cm) | v28 +3 | v30 +3 |
  | jab 2 Overlord | v43 +7 | v43 +7 |
  | dropkick_hit (dummy a 275 cm dalla partenza, 167 davanti al punto di caduta) | v152 +10 | nessun colpo: ci arrivava solo la sfera vecchia, 51 cm troppo avanti |
  | dropkick_hit con dummy a 180 cm (`PIE_CAPTURE_DROPKICK_DIST=180`, solo dopo) | - | v153 +10 (Late) |
  | dropkick_sweet_hit | nessun colpo: atterra prima di f15 | uguale |
- Le immagini di cattura (SceneCapture) non mostrano il disegno di debug: le hitbox nelle immagini sono disegnate dal log con
  `pie_capture_grid.py --hitboxes=1`. Prima/dopo, vista laterale az90: `docs/notes/reviews/hitbox-tune-2026-11-30/`
  (`jab_playtest_az90.jpg`, `jab_overlord_az90.jpg`, `dropkick_az90.jpg`). Jab: le due sfere stanno sui marcatori della mano della capsula,
  ad altezza spalla, fra i due corpi (prima: r140 su tutto, sfere a 2 m). Dropkick: Sweet sui piedi disegnati, Late sulla metà bassa del
  corpo verso i piedi (prima: sfera staccata davanti e sotto).
- Aperto (non fatto qui): `dropkick_sweet_hit` non arriva mai alla finestra attiva (preme a 374 cm in caduta); fra Sweet (sui piedi
  greybox) e Sour (sulle gambe del manichino) resta un buco di ~20 cm nei 4 frame forti; la timeline del jab Playtest tiene ancora i
  BakedSockets finti di hand_r (non usati da nessuna hitbox).

ESITO: PASS hitbox di jab (Playtest, Jab1, Jab2) e dropkick tarate su base Smash, numeri del colpo invariati, test 769/769, colpi verificati in cattura
SUBAGENTI: 0
COSTO: ~$18 stimati | ~45 minuti desktop (build, 7 avvii headless, 5 catture) | 0 token review
