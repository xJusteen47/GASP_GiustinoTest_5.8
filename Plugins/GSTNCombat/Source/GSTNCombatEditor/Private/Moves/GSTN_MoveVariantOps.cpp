// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Moves/GSTN_MoveVariantOps.h"

#include "Abilities/GameplayAbility.h"
#include "Animation/AnimMontage.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Bake/GSTN_SocketBaker.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "IAssetTools.h"
#include "Misc/Crc.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"
#include "SourceCodeNavigation.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "Timeline/GSTN_PhaseBarData.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "GSTNMoveVariantOps"

namespace GSTNMoveVariantOpsPrivate
{
	/** The main timeline then the phases in name order, each with its role ("main", "phase:<name>") */
	TArray<TPair<FString, TSoftObjectPtr<UGSTN_CombatTimeline>>> TimelinesOf(const FGSTN_MoveVariant& Variant)
	{
		TArray<TPair<FString, TSoftObjectPtr<UGSTN_CombatTimeline>>> Out;
		Out.Emplace(TEXT("main"), Variant.Timeline);
		TArray<FName> Names;
		Variant.Phases.GetKeys(Names);
		Names.Sort(FNameLexicalLess());
		for (const FName Name : Names)
		{
			Out.Emplace(TEXT("phase:") + Name.ToString(), Variant.Phases.FindChecked(Name));
		}
		return Out;
	}

	FGSTN_MoveVariant* FindMutable(UGSTN_MoveDefinition& Move, FName Label)
	{
		return Move.Variants.FindByPredicate([Label](const FGSTN_MoveVariant& Variant) { return Variant.Label == Label; });
	}
}

FString FGSTN_MoveVariantOps::DescribeTimeline(const FGSTN_CombatTimelineData& Data)
{
	// The bake's inputs first, so an approval also breaks when the animation under the timeline changes (a reimport, a new segment), not only the data
	FGSTN_BakeInputs Inputs;
	Inputs.Montage = Data.Montage.IsNull() ? nullptr : Data.Montage.LoadSynchronous();
	Inputs.Mesh = nullptr;
	// The tick rate is the project's, not the timeline's: an approval is about the data
	Inputs.TickRateHz = 0.f;
	FString Out = GSTNBake::DescribeInputs(Data, Inputs);
	FString DataText;
	FGSTN_CombatTimelineData::StaticStruct()->ExportText(DataText, &Data, nullptr, nullptr, PPF_None, nullptr);
	Out += TEXT("data=") + DataText + TEXT("\n");
	return Out;
}

FString FGSTN_MoveVariantOps::HashTimeline(const FGSTN_CombatTimelineData& Data)
{
	return FString::Printf(TEXT("%08x"), FCrc::StrCrc32(*DescribeTimeline(Data)));
}

bool FGSTN_MoveVariantOps::ComputeVariantHash(const FGSTN_MoveVariant& Variant, FString& OutHash, FText* OutError)
{
	OutHash.Reset();
	if (Variant.Timeline.IsNull())
	{
		if (OutError)
		{
			*OutError = FText::Format(LOCTEXT("HashNoTimeline", "The variant {0} has no timeline."), FText::FromName(Variant.Label));
		}
		return false;
	}
	FString Text;
	for (const TPair<FString, TSoftObjectPtr<UGSTN_CombatTimeline>>& Entry : GSTNMoveVariantOpsPrivate::TimelinesOf(Variant))
	{
		const UGSTN_CombatTimeline* Timeline = Entry.Value.IsNull() ? nullptr : Entry.Value.LoadSynchronous();
		if (!Timeline)
		{
			if (OutError)
			{
				*OutError = FText::Format(LOCTEXT("HashMissing", "The variant {0}: the timeline of {1} ({2}) does not load."), FText::FromName(Variant.Label),
					FText::FromString(Entry.Key), FText::FromString(Entry.Value.ToString()));
			}
			return false;
		}
		Text += Entry.Key + TEXT("=") + HashTimeline(Timeline->Data) + TEXT("\n");
	}
	OutHash = FString::Printf(TEXT("%08x"), FCrc::StrCrc32(*Text));
	return true;
}

