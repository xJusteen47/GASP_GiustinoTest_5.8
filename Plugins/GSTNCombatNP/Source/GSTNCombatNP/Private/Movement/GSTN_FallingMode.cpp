// Combat simulation (GAS-NPP fork): Mover's falling mode whose start-of-fall floor snap runs only on the frame the pawn leaves the ground,
// with the air forgiveness of the platformer (corner and ledge correction).

#include "Movement/GSTN_FallingMode.h"

#include "Components/PrimitiveComponent.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Jump/GSTN_JumpTypes.h"
#include "MoveLibrary/MovementUtils.h"
#include "MoverComponent.h"
#include "MoverDataModelTypes.h"
#include "MoverSimulationTypes.h"
#include "MoverTypes.h"
#include "Sim/GSTN_SimQuery.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "Timeline/GSTN_TimelineTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_FallingMode)

bool UGSTN_FallingMode::IsAttackHitboxActive(const FGSTN_CombatTimelineData* Data, int32 Frame)
{
	if (!Data || Frame == INDEX_NONE)
	{
		return false;
	}
	for (const TInstancedStruct<FGSTN_TimelineTrack>& Entry : Data->Tracks)
	{
		const FGSTN_TimelineTrack_Hitbox* Hitbox = GSTNTimelineTracks::AsAttackHitbox(Entry);
		if (Hitbox && Hitbox->Contains(Frame))
		{
			return true;
		}
	}
	return false;
}

bool UGSTN_FallingMode::ShouldBlockSnap(EGSTN_FallStartSnap Policy, bool bPreviousFrameGrounded, bool bHitboxActive)
{
	switch (Policy)
	{
	case EGSTN_FallStartSnap::NotWhileHitboxActive:
		return bHitboxActive;
	case EGSTN_FallStartSnap::FirstAirFrameOnly:
		return !bPreviousFrameGrounded;
	default:
		return false;
	}
}

FVector UGSTN_FallingMode::NudgeStartVelocity(const FVector& Velocity, const FVector& Up, float NudgeSpeed)
{
	const double Along = Velocity.Dot(Up);
	// The parent's test: FMath::IsNearlyZero with its default tolerance
	if (!FMath::IsNearlyZero(Along))
	{
		return Velocity;
	}
	return Velocity - Along * Up - static_cast<double>(FMath::Max(NudgeSpeed, 0.001f)) * Up;
}

float UGSTN_FallingMode::FindNudgeDistance(float MaxDistance, float Step, TFunctionRef<bool(float)> IsClear)
{
	if (MaxDistance <= 0.f || Step <= 0.f)
	{
		return -1.f;
	}
	// Integer count of steps, so the candidates are the same floats on every machine
	const int32 Count = FMath::Max(1, FMath::CeilToInt32(MaxDistance / Step));
	for (int32 Index = 1; Index <= Count; ++Index)
	{
		const float Distance = FMath::Min(Index * Step, MaxDistance);
		if (IsClear(Distance))
		{
			return Distance;
		}
	}
	return -1.f;
}

bool UGSTN_FallingMode::IsCeilingHit(const FVector& Normal, const FVector& Up, float MinDownDot)
{
	return Normal.Dot(Up) < -MinDownDot;
}

FVector UGSTN_FallingMode::CornerNudgeDirection(const FVector& Normal, const FVector& Up)
{
	const FVector Across = Normal - Normal.Dot(Up) * Up;
	// Under ~3 degrees of tilt the contact is the flat underside straight above the axis: no side to prefer, a real bonk
	return Across.SizeSquared() < 0.0025 ? FVector::ZeroVector : Across.GetSafeNormal();
}

bool UGSTN_FallingMode::IsLedgeFace(const FVector& Normal, const FVector& Up, float MaxAbsUpDot)
{
	return FMath::Abs(Normal.Dot(Up)) < MaxAbsUpDot;
}

float UGSTN_FallingMode::LedgeLift(const FVector& CapsuleBottom, const FVector& TopPoint, const FVector& Up, float MaxPop, float Skin)
{
	const double Height = (TopPoint - CapsuleBottom).Dot(Up);
	if (Height <= 0.0 || Height > MaxPop)
	{
		return -1.f;
	}
	return static_cast<float>(Height) + Skin;
}

