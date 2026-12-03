// The controller of an enemy that is a full fighter: a team, a PlayerState (the loadout lives there) and the loadout it fights with.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Loadout/GSTN_LoadoutData.h"
#include "GSTN_EnemyAIController.generated.h"

class UStateTreeAIComponent;
class UGSTN_EnemyArchetype;

/**
 * Possesses an enemy fighter on the authority. Once the pawn has begun play it accepts Loadout on the fighter's UGSTN_LoadoutComponent,
 * looked up like the combat component does (on the pawn first: the test character carries one; else on the PlayerState, which is why it
 * asks for one with bWantsPlayerState), the same server path a player's request takes, so the kit's bindings, abilities and extensions
 * (parts, grab) are granted exactly like a player's. The brain is not here: it is the combat component's input source
 * (UGSTN_FighterBrainSource).
 *
 * Set it as the pawn Blueprint's AI Controller Class with Auto Possess AI = Placed in World or Spawned.
 */
UCLASS(Blueprintable)
class GSTNENEMY_API AGSTN_EnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	AGSTN_EnemyAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** The kit (and weapons) the enemy fights with */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	FGSTN_LoadoutData Loadout;

	/** The team of the enemy (players have none by default: every pair without a team is hostile) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	uint8 Team = 1;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** Applies UGSTN_EnemyConfigComponent::Archetype (loadout, team, brain/StateTree) if present on InPawn */
	void ApplyArchetypeFromPawn(APawn& InPawn);

	/** Accepts Loadout on the PlayerState's loadout component; false while the PlayerState or the pawn is not ready */
	bool TryApplyLoadout();

	UPROPERTY(Transient)
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;

	bool bLoadoutPending = false;
	int32 LoadoutAttempts = 0;
};