EGSTN_ApprovalCheck FGSTN_MoveVariantOps::CheckApproval(const FGSTN_MoveVariant& Variant, FString* OutCurrentHash)
{
	if (Variant.State != EGSTN_MoveVariantState::Approved)
	{
		return EGSTN_ApprovalCheck::NotApproved;
	}
	FString Hash;
	const bool bHashed = ComputeVariantHash(Variant, Hash);
	if (OutCurrentHash)
	{
		*OutCurrentHash = Hash;
	}
	if (!bHashed)
	{
		return EGSTN_ApprovalCheck::MissingTimeline;
	}
	if (Variant.ApprovalHash.IsEmpty())
	{
		return EGSTN_ApprovalCheck::NoHash;
	}
	return Variant.ApprovalHash == Hash ? EGSTN_ApprovalCheck::Valid : EGSTN_ApprovalCheck::Mismatch;
}

int32 FGSTN_MoveVariantOps::FindVariantIndex(const UGSTN_MoveDefinition& Move, FName Label)
{
	return Move.Variants.IndexOfByPredicate([Label](const FGSTN_MoveVariant& Variant) { return Variant.Label == Label; });
}

FName FGSTN_MoveVariantOps::MakeNewLabel(const UGSTN_MoveDefinition& Move)
{
	int32 Highest = 0;
	for (const FGSTN_MoveVariant& Variant : Move.Variants)
	{
		const FString Label = Variant.Label.ToString();
		if (Label.Len() > 1 && (Label[0] == TCHAR('v') || Label[0] == TCHAR('V')) && Label.Mid(1).IsNumeric())
		{
			Highest = FMath::Max(Highest, FCString::Atoi(*Label.Mid(1)));
		}
	}
	for (int32 Number = Highest + 1;; ++Number)
	{
		const FName Candidate(*FString::Printf(TEXT("v%d"), Number));
		if (FindVariantIndex(Move, Candidate) == INDEX_NONE)
		{
			return Candidate;
		}
	}
}

FString FGSTN_MoveVariantOps::MakeTimelineCopyName(const FString& SourceName, FName SourceLabel, FName NewLabel)
{
	FString Base = SourceName;
	if (!SourceLabel.IsNone())
	{
		Base.RemoveFromEnd(TEXT("_") + SourceLabel.ToString(), ESearchCase::IgnoreCase);
	}
	return Base + TEXT("_") + NewLabel.ToString();
}

