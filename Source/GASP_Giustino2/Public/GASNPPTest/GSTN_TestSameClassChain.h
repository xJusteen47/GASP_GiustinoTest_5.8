// Test only: two "data only" moves on one ability class, chained in the network harness (move-as-asset plan, phase 0). Not a real move.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSTN_TestSameClassChain.generated.h"

class UAnimMontage;
class UGameplayAbility;
class UGSTN_CombatTimeline;
class UGSTN_PrimaryKitDefinition;

/**
 * Editor scripting of the same class chain test content (Tools/GAS/setup_same_class_chain_test.py, scenario same_class_chain in
 * Tools/GASNPPTest/same_class_scenarios.py): two timeline assets TL_Test_SccJab1 / TL_Test_SccJab2 bound, each as the TimelineOverride of
 * its own binding, to ONE ability class (UGSTN_GA_TestAttack) in KIT_Test_SameClass, so the compiled registry holds two entries of that class
 * as a modded kit's does. Every writer returns whether it changed something (the script then saves only what changed).
 */
UCLASS()
class GASP_GIUSTINO2_API UGSTN_TestSameClassChainLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Variant 1 (Jab1): 40 frames, free from 34, a 4 frame startup window, a cancel window [8, 36) into CancelInto, Montage on the slot.
	 * Variant 2 (Jab2): 40 frames, free from 34, a 4 frame startup window, no cancel window, Montage on the slot.
	 * The cancel window is wide so a scripted press lands in it whatever the input lead, and it stays open through a hitstop (the timeline
	 * stands on its frame there)
	 */
	UFUNCTION(BlueprintCallable, Category = "GASNPP Test|Same Class Chain")
	static bool FillJabTimeline(UGSTN_CombatTimeline* Timeline, int32 Variant, UAnimMontage* Montage, FGameplayTag CancelInto);

	/** Binds Command (no requirements) to Ability with Timeline as its TimelineOverride, in the kit's own bindings (added when missing) */
	UFUNCTION(BlueprintCallable, Category = "GASNPP Test|Same Class Chain")
	static bool BindKitCommandWithTimeline(UGSTN_PrimaryKitDefinition* Kit, FGameplayTag Command, TSubclassOf<UGameplayAbility> Ability, UGSTN_CombatTimeline* Timeline);

	/** "Command -> Ability (override)" per kit binding, for the script's log */
	UFUNCTION(BlueprintCallable, Category = "GASNPP Test|Same Class Chain")
	static FString DescribeKitBindings(const UGSTN_PrimaryKitDefinition* Kit);
};
