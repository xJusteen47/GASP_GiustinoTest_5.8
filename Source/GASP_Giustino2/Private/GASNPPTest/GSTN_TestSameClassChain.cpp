#include "GASNPPTest/GSTN_TestSameClassChain.h"

#include "Abilities/GameplayAbility.h"
#include "Animation/AnimMontage.h"
#include "GameplayEffect.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "StructUtils/InstancedStruct.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "Timeline/GSTN_TimelineTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_TestSameClassChain)

namespace
{
	FGSTN_CombatTimelineData MakeJabData(int32 Variant, UAnimMontage* Montage, const FGameplayTag& CancelInto)
	{
		FGSTN_CombatTimelineData Data;
		Data.TotalFrames = 40;
		Data.FirstActionableFrame = 34;
		Data.OverrideFrames = 4;
		Data.Montage = Montage;
		if (Variant == 1 && CancelInto.IsValid())
		{
			FGSTN_TimelineTrack_CancelWindow Window;
			Window.StartFrame = 8;
			Window.EndFrame = 36;
			Window.IntoCommands = FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(CancelInto));
			Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_CancelWindow>(Window));
		}
		return Data;
	}
}

bool UGSTN_TestSameClassChainLibrary::FillJabTimeline(UGSTN_CombatTimeline* Timeline, int32 Variant, UAnimMontage* Montage, FGameplayTag CancelInto)
{
	if (!Timeline || (Variant != 1 && Variant != 2))
	{
		return false;
	}
	FGSTN_CombatTimelineData Data = MakeJabData(Variant, Montage, CancelInto);
	// Compared as exported text so a rerun on an up-to-date asset changes nothing
	FString Old;
	FString New;
	FGSTN_CombatTimelineData::StaticStruct()->ExportText(Old, &Timeline->Data, nullptr, nullptr, PPF_None, nullptr);
	FGSTN_CombatTimelineData::StaticStruct()->ExportText(New, &Data, nullptr, nullptr, PPF_None, nullptr);
	if (Old == New)
	{
		return false;
	}
	Timeline->Modify();
	Timeline->Data = MoveTemp(Data);
	Timeline->MarkPackageDirty();
	return true;
}

bool UGSTN_TestSameClassChainLibrary::BindKitCommandWithTimeline(UGSTN_PrimaryKitDefinition* Kit, FGameplayTag Command, TSubclassOf<UGameplayAbility> Ability, UGSTN_CombatTimeline* Timeline)
{
	if (!Kit || !Command.IsValid() || !Ability || !Timeline)
	{
		return false;
	}
	const TSoftClassPtr<UGameplayAbility> WantedAbility(Ability.Get());
	const TSoftObjectPtr<UGSTN_CombatTimeline> WantedTimeline(Timeline);
	// The binding without requirements of the command (a context-bound one of the same command is another binding and is left alone)
	FGSTN_AbilityBinding* Binding = Kit->KitBindings.FindByPredicate([&Command](const FGSTN_AbilityBinding& Entry)
	{
		return Entry.Command == Command && Entry.Requirements.RequireTags.IsEmpty() && Entry.Requirements.IgnoreTags.IsEmpty();
	});
	if (Binding && Binding->Ability == WantedAbility && Binding->TimelineOverride == WantedTimeline)
	{
		return false;
	}
	Kit->Modify();
	if (!Binding)
	{
		Binding = &Kit->KitBindings.AddDefaulted_GetRef();
		Binding->Command = Command;
	}
	Binding->Ability = WantedAbility;
	Binding->TimelineOverride = WantedTimeline;
	Kit->MarkPackageDirty();
	return true;
}