void UGSTN_FallingMode::ApplyAirNudges(const FSimulationTickParams& Params) const
{
	if (!AirNudges.bCornerCorrection && !AirNudges.bLedgeCorrection)
	{
		return;
	}
	USceneComponent* Updated = Params.MovingComps.UpdatedComponent.Get();
	const UPrimitiveComponent* Primitive = Params.MovingComps.UpdatedPrimitive.Get();
	const UMoverComponent* Mover = GetMoverComponent();
	const UWorld* World = Updated ? Updated->GetWorld() : nullptr;
	if (!Updated || !Primitive || !Mover || !World)
	{
		return;
	}
	const FCollisionShape Shape = Primitive->GetCollisionShape();
	if (!Shape.IsCapsule())
	{
		return;
	}

	// The move the parent is about to make (its MoveDelta)
	const FVector Velocity = Params.ProposedMove.LinearVelocity;
	const FVector Delta = Velocity * (Params.TimeStep.StepMs * 0.001f);
	if (Delta.IsNearlyZero(0.01))
	{
		return;
	}
	const FVector Up = Mover->GetUpDirection();
	const FQuat Rotation = Updated->GetComponentQuat();
	const ECollisionChannel Channel = Primitive->GetCollisionObjectType();
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GSTN_AirNudge), false, Updated->GetOwner());
	FCollisionResponseParams ResponseParams;
	UMovementUtils::InitCollisionParams(Primitive, QueryParams, ResponseParams);

	const FVector Start = Updated->GetComponentLocation();
	FHitResult Hit;
	if (!FGSTN_SimQuery::SweepSingleByChannel(World, Hit, Start, Start + Delta, Rotation, Channel, Shape, QueryParams, ResponseParams)
		|| !Hit.bBlockingHit || Hit.bStartPenetrating || Cast<APawn>(Hit.GetActor()))
	{
		return;
	}
	if (AirNudges.bSkipWhileKnocked)
	{
		// The combat model ticked before Mover this frame: its jump state is the one of this frame on every machine
		const UGSTN_CombatSimComponent* Combat = Mover->GetOwner() ? Mover->GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>() : nullptr;
		FGSTN_JumpState JumpState;
		if (Combat && Combat->ReadJumpState(JumpState) && JumpState.bKnocked)
		{
			return;
		}
	}

	const auto IsClear = [&](const FVector& From, const FVector& To)
	{
		FHitResult Probe;
		return !FGSTN_SimQuery::SweepSingleByChannel(World, Probe, From, To, Rotation, Channel, Shape, QueryParams, ResponseParams);
	};
	const float Step = FMath::Max(AirNudges.NudgeStep, 0.5f);
	FVector Nudge = FVector::ZeroVector;

	// Hit.Normal, not ImpactNormal: on an edge the sweep normal points from the contact to the capsule, so it tells which side the edge is on,
	// while ImpactNormal is one of the edge's faces (the flat underside for a ceiling, which has no side)
	if (AirNudges.bCornerCorrection && Velocity.Dot(Up) > AirNudges.CornerMinUpSpeed && IsCeilingHit(Hit.Normal, Up))
	{
		const FVector Side = CornerNudgeDirection(Hit.Normal, Up);
		if (!Side.IsZero())
		{
			// Free sideways, then free for this frame's whole rise from there: the jump goes on at full speed
			const FVector Rise = Up * FMath::Max(Delta.Dot(Up), static_cast<double>(Step));
			const float Distance = FindNudgeDistance(AirNudges.CornerMaxNudge, Step, [&](float Candidate)
			{
				const FVector Moved = Start + Side * Candidate;
				return IsClear(Start, Moved) && IsClear(Moved, Moved + Rise);
			});
			if (Distance > 0.f)
			{
				Nudge = Side * Distance;
			}
		}
	}
	else if (AirNudges.bLedgeCorrection && IsLedgeFace(Hit.Normal, Up))
	{
		const FVector Into = -(Hit.Normal - Hit.Normal.Dot(Up) * Up).GetSafeNormal();
		const FVector Bottom = Start - Up * Shape.GetCapsuleHalfHeight();
		// Just past the face, from LedgeMaxPop above the capsule's bottom down to the bottom: the first walkable top is the ledge
		const FVector Past = Hit.ImpactPoint + Into * AirNudges.LedgeInset;
		const FVector AtBottom = Past - (Past - Bottom).Dot(Up) * Up;
		FHitResult Top;
		const float MaxWalkCos = CommonLegacySettings ? CommonLegacySettings->MaxWalkSlopeCosine : 0.71f;
		if (!Into.IsZero()
			&& FGSTN_SimQuery::LineTraceSingleByChannel(World, Top, AtBottom + Up * (AirNudges.LedgeMaxPop + 1.f), AtBottom, Channel, QueryParams, ResponseParams)
			&& !Top.bStartPenetrating && Top.ImpactNormal.Dot(Up) >= MaxWalkCos && !Cast<APawn>(Top.GetActor()))
		{
			const float Lift = LedgeLift(Bottom, Top.ImpactPoint, Up, AirNudges.LedgeMaxPop);
			if (Lift > 0.f)
			{
				// Room to rise, then room to go on across the top (at least one step, so a slow drift into the face still counts)
				const FVector Raised = Start + Up * Lift;
				FVector Across = Delta - Delta.Dot(Up) * Up;
				if (Across.Dot(Into) < Step)
				{
					Across = Into * Step;
				}
				if (IsClear(Start, Raised) && IsClear(Raised, Raised + Across))
				{
					Nudge = Up * Lift;
				}
			}
		}
	}

	if (!Nudge.IsZero())
	{
		// Outside the parent's movement record: the velocity Mover keeps for the frame is the proposed one, not the nudge
		FHitResult NudgeHit;
		UMovementUtils::TrySafeMoveUpdatedComponentNoMovementRecord(Params.MovingComps, Nudge, Rotation, true, NudgeHit, ETeleportType::None);
	}
}

