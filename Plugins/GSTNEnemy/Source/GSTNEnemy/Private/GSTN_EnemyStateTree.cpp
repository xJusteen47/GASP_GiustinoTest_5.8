#include "GSTN_EnemyStateTree.h"

#include "GameFramework/Pawn.h"
#include "GSTN_EnemyArchetype.h"
#include "Sources/GSTN_InputSource.h"
#include "StateTreeExecutionContext.h"

namespace GSTNEnemyStateTree
{
	APawn* ResolveTarget(const APawn& Owner, AActor* ExplicitTarget, float SightRangeCm)
	{
		if (APawn* TargetPawn = Cast<APawn>(ExplicitTarget))
		{
			return TargetPawn;
		}
		return FGSTN_EnemySteeringMath::FindNearestPlayerTarget(&Owner, SightRangeCm);
	}

	FVector ResolveTargetLocation(const APawn& Owner, AActor* ExplicitTarget, float SightRangeCm, bool& bOutValid)
	{
		if (ExplicitTarget)
		{
			bOutValid = true;
			return ExplicitTarget->GetActorLocation();
		}
		if (APawn* Player = FGSTN_EnemySteeringMath::FindNearestPlayerTarget(&Owner, SightRangeCm))
		{
			bOutValid = true;
			return Player->GetActorLocation();
		}
		bOutValid = false;
		return FVector::ZeroVector;
	}

	void ClearStick(UObject* ContextOwner)
	{
		if (APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(ContextOwner))
		{
			if (UGSTN_AIInputSource* Input = FGSTN_EnemySteeringMath::FindAIInputSource(Owner))
			{
				Input->SetStick(FVector2D::ZeroVector);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// Tasks

EStateTreeRunStatus FGSTN_STTask_ApproachTarget::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	return Tick(Context, 0.f);
}

EStateTreeRunStatus FGSTN_STTask_ApproachTarget::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(Context.GetOwner());
	UGSTN_AIInputSource* Input = FGSTN_EnemySteeringMath::FindAIInputSource(Owner);
	if (!Owner || !Input)
	{
		return EStateTreeRunStatus::Failed;
	}

	bool bHasTarget = false;
	const FVector TargetLoc = GSTNEnemyStateTree::ResolveTargetLocation(*Owner, Data.TargetActor.Get(), Data.SightRangeCm, bHasTarget);
	if (!bHasTarget)
	{
		Input->SetStick(FVector2D::ZeroVector);
		return EStateTreeRunStatus::Failed;
	}

	const FVector Up = Owner->GetActorUpVector();
	float DistanceCm = 0.f;
	float FacingErrorDeg = 0.f;
	FVector Direction = FVector::ZeroVector;
	FGSTN_EnemySteeringMath::ComputePlanarTargetMetrics(Owner->GetActorLocation(), Owner->GetActorForwardVector(), Up, TargetLoc,
		DistanceCm, FacingErrorDeg, Direction);

	if (DistanceCm <= Data.StopDistanceCm)
	{
		Input->SetStick(FVector2D::ZeroVector);
		return Data.bSucceedOnReach ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
	}

	const FVector SteeredDir = FGSTN_EnemySteeringMath::ClampTurnDirection(Owner->GetActorForwardVector(), Direction, Up,
		Data.MaxTurnRateDegPerSec, DeltaTime);
	Input->SetStick(FGSTN_EnemySteeringMath::DirectionToStick(SteeredDir, Data.ApproachStick));
	return EStateTreeRunStatus::Running;
}

void FGSTN_STTask_ApproachTarget::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	GSTNEnemyStateTree::ClearStick(Context.GetOwner());
}

EStateTreeRunStatus FGSTN_STTask_FaceTarget::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	return Tick(Context, 0.f);
}

