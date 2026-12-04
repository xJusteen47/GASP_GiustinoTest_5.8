// Combat vocabulary that needs the ability system (no Network Prediction, no Mover).

#include "Kits/GSTN_MoveDefinition.h"

#include "Abilities/GameplayAbility.h"
#include "Kits/GSTN_CombatAssetTypes.h"
#include "Misc/DataValidation.h"
#include "Timeline/GSTN_CombatTimeline.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_MoveDefinition)

#define LOCTEXT_NAMESPACE "GSTNMoveDefinition"

FSoftObjectPath UGSTN_MoveDefinition::GetDefaultBehaviourPath()
{
	return FSoftObjectPath(TEXT("/Script/GSTNCombatNP.GSTN_GA_TimelineMove"));
}

FSoftObjectPath UGSTN_MoveDefinition::GetBehaviourPath() const
{
	return Behaviour.IsNull() ? GetDefaultBehaviourPath() : Behaviour.ToSoftObjectPath();
}

const FGSTN_MoveVariant* UGSTN_MoveDefinition::ResolveVariant(FName Label) const
{
	const FName Wanted = Label.IsNone() ? ActiveVariant : Label;
	if (!Wanted.IsNone())
	{
		if (const FGSTN_MoveVariant* Found = Variants.FindByPredicate([Wanted](const FGSTN_MoveVariant& Variant) { return Variant.Label == Wanted; }))
		{
			return Found;
		}
	}
	return Variants.IsEmpty() ? nullptr : &Variants[0];
}

bool UGSTN_MoveDefinition::AreActivationTagsMet(const FGameplayTagContainer& OwnedTags, FGameplayTagContainer* OutRelevantTags) const
{
	if (!ActivationRequiredTags.IsEmpty() && !OwnedTags.HasAll(ActivationRequiredTags))
	{
		if (OutRelevantTags)
		{
			OutRelevantTags->AppendTags(ActivationRequiredTags);
		}
		return false;
	}
	if (OwnedTags.HasAny(ActivationBlockedTags))
	{
		if (OutRelevantTags)
		{
			OutRelevantTags->AppendTags(ActivationBlockedTags);
		}
		return false;
	}
	return true;
}

bool UGSTN_MoveDefinition::FindVariable(FName Name, EGSTN_MoveVariableType& OutType, int32& OutSlot) const
{
	int32 Ints = 0;
	int32 Bools = 0;
	for (const FGSTN_MoveVariableDecl& Variable : Variables)
	{
		int32& Count = Variable.Type == EGSTN_MoveVariableType::Bool ? Bools : Ints;
		if (Variable.Name == Name && !Name.IsNone())
		{
			OutType = Variable.Type;
			OutSlot = Count;
			return Count < (Variable.Type == EGSTN_MoveVariableType::Bool ? MaxBoolVariables : MaxIntVariables);
		}
		++Count;
	}
	return false;
}

bool UGSTN_MoveDefinition::HasStanceExit() const
{
	return StanceMaxFrames > 0 || StanceExitCommand.IsValid() || bStanceExitOnRelease || !StanceMoves.IsEmpty();
}

float UGSTN_MoveDefinition::GetParameter(const FGameplayTag& Parameter, FName VariantLabel, float Fallback) const
{
	if (const FGSTN_MoveVariant* Variant = ResolveVariant(VariantLabel))
	{
		if (const float* Override = Variant->ParameterOverrides.Find(Parameter))
		{
			return *Override;
		}
	}
	const float* Value = Parameters.Find(Parameter);
	return Value ? *Value : Fallback;
}