bool UGSTN_TestSameClassChainLibrary::FillTestMove(UGSTN_MoveDefinition* Move, TSubclassOf<UGameplayAbility> Behaviour, UGSTN_CombatTimeline* Timeline,
	TSubclassOf<UGameplayEffect> Cost, TSubclassOf<UGameplayEffect> Cooldown, FGameplayTagContainer OwnedTags)
{
	if (!Move || !Timeline)
	{
		return false;
	}
	const TSoftClassPtr<UGameplayAbility> WantedBehaviour = Behaviour ? TSoftClassPtr<UGameplayAbility>(Behaviour.Get()) : TSoftClassPtr<UGameplayAbility>();
	const EGSTN_MoveKind WantedKind = Behaviour ? EGSTN_MoveKind::WithGraph : EGSTN_MoveKind::Data;
	const bool bSame = Move->Behaviour == WantedBehaviour && Move->Kind == WantedKind && Move->Variants.Num() == 1 && Move->Variants[0].Label == TEXT("v1")
		&& Move->Variants[0].Timeline == TSoftObjectPtr<UGSTN_CombatTimeline>(Timeline) && Move->ActiveVariant == TEXT("v1") && Move->CostEffect == Cost
		&& Move->CooldownEffect == Cooldown && Move->ActivationOwnedTags == OwnedTags;
	if (bSame)
	{
		return false;
	}
	Move->Modify();
	Move->Behaviour = WantedBehaviour;
	Move->Kind = WantedKind;
	Move->Variants.Reset();
	FGSTN_MoveVariant& Variant = Move->Variants.AddDefaulted_GetRef();
	Variant.Label = TEXT("v1");
	Variant.Timeline = Timeline;
	Variant.Note = TEXT("Test content (move-as-asset phase 1): the same timeline as KIT_Test_SameClass binds by class");
	Move->ActiveVariant = TEXT("v1");
	Move->CostEffect = Cost;
	Move->CooldownEffect = Cooldown;
	Move->ActivationOwnedTags = OwnedTags;
	Move->MarkPackageDirty();
	return true;
}

bool UGSTN_TestSameClassChainLibrary::BindKitCommandToMove(UGSTN_PrimaryKitDefinition* Kit, FGameplayTag Command, UGSTN_MoveDefinition* Move)
{
	if (!Kit || !Command.IsValid() || !Move)
	{
		return false;
	}
	const TSoftObjectPtr<UGSTN_MoveDefinition> Wanted(Move);
	FGSTN_AbilityBinding* Binding = Kit->KitBindings.FindByPredicate([&Command](const FGSTN_AbilityBinding& Entry)
	{
		return Entry.Command == Command && Entry.Requirements.RequireTags.IsEmpty() && Entry.Requirements.IgnoreTags.IsEmpty();
	});
	if (Binding && Binding->Move == Wanted && Binding->Ability.IsNull() && Binding->TimelineOverride.IsNull())
	{
		return false;
	}
	Kit->Modify();
	if (!Binding)
	{
		Binding = &Kit->KitBindings.AddDefaulted_GetRef();
		Binding->Command = Command;
	}
	Binding->Move = Wanted;
	Binding->Ability.Reset();
	Binding->TimelineOverride.Reset();
	Kit->MarkPackageDirty();
	return true;
}

FString UGSTN_TestSameClassChainLibrary::DescribeKitBindings(const UGSTN_PrimaryKitDefinition* Kit)
{
	if (!Kit)
	{
		return TEXT("no kit");
	}
	FString Out;
	for (const FGSTN_AbilityBinding& Binding : Kit->KitBindings)
	{
		const FString Target = Binding.Move.IsNull() ? Binding.Ability.GetAssetName() : TEXT("move ") + Binding.Move.GetAssetName();
		Out += FString::Printf(TEXT("%s%s -> %s%s"), Out.IsEmpty() ? TEXT("") : TEXT("; "), *Binding.Command.ToString(),
			*Target, Binding.TimelineOverride.IsNull() ? TEXT("") : *FString::Printf(TEXT(" (%s)"), *Binding.TimelineOverride.GetAssetName()));
	}
	return Out;
}
