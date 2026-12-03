// Single-asset enemy configuration (loadout, team, brain tuning/actions or StateTree) and pawn component.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "GSTN_FighterBrainSource.h"
#include "Loadout/GSTN_LoadoutData.h"
#include "GSTN_EnemyArchetype.generated.h"

class APawn;
class UStateTree;
class UGSTN_AIInputSource;

/**
 * Single data asset describing an enemy fighter: kit/weapon loadout, team, and either a simple weighted brain
 * (BrainTuning + Actions) or a StateTree asset for multi-phase boss / custom AI logic.
 * Attach it to the enemy Pawn via UGSTN_EnemyConfigComponent so AGSTN_EnemyAIController works generically with no Blueprint subclasses.
 */
UCLASS(BlueprintType)
class GSTNENEMY_API UGSTN_EnemyArchetype : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Kit, additional weapons, supers and skin the enemy fights with */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Loadout")
	FGSTN_LoadoutData Loadout;

	/** Team index assigned to the AIController on possess */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Loadout")
	uint8 Team = 1;

	/** Optional StateTree asset driving the enemy via UGSTN_AIInputSource. When set, replaces the weighted-table brain */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|AI")
	TSoftObjectPtr<UStateTree> StateTreeAsset;

	/** Used when StateTreeAsset is unset (or alongside a UGSTN_FighterBrainSource) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|AI", meta = (EditCondition = "StateTreeAsset == nullptr"))
	FGSTN_FighterBrainTuning BrainTuning;

	/** Weighted actions used by UGSTN_FighterBrainSource when StateTreeAsset is unset */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|AI", meta = (EditCondition = "StateTreeAsset == nullptr"))
	TArray<FGSTN_FighterBrainAction> Actions;
};

/**
 * Placed on an enemy Pawn Blueprint so designers configure Loadout, Team, and AI behavior in one UGSTN_EnemyArchetype asset
 * without needing per-enemy AIController Blueprints.
 */
UCLASS(ClassGroup = (AI), Blueprintable, meta = (BlueprintSpawnableComponent))
class GSTNENEMY_API UGSTN_EnemyConfigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Archetype asset applied by AGSTN_EnemyAIController on possess */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	TObjectPtr<UGSTN_EnemyArchetype> Archetype;
};

/**
 * Pure horizontal-plane steering and target math shared by UGSTN_FighterBrainSource and GSTN StateTree tasks/conditions.
 */
struct GSTNENEMY_API FGSTN_EnemySteeringMath
{
	/** Resolves the controlled APawn from a StateTree owner (AAIController or APawn) */
	static APawn* ResolveOwnerPawn(UObject* ContextOwner);

	/** Finds the pawn's UGSTN_AIInputSource via IGSTN_AIInputSourceProvider */
	static UGSTN_AIInputSource* FindAIInputSource(APawn* Pawn);

	/** Nearest player-controlled pawn within SightRangeCm, or nullptr */
	static APawn* FindNearestPlayerTarget(const APawn* Me, float SightRangeCm);

	/** Projects vector onto the plane perpendicular to Up and computes planar distance + facing error in degrees [0..180] */
	static void ComputePlanarTargetMetrics(const FVector& OwnerLocation, const FVector& OwnerForward, const FVector& OwnerUp,
		const FVector& TargetLocation, float& OutDistanceCm, float& OutFacingErrorDeg, FVector& OutDirection);

	/** Clamps Direction toward Forward by MaxTurnRateDegPerSec * DeltaSeconds (0 = no clamp) */
	static FVector ClampTurnDirection(const FVector& Forward, const FVector& Direction, const FVector& Up,
		float MaxTurnRateDegPerSec, float DeltaSeconds);

	/** Converts a world-plane direction into AI stick coordinates (+Y forward, +X right in world yaw 0) */
	static FVector2D DirectionToStick(const FVector& WorldDirection, float Size);

	/** Computes a lateral orbit (Sign +1 right / -1 left) or retreat direction relative to ToTarget */
	static FVector ComputeOrbitOrRetreatDirection(const FVector& ToTarget, const FVector& Up, int32 Mode);

	/** Reads owned gameplay tags on Actor (empty if no AbilitySystemComponent) */
	static FGameplayTagContainer GetOwnedTags(const AActor* Actor);
};
