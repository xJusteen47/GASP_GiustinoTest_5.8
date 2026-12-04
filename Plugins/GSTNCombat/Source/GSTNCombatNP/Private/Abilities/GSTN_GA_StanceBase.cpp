// Combat abilities (GAS-NPP fork).

#include "Abilities/GSTN_GA_StanceBase.h"

#include "Abilities/NpAbilitySystemComponent.h"
#include "Input/GSTN_CommandBindings.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "Simulation/GSTN_CombatVictim.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNStance, Log, All);

bool FGSTN_StanceRules::IsTimeOver(int32 StartClock, int32 Clock, int32 MaxFrames)
{
	return MaxFrames > 0 && StartClock != INDEX_NONE && Clock - StartClock >= MaxFrames;
}

bool FGSTN_StanceRules::ClaimsCommand(bool bInStance, TConstArrayView<int32> StanceCommands, int32 CommandIndex)
{
	return bInStance && CommandIndex != INDEX_NONE && StanceCommands.Contains(CommandIndex);
}

int32 FGSTN_StanceRules::PickStanceMove(TConstArrayView<FCandidate> Candidates)
{
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		if (Candidates[Index].bEntered && Candidates[Index].bRequirementsMet)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool FGSTN_StanceRules::AreRequirementsMet(const FGSTN_TagRequirements& Requirements, const FGameplayTagContainer& OwnedTags)
{
	return OwnedTags.HasAll(Requirements.RequireTags) && !OwnedTags.HasAny(Requirements.IgnoreTags);
}

bool FGSTN_StanceRules::ShouldEndAfterCut(bool bExitWhenHit, bool bInReaction)
{
	return !bInReaction || bExitWhenHit;
}

UGSTN_GA_StanceBase::UGSTN_GA_StanceBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// A host: it plays its phases itself, and a cut phase does not end it by itself (the stance decides: Exit When Hit)
	bPlayTimelineOnActivation = false;
	bEndWhenTimelineInterrupted = false;
}

void UGSTN_GA_StanceBase::GetStanceCommands(TArray<int32, TInlineAllocator<8>>& Out) const
{
	Out.Reset();
	const UGSTN_MoveDefinition* Move = GetMoveDefinition();
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	if (!Move || !Combat)
	{
		return;
	}
	for (const FGSTN_AbilityBinding& Row : Move->StanceMoves)
	{
		Out.Add(Combat->FindCommandIndex(Row.Command));
	}
	if (Move->StanceExitCommand.IsValid())
	{
		Out.Add(Combat->FindCommandIndex(Move->StanceExitCommand));
	}
}

bool UGSTN_GA_StanceBase::ClaimsCommand(int32 InCommandIndex) const
{
	if (!IsActive() || !bInStance.Value)
	{
		return false;
	}
	TArray<int32, TInlineAllocator<8>> Commands;
	GetStanceCommands(Commands);
	return FGSTN_StanceRules::ClaimsCommand(bInStance.Value, Commands, InCommandIndex);
}

int32 UGSTN_GA_StanceBase::GetStanceFrame() const
{
	return bInStance.Value ? GetCombatClock() - StanceStartClock.Value : INDEX_NONE;
}

void UGSTN_GA_StanceBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	bInStance.Value = false;
	StanceStartClock.Value = INDEX_NONE;
	bPhaseCutThisStep = false;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (IsActive() && bEnterOnActivation && !bInStance.Value)
	{
		EnterStance();
	}
}

bool UGSTN_GA_StanceBase::EnterStance()
{
	const UGSTN_MoveDefinition* Move = GetMoveDefinition();
	if (!IsActive() || bInStance.Value || !Move)
	{
		UE_LOG(LogGSTNStance, Warning, TEXT("%s: Enter Stance refused: %s"), *GetName(), !Move ? TEXT("no move asset started this ability (bind it through a Move Definition of Kind Stance)")
			: TEXT("not active, or in the stance already"));
		return false;
	}
	bInStance.Value = true;
	StanceStartClock.Value = GetCombatClock();
	// The entry phase; a move without one goes straight to the loop (the next step plays it)
	if (!Move->StanceEnterPhase.IsNone())
	{
		PlayPhase(Move->StanceEnterPhase);
	}
	return true;
}