EStateTreeRunStatus FGSTN_STTask_FaceTarget::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(Context.GetOwner());
	UGSTN_AIInputSource* Input = FGSTN_EnemySteeringMath::FindAIInputSource(Owner);
	if (!Owner || !Input)
	{
		return EStateTreeRunStatus::Failed;
	}

	bool bHasTarget = false;
	const FVector TargetLoc = GSTNEnemyStateTree::ResolveTargetLocation(*Owner, Data.TargetActor.Get(), Data.SightRangeCm, bHasTarget);
	if (!bHasTarget)
	{
		Input->SetStick(FVector2D::ZeroVector);
		return EStateTreeRunStatus::Failed;
	}

	const FVector Up = Owner->GetActorUpVector();
	float DistanceCm = 0.f;
	float FacingErrorDeg = 0.f;
	FVector Direction = FVector::ZeroVector;
	FGSTN_EnemySteeringMath::ComputePlanarTargetMetrics(Owner->GetActorLocation(), Owner->GetActorForwardVector(), Up, TargetLoc,
		DistanceCm, FacingErrorDeg, Direction);

	if (FacingErrorDeg <= Data.ToleranceDeg)
	{
		Input->SetStick(FVector2D::ZeroVector);
		return Data.bSucceedOnFacing ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
	}

	const FVector SteeredDir = FGSTN_EnemySteeringMath::ClampTurnDirection(Owner->GetActorForwardVector(), Direction, Up,
		Data.MaxTurnRateDegPerSec, DeltaTime);
	Input->SetStick(FGSTN_EnemySteeringMath::DirectionToStick(SteeredDir, Data.TurnStick));
	return EStateTreeRunStatus::Running;
}

void FGSTN_STTask_FaceTarget::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	GSTNEnemyStateTree::ClearStick(Context.GetOwner());
}

EStateTreeRunStatus FGSTN_STTask_OrbitOrRetreat::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.ElapsedSec = 0.f;
	return Tick(Context, 0.f);
}

EStateTreeRunStatus FGSTN_STTask_OrbitOrRetreat::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.ElapsedSec += DeltaTime;

	APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(Context.GetOwner());
	UGSTN_AIInputSource* Input = FGSTN_EnemySteeringMath::FindAIInputSource(Owner);
	if (!Owner || !Input)
	{
		return EStateTreeRunStatus::Failed;
	}

	bool bHasTarget = false;
	const FVector TargetLoc = GSTNEnemyStateTree::ResolveTargetLocation(*Owner, Data.TargetActor.Get(), Data.SightRangeCm, bHasTarget);
	if (!bHasTarget)
	{
		Input->SetStick(FVector2D::ZeroVector);
		return EStateTreeRunStatus::Failed;
	}

	if (Data.DurationSec > 0.f && Data.ElapsedSec >= Data.DurationSec)
	{
		Input->SetStick(FVector2D::ZeroVector);
		return EStateTreeRunStatus::Succeeded;
	}

	const FVector Up = Owner->GetActorUpVector();
	const FVector ToTarget = FVector::VectorPlaneProject(TargetLoc - Owner->GetActorLocation(), Up);
	const FVector MoveDir = FGSTN_EnemySteeringMath::ComputeOrbitOrRetreatDirection(ToTarget, Up, static_cast<int32>(Data.Mode));
	Input->SetStick(FGSTN_EnemySteeringMath::DirectionToStick(MoveDir, Data.StickScale));
	return EStateTreeRunStatus::Running;
}

void FGSTN_STTask_OrbitOrRetreat::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	GSTNEnemyStateTree::ClearStick(Context.GetOwner());
}

EStateTreeRunStatus FGSTN_STTask_RequestCommand::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.ElapsedSec = 0.f;
	return Tick(Context, 0.f);
}