FName FGSTN_MoveVariantOps::DuplicateVariant(UGSTN_MoveDefinition& Move, FName SourceLabel, FText& OutError, TArray<UGSTN_CombatTimeline*>* OutCreated)
{
	const FGSTN_MoveVariant* Source = Move.ResolveVariant(SourceLabel);
	if (!Source || (!SourceLabel.IsNone() && Source->Label != SourceLabel))
	{
		OutError = FText::Format(LOCTEXT("DuplicateNoSource", "{0} has no variant {1} to duplicate."), FText::FromString(Move.GetName()), FText::FromName(SourceLabel));
		return NAME_None;
	}
	// Every timeline first, so a source that does not load changes nothing
	TMap<FSoftObjectPath, UGSTN_CombatTimeline*> Sources;
	for (const TPair<FString, TSoftObjectPtr<UGSTN_CombatTimeline>>& Entry : GSTNMoveVariantOpsPrivate::TimelinesOf(*Source))
	{
		if (Entry.Value.IsNull())
		{
			if (Entry.Key == TEXT("main"))
			{
				OutError = FText::Format(LOCTEXT("DuplicateNoTimeline", "The variant {0} has no timeline to copy."), FText::FromName(Source->Label));
				return NAME_None;
			}
			continue;
		}
		UGSTN_CombatTimeline* Timeline = Entry.Value.LoadSynchronous();
		if (!Timeline)
		{
			OutError = FText::Format(LOCTEXT("DuplicateMissing", "The timeline {0} of the variant {1} does not load."), FText::FromString(Entry.Value.ToString()), FText::FromName(Source->Label));
			return NAME_None;
		}
		Sources.Add(Entry.Value.ToSoftObjectPath(), Timeline);
	}

	const FName NewLabel = MakeNewLabel(Move);
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
	TMap<FSoftObjectPath, UGSTN_CombatTimeline*> Copies;
	for (const TPair<FSoftObjectPath, UGSTN_CombatTimeline*>& Pair : Sources)
	{
		UGSTN_CombatTimeline* Original = Pair.Value;
		const FString Folder = FPackageName::GetLongPackagePath(Original->GetOutermost()->GetName());
		FString PackageName;
		FString AssetName;
		AssetTools.CreateUniqueAssetName(Folder / MakeTimelineCopyName(Original->GetName(), Source->Label, NewLabel), FString(), PackageName, AssetName);
		UPackage* Package = CreatePackage(*PackageName);
		UGSTN_CombatTimeline* Copy = DuplicateObject<UGSTN_CombatTimeline>(Original, Package, FName(*AssetName));
		if (!Copy)
		{
			OutError = FText::Format(LOCTEXT("DuplicateFailed", "Could not copy {0}."), FText::FromString(Original->GetName()));
			return NAME_None;
		}
		Copy->SetFlags(RF_Public | RF_Standalone | RF_Transactional);
		FAssetRegistryModule::AssetCreated(Copy);
		Copy->MarkPackageDirty();
		Copies.Add(Pair.Key, Copy);
		if (OutCreated)
		{
			OutCreated->Add(Copy);
		}
	}

	FGSTN_MoveVariant NewVariant = *Source;
	NewVariant.Label = NewLabel;
	NewVariant.State = EGSTN_MoveVariantState::Draft;
	NewVariant.ApprovalHash.Reset();
	NewVariant.Note = FString::Printf(TEXT("Copia di %s"), *Source->Label.ToString()) + (Source->Note.IsEmpty() ? FString() : TEXT("\n") + Source->Note);
	NewVariant.Timeline = Copies.FindRef(Source->Timeline.ToSoftObjectPath());
	for (TPair<FName, TSoftObjectPtr<UGSTN_CombatTimeline>>& Phase : NewVariant.Phases)
	{
		if (UGSTN_CombatTimeline* const* Copy = Copies.Find(Phase.Value.ToSoftObjectPath()))
		{
			Phase.Value = *Copy;
		}
	}

	const FScopedTransaction Transaction(LOCTEXT("DuplicateVariantTransaction", "Duplica variante"));
	Move.Modify();
	Move.Variants.Add(MoveTemp(NewVariant));
	Move.MarkPackageDirty();
	return NewLabel;
}

bool FGSTN_MoveVariantOps::MakeActive(UGSTN_MoveDefinition& Move, FName Label)
{
	const FGSTN_MoveVariant* Active = Move.ResolveVariant();
	if (FindVariantIndex(Move, Label) == INDEX_NONE || (Active && Active->Label == Label && Move.ActiveVariant == Label))
	{
		return false;
	}
	const FScopedTransaction Transaction(LOCTEXT("MakeActiveTransaction", "Rendi attiva variante"));
	Move.Modify();
	Move.ActiveVariant = Label;
	Move.MarkPackageDirty();
	return true;
}

bool FGSTN_MoveVariantOps::SetState(UGSTN_MoveDefinition& Move, FName Label, EGSTN_MoveVariantState State, FText& OutError)
{
	FGSTN_MoveVariant* Variant = GSTNMoveVariantOpsPrivate::FindMutable(Move, Label);
	if (!Variant)
	{
		OutError = FText::Format(LOCTEXT("StateNoVariant", "{0} has no variant {1}."), FText::FromString(Move.GetName()), FText::FromName(Label));
		return false;
	}
	if (IsReadOnly(*Variant))
	{
		OutError = FText::Format(LOCTEXT("StateApproved", "The variant {0} is approved and stays as it is: duplicate it to keep working."), FText::FromName(Label));
		return false;
	}
	if (State == EGSTN_MoveVariantState::Approved)
	{
		return Approve(Move, Label, OutError);
	}
	if (Variant->State == State)
	{
		return false;
	}
	const FScopedTransaction Transaction(LOCTEXT("SetStateTransaction", "Stato variante"));
	Move.Modify();
	Variant->State = State;
	Move.MarkPackageDirty();
	return true;
}

