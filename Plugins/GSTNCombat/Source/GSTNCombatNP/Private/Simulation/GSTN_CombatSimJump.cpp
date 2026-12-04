// Combat simulation (GAS-NPP fork): the jump part of the combat tick (combat-m3 7.9).

#include "Simulation/GSTN_CombatSimComponent.h"

#include "Abilities/GSTN_GA_PlatformJump.h"
#include "Abilities/NpAbilitySystemComponent.h"
#include "AbilitySystemComponent.h"
#include "Attributes/GSTN_CombatAttributeSet.h"
#include "GameFramework/Actor.h"
#include "Input/GSTN_CombatSettings.h"
#include "Jump/GSTN_JumpDesigner.h"
#include "Kits/GSTN_LocomotionProfile.h"
#include "Hits/GSTN_KnockbackModel.h"
#include "Movement/GSTN_LayeredMove_Knockback.h"
#include "Movement/GSTN_LayeredMove_Launch.h"
#include "Rules/GSTN_CombatRules.h"
#include "Movement/GSTN_SurfaceLaunch.h"
#include "Mover/GSTN_MoverSimStateTracker.h"
#include "MoverComponent.h"
#include "MoverTypes.h"

UGSTN_MoverSimStateTracker* UGSTN_CombatSimComponent::GetJumpTracker()
{
	if (UGSTN_MoverSimStateTracker* Cached = JumpTracker.Get())
	{
		return Cached;
	}
	const AActor* Owner = GetOwner();
	UMoverComponent* Mover = Owner ? Owner->FindComponentByClass<UMoverComponent>() : nullptr;
	UGSTN_MoverSimStateTracker* Tracker = Mover ? UGSTN_MoverSimStateTracker::FindOrAdd(Mover) : nullptr;
	JumpTracker = Tracker;
	return Tracker;
}

