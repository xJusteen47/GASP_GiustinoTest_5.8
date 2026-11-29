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

## Esiti (portatile)
- Verdi: impact_wall (15), tilted_gravity_jump (8), air_dodge, stagger_threshold, ko_zone, super_code, dodge_blocked_in_hitstun, variable_jump, external_launch_jump.
- Ritarati in 41e7345f e non ancora riprovati: air_jump_fastfall (velocità di picco) e impact_wall_mode (anticipo 0,60 s).

## Aperto
- **trampoline**: il lancio dell'owner è instabile (count 0 in un giro, 7 nell'altro), ci sono sempre 5 rollback per tiro, e la traiettoria si scosta di 7-38 cm (soglia 7).
- **hit_on_wall_hit**: nel giro 4 il tap non è partito (climber mai in WallSliding nella finestra?). Nel giro 3 era passato al secondo tentativo. Intermittente.
- **spike_stats (bug reale)**: dopo il cambio di stat applicato dal server, il client simula il pawn A a velocità 0 o a metà: 13 reconcile ogni 6 frame, con lo spring di SmoothWalking diverso. A fine scenario il client tiene effetti che il server ha già tolto, con 352 cm di distanza finale.
- **di (bug reale)**: sul colpo predetto il client non apre la nuova finestra di hitstop (tiene quella del colpo prima) e non mette il layered move del knockback, e il server riceve lo stick neutro nel frame del DI: 2 rollback per colpo.
- **Effect.PeriodTimeMS**: si riconcilia circa due volte per frame per differenze sotto il ms. Probabilmente sparisce con la sim a 60 Hz esatti (PR #72, il tempo è F*1e6/Hz).
- **loadout_change**: aspetta la gerarchia dei profili (thread dedicato, PR #75). La differenza di kit Beta/Alpha deve venire dal profilo figlio del kit.

ESITO: PARZIALE fix tracker rollback e stat di salto, impatti e salto inclinato verdi; aperti trampolino instabile, spike_stats e di (bug di predizione), hit_on_wall_hit intermittente
SUBAGENTI: 0
COSTO: ~40 $ cloud + ~6 $ macchine | ~3 ore desktop e portatile | 0 token review
