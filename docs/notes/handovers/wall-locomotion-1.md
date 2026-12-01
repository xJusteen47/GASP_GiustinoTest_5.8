# Wall slide e wall jump nella locomotion (thread w09wh5, 2026-12-01)

Richiesta owner: impostazioni del wall slide nel profilo di locomozione; jump squat e coyote time anche sul salto dal muro.

- Dove si tarano: `BP_Locomotion_*` > Class Defaults > **Wall** (`Wall From Profile`, `WallSlide`, `WallBrake`, `WallJump`). I kit di playtest usano `BP_Locomotion_Overlord`. I valori sul modo `WallSlidingV2` di `SandboxCharacter_Mover` valgono solo per pawn senza profilo.
- Default del profilo = valori che c'erano sul modo (TerminalDownSpeed 600, salto 400/300, ecc.), letti dal fisso: niente cambia di feel tranne squat 3 frame e coyote 6 frame.
- Squat: contatore nel sync state del muro. Coyote: `FGSTN_LayeredMove_WallJumpWindow` messo in coda all'uscita dal muro senza salto.
- Bug corretto: un salto sul muro faceva partire anche il salto aereo combat (tag `Mover.Wall.JumpWindow` + `AirJumpBlockingMoverTags`; la pressione viene consumata, non bufferizzata).
- Oggi, con detach a pulsante e pull-away spenti sul modo, il coyote scatta solo quando il muro finisce (bordo, cima).
- `hit_on_wall_hit` fallisce al primo giro anche su main ca73d508 (colpo che arriva 3-4 frame dopo l'atterraggio): non dipende da questo branch.

Prove sul fisso (worktree GASP_Giustino2_w09wh5, report in `_scratch/wall-locomotion-build*.md` sul fisso): build OK; GSTN.Wall 87/87, filtro Jump 25/25, GSTNCombat.GAS.Locomotion 5/5; rete listen + 2 client: wall_jump_coyote 8/8, wall_jump_coyote_late 8/8, wall_jump_squat_crouch 8/8, jump_wall OK, air_jump_fastfall 10/10 (da solo); caricamento di SandboxCharacter_Mover e BP_Locomotion_* senza avvisi di struct.

ESITO: PASS impostazioni wall nel profilo, squat e coyote del wall jump, compilati e provati in rete sul fisso
SUBAGENTI: 1, sessione Remote Control sul fisso (indagine, build, test, scenari), Opus
COSTO: ~6 $ | ~75 min desktop | 0
