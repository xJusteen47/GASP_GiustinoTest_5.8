#include "GSTN_EnemyArchetype.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Sources/GSTN_InputSource.h"

APawn* FGSTN_EnemySteeringMath::ResolveOwnerPawn(UObject* ContextOwner)
{
	if (AController* Controller = Cast<AController>(ContextOwner))
	{
		return Controller->GetPawn();
	}
	return Cast<APawn>(ContextOwner);
}

UGSTN_AIInputSource* FGSTN_EnemySteeringMath::FindAIInputSource(APawn* Pawn)
{
	if (!Pawn)
	{
		return nullptr;
	}
	for (UActorComponent* Component : Pawn->GetComponents())
	{
		if (const IGSTN_AIInputSourceProvider* Provider = Cast<IGSTN_AIInputSourceProvider>(Component))
		{
			if (UGSTN_AIInputSource* Source = Provider->GetAIInputSource())
			{
				return Source;
			}
		}
	}
	return nullptr;
}

APawn* FGSTN_EnemySteeringMath::FindNearestPlayerTarget(const APawn* Me, float SightRangeCm)
{
	if (!Me || !Me->GetWorld())
	{
		return nullptr;
	}
	APawn* Best = nullptr;
	double BestDistSq = FMath::Square(static_cast<double>(FMath::Max(0.f, SightRangeCm)));
	for (TActorIterator<APawn> It(Me->GetWorld()); It; ++It)
	{
		APawn* Candidate = *It;
		if (Candidate == Me || !Candidate->IsPlayerControlled())
		{
			continue;
		}
		const double DistSq = FVector::DistSquared(Candidate->GetActorLocation(), Me->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return Best;
}

void FGSTN_EnemySteeringMath::ComputePlanarTargetMetrics(const FVector& OwnerLocation, const FVector& OwnerForward, const FVector& OwnerUp,
	const FVector& TargetLocation, float& OutDistanceCm, float& OutFacingErrorDeg, FVector& OutDirection)
{
	const FVector ToTarget = FVector::VectorPlaneProject(TargetLocation - OwnerLocation, OwnerUp);
	OutDistanceCm = static_cast<float>(ToTarget.Size());
	OutDirection = ToTarget.GetSafeNormal();

	const FVector Forward = FVector::VectorPlaneProject(OwnerForward, OwnerUp).GetSafeNormal();
	if (OutDirection.IsNearlyZero() || Forward.IsNearlyZero())
	{
		OutFacingErrorDeg = 0.f;
		return;
	}
	OutFacingErrorDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(Forward, OutDirection)), -1.f, 1.f)));
}

FVector FGSTN_EnemySteeringMath::ClampTurnDirection(const FVector& Forward, const FVector& Direction, const FVector& Up,
	float MaxTurnRateDegPerSec, float DeltaSeconds)
{
	if (MaxTurnRateDegPerSec <= 0.f || DeltaSeconds <= 0.f || Forward.IsNearlyZero() || Direction.IsNearlyZero())
	{
		return Direction;
	}
	const FVector FlatForward = FVector::VectorPlaneProject(Forward, Up).GetSafeNormal();
	const FVector FlatDir = FVector::VectorPlaneProject(Direction, Up).GetSafeNormal();
	if (FlatForward.IsNearlyZero() || FlatDir.IsNearlyZero())
	{
		return Direction;
	}
	const float FacingError = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(FlatForward, FlatDir)), -1.f, 1.f)));
	const float MaxStepDeg = MaxTurnRateDegPerSec * DeltaSeconds;
	if (FacingError <= MaxStepDeg)
	{
		return FlatDir;
	}
	const float Sign = FVector::DotProduct(FVector::CrossProduct(FlatForward, FlatDir), Up) >= 0.0 ? 1.f : -1.f;
	return FlatForward.RotateAngleAxis(Sign * MaxStepDeg, Up);
}

FVector2D FGSTN_EnemySteeringMath::DirectionToStick(const FVector& WorldDirection, float Size)
{
	const FVector2D Flat(WorldDirection.Y, WorldDirection.X);
	return Flat.IsNearlyZero() ? FVector2D::ZeroVector : Flat.GetSafeNormal() * FMath::Clamp(Size, 0.f, 1.f);
}

FVector FGSTN_EnemySteeringMath::ComputeOrbitOrRetreatDirection(const FVector& ToTarget, const FVector& Up, int32 Mode)
{
	const FVector Dir = ToTarget.GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		return FVector::ZeroVector;
	}
	if (Mode == 0)
	{
		// Orbit Left
		return FVector::CrossProduct(Up, Dir).GetSafeNormal();
	}
	if (Mode == 1)
	{
		// Orbit Right
		return FVector::CrossProduct(Dir, Up).GetSafeNormal();
	}
	// Retreat
	return -Dir;
}

FGameplayTagContainer FGSTN_EnemySteeringMath::GetOwnedTags(const AActor* Actor)
{
	FGameplayTagContainer Tags;
	if (const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor))
	{
		AbilitySystem->GetOwnedGameplayTags(Tags);
	}
	return Tags;
}