bool UGSTN_CombatSimComponent::BuildJumpParams(FGSTN_JumpParams& OutParams) const
{
	if (!AbilitySystem)
	{
		return false;
	}

	// The ability system ticks after the combat model: these are the stats of the end of the previous frame, the same on every machine
	bool bFound = false;
	OutParams.RiseGravityScale = AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetJumpRiseGravityScaleAttribute(), bFound);
	if (!bFound)
	{
		return false;
	}
	OutParams.CutGravityScale = AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetJumpCutGravityScaleAttribute(), bFound);
	OutParams.FallGravityScale = AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetFallGravityScaleAttribute(), bFound);
	OutParams.FastFallGravityScale = AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetFastFallGravityScaleAttribute(), bFound);
	OutParams.MaxFallSpeed = AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetMaxFallSpeedAttribute(), bFound);
	OutParams.FastFallSpeed = AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetFastFallSpeedAttribute(), bFound);
	OutParams.MinHoldFrames = FMath::FloorToInt32(AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetMinJumpHoldFramesAttribute(), bFound));
	OutParams.MaxHoldFrames = FMath::FloorToInt32(AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetMaxJumpHoldFramesAttribute(), bFound));
	OutParams.AirJumpCount = FMath::FloorToInt32(AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetAirJumpCountAttribute(), bFound));
	OutParams.GlideGravityScale = AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetGlideGravityScaleAttribute(), bFound);
	OutParams.GlideMaxFallSpeed = AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetGlideMaxFallSpeedAttribute(), bFound);
	const UGSTN_GA_PlatformJump* TableJumpData = Tables().TableJumpData;
	// Coyote time is kit data only (no project setting); without a jump ability the params keep their default
	if (TableJumpData)
	{
		OutParams.CoyoteFrames = TableJumpData->CoyoteFrames;
		OutParams.CutRampFrames = TableJumpData->CutRampFrames;
		OutParams.GravityModel = TableJumpData->GravityModel;
		OutParams.ApexHang = TableJumpData->ApexHang;
	}
	OutParams.SquatFrames = TableJumpData && TableJumpData->bOverrideSquatFrames ? TableJumpData->SquatFrames : UGSTN_CombatSettings::Get().JumpSquatFrames;
	// Jump designer (owner 2026-11-18): the kit's locomotion profile replaces the gravity scales, hold frames, cut ramp and model it derived.
	// The share of the active effects (a weapon, a pickup) stays on top of the profile's values (owner 2026-11-28, A): before this a spear that
	// lightens the rise did nothing on a pawn with a profile
	if (const FGSTN_LocomotionSimTuning* Locomotion = FGSTN_LocomotionAttach::Find(GetOwner()))
	{
		const bool bDesigned = Locomotion->JumpDesigner.bEnabled && Locomotion->JumpDesigner.bDerivedValid;
		const double RiseFactor = FGSTN_JumpDesigner::StatFactor(OutParams.RiseGravityScale, AbilitySystem->GetNumericAttributeBase(UGSTN_CombatAttributeSet::GetJumpRiseGravityScaleAttribute()));
		const double CutFactor = FGSTN_JumpDesigner::StatFactor(OutParams.CutGravityScale, AbilitySystem->GetNumericAttributeBase(UGSTN_CombatAttributeSet::GetJumpCutGravityScaleAttribute()));
		const double FallFactor = FGSTN_JumpDesigner::StatFactor(OutParams.FallGravityScale, AbilitySystem->GetNumericAttributeBase(UGSTN_CombatAttributeSet::GetFallGravityScaleAttribute()));
		FGSTN_JumpDesigner::ApplyToParams(Locomotion->JumpDesigner, OutParams);
		if (bDesigned)
		{
			OutParams.RiseGravityScale = static_cast<float>(OutParams.RiseGravityScale * RiseFactor);
			OutParams.CutGravityScale = static_cast<float>(OutParams.CutGravityScale * CutFactor);
			OutParams.FallGravityScale = static_cast<float>(OutParams.FallGravityScale * FallFactor);
		}
	}
	// The knocked flight's gravity belongs to the combat rules, so every victim flies a launch the same way whatever its kit (owner 2026-11-24, 1A)
	if (CombatRules && CombatRules->KnockbackModel)
	{
		OutParams.KnockbackGravityScale = CombatRules->KnockbackModel->Tuning.KnockbackGravityScale;
	}
	return true;
}

