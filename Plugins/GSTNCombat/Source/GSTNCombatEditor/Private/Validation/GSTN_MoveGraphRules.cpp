// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Validation/GSTN_MoveGraphRules.h"

#include "Abilities/GameplayAbility.h"
#include "Abilities/GSTN_GA_StanceBase.h"
#include "Misc/PackageName.h"
#include "Moves/GSTN_MoveVariantOps.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "K2Node_CallFunction.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Validation/GSTN_ValidationReport.h"

#define LOCTEXT_NAMESPACE "GSTNMoveGraphRules"

namespace GSTNMoveGraphRulesPrivate
{
	/** A literal pin (no wire): its default value, its object */
	const UEdGraphPin* FindLiteralPin(const UEdGraphNode& Node, FName PinName)
	{
		const UEdGraphPin* Pin = Node.FindPin(PinName, EGPD_Input);
		return Pin && Pin->LinkedTo.IsEmpty() ? Pin : nullptr;
	}

	void CollectGraph(const UEdGraph* Graph, FGSTN_MoveGraphRefs& Out)
	{
		if (!Graph)
		{
			return;
		}
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node)
			{
				continue;
			}
			if (const UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(Node))
			{
				const UFunction* Function = Call->GetTargetFunction();
				const FName Name = Function ? Function->GetFName() : NAME_None;
				if (Name == TEXT("GetMoveParam"))
				{
					if (const UEdGraphPin* Pin = FindLiteralPin(*Node, TEXT("Param")))
					{
						FGameplayTag Tag;
						Tag.FromExportString(Pin->DefaultValue);
						if (Tag.IsValid())
						{
							Out.Params.AddUnique(Tag);
						}
					}
				}
				else if (Name == TEXT("GetMoveVariable") || Name == TEXT("SetMoveVariable"))
				{
					if (const UEdGraphPin* Pin = FindLiteralPin(*Node, TEXT("Name")); Pin && !Pin->DefaultValue.IsEmpty())
					{
						Out.Variables.AddUnique(FName(*Pin->DefaultValue));
					}
				}
				else if (Name == TEXT("StartCombatMoveAsset"))
				{
					if (const UEdGraphPin* Pin = FindLiteralPin(*Node, TEXT("Move")); Pin && Pin->DefaultObject)
					{
						Out.StartedMoves.AddUnique(FSoftObjectPath(Pin->DefaultObject));
					}
				}
				continue;
			}
			// Play Phase And Wait is a node of the fork's prediction tasks: found by its title and its PhaseName pin
			const UEdGraphPin* Phase = FindLiteralPin(*Node, TEXT("PhaseName"));
			if (Phase && !Phase->DefaultValue.IsEmpty() && Node->GetNodeTitle(ENodeTitleType::ListView).ToString().Contains(TEXT("Play Phase")))
			{
				Out.Phases.AddUnique(FName(*Phase->DefaultValue));
			}
		}
	}
}

void FGSTN_MoveGraphRules::Collect(const UBlueprint& Blueprint, FGSTN_MoveGraphRefs& Out)
{
	using namespace GSTNMoveGraphRulesPrivate;
	for (const UEdGraph* Graph : Blueprint.UbergraphPages)
	{
		CollectGraph(Graph, Out);
	}
	for (const UEdGraph* Graph : Blueprint.FunctionGraphs)
	{
		CollectGraph(Graph, Out);
	}
	for (const UEdGraph* Graph : Blueprint.MacroGraphs)
	{
		CollectGraph(Graph, Out);
	}
}

const UBlueprint* FGSTN_MoveGraphRules::FindBehaviourBlueprint(const UClass* Behaviour)
{
	return Behaviour ? Cast<UBlueprint>(Behaviour->ClassGeneratedBy) : nullptr;
}