void UGSTN_MoveDefinition::Validate(TArray<FText>& OutErrors, TArray<FText>& OutWarnings) const
{
	if (Variants.IsEmpty())
	{
		OutErrors.Add(LOCTEXT("NoVariant", "The move has no variant: a kit that binds it gets no timeline."));
	}
	TSet<FName> Labels;
	for (int32 Index = 0; Index < Variants.Num(); ++Index)
	{
		const FGSTN_MoveVariant& Variant = Variants[Index];
		if (Variant.Timeline.IsNull())
		{
			OutErrors.Add(FText::Format(LOCTEXT("NoTimeline", "Variant {0} ({1}) has no timeline."), FText::AsNumber(Index), FText::FromName(Variant.Label)));
		}
		bool bAlready = false;
		Labels.Add(Variant.Label, &bAlready);
		if (bAlready)
		{
			OutErrors.Add(FText::Format(LOCTEXT("SameLabel", "Two variants are labelled {0}."), FText::FromName(Variant.Label)));
		}
		for (const TPair<FName, TSoftObjectPtr<UGSTN_CombatTimeline>>& Phase : Variant.Phases)
		{
			if (Phase.Key.IsNone() || Phase.Value.IsNull())
			{
				OutErrors.Add(FText::Format(LOCTEXT("BadPhase", "Variant {0} has a phase without a name or a timeline."), FText::FromName(Variant.Label)));
			}
		}
	}
	if (!ActiveVariant.IsNone() && !Labels.Contains(ActiveVariant))
	{
		OutWarnings.Add(FText::Format(LOCTEXT("NoActive", "Active Variant {0} is not a variant's label: the first variant runs."), FText::FromName(ActiveVariant)));
	}
	for (int32 Index = 0; Index < StanceMoves.Num(); ++Index)
	{
		if (StanceMoves[Index].Move.IsNull() && StanceMoves[Index].Ability.IsNull())
		{
			OutErrors.Add(FText::Format(LOCTEXT("StanceEmpty", "Stance move {0} names neither a move nor an ability."), FText::AsNumber(Index)));
		}
	}
	if (Kind == EGSTN_MoveKind::Stance && StanceMoves.IsEmpty())
	{
		OutWarnings.Add(LOCTEXT("StanceNoMoves", "A stance with no stance move answers no command of its own."));
	}
	if (Kind == EGSTN_MoveKind::Stance && !HasStanceExit())
	{
		OutErrors.Add(LOCTEXT("StanceNoExit", "The stance has no way out: set Stance Max Frames, a Stance Exit Command, Exit On Release, or a stance move."));
	}
	if (Kind == EGSTN_MoveKind::Stance)
	{
		const FGSTN_MoveVariant* Active = ResolveVariant();
		for (const FName Phase : { StanceEnterPhase, StanceLoopPhase })
		{
			if (Active && !Phase.IsNone() && !Active->Phases.Contains(Phase))
			{
				OutErrors.Add(FText::Format(LOCTEXT("StancePhase", "The stance plays phase {0}, which the active variant does not have."), FText::FromName(Phase)));
			}
		}
	}
	// The declared variables live in the ability's rollback slots: a fixed number of each type, every name once
	int32 Ints = 0;
	int32 Bools = 0;
	TSet<FName> Names;
	for (const FGSTN_MoveVariableDecl& Variable : Variables)
	{
		(Variable.Type == EGSTN_MoveVariableType::Bool ? Bools : Ints) += 1;
		bool bAlready = false;
		Names.Add(Variable.Name, &bAlready);
		if (Variable.Name.IsNone() || bAlready)
		{
			OutErrors.Add(FText::Format(LOCTEXT("VarName", "Variable {0}: every variable needs its own name."), FText::FromName(Variable.Name)));
		}
	}
	if (Ints > MaxIntVariables || Bools > MaxBoolVariables)
	{
		OutErrors.Add(FText::Format(LOCTEXT("VarCap", "{0} Int and {1} Bool variables: a move keeps at most {2} Int and {3} Bool (they live in the ability's rollback slots)."),
			FText::AsNumber(Ints), FText::AsNumber(Bools), FText::AsNumber(MaxIntVariables), FText::AsNumber(MaxBoolVariables)));
	}
	if (Kind == EGSTN_MoveKind::Data && !Behaviour.IsNull())
	{
		OutWarnings.Add(LOCTEXT("DataWithGraph", "Kind is Data but Behaviour names a class: set Kind to With Graph (it only guides the editor)."));
	}
	for (const TSoftObjectPtr<UGSTN_MoveDefinition>& Reachable : ReachableMoves)
	{
		if (Reachable.IsNull())
		{
			OutWarnings.Add(LOCTEXT("ReachNull", "Reachable Moves has an empty entry."));
		}
	}
}

FPrimaryAssetId UGSTN_MoveDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(GSTNCombatAssetTypes::Move(), GetFName());
}

#if WITH_EDITOR
EDataValidationResult UGSTN_MoveDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TArray<FText> Errors;
	TArray<FText> Warnings;
	Validate(Errors, Warnings);
	for (const FText& Error : Errors)
	{
		Context.AddError(Error);
		Result = EDataValidationResult::Invalid;
	}
	for (const FText& Warning : Warnings)
	{
		Context.AddWarning(Warning);
	}
	return Result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : Result;
}
#endif

#undef LOCTEXT_NAMESPACE
