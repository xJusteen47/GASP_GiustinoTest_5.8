// Test only (move-as-asset plan, phase 2): a reusable charge graph and the content of the stance and charge scenarios. Not real moves.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GSTN_GA_BaseCombat.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSTN_TestMovePhase2.generated.h"

class UAnimMontage;
class UGameplayAbility;
class UGSTN_CombatTimeline;
class UGSTN_MoveDefinition;
class UGSTN_PrimaryKitDefinition;

/**
 * TEST GRAPH, no design value: a reusable charge-and-release host, written in C++ with the functions the phase 2 nodes call (Play Phase, Get Move
 * Param, Get / Set Move Variable), so the network scenario move_phase2 runs it headless. It never names a timeline: it plays the phases of the move
 * asset that started it. Charge: phase "Carica" while the button that started it is held, counting the frames in the move variable "Charged"; at
 * Move.Param.ChargeFrames (or on release) it plays "RilascioPieno" (full) or "Rilascio" once (variable "Released"), and ends when that phase ends.
 * The full release records Move.Param.FullChargeDamageMul x 100 in the variable "DamagePct" (the graph reads the move's numbers, not its own)
 */
UCLASS()
class GASP_GIUSTINO2_API UGSTN_GA_TestCharge : public UGSTN_GA_BaseCombat
{
	GENERATED_BODY()

public:
	UGSTN_GA_TestCharge(const FObjectInitializer& ObjectInitializer);

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void OnSimulationTick(const FAbilitySystemTimeStep& TimeStep) override;
};

/** Editor scripting of the phase 2 test content (Tools/GAS/setup_move_phase2_test.py). Every writer returns whether it changed something */
UCLASS()
class GASP_GIUSTINO2_API UGSTN_TestMovePhase2Library : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** A plain test timeline: TotalFrames frames, free from the last 4, a 2 frame startup window, Montage on the slot */
	UFUNCTION(BlueprintCallable, Category = "GASNPP Test|Move Phase 2")
	static bool FillPhaseTimeline(UGSTN_CombatTimeline* Timeline, int32 TotalFrames, UAnimMontage* Montage);

	/**
	 * MD_Test_Charge: Kind Phased, Behaviour Behaviour, one variant "v1" with main timeline Main and phases Carica / Rilascio / RilascioPieno,
	 * parameters Move.Param.ChargeFrames and Move.Param.FullChargeDamageMul, variables Charged (Int), DamagePct (Int), Released (Bool)
	 */
	UFUNCTION(BlueprintCallable, Category = "GASNPP Test|Move Phase 2")
	static bool FillChargeMove(UGSTN_MoveDefinition* Move, TSubclassOf<UGameplayAbility> Behaviour, UGSTN_CombatTimeline* Main, UGSTN_CombatTimeline* Carica,
		UGSTN_CombatTimeline* Rilascio, UGSTN_CombatTimeline* RilascioPieno, float ChargeFrames, float FullChargeDamageMul);

	/**
	 * MD_Test_Stance: Kind Stance, Behaviour UGSTN_GA_StanceBase, one variant "v1" with main timeline Main and phases Entra / Loop, one stance
	 * move (CounterCommand -> Counter), exit on release of its button, MaxFrames frames at most
	 */
	UFUNCTION(BlueprintCallable, Category = "GASNPP Test|Move Phase 2")
	static bool FillStanceMove(UGSTN_MoveDefinition* Move, UGSTN_CombatTimeline* Main, UGSTN_CombatTimeline* Entra, UGSTN_CombatTimeline* Loop,
		FGameplayTag CounterCommand, UGSTN_MoveDefinition* Counter, int32 MaxFrames);

	/** A data move with Behaviour and one variant "v1" on Timeline (the stance's counter) */
	UFUNCTION(BlueprintCallable, Category = "GASNPP Test|Move Phase 2")
	static bool FillSimpleMove(UGSTN_MoveDefinition* Move, TSubclassOf<UGameplayAbility> Behaviour, UGSTN_CombatTimeline* Timeline);
};