void UGSTN_CombatSimComponent::StepJump(int32 Frame, uint32 HeldButtons, FGSTN_CombatSyncCore& Core)
{
	bFrameJumpValid = false;
	bFrameInCoyote = false;

	// Without a Mover component or the combat stats the jump state stays what it is (the default): nothing of this runs
	const UGSTN_MoverSimStateTracker* Tracker = GetJumpTracker();
	if (!Tracker || !BuildJumpParams(FrameJumpParams))
	{
		return;
	}

	FrameJumpSample.bGrounded = Tracker->HasGameplayTag(Mover_IsOnGround, true);
	FrameJumpSample.UpSpeed = Tracker->GetUpSpeed();
	FrameJumpSample.bExternalLaunch = Tracker->WasExternallyLaunchedThisFrame();
	// The knockback move is not a Mover launch (it overrides velocity on its own first frame), so the tracker is asked for it by name
	FrameJumpSample.bKnockbackLaunch = Tracker->WasMoveStartedThisFrame(FGSTN_LayeredMove_Knockback::StaticStruct());
	FrameJumpSample.bAirJumpBlocked = false;
	for (const FGameplayTag& BlockingTag : UGSTN_CombatSettings::Get().AirJumpBlockingMoverTags)
	{
		if (Tracker->HasGameplayTag(BlockingTag, false))
		{
			FrameJumpSample.bAirJumpBlocked = true;
			break;
		}
	}
	bFrameJumpValid = true;

	// The hold is read from the command of this frame: the button that started the jump, still down or not
	const int32 Button = Core.Jump.Button;
	const bool bHeld = Button >= 0 && Button < 32 && (HeldButtons & (1u << Button)) != 0;
	const UGSTN_GA_PlatformJump* TableJumpData = Tables().TableJumpData;
	FGSTN_JumpResetRules JumpRules = TableJumpData && TableJumpData->bOverrideResetRules ? TableJumpData->ResetRules : UGSTN_CombatSettings::Get().JumpResetRules;

	// A surface launch carries its own reset flags, read from the move in the tracked state (a rollback restores them with the rest)
	bool bRestartCoyote = false;
	if (FrameJumpSample.bExternalLaunch)
	{
		for (const TSharedPtr<FLayeredMoveBase>& Move : Tracker->GetSyncState().LayeredMoves.GetActiveMoves())
		{
			if (Move.IsValid() && Move->GetScriptStruct() == FGSTN_LayeredMove_Launch::StaticStruct())
			{
				const FGSTN_LayeredMove_Launch& Launch = static_cast<const FGSTN_LayeredMove_Launch&>(*Move);
				JumpRules = FGSTN_SurfaceLaunch::ResetRulesFor(JumpRules, Launch.bResetAirJumps, Launch.bResetCoyote);
				bRestartCoyote = Launch.bResetCoyote;
				break;
			}
		}
	}
	Core.Jump = FGSTN_JumpLogic::Step(Core.Jump, Frame, FrameJumpSample, bHeld, FrameJumpParams, JumpRules);
	if (bRestartCoyote)
	{
		Core.Jump.CoyoteFramesLeft = static_cast<uint8>(FMath::Clamp(FrameJumpParams.CoyoteFrames, 0, 255));
	}
	// In the air with the jump's coyote window still open: the ground moves that may take off still count as ground moves (AppendContextTags)
	bFrameInCoyote = !FrameJumpSample.bGrounded && Core.Jump.CoyoteFramesLeft > 0;
}

bool UGSTN_CombatSimComponent::IsJumpBindingAllowed(int32 BindingIndex) const
{
	// Outside the combat tick, for a binding that is not a jump, or without the movement facts: not this gate's business
	const TArray<uint8>& BindingJumpRole = Tables().BindingJumpRole;
	if (!GateCore || !bFrameJumpValid || !BindingJumpRole.IsValidIndex(BindingIndex) || BindingJumpRole[BindingIndex] == 0)
	{
		return true;
	}

	const EGSTN_PlatformJumpRole Role = static_cast<EGSTN_PlatformJumpRole>(BindingJumpRole[BindingIndex] - 1);
	if (Role == EGSTN_PlatformJumpRole::FastFall)
	{
		return FGSTN_JumpLogic::CanFastFall(GateCore->Jump, FrameJumpSample.bGrounded);
	}
	// A press that a Mover tag of AirJumpBlockingMoverTags owns (the wall jump, its coyote window) is let through and used up: ApplyJumpRequest
	// then takes no air jump and the ability ends at once. Refusing it kept it in the input buffer, and it became an air jump on the frame after
	// the wall jump, once the tag was gone (wall_jump_coyote, desktop 2026-12-01)
	return FGSTN_JumpLogic::ClassifyJump(GateCore->Jump, FrameJumpSample.bGrounded, FrameJumpParams) != EGSTN_JumpKind::None;
}