bool FGSTN_MoveVariantOps::Approve(UGSTN_MoveDefinition& Move, FName Label, FText& OutError)
{
	FGSTN_MoveVariant* Variant = GSTNMoveVariantOpsPrivate::FindMutable(Move, Label);
	if (!Variant)
	{
		OutError = FText::Format(LOCTEXT("ApproveNoVariant", "{0} has no variant {1}."), FText::FromString(Move.GetName()), FText::FromName(Label));
		return false;
	}
	if (IsReadOnly(*Variant))
	{
		OutError = FText::Format(LOCTEXT("ApproveAgain", "The variant {0} is already approved."), FText::FromName(Label));
		return false;
	}
	FString Hash;
	if (!ComputeVariantHash(*Variant, Hash, &OutError))
	{
		return false;
	}
	const FScopedTransaction Transaction(LOCTEXT("ApproveTransaction", "Approva variante"));
	Move.Modify();
	Variant->State = EGSTN_MoveVariantState::Approved;
	Variant->ApprovalHash = Hash;
	Move.MarkPackageDirty();
	return true;
}

FGSTN_VariantFrameData FGSTN_MoveVariantOps::GetFrameData(const FGSTN_MoveVariant& Variant, FName Phase)
{
	FGSTN_VariantFrameData Out;
	Out.Label = Variant.Label;
	Out.State = Variant.State;
	const TSoftObjectPtr<UGSTN_CombatTimeline>* Path = Phase.IsNone() ? &Variant.Timeline : Variant.Phases.Find(Phase);
	const UGSTN_CombatTimeline* Timeline = (Path && !Path->IsNull()) ? Path->LoadSynchronous() : nullptr;
	if (!Timeline)
	{
		return Out;
	}
	const FGSTN_PhaseBarData Bar = FGSTN_PhaseBarData::Compute(Timeline->Data);
	Out.bHasTimeline = true;
	Out.bHasActive = Bar.bHasActive;
	Out.Startup = Bar.StartupFrames;
	Out.Active = Bar.ActiveFrames;
	Out.Recovery = Bar.RecoveryFrames;
	Out.FirstActionable = Bar.FirstActionableFrame;
	Out.Total = Bar.TotalFrames;
	Out.ActiveRanges = Bar.ActiveRanges;
	return Out;
}

FLinearColor FGSTN_MoveVariantOps::StateColor(EGSTN_MoveVariantState State)
{
	switch (State)
	{
	case EGSTN_MoveVariantState::InReview:
		return FLinearColor(0.95f, 0.65f, 0.1f);
	case EGSTN_MoveVariantState::Approved:
		return FLinearColor(0.2f, 0.75f, 0.3f);
	case EGSTN_MoveVariantState::Draft:
	default:
		return FLinearColor(0.55f, 0.55f, 0.55f);
	}
}

TArray<const FGSTN_MoveVariant*> FGSTN_MoveVariantOps::FindVariantsUsingTimeline(const UGSTN_MoveDefinition& Move, const UGSTN_CombatTimeline* Timeline)
{
	TArray<const FGSTN_MoveVariant*> Out;
	if (!Timeline)
	{
		return Out;
	}
	const FSoftObjectPath Path(Timeline);
	for (const FGSTN_MoveVariant& Variant : Move.Variants)
	{
		bool bUses = Variant.Timeline.ToSoftObjectPath() == Path;
		for (const TPair<FName, TSoftObjectPtr<UGSTN_CombatTimeline>>& Phase : Variant.Phases)
		{
			bUses |= Phase.Value.ToSoftObjectPath() == Path;
		}
		if (bUses)
		{
			Out.Add(&Variant);
		}
	}
	Out.StableSort([](const FGSTN_MoveVariant& A, const FGSTN_MoveVariant& B) { return IsReadOnly(A) && !IsReadOnly(B); });
	return Out;
}