void UGSTN_GA_StanceBase::ExitStance()
{
	if (!IsActive())
	{
		return;
	}
	bInStance.Value = false;
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UGSTN_GA_StanceBase::OnMoveEnded(EGSTN_MoveEndReason Reason)
{
	Super::OnMoveEnded(Reason);
	bPhaseCutThisStep |= Reason == EGSTN_MoveEndReason::Interrupted;
}

void UGSTN_GA_StanceBase::OnSimulationTick(const FAbilitySystemTimeStep& TimeStep)
{
	bPhaseCutThisStep = false;
	Super::OnSimulationTick(TimeStep);
	const UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	if (!IsActive() || !bInStance.Value || !AbilitySystem || AbilitySystem->GetIsRestoringFrame())
	{
		return;
	}
	if (StepStance())
	{
		return;
	}
	K2_OnStanceFrame(GetStanceFrame());
}

bool UGSTN_GA_StanceBase::StepStance()
{
	UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	const UGSTN_MoveDefinition* Move = GetMoveDefinition();
	const UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	if (!Combat || !Move || !AbilitySystem)
	{
		ExitStance();
		return true;
	}
	const FGSTN_CombatSyncState* Sync = Combat->GetSyncState();
	const bool bInReaction = Sync && FGSTN_CombatVictim::IsInReaction(Sync->Core);

	// A phase cut in this frame (by OnMoveEnded): a hit ends the stance unless it says otherwise; anything else took over
	if (bPhaseCutThisStep && FGSTN_StanceRules::ShouldEndAfterCut(Move->bStanceExitWhenHit, bInReaction))
	{
		ExitStance();
		return true;
	}
	if (FGSTN_StanceRules::IsTimeOver(StanceStartClock.Value, GetCombatClock(), Move->StanceMaxFrames))
	{
		ExitStance();
		return true;
	}
	const int32 Button = GetActivationContext().Button;
	if (Move->bStanceExitOnRelease && Button != INDEX_NONE && !Combat->IsCommandButtonHeld(Button))
	{
		ExitStance();
		return true;
	}

	// The commands of the stance, with the rules of Wait Command (never in hitstop or a reaction, never a locked command, the buffer of the row)
	if (Move->StanceExitCommand.IsValid())
	{
		const int32 Exit = Combat->FindCommandIndex(Move->StanceExitCommand);
		if (Exit != INDEX_NONE && Combat->CanTakeCommandForWait(Exit, EGSTN_CancelCondition::Always) && Combat->IsCommandEnteredForWait(Exit, -1)
			&& Combat->ConsumeCommandForWait(Exit, -1))
		{
			ExitStance();
			return true;
		}
	}
	FGameplayTagContainer Owned;
	AbilitySystem->GetOwnedGameplayTags(Owned);
	TArray<FGSTN_StanceRules::FCandidate, TInlineAllocator<8>> Candidates;
	TArray<int32, TInlineAllocator<8>> Commands;
	for (const FGSTN_AbilityBinding& Row : Move->StanceMoves)
	{
		const int32 Command = Combat->FindCommandIndex(Row.Command);
		FGSTN_StanceRules::FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.bRequirementsMet = FGSTN_StanceRules::AreRequirementsMet(Row.Requirements, Owned);
		Candidate.bEntered = Command != INDEX_NONE && Combat->CanTakeCommandForWait(Command, EGSTN_CancelCondition::Always)
			&& Combat->IsCommandEnteredForWait(Command, Row.BufferFramesOverride);
		Commands.Add(Command);
	}
	const int32 Picked = FGSTN_StanceRules::PickStanceMove(Candidates);
	if (Picked != INDEX_NONE && Combat->ConsumeCommandForWait(Commands[Picked], Move->StanceMoves[Picked].BufferFramesOverride))
	{
		const FGSTN_AbilityBinding& Row = Move->StanceMoves[Picked];
		// The move replaces the stance's phase in this frame (Forced, as Start Combat Move): the stance is over
		bInStance.Value = false;
		const bool bMoveStarted = !Row.Move.IsNull() ? StartCombatMoveAsset(Row.Move.Get())
			: StartCombatMove(TSubclassOf<UGSTN_GA_BaseCombat>(Row.Ability.Get()));
		UE_LOG(LogGSTNStance, Verbose, TEXT("%s: stance move %d (%s) %s"), *GetName(), Picked, *Row.Command.ToString(), bMoveStarted ? TEXT("started") : TEXT("refused"));
		if (IsActive())
		{
			ExitStance();
		}
		return true;
	}

	// Between phases (the entry phase completed, a loop ended): the loop again, once no reaction holds the character
	if (!HasTimelineStarted() && !bInReaction && !Move->StanceLoopPhase.IsNone())
	{
		PlayPhase(Move->StanceLoopPhase);
	}
	return false;
}

void UGSTN_GA_StanceBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	bInStance.Value = false;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
