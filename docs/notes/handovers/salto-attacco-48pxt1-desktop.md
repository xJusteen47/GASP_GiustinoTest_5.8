# Handover salto+attacco aerial, desktop check (2026-11-29)

Branch `claude/project-thread-48pxt1`, code commit 7c649c21 (press yield: jump + attack/strong pressed together = jump, attack press kept).
Desktop, worktree `GASP_Giustino2_48pxt1`, _ue59 lock held 13:44-14:2x UTC.

ESITO: build OK, test PASS, PIE FAIL (the grounded attack comes out, not the aerial)
SUBAGENTI: nessuno
COSTO: ~4 $ (stima, Opus, desktop)

## Results
- Build `Run-Timed -Preset Build`: OK, 1164 s (fresh worktree). Log `Saved/Logs/ci/build.log`.
- Tests: GSTNInput 143/143 PASS (incl. `GSTNInput.Core.Input.Resolver.PressYield`), GSTNCombat 756/756 PASS. Logs
  `Saved/Logs/ci/test_input.log`, `Saved/Logs/ci/test_combat.log`.
- PIE (`pie_capture_move.py`, 1 player, KIT_Test_OverlordDropkick, sequences `ja_*` added in this commit; rows in
  `Saved/JumpAttack48/r1/<seq>/frames.jsonl`, log `Saved/Logs/ci/pie_ja_r1.log`). Frames are the sim history frame (hf):
  - Jump + Attack, stick forward, press hf 1161: hf 1161 the jump command (request 15), jump squat 3; hf 1162 (squat 2, still on the ground,
    z 88) the KEPT attack press resolves in the GROUNDED context: command 6 (the same as Attack alone + forward on the ground), timeline 5,
    montage AM_OverlordJab1V3; hf 1164 takeoff (jump phase 1, vz 1033) with the jab still playing; the jab runs to ~hf 1194, in the air.
    The aerial (dropkick) never starts.
  - Jump + Attack, no stick: same pattern, grounded neutral attack (command 7) at hf+1 during the squat, then the jump.
  - Jump + Strong (with and without stick): the jump only (takeoff hf+3); the kept strong press starts nothing (no strong timeline at all).
  - Attack alone (with/without stick): grounded jab at the press frame (commands 6 / 7). Jump alone: squat 3 frames, takeoff hf+3. Both as expected.
- Network harness: not run (the single-player behaviour already fails; see below).

## Diagnosis
The jump has a 3-frame jump squat (`jump.squat` 3,2,1) during which the pawn is still grounded, so the input context is still Grounded.
The yield keeps the attack press, but it resolves on the NEXT frame, inside the squat, so the grounded binding wins. The context is
Airborne only from hf+3 (takeoff), by then the press is consumed by the grounded attack. The grounded attack does not cancel the jump either.

## Next (owner / code thread decision)
- A: while the jump squat runs (or until the Airborne context), the kept press is not resolvable (reserved), so it fires on the takeoff frame
  in the Airborne context; the buffer window must cover the squat (3 frames).
- B: the squat counts as Airborne for the input context (Airborne binding during the squat).
- Strong: check that the Dropkick kit has an airborne strong binding at all, else jump + strong can only be the jump.

## Fix A (cloud, 2026-11-29, after the desktop check)
`UGSTN_CombatSettings::JumpSquatHeldCommands` (default Command.Attack + Command.Strong) and `FGSTN_JumpLogic::IsGroundTakeoffPending`:
from the ground jump request until the character is airborne (squat, or a take-off frame Mover still reports grounded) the combat gate
(`UGSTN_CombatSimComponent::IsCommandAllowed`) refuses those commands, so their press stays buffered and resolves in the Airborne context as
the aerial (Smash behaviour). Specials are not held. Test `GSTNCombat.Core.Jump.GroundTakeoffPending`. NOT compiled yet: rebuild and rerun
the `ja_*` PIE sequences (expect hf+4 aerial with a 3-frame squat).

## Desktop recheck of fix A (2026-11-29, 14:42-14:55 UTC, commit ebeca429)
ESITO: OK (build, tests, PIE and network harness all pass)
SUBAGENTI: nessuno
COSTO: ~2 $ (stima, Opus, desktop)

- Incremental build OK (178 s, `Saved/Logs/ci/build2.log`). Tests: GSTNInput 143/143, GSTNCombat 757/757 PASS (incl.
  `GSTNCombat.Core.Jump.GroundTakeoffPending`). Logs `test_input2.log`, `test_combat2.log`.
- PIE (`Saved/JumpAttack48/r2`, log `pie_ja_r2.log`), KIT_Test_OverlordDropkick, hf = sim history frame:
  - Jump + Attack, stick forward, press hf 1158: jump request 1158, squat 3/2/1 with nothing else, takeoff hf 1161 (+3), dropkick
    (AM_OverlordDropkick, timeline 4, command binding 5) requested on hf 1162 (+4) in the air (z 122, vz 1006). Lands with the existing bounce.
  - Jump + Attack, no stick: same timing, takeoff +3, binding 8 (airborne neutral -> dropkick timeline 4) on +4. No grounded jab.
  - Jump + Strong (with/without stick): the jump only. KIT_Test_OverlordDropkick has NO Strong binding at all: Strong alone on the ground
    (`ja_strong`) and in the air (`ja_air_strong`) start nothing either. So no strong aerial exists to test in this kit.
  - Attack alone: grounded jab on the press frame (bindings 6 fwd / 7 neutral). Jump alone: takeoff +3.
- Network harness (listen + 2 clients, 60 ms lag, 15 ms jitter): new `gasnpp_test.scenario_jump_attack_together` (applies the Dropkick kit:
  the harness test config jumps through IA_Jump, not through the resolver). PASS 8 checks: ground Attack = binding 7; together = [15 jump, 8
  aerial] on authority AND owner; mode Falling when the aerial is requested on both; 0 unexplained reconciles. Report
  `Saved/R31/report-ja48b.txt`, log `Saved/Logs/ci/harness_ja2.log.ue.log`. `combat_context` still PASS (report-ja48).
