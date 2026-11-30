# F8 round 13: read-only Blueprint export (2026-11-29)

Exported from the laptop worktree GASP_Giustino2_n7diie (3aab7692) with the editor's MCP tools (BlueprintDslToolset.Read,
BlueprintToolset.ListGraphs/FindNodes/GetNodeInfos/GetConnectedSubgraph). Nothing was edited or saved: the editor was closed
through the session's quit file and `git status` shows no asset change.

Files: `*.dsl.txt` (Graph DSL per graph), `SandboxCharacter_Mover__SetMembers_nodes.json` (every "Set members" node with pins),
`*_EventTick.json` (nodes reachable from Event Tick). The DSL reader cannot read four graphs of SandboxCharacter_Mover
(EventGraph, Get_MoveInput, Get_RotationMode, Update_TwinStickMode, Update_SmoothedAnalogInputAmount: Enhanced Input getter and
Debug Key nodes it cannot name); those were inspected node by node.

## (a) SandboxCharacter_Mover: nothing writes CommonLegacyMovementSettings

- Event Tick (EventGraph, K2Node_Event_1) calls: CacheInputsFromMover, Update_ControlRotationRate, Update_FloorValues,
  Update_SlidingAudio, Update_SmoothedAnalogInputAmount, Update_TargetedActor, Update_TwinStickMode, DebugDraws. They write character
  variables (ControlRotationRate = yaw delta / GetWorldDeltaSeconds, LastControlRotation, HasFloor/FloorLocation/FloorNormal from
  FloorQueryUtils.TryFindFloor, twin stick state, smoothed analog input...), read by ProduceInput, i.e. they shape the INPUT, which
  the replay records and feeds back.
- All 19 K2Node_SetFieldsInStruct ("Set members") nodes write input structs, none the movement settings:
  EventGraph 0-7, 9 -> S_PlayerInputState (WantsToAim / Walk / Sprint / Strafe / Crouch), 8 -> CharacterDefaultInputs.OrientationIntent;
  ProduceInput 0, 2 -> CharacterDefaultInputs (ControlRotation, bIsJumpJustPressed, OrientationIntent), 4, 5, 7 -> S_MoverCustomInputs
  (RotationMode, Gait, ControlRotationRate, WantsToCrouch, MovementDirection, RotationOffset); On_MovementModeChanged_PostFinalize
  0, 6 and CustomTeleport 0, 1 -> PlayerInputState.WantsToCrouch / CharacterDefaultInputs.OrientationIntent.
- On_PreSimulateTick (bound to OnPreSimulationTick, inside the sim): reads S_MoverCustomInputs.WantsToCrouch from the tick's
  InputCmd and calls CharacterMoverComponent.Crouch / UnCrouch.
- The "CommonLegacyMovementSettings" / MaxSpeed strings in the asset are reads (Get_PropertiesForAnimation and friends), not writes.

## (b) BP_MovementMode_Walking: the walking settings are mode member variables written every tick, and one is time-based

GenerateWalkMove (override, then calls parent.GenerateWalkMove) first writes, on the mode object (not the sync state):
- `MaxSpeedOverride` = CrouchSpeed if CharacterMoverComponent.IsCrouching (component) else Walk/Run/SprintSpeed by the input's Gait
  (S_MoverCustomInputs.Gait from the tick's InputCmd);
- `Acceleration` = Walk/Run acceleration by Gait; for Sprint, SprintAcceleration only when VSizeXY(InOutVelocity) > RunSpeed;
- `Deceleration` = GaitChangeDeceleration if the input's MoveInput is non-zero, else (**JustLanded** ? 20000 : StoppingDeceleration);
- `TurningStrength`, `FacingSmoothingTime` from VSizeXY(InOutVelocity) and the facing offset.
Other component reads: MoverComponent.HasGameplayTag(Mover.AnimRootMotion), TryGetFloorCheckHitResult (sim blackboard),
CharacterMoverComponent.IsCrouching.

**Time-based state:** event K2_OnActivated: if the mode it comes from (MoverComponent.GetMovementModeName) is "Falling", set
`JustLanded` = true, then `KismetSystemLibrary.RetriggerableDelay 0.2`, then `JustLanded` = false. The delay is a latent action
counted in world time and resolved on engine frames, not on simulation frames, so how many sim ticks see JustLanded = true after a
landing depends on engine-frame batching; JustLanded is outside the sync state and the replay cannot carry it. Every harness reset
(teleport -> Falling -> landing on Walking) re-arms it. The two remaining divergences (round 11 frame 441, round 12 frame 562) are
right after reset windows, on the first moving frame.

## (c) BP_GASNPP_TestCharacter

EventGraph: Event Tick (K2Node_Event_2) -> Call Parent Function (K2Node_CallParentFunction_1): it only forwards to the
SandboxCharacter_Mover Event Tick. UserConstructionScript calls the parent's.
