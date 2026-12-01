# Hit balance 2026-12-01: test sul fisso

Worktree `GASP_Giustino2_07vda3`, branch `claude/project-thread-07vda3`. Build OK su 1ca4cd9d (21 min, worktree nuovo). Asset scritti da `setup_hit_balance_1201.py` preset A: prima su 1ca4cd9d, poi di nuovo su cd90158e (penetrazione 3 sulle mosse di spada e sulle onde). Il secondo giro è idempotente: `before.json` usa setdefault.

ESITO: dati applicati e test verdi. La PIE mostra che i colpi a terra rimbalzano sul braccio del gorilla, come chiedeva il design. Di conseguenza la rottura del braccio e la presa nella PIE non si verificano più (vedi sotto).

## File
- `setup_1ca4cd9d.log`, `setup_cd90158e.log`: ogni hitbox con i valori prima -> dopo. Il primo giro ha scritto 41 hitbox e 30 asset. Il secondo giro ha scritto 15 hitbox, `DA_OverlordRef_NSpWaveH`/`V` con penetrazione 3, e 6 asset.
- `dump_after.txt`: `dump_kit_hits.py` dopo il secondo giro. Penetrazione: mosse di spada Ref 3, N.L Aerial 2, jab e colpo a terra 1, dropkick e dair 3, gorilla 2 (dropkick 3).
- `strike_probe.txt`: lo StrikeKind è scritto a livello di timeline (Stab/Swing). Il dump mostra "kind Unspecified" perché la sua regex legge il primo `StrikeKind=`, che è l'override per hit (`bOverrideStrike=False`). È un difetto del dump, non dei dati.
- `gorilla_parts.txt`: ArmL e ArmR hanno Hardness=2.
- `tests.txt`: GSTNParts + GSTNCombat.Core.Reaction + GSTNCombat.NP.Hits.Ricochet + GSTNCombat.NP.Weakpoint, 219/219 passati.
- `gorilla_pie_results.json`, `gorilla_pie_log.txt`: run `Saved/GorillaPIE/20261201_182611` (asset di 1ca4cd9d; cd90158e cambia solo spada e onde, che questa PIE non usa).

## PIE gorilla rispetto a docs/notes/nemico-medio-gorilla.md
- 1 avvicinamento: OK (da 530 a 229 cm).
- 2a colpi frontali: ArmL x2 con `ricochet` true, come atteso dalla nuova regola (penetrazione 1 contro durezza 2).
- 2b colpo da dietro: Torso. OK.
- 2c durante un attacco: guardia aperta al frame 770, ma il colpo prende ArmL. Il gorilla colpisce l'host 1 volta, 0 riconciliazioni.
- 3 rottura del braccio: FALLITA. 30 colpi a terra su ArmL, tutti rimbalzi senza danno, quindi il braccio non si rompe. È un effetto diretto della durezza 2: l'harness rompe il braccio con il colpo a terra, che ora ha penetrazione 1. Prima del cambio si rompeva in 6-7 colpi.
- 4 presa e lancio: non possibile, perché la presa resta bloccata (braccia intere).
- 5 il gorilla ti afferra: OK (102 frame tenuto, lanciato, 0 riconciliazioni).
- Recoil (montage Stab): il rimbalzo risulta nel log dei colpi. Nei video greybox (capsula) il recoil non si distingue a vista e non l'ho confermato.

Decisione aperta: per rompere il braccio serve una mossa con penetrazione 2 o più nel kit di playtest (tilt, dropkick 3, spada 3), oppure va aggiornato l'harness (passo 3).

Misura del lancio (dropkick e F.S a 0 e 100 %): saltata, l'harness non ha uno strumento pronto.