void UGSTN_CombatSimComponent::ApplyJumpRequest(int32 Frame, int32 BindingIndex, FGSTN_CombatSyncCore& Core)
{
	const TArray<uint8>& BindingJumpRole = Tables().BindingJumpRole;
	if (!bFrameJumpValid || !BindingJumpRole.IsValidIndex(BindingIndex) || BindingJumpRole[BindingIndex] == 0)
	{
		return;
	}

	const EGSTN_PlatformJumpRole Role = static_cast<EGSTN_PlatformJumpRole>(BindingJumpRole[BindingIndex] - 1);
	if (Role == EGSTN_PlatformJumpRole::FastFall)
	{
		Core.Jump = FGSTN_JumpLogic::ApplyFastFall(Core.Jump);
		return;
	}

	const EGSTN_JumpKind Kind = FGSTN_JumpLogic::ClassifyJump(Core.Jump, FrameJumpSample.bGrounded, FrameJumpParams);
	// A Mover tag of AirJumpBlockingMoverTags (the wall jump's coyote window) takes the press: no air jump on top of it
	if (Kind != EGSTN_JumpKind::None && !(Kind == EGSTN_JumpKind::Air && FrameJumpSample.bAirJumpBlocked))
	{
		// RequestButton is 1 + the button index, 0 for none (a forced command has no button, nothing to hold)
		const int32 Button = Core.Input.RequestButton >= 1 && Core.Input.RequestButton != FGSTN_InputSimState::CommandWithoutButton ? static_cast<int32>(Core.Input.RequestButton) - 1 : INDEX_NONE;
		Core.Jump = FGSTN_JumpLogic::ApplyRequest(Core.Jump, Frame, Button, Kind, FrameJumpSample.bGrounded, FrameJumpParams);
	}
}

bool UGSTN_CombatSimComponent::ReadJumpState(FGSTN_JumpState& OutState) const
{
	const FGSTN_CombatSyncState* Sync = NetworkPredictionProxy.ReadSyncState<FGSTN_CombatSyncState>(ENetworkPredictionStateRead::Simulation);
	if (!Sync)
	{
		return false;
	}
	OutState = Sync->Core.Jump;
	return true;
}

void UGSTN_CombatSimComponent::ApplyJumpGravity(UMoverComponent& MoverComp, double DeltaSeconds)
{
	FGSTN_JumpParams Params;
	FGSTN_JumpState State;
	if (!BuildJumpParams(Params) || !ReadJumpState(State))
	{
		return;
	}

	// The terminal speed lowers the scale on the step that would pass it: from the velocity of the simulated state (the tracker: the end
	// of the previous frame, restored by a rollback) and the authored gravity (the base the phases scale), so it is the same on every
	// machine and in every re-simulation. Not UMoverComponent::GetVelocity: during a re-simulation that is the newest frame from before the
	// rollback, so a client's re-simulated fall passed the cap the server applied (spike_stats, laptop round 12: -1723 vs -2000 cm/s)
	const UGSTN_MoverSimStateTracker* Tracker = GetJumpTracker();
	const FVector Velocity = Tracker ? Tracker->GetVelocity() : MoverComp.GetVelocity();
	const FVector CurrentGravity = MoverComp.GetGravityAcceleration();
	const FVector AuthoredGravity = GravityBase.bValid ? GravityBase.Base : CurrentGravity;
	const double DownSpeed = AuthoredGravity.IsNearlyZero() ? 0.0 : Velocity.Dot(AuthoredGravity.GetSafeNormal());
	// The running move's Air Momentum tracks (owner 2026-12-04: "a different gravity during the charge and during the attack"), in the air only:
	// the jump state's phase says airborne (Rising / Falling), not a launch, which keeps its own arc
	FGSTN_AirMoveModifier Move;
	if (State.Phase == EGSTN_JumpPhase::Rising || State.Phase == EGSTN_JumpPhase::Falling)
	{
		Move = ReadRunningAirModifier();
	}
	bool bWrite = false;
	const FVector Gravity = FGSTN_GravityPhases::Resolve(GravityBase, CurrentGravity,
		FGSTN_JumpLogic::LimitedGravityScale(State, Params, DownSpeed, AuthoredGravity.Size(), DeltaSeconds, Move.Gravity, Move.MaxFallSpeed), bWrite);
	if (bWrite)
	{
		MoverComp.SetGravityOverride(true, Gravity);
	}
}
