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

## Fatto nei giri 12-15 (portatile)
- **di (bug reale, risolto)**: il Blueprint GASP `BP_MovementMode_Walking` alza la Deceleration a 20000 mentre la sua variabile JustLanded è vera, e la imposta da OnActivated con un RetriggerableDelay (tempo del mondo, fuori dalla simulazione). Al substep di atterraggio il server frenava a 20000 e il client a 1500. Ora `FGSTN_LandingSyncState` (persistente nel sync state di Mover) tiene il frame dell'atterraggio, e il modificatore delle stat assegna JustLanded a ogni substep dallo stato del tracker: a terra da al massimo `UGSTN_CombatSettings::LandingStickyFrames` frame (6). Il Blueprint non è stato toccato. Giro 15: 1 rollback per colpo. Test `GSTNCombat.NP.Movement.Landing.StickyWindow`.
- **spike_stats (bug reale, risolto)**: `ApplyJumpGravity` leggeva `UMoverComponent::GetVelocity`, che in una risimulazione è il frame più nuovo prima del rollback, quindi il limite della velocità di caduta non scattava sul client (-1723 contro -2000). Ora legge il tracker. Il controllo finale ora gira dopo l'atterraggio (A cadeva ancora a 10,6 s, e l'owner è avanti di una latenza).
- **trampoline**: il tiro piatto cade da 700 cm (era 220). L'owner riceveva il teletrasporto del server circa 23 frame dopo, e il lancio arrivava dopo 18, quindi non poteva predirlo.
- Diagnostica: `mover.Debug.SmoothWalkLog 1` (`GSTN_SWL`, valori del modo inclusi), righe `GSTN_RS` della run stage sotto `gstn.Debug.MoverFrameLog`.

## Esiti giro 15 (portatile, c6f33543)
- Verdi: di (1 rollback per colpo), spike_stats, trampoline 24/24, air_jump_fastfall, impact_wall 15/15. Test 19/19. Nessun reconcile non spiegato.
- Dai giri precedenti: tilted_gravity_jump (giro 12), air_dodge, stagger_threshold, ko_zone, super_code, dodge_blocked_in_hitstun, variable_jump, external_launch_jump.

## Aperto
- **impact_wall_mode**: il climber non arriva mai sul muro (né a 110 né a 135 cm), quindi niente tap. Il driver si ferma dopo "driving" senza log. Da guardare con una cattura.
- **hit_on_wall_hit**: fallito in entrambi i run del giro 15. Lo spin colpisce quando il climber è già tornato a terra (Walking durante l'hitstop, uguale su server e client). Era passato nei giri 6 e 7. Non è ancora chiaro se sia tempismo del tap o una scivolata più corta.
- **Effect.PeriodTimeMS**: probabilmente sparisce con la sim a 60 Hz esatti (PR #72).
- **loadout_change**: aspetta la gerarchia dei profili (PR #75).
- **Nota di design**: in multiplayer il contatto tra un pawn predetto e un pawn remoto interpolato diverge per costruzione; conta per il rollback 1v1.
- **Nota Blueprint**: i pawn senza il modificatore combat usano ancora il delay del Blueprint per JustLanded. Per toglierlo del tutto va cambiato il Blueprint (chiedere all'owner).

ESITO: PARZIALE di, spike_stats e trampolino risolti (JustLanded GASP e limite di caduta su stato simulato), 1 rollback per colpo; aperti impact_wall_mode e hit_on_wall_hit (tempismo harness)
SUBAGENTI: 0
COSTO: ~80 $ cloud + ~14 $ macchine | ~9 ore portatile e desktop | 0 token review