void UGSTN_FallingMode::SimulationTick_Implementation(const FSimulationTickParams& Params, FMoverTickEndData& OutputState)
{
	ApplyAirNudges(Params);

	const UMoverComponent* Mover = GetMoverComponent();
	const FMoverDefaultSyncState* Start = Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
	if (!Mover || !Start || FallStartSnap == EGSTN_FallStartSnap::Stock)
	{
		Super::SimulationTick_Implementation(Params, OutputState);
		return;
	}
	// The last finished frame's ground, as every reader of the frame sees it (the body capsule modifier reads it the same way)
	const bool bPreviousFrameGrounded = Mover->HasGameplayTag(Mover_IsOnGround, true);
	bool bHitboxActive = false;
	if (FallStartSnap == EGSTN_FallStartSnap::NotWhileHitboxActive)
	{
		const AActor* Owner = Mover->GetOwner();
		const UGSTN_CombatSimComponent* Combat = Owner ? Owner->FindComponentByClass<UGSTN_CombatSimComponent>() : nullptr;
		int32 TimelineFrame = INDEX_NONE;
		bHitboxActive = IsAttackHitboxActive(Combat ? Combat->ReadEvaluatedTimeline(TimelineFrame) : nullptr, TimelineFrame);
	}
	if (!ShouldBlockSnap(FallStartSnap, bPreviousFrameGrounded, bHitboxActive))
	{
		Super::SimulationTick_Implementation(Params, OutputState);
		return;
	}
	const FVector Up = Mover->GetUpDirection();
	const FVector Velocity = Start->GetVelocity_WorldSpace();
	const FVector Nudged = NudgeStartVelocity(Velocity, Up, StartNudgeSpeed);
	if (Nudged.Equals(Velocity, 0.0))
	{
		Super::SimulationTick_Implementation(Params, OutputState);
		return;
	}
	// A copy of the tick parameters with the start velocity nudged: the parent reads it for the start-of-fall test only (and as the velocity
	// passed on when the frame used no time, where the nudge is below anything that moves). The real start state is not touched
	FSimulationTickParams Copy = Params;
	if (FMoverDefaultSyncState* CopyStart = Copy.StartState.SyncState.SyncStateCollection.FindMutableDataByType<FMoverDefaultSyncState>())
	{
		CopyStart->SetTransforms_WorldSpace(Start->GetLocation_WorldSpace(), Start->GetOrientation_WorldSpace(), Nudged,
			Start->GetAngularVelocityDegrees_WorldSpace(), Start->GetMovementBase(), Start->GetMovementBaseBoneName());
	}
	Super::SimulationTick_Implementation(Copy, OutputState);
}
