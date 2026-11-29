# Handover jump-forgiveness-1: apex hang, corner and ledge correction (2026-11-29)

Branch `claude/project-thread-2an5mh` from `main` a334b1e2. Cloud thread: written and NOT compiled yet. Owner question: which of the
platformer "forgiveness" tricks (Kimo's list: coyote time, jump buffer, variable jump, fast fall, apex hang, corner correction,
ledge correction, wall jump reach, squash and stretch + dust) we have. Owner chose B on the card: add apex hang + corner + ledge.

## Audit (main a334b1e2)
- Already there: coyote time (`UGSTN_GA_PlatformJump::CoyoteFrames`, kit data, 6 f), jump buffer (generic input buffer,
  `GSTN_InputSettings::DefaultBufferFrames` 8, per slot `BufferFramesOverride`; with air jumps left an early press is an air jump),
  variable jump (HoldWindow, DA_Locomotion_* > Jump > Jump Designer), fast fall (attributes `FastFallGravityScale` 12,
  `FastFallSpeed` 2400), wall jump reach (owner's correction: `UGSTN_WallEntryTransition::ProbeDistance` 30 cm, stick toward the
  wall, `MinAirTime` 0.1 s), squash/stretch (greybox ABP, presentation) and dust (presentation events).
- Missing before this branch: apex hang, corner correction, ledge correction in the air. Still missing: a wall coyote (jump just after
  leaving a wall), not asked.

## What
- `FGSTN_JumpApexHang` (GSTN_JumpTypes.h): `bEnabled` (true), `SpeedThreshold` 200 cm/s, `GravityMultiplier` 0.5. Applied by
  `FGSTN_JumpLogic::ApexHangScale` inside `LimitedGravityScale` (the only path to Mover's gravity) and in `SimulateApex`. Own jumps only
  (take-off frame set, Rising or Falling), never walk-off, launch, knocked, fast fall, glide. Stateless: the tracker's speed at the
  start of the step decides. `FGSTN_JumpParams::ApexHang` is Off by default, so plain params (tests, kits without jump data) keep
  the old arc.
- Tuning: kit data `UGSTN_GA_PlatformJump::ApexHang` (Jump|Kit Data); with the designer on, `BP_Locomotion_* Class Defaults > Jump > Apex Hang (Content/GSTN/Data/Locomotion, since PR #82)`
  replaces it and Refresh solves the take-off speed with the hang in, so `FullJumpHeight` is still exact (apex frames grow a little,
  shown in ResultFullApexFrames). Default ON on both: designer kits keep their height; kits with the designer off jump ~5-10 cm higher.
- `FGSTN_AirNudgeSettings` on `UGSTN_FallingMode::AirNudges` (BP_MovementMode_Falling details, Mover|Forgiveness): corner correction
  (`CornerMaxNudge` 14 cm, `CornerMinUpSpeed` 50 cm/s), ledge correction (`LedgeMaxPop` 25 cm, `LedgeInset` 3 cm), `NudgeStep` 2 cm,
  `bSkipWhileKnocked`. One capsule sweep of this frame's proposed move; on a hit, a fixed-order search; the nudge is a swept move
  outside the parent's movement record (velocity untouched). All queries through FGSTN_SimQuery. gasp-divergenze row 28b.
- Tests: `GSTNCombat.Core.Jump.ApexHang`, `GSTNCombat.Core.JumpDesigner.ApexHang` (new), the two designer timing tests now pin the
  hang off; `GSTNCombat.NP.FallingMode.AirNudges` (pure rules).

## Desktop steps (one thread, _ue59 lock)
1. Close the editor, merge the branch, `Tools\CI\Run-Timed.ps1 -Preset Build -Log Saved\Logs\ci\build.log` (new UPROPERTYs: full build).
2. Tests `GSTNCombat` (`-Preset Test`), expected all green.
3. The air nudges need `BP_MovementMode_Falling` reparented on `UGSTN_FallingMode` (Tools/GAS/setup_gstn_falling_mode.py, row 28):
   check its parent in the editor.
4. PIE: jump under a ledge edge (head 5-10 cm under the corner) and against a step 15-20 cm higher than the jump; watch the apex.
   Then the network harness (`gasnpp_test.py` inside Run-Timed) for rollback divergence.

## Not checked
Compile, the in-game feel, the default numbers (owner: "va tarato il tutto meglio dopo"), the Unreal Assistant on the stock way.

## Desktop result (2026-11-29 15:25 UTC)
Built in a separate worktree `GASP_Giustino2_2an5mh` (the _ue59 copy had 41 uncommitted changes of locomotion-ereditarieta, left untouched).
First build failed: a `protected:` added before the existing public test helpers of UGSTN_FallingMode; fixed in edd11b53. Rebuild OK.
Tests GSTNCombat: 767/768 pass; the one fail is `GSTNCombat.Editor.Preview.Spike.MontageSampling` (no untracked sample content in a fresh
worktree, same as before this branch). BP_MovementMode_Falling's parent is UGSTN_FallingMode; BP_Locomotion_Default shows Jump > Apex Hang
(200 cm/s, x0.5). Owner playtest of the feel still to do.

ESITO: PARZIALE compilato e testato sul fisso (767/768, il fail non è di questo branch), manca la prova del feel in gioco dell'owner
SUBAGENTI: 0
COSTO: ~5 $ | ~25 min desktop | 0