TArray<UGSTN_MoveDefinition*> FGSTN_MoveVariantOps::FindMovesUsingTimeline(const UGSTN_CombatTimeline* Timeline)
{
	TArray<UGSTN_MoveDefinition*> Out;
	if (!Timeline)
	{
		return Out;
	}
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	TArray<FName> Referencers;
	Registry.GetReferencers(Timeline->GetOutermost()->GetFName(), Referencers);
	for (const FName Package : Referencers)
	{
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPackageName(Package, Assets);
		for (const FAssetData& Asset : Assets)
		{
			if (Asset.IsInstanceOf(UGSTN_MoveDefinition::StaticClass()))
			{
				if (UGSTN_MoveDefinition* Move = Cast<UGSTN_MoveDefinition>(Asset.GetAsset()))
				{
					Out.AddUnique(Move);
				}
			}
		}
	}
	// A move made in this session and not saved yet has no referencer record: the ones in memory are asked too
	for (TObjectIterator<UGSTN_MoveDefinition> It; It; ++It)
	{
		if (!It->HasAnyFlags(RF_ClassDefaultObject) && !FindVariantsUsingTimeline(**It, Timeline).IsEmpty())
		{
			Out.AddUnique(*It);
		}
	}
	return Out;
}

bool FGSTN_MoveVariantOps::IsTimelineApproved(const UGSTN_CombatTimeline* Timeline, UGSTN_MoveDefinition** OutMove, FName* OutLabel)
{
	for (UGSTN_MoveDefinition* Move : FindMovesUsingTimeline(Timeline))
	{
		const TArray<const FGSTN_MoveVariant*> Variants = FindVariantsUsingTimeline(*Move, Timeline);
		if (!Variants.IsEmpty() && IsReadOnly(*Variants[0]))
		{
			if (OutMove)
			{
				*OutMove = Move;
			}
			if (OutLabel)
			{
				*OutLabel = Variants[0]->Label;
			}
			return true;
		}
	}
	return false;
}

TArray<UGSTN_MoveDefinition*> FGSTN_MoveVariantOps::FindMovesUsingBehaviour(const UClass* Class)
{
	TArray<UGSTN_MoveDefinition*> Out;
	if (!Class)
	{
		return Out;
	}
	const FSoftObjectPath Path(Class);
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	TArray<FAssetData> Assets;
	Registry.GetAssetsByClass(UGSTN_MoveDefinition::StaticClass()->GetClassPathName(), Assets, true);
	for (const FAssetData& Asset : Assets)
	{
		if (UGSTN_MoveDefinition* Move = Cast<UGSTN_MoveDefinition>(Asset.GetAsset()); Move && Move->Behaviour.ToSoftObjectPath() == Path)
		{
			Out.AddUnique(Move);
		}
	}
	for (TObjectIterator<UGSTN_MoveDefinition> It; It; ++It)
	{
		if (!It->HasAnyFlags(RF_ClassDefaultObject) && It->Behaviour.ToSoftObjectPath() == Path)
		{
			Out.AddUnique(*It);
		}
	}
	return Out;
}

bool FGSTN_MoveVariantOps::OpenLogic(const UGSTN_MoveDefinition& Move, FText& OutMessage)
{
	if (Move.Behaviour.IsNull())
	{
		OutMessage = LOCTEXT("LogicNone", "This move has no logic of its own: it runs on GSTN_GA_TimelineMove (data only). Set a Behaviour, or make the move a graph move.");
		return false;
	}
	UClass* Class = Move.Behaviour.LoadSynchronous();
	if (!Class)
	{
		OutMessage = FText::Format(LOCTEXT("LogicMissing", "The Behaviour {0} does not load."), FText::FromString(Move.Behaviour.ToString()));
		return false;
	}
	if (UBlueprint* Blueprint = Cast<UBlueprint>(Class->ClassGeneratedBy))
	{
		const bool bOpened = GEditor && GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Blueprint);
		OutMessage = FText::Format(LOCTEXT("LogicBlueprint", "{0} opened."), FText::FromString(Blueprint->GetName()));
		return bOpened;
	}
	if (FSourceCodeNavigation::CanNavigateToClass(Class) && FSourceCodeNavigation::NavigateToClass(Class))
	{
		OutMessage = FText::Format(LOCTEXT("LogicCpp", "{0} is a C++ class: opened in the IDE."), FText::FromString(Class->GetName()));
		return true;
	}
	OutMessage = FText::Format(LOCTEXT("LogicCppNoIde", "{0} is a C++ class and no IDE could open it."), FText::FromString(Class->GetName()));
	return false;
}

#undef LOCTEXT_NAMESPACE