void FGSTN_MoveGraphRules::CheckMove(const UGSTN_MoveDefinition& Move, const FGSTN_MoveGraphRefs& Refs, FGSTN_ValidationReport& Report, UObject* Asset)
{
	TArray<FText> Errors;
	TArray<FText> Warnings;
	Move.Validate(Errors, Warnings);
	for (const FText& Error : Errors)
	{
		Report.Add(EGSTN_Severity::Error, TEXT("Move.Asset"), Error, Asset);
	}
	for (const FText& Warning : Warnings)
	{
		Report.Add(EGSTN_Severity::Warning, TEXT("Move.Asset"), Warning, Asset);
	}

	const FGSTN_MoveVariant* Active = Move.ResolveVariant();
	for (const FName Phase : Refs.Phases)
	{
		if (!Active || !Active->Phases.Contains(Phase))
		{
			Report.Add(EGSTN_Severity::Error, TEXT("Move.PhaseMissing"), FText::Format(LOCTEXT("PhaseMissing",
				"The graph plays phase {0}, which the active variant {1} does not have: Play Phase And Wait ends on On Cancelled."),
				FText::FromName(Phase), FText::FromName(Active ? Active->Label : NAME_None)), Asset);
		}
	}
	for (const FGameplayTag& Param : Refs.Params)
	{
		const bool bDeclared = Move.Parameters.Contains(Param) || Move.Variants.ContainsByPredicate([&Param](const FGSTN_MoveVariant& Variant) { return Variant.ParameterOverrides.Contains(Param); });
		if (!bDeclared)
		{
			Report.Add(EGSTN_Severity::Warning, TEXT("Move.ParamUndeclared"), FText::Format(LOCTEXT("ParamUndeclared",
				"The graph reads parameter {0}, which the move does not declare: Get Move Param returns its default."), FText::FromString(Param.ToString())), Asset);
		}
	}
	for (const FName Variable : Refs.Variables)
	{
		EGSTN_MoveVariableType Type = EGSTN_MoveVariableType::Int;
		int32 Slot = INDEX_NONE;
		if (!Move.FindVariable(Variable, Type, Slot))
		{
			Report.Add(EGSTN_Severity::Error, TEXT("Move.VariableUndeclared"), FText::Format(LOCTEXT("VariableUndeclared",
				"The graph uses variable {0}, which the move does not declare (Variables): Set Move Variable refuses it and Get reads 0."), FText::FromName(Variable)), Asset);
		}
	}
	for (const FSoftObjectPath& Started : Refs.StartedMoves)
	{
		const bool bReachable = Move.ReachableMoves.ContainsByPredicate([&Started](const TSoftObjectPtr<UGSTN_MoveDefinition>& Reachable) { return Reachable.ToSoftObjectPath() == Started; })
			|| Move.StanceMoves.ContainsByPredicate([&Started](const FGSTN_AbilityBinding& Row) { return Row.Move.ToSoftObjectPath() == Started; });
		if (!bReachable)
		{
			Report.Add(EGSTN_Severity::Error, TEXT("Move.NotReachable"), FText::Format(LOCTEXT("NotReachable",
				"The graph starts {0}, which is not in Reachable Moves: add it there (it then enters the registry with the kit), or Start Combat Move refuses it unless the kit binds it."),
				FText::FromString(Started.GetAssetName())), Asset);
		}
	}
}

void FGSTN_MoveGraphRules::CheckKitStarts(const TArray<FSoftObjectPath>& BoundMoves, const TMap<FSoftObjectPath, TArray<FSoftObjectPath>>& StartedByMove,
	FGSTN_ValidationReport& Report, UObject* Asset)
{
	for (const TPair<FSoftObjectPath, TArray<FSoftObjectPath>>& Pair : StartedByMove)
	{
		for (const FSoftObjectPath& Started : Pair.Value)
		{
			if (BoundMoves.Contains(Started))
			{
				Report.Add(EGSTN_Severity::Warning, TEXT("Move.StartOfBoundMove"), FText::Format(LOCTEXT("StartOfBoundMove",
					"{0} starts {1} with Start Combat Move, and the kit also binds {1} to a command: usually a cancel to write as a cancel window of the timeline (it then goes through the buffer)."),
					FText::FromString(Pair.Key.GetAssetName()), FText::FromString(Started.GetAssetName())), Asset);
			}
		}
	}
}

void FGSTN_MoveGraphRules::CheckKit(const UGSTN_PrimaryKitDefinition& Kit, FGSTN_ValidationReport& Report)
{
	TArray<FGSTN_AbilityBinding> Bindings = Kit.KitBindings;
	if (const UGSTN_WeaponDefinition* Weapon = Kit.PrimaryWeapon.LoadSynchronous())
	{
		TArray<FGSTN_AbilityBinding> WeaponBindings;
		Weapon->GetEffectiveBindings(WeaponBindings);
		Bindings.Append(WeaponBindings);
	}
	TArray<FSoftObjectPath> Bound;
	TMap<FSoftObjectPath, TArray<FSoftObjectPath>> Started;
	TArray<const UGSTN_MoveDefinition*> Moves;
	for (const FGSTN_AbilityBinding& Binding : Bindings)
	{
		const UGSTN_MoveDefinition* Move = Binding.Move.LoadSynchronous();
		if (!Move)
		{
			continue;
		}
		Moves.AddUnique(Move);
		Bound.AddUnique(Binding.Move.ToSoftObjectPath());
		const UClass* Behaviour = TSoftClassPtr<UGameplayAbility>(Move->GetBehaviourPath()).LoadSynchronous();
		if (const UBlueprint* Blueprint = FindBehaviourBlueprint(Behaviour))
		{
			FGSTN_MoveGraphRefs Refs;
			Collect(*Blueprint, Refs);
			Started.Add(Binding.Move.ToSoftObjectPath(), Refs.StartedMoves);
		}
	}
	CheckKitStarts(Bound, Started, Report, const_cast<UGSTN_PrimaryKitDefinition*>(&Kit));
	CheckDraftMoves(Kit.GetOutermost()->GetName(), Moves, Report, const_cast<UGSTN_PrimaryKitDefinition*>(&Kit));
}

