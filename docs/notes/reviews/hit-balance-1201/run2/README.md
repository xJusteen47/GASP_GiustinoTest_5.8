# Hit balance 2026-12-01, giro 2: braccia del gorilla rotte con la spada

Worktree `GASP_Giustino2_07vda3`. Commit di partenza 76ecbfc7 (step 3 di gorilla_pie con F.S, dump che legge lo StrikeKind della mossa), poi 87e422cc
(calci del player a penetrazione 1). Ho rilanciato `setup_hit_balance_1201.py` preset A: 34 hitbox, 19 asset salvati (`setup_87e422cc.log`).

ESITO: tutti i controlli della PIE passano (run `Saved/GorillaPIE/20261201_185119`, `gorilla_pie_results.json`).

## Dump (`dump_after.txt`)
- StrikeKind: tutte le mosse GA_Gorilla_* sono Stab (i loro timeline inline vengono dal colpo a terra di playtest, che il setup scrive Stab). GroundHit,
  Jab1 e Dropkick sono Stab, RefFSGanon è Swing.
- Penetrazione: Dropkick (tutte le varianti), DAir e RefNLAirGanon 1. Spada Ref (FSGanon, NSIke, NSAirIke, FSAirIke) 3. GA_Gorilla_Dropkick 3,
  gli altri colpi del gorilla 2. GroundHit e Jab 1.

## PIE
- 1 avvicinamento: da 555 a 227 cm.
- 2a frontale con il colpo a terra: ArmL x2, entrambi rimbalzi.
- 2b dietro: Torso.
- 2c durante l'attacco: guardia aperta al frame 777, colpo su ArmL, 1 colpo del gorilla sull'host, 0 riconciliazioni.
- 3 braccia rotte con la spada: sinistro dopo 2 colpi, destro dopo 4 (2+2). Tag ArmLost presente anche sul client. GrabLocked sparito, AllBroken.
- 4 presa e lancio: preso. Il gorilla percorre 2073 cm con un picco di 518 cm.
- 5 il gorilla ti afferra: tenuto 102 frame, lanciato, 2 colpi, 0 riconciliazioni.

## Modifica all'harness (gorilla_pie.py)
La spada fa cadere il gorilla (ground bounce, poi getup). Senza attesa succedevano due cose:
- la presa del passo 4 partiva mentre il gorilla era ancora a terra e veniva rifiutata (GSTN_GrabRules blocca Tumble e Knockdown). Vedi `gorilla_pie_results_76ecbfc7_nogetupwait.json`: grabbed false;
- in un altro giro la spada passava sopra il gorilla a terra: braccio destro mai rotto, 3 colpi su 12. Con un braccio ancora intero il passo 5 è andato
  diversamente, con 23 riconciliazioni non spiegate (`gorilla_pie_results_miss_run.json`).
Ho aggiunto `wait_gorilla_up()`, che aspetta la fine di Hitstun, Tumble e Knockdown (al massimo 240 frame). Viene chiamata prima di ogni colpo di spada del passo 3 e prima
della presa del passo 4. Distanza e direzione di place_host non sono cambiate.

Video: `C:\Users\jacop\Documents\Unreal Projects\_catture\hit-balance-1201\run2\`.
