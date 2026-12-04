// Combat abilities (GAS-NPP fork).

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GSTN_GA_BaseCombat.h"
#include "GSTN_GA_StanceBase.generated.h"

struct FGSTN_TagRequirements;

/** The rules of the standard stance, split out of the ability so they run in a test without a world or an ability system */
struct GSTNCOMBATNP_API FGSTN_StanceRules
{
	/** Whether the stance's time is over: MaxFrames combat frames since StartClock (hitstop frames do not count). MaxFrames 0 = no limit */
	static bool IsTimeOver(int32 StartClock, int32 Clock, int32 MaxFrames);

	/** Whether a stance that is in force keeps the bindings of the command at CommandIndex from starting: one of its own commands */
	static bool ClaimsCommand(bool bInStance, TConstArrayView<int32> StanceCommands, int32 CommandIndex);

	/** One stance move this frame: its command was entered by presses no command used, and its binding's requirements hold */
	struct FCandidate
	{
		bool bEntered = false;
		bool bRequirementsMet = false;
	};

	/** The stance move that fires: the first, in the order of Stance Moves, whose command was entered and whose requirements hold. INDEX_NONE for none */
	static int32 PickStanceMove(TConstArrayView<FCandidate> Candidates);

	/** Whether the owner's tags meet a binding's requirements (all RequireTags, none of IgnoreTags) */
	static bool AreRequirementsMet(const FGSTN_TagRequirements& Requirements, const FGameplayTagContainer& OwnedTags);

	/**
	 * A phase of the stance was cut (Interrupted). Hit (bInReaction): the stance ends when its move says so (Exit When Hit, default on). Any other
	 * cut (a command of the kit, a forced move) ends it: something else took over
	 */
	static bool ShouldEndAfterCut(bool bExitWhenHit, bool bInReaction);
};

/**
 * The standard stance (move-as-asset phase 2): a host that stays active and answers its own command table. Bound through a move asset of Kind
 * Stance, it plays the move's StanceEnterPhase once, then StanceLoopPhase over and over (Play Phase). Every row of the move's Stance Moves is a
 * complete binding (command, requirements, buffer): while the stance is in force its command is claimed before the kit's bindings (as a Wait
 * Command with priority Before Bindings), and when it is entered the stance starts that move (Start Combat Move by asset, source Forced) and ends.
 * The other commands stay the kit's. The stance ends on StanceMaxFrames, on StanceExitCommand, on the release of the button that started it
 * (bStanceExitOnRelease) or, by default, when the character is hit (bStanceExitWhenHit, owner 2026-12-04, answer C).
 *
 * Everything it keeps is in sync variables, and it reads the input buffer of the frame the ability system simulates, so a rollback restores it and a
 * re-simulation decides the same. A Blueprint child adds logic on On Stance Frame (and any node of a combat move graph); with Enter On Activation off
 * it calls Enter Stance itself (a hand-written stance)
 */
UCLASS(Blueprintable, meta = (DisplayName = "GSTN Stance Base"))
class GSTNCOMBATNP_API UGSTN_GA_StanceBase : public UGSTN_GA_BaseCombat
{
	GENERATED_BODY()

public:
	UGSTN_GA_StanceBase(const FObjectInitializer& ObjectInitializer);

	/** On (the standard stance): the stance is entered when the ability activates. Off: the graph calls Enter Stance */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Stance")
	bool bEnterOnActivation = true;

	/** Enters the stance: plays the entry phase and claims the stance's commands. Refused (false) without a move asset or when already in it */
	UFUNCTION(BlueprintCallable, Category = "Combat|Stance", meta = (DisplayName = "Enter Stance"))
	bool EnterStance();

	/** Leaves the stance and ends the ability (its phase stops, the commands go back to the kit) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Stance", meta = (DisplayName = "Exit Stance"))
	void ExitStance();

	/** True while the stance is in force (sync variable) */
	UFUNCTION(BlueprintPure, Category = "Combat|Stance")
	bool IsInStance() const { return bInStance.Value; }

	/** Combat frames since the stance was entered, -1 outside it */
	UFUNCTION(BlueprintPure, Category = "Combat|Stance")
	int32 GetStanceFrame() const;

	virtual bool ClaimsCommand(int32 InCommandIndex) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void OnSimulationTick(const FAbilitySystemTimeStep& TimeStep) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Every simulated frame the stance is in force, after its own rules ran (not raised while a frame is restored) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat|Stance", meta = (DisplayName = "On Stance Frame"))
	void K2_OnStanceFrame(int32 StanceFrame);

	virtual void OnMoveEnded(EGSTN_MoveEndReason Reason) override;

private:
	/** The command indices the stance claims: its Stance Moves' and its exit command. Pure function of the move and the table */
	void GetStanceCommands(TArray<int32, TInlineAllocator<8>>& Out) const;

	/** Steps the stance's rules for this frame. True when it ended the ability */
	bool StepStance();

	UPROPERTY(Transient)
	FSyncBool bInStance;

	/** Combat clock when the stance was entered */
	UPROPERTY(Transient)
	FSyncInteger StanceStartClock;

	/** A phase of the stance was cut in this frame's step (set by OnMoveEnded, read by the same step: never across frames) */
	bool bPhaseCutThisStep = false;
};