bool FGSTN_MoveGraphRules::IsTestPackage(const FString& PackageName)
{
	return PackageName.Contains(TEXT("/_Test/"));
}

void FGSTN_MoveGraphRules::CheckDraftMoves(const FString& KitPackageName, const TArray<const UGSTN_MoveDefinition*>& Moves, FGSTN_ValidationReport& Report, UObject* Asset)
{
	if (IsTestPackage(KitPackageName))
	{
		return;
	}
	for (const UGSTN_MoveDefinition* Move : Moves)
	{
		const FGSTN_MoveVariant* Active = Move ? Move->ResolveVariant() : nullptr;
		if (Active && Active->State == EGSTN_MoveVariantState::Draft)
		{
			Report.Add(EGSTN_Severity::Warning, TEXT("Move.DraftInGameKit"), FText::Format(LOCTEXT("DraftInGameKit",
				"{0} plays the variant {1} of {2}, which is still in Bozza: put it In review or approve it, or make an approved variant active."),
				FText::FromString(FPackageName::GetShortName(KitPackageName)), FText::FromName(Active->Label), FText::FromString(Move->GetName())), Asset);
		}
	}
}

void FGSTN_MoveGraphRules::CheckKindAndApprovals(const UGSTN_MoveDefinition& Move, const UClass* Behaviour, FGSTN_ValidationReport& Report, UObject* Asset)
{
	const bool bOwnBehaviour = !Move.Behaviour.IsNull() && Move.Behaviour.ToSoftObjectPath() != UGSTN_MoveDefinition::GetDefaultBehaviourPath();
	if (Move.Kind == EGSTN_MoveKind::Data && bOwnBehaviour)
	{
		Report.Add(EGSTN_Severity::Warning, TEXT("Move.KindDataWithBehaviour"), FText::Format(LOCTEXT("KindDataWithBehaviour",
			"Kind is Data (solo dati) but the move names the Behaviour {0}, which runs it: set Kind to Con grafo (or A fasi, Stance), or clear the Behaviour."),
			FText::FromString(Move.Behaviour.GetAssetName())), Asset);
	}
	if (Move.Kind == EGSTN_MoveKind::Stance && !(Behaviour && Behaviour->IsChildOf(UGSTN_GA_StanceBase::StaticClass())))
	{
		Report.Add(EGSTN_Severity::Error, TEXT("Move.StanceWithoutStanceBase"), FText::Format(LOCTEXT("StanceWithoutStanceBase",
			"Kind is Stance but the Behaviour ({0}) is not a child of GSTN_GA_StanceBase: nothing enters the stance, loops it or answers its stance moves."),
			Move.Behaviour.IsNull() ? LOCTEXT("NoBehaviour", "none") : FText::FromString(Move.Behaviour.GetAssetName())), Asset);
	}
	for (const FGSTN_MoveVariant& Variant : Move.Variants)
	{
		FString Hash;
		switch (FGSTN_MoveVariantOps::CheckApproval(Variant, &Hash))
		{
		case EGSTN_ApprovalCheck::Mismatch:
			Report.Add(EGSTN_Severity::Error, TEXT("Move.ApprovalHash"), FText::Format(LOCTEXT("ApprovalMismatch",
				"The approved variant {0} changed after it was approved (hash {1}, now {2}): an approved variant is never edited. Undo the change, or duplicate the variant and work on the copy."),
				FText::FromName(Variant.Label), FText::FromString(Variant.ApprovalHash), FText::FromString(Hash)), Asset);
			break;
		case EGSTN_ApprovalCheck::NoHash:
			Report.Add(EGSTN_Severity::Error, TEXT("Move.ApprovalHash"), FText::Format(LOCTEXT("ApprovalNoHash",
				"The variant {0} is marked Approvata with no approval hash (set by hand): approve it from the move editor (Stato > Approva), which stores the hash."),
				FText::FromName(Variant.Label)), Asset);
			break;
		case EGSTN_ApprovalCheck::MissingTimeline:
			Report.Add(EGSTN_Severity::Error, TEXT("Move.ApprovalHash"), FText::Format(LOCTEXT("ApprovalMissing",
				"The approved variant {0} names a timeline that does not load: its approval cannot be checked."), FText::FromName(Variant.Label)), Asset);
			break;
		default:
			break;
		}
	}
}

#undef LOCTEXT_NAMESPACE
