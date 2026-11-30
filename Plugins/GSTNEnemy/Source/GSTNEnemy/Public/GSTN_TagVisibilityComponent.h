// Greybox presentation: shows or hides the owner's own components from its gameplay tags (an arm shape that disappears when the arm part
// breaks, a guard pose that swaps for an open one while an attack runs).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GSTN_TagVisibilityComponent.generated.h"

class USceneComponent;

/** The named components are visible while the owner has all of RequireAll and none of BlockAny */
USTRUCT(BlueprintType)
struct GSTNENEMY_API FGSTN_TagVisibilityRule
{
	GENERATED_BODY()

	/** Component names on the owner (the variable names in the Blueprint's component list) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visibility")
	TArray<FName> Components;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visibility")
	FGameplayTagContainer RequireAll;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visibility")
	FGameplayTagContainer BlockAny;
};

/**
 * Presentation only: reads the owner's tags every frame on every machine (the tags come from the simulation's sync state) and sets the
 * visibility of the named components. A component named by several rules is visible only while all of them hold. Never read by the
 * simulation, never writes a tag.
 */
UCLASS(ClassGroup = "GSTN Enemy", BlueprintType, Blueprintable, meta = (BlueprintSpawnableComponent))
class GSTNENEMY_API UGSTN_TagVisibilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGSTN_TagVisibilityComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visibility")
	TArray<FGSTN_TagVisibilityRule> Rules;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Finds the owner's component by name (cached; rebuilt when the owner gains or loses components) */
	USceneComponent* FindNamed(FName Name);

	TMap<FName, TWeakObjectPtr<USceneComponent>> Cache;
};
