# Regressioni harness: impatti, trampolino e rossi della suite lunga (thread 26hd7a)

Thread cloud, Opus, 2026-11-28/29. Branch `claude/project-thread-26hd7a`, PR #73 (draft). Giri sul fisso (26hd7a, _all, _b, _loco0) e poi sul portatile (giri 3 e 4, worktree `GASP_Giustino2_26hd7a`, lock `_ue59/IN-USO.txt` del portatile).

## Fatto
- **Bug reale, C++** `GSTN_MoverSimStateTracker.cpp`: dopo un rollback il liaison NP passa `StepMs = 0`, quindi il tracker datava il passo ripristinato al tempo base successivo, e mosse iniziate nel frame ripristinato (bKnocked, lancio esterno) sparivano dal primo frame risimulato. Ora la durata viene dall'ultimo tick. Il lancio piatto del trampolino è passato nei giri 2 e 4 (run 2).
- **Statistiche di salto sopra il Jump Designer** (owner, card: "A: sì, si sommano al profilo"): `FGSTN_JumpDesigner::StatFactor` (corrente/base), `BuildJumpParams` e `GA_PlatformJump` moltiplicano i valori del designer, e `UGSTN_CombatSettings::StatsReferenceJumpVelocity` (0 = contano solo gli effetti). Test `GSTNCombat.Core.Jump.DesignerStatFactor`, Jump 14/14.
- **Hook test** `UGSTN_ImpactTestLibrary::SetHitBaseKnockback` (6d67f028): gli scenari impatto lanciano a 740 cm/s, perché la mossa test ha crescita 0 e la percentuale non cambia nulla. Il balloon e i valori Ultimate dell'asset restano invariati (regola owner).
- **Taratura harness** (`gasnpp_test.py`):
  - `IMPACT_TUNING` (niente gravità x4 né fade, solo per questi scenari, e `hit_rules_setup` li ripristina).
  - Tap sul muro letti dall'autorità con velocità limitata a 600, e `impact_wall_mode` con anticipo misurato di 0,60 s a 190 cm.
  - Tap del fast fall in discesa, giudicato sulla velocità di caduta di picco (sotto la gravità del designer il tempo differisce di un tick).
  - Colpi sul muro giudicati su splat e break: dall'11-17 un muro che non fa splat risponde con bump o rimbalzo.
  - `super_code` conta almeno le binding proprie del kit.

## Esiti (giri 5-11, portatile e fisso)
- Verdi: impact_wall, air_jump_fastfall (velocità di picco, almeno 150 cm/s in più), trampoline (giro 5), hit_on_wall_hit (giri 6 e 7), tilted_gravity_jump (giro 7 sul fisso, tap dopo il salto in aria e solo campioni in discesa), air_dodge, stagger_threshold, ko_zone, super_code, dodge_blocked_in_hitstun, variable_jump, external_launch_jump.
- spike_stats: i due pawn ora camminano di lato. In avanti A finiva contro la copia interpolata del pawn dell'host, e quel contatto diverge (13 reconcile, ora 1).
- Ipotesi scartate: fame di input per di e spike_stats (buffer 8, nessun cambio); collisione delle capsule in di (vittima a 205 cm).

## Diagnostica (sola lettura, spenta di default)
- `gstn.Debug.MoverFrameLog 1`: riga `GSTN_MFL` per substep con fattore stat, lock, modo e sync state.
- `mover.Debug.SmoothWalkLog 1` (f562c7a7): riga `GSTN_SWL` con la decisione di reset dello spring di SmoothWalking.

## Aperto
- **di (bug reale)**: il secondo rollback nasce al substep di atterraggio della vittima (frame server 295). Input, stat, lock e modo sono uguali, ma la velocità intermedia dello spring è 25 sul server e 195 sul client. Sospetto: la decisione di reset (flag DidGenerateMove del blackboard). Il frame e il tempo del RestoreFrame del liaison sono corretti (controllato). Prossimo giro con `GSTN_SWL`.
- **spike_stats**: resta un reconcile (caduta -2000 sul server, -1559 sul client) e 359 cm di distanza finale su A.
- **trampoline**: il lancio dell'owner a volte manca (count 0).
- **impact_wall_mode**: lo spin non arriva mai al climber in scivolata (provati anticipo 0,45-0,62 s, altezza 120-230, muro a 110 cm).
- **Effect.PeriodTimeMS**: probabilmente sparisce con la sim a 60 Hz esatti (PR #72).
- **loadout_change**: aspetta la gerarchia dei profili (PR #75).
- **Nota di design**: in multiplayer il contatto tra un pawn predetto e un pawn remoto interpolato diverge per costruzione; conta per il rollback 1v1.

ESITO: PARZIALE fix tracker rollback e stat di salto, quasi tutti gli scenari verdi; aperti di (spring SmoothWalking all'atterraggio), spike_stats, trampolino intermittente, impact_wall_mode
SUBAGENTI: 0
COSTO: ~60 $ cloud + ~10 $ macchine | ~6 ore desktop e portatile | 0 token review