EStateTreeRunStatus FGSTN_STTask_RequestCommand::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.ElapsedSec += DeltaTime;

	APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(Context.GetOwner());
	UGSTN_AIInputSource* Input = FGSTN_EnemySteeringMath::FindAIInputSource(Owner);
	if (!Owner || !Input || !Data.Command.IsValid())
	{
		return EStateTreeRunStatus::Failed;
	}

	if (!Data.BusyTags.IsEmpty())
	{
		const FGameplayTagContainer OwnTags = FGSTN_EnemySteeringMath::GetOwnedTags(Owner);
		if (OwnTags.HasAny(Data.BusyTags))
		{
			if (!Data.bWaitUntilNotBusy || (Data.TimeoutSec > 0.f && Data.ElapsedSec >= Data.TimeoutSec))
			{
				return EStateTreeRunStatus::Failed;
			}
			return EStateTreeRunStatus::Running;
		}
	}

	if (Data.bClearStick)
	{
		Input->SetStick(FVector2D::ZeroVector);
	}
	Input->RequestCommand(Data.Command);
	return EStateTreeRunStatus::Succeeded;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// Conditions

bool FGSTN_STCond_TargetInRange::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	const APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(Context.GetOwner());
	if (!Owner)
	{
		return Data.bInvert;
	}

	bool bHasTarget = false;
	const FVector TargetLoc = GSTNEnemyStateTree::ResolveTargetLocation(*Owner, Data.TargetActor.Get(), Data.SightRangeCm, bHasTarget);
	if (!bHasTarget)
	{
		return Data.bInvert;
	}

	float DistanceCm = 0.f;
	float FacingErrorDeg = 0.f;
	FVector Direction = FVector::ZeroVector;
	FGSTN_EnemySteeringMath::ComputePlanarTargetMetrics(Owner->GetActorLocation(), Owner->GetActorForwardVector(), Owner->GetActorUpVector(),
		TargetLoc, DistanceCm, FacingErrorDeg, Direction);
	const bool bPasses = DistanceCm >= Data.MinRangeCm && DistanceCm <= Data.MaxRangeCm;
	return bPasses ^ Data.bInvert;
}

bool FGSTN_STCond_TargetInAngle::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	const APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(Context.GetOwner());
	if (!Owner)
	{
		return Data.bInvert;
	}

	bool bHasTarget = false;
	const FVector TargetLoc = GSTNEnemyStateTree::ResolveTargetLocation(*Owner, Data.TargetActor.Get(), Data.SightRangeCm, bHasTarget);
	if (!bHasTarget)
	{
		return Data.bInvert;
	}

	float DistanceCm = 0.f;
	float FacingErrorDeg = 0.f;
	FVector Direction = FVector::ZeroVector;
	FGSTN_EnemySteeringMath::ComputePlanarTargetMetrics(Owner->GetActorLocation(), Owner->GetActorForwardVector(), Owner->GetActorUpVector(),
		TargetLoc, DistanceCm, FacingErrorDeg, Direction);
	const bool bPasses = FacingErrorDeg <= Data.MaxAngleDeg;
	return bPasses ^ Data.bInvert;
}

bool FGSTN_STCond_OwnerHasTags::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	const APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(Context.GetOwner());
	if (!Owner)
	{
		return Data.bInvert;
	}

	const FGameplayTagContainer OwnTags = FGSTN_EnemySteeringMath::GetOwnedTags(Owner);
	const bool bPasses = OwnTags.HasAll(Data.RequiredTags) && !OwnTags.HasAny(Data.BlockedTags);
	return bPasses ^ Data.bInvert;
}

bool FGSTN_STCond_IsActionable::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	const APawn* Owner = FGSTN_EnemySteeringMath::ResolveOwnerPawn(Context.GetOwner());
	if (!Owner)
	{
		return Data.bInvert;
	}

	const FGameplayTagContainer OwnTags = FGSTN_EnemySteeringMath::GetOwnedTags(Owner);
	const bool bPasses = Data.BusyTags.IsEmpty() || !OwnTags.HasAny(Data.BusyTags);
	return bPasses ^ Data.bInvert;
}
