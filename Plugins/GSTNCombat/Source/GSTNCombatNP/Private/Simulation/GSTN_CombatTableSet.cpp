// Combat simulation (GAS-NPP fork).

#include "Simulation/GSTN_CombatTableSet.h"

#include "Abilities/GameplayAbility.h"
#include "Abilities/GSTN_GA_Base.h"
#include "Abilities/GSTN_GA_BaseCombat.h"
#include "Abilities/GSTN_GA_PlatformJump.h"
#include "Algo/StableSort.h"
#include "Input/GSTN_CombatSettings.h"
#include "Input/GSTN_CommandLocks.h"
#include "Input/GSTN_InputSettings.h"
#include "Loadout/GSTN_EntrySourceMask.h"
#include "GSTN_CombatTags.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryWriter.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "Timeline/GSTN_HitBounce.h"
#include "Timeline/GSTN_Landing.h"
#include "Timeline/GSTN_Ledge.h"

namespace
{
	/** Name order, not tag index order: the index depends on the load order of the tag tables, which differs per machine */
	bool TagNameLess(const FGameplayTag& A, const FGameplayTag& B)
	{
		return A.GetTagName().Compare(B.GetTagName()) < 0;
	}

	TMap<FName, FGSTN_CombatTableConverter::FExtension>& Extensions()
	{
		static TMap<FName, FGSTN_CombatTableConverter::FExtension> Registered;
		return Registered;
	}

	void WriteString(FArchive& Ar, const FString& Text)
	{
		FString Copy = Text;
		Ar << Copy;
	}

	void WriteTag(FArchive& Ar, const FGameplayTag& Tag)
	{
		WriteString(Ar, Tag.GetTagName().ToString());
	}
}

FGSTN_CombatTableConvertInput::FGSTN_CombatTableConvertInput(TFunction<UClass*(const FSoftObjectPath&)> InLoadClass)
	: LoadClass(MoveTemp(InLoadClass))
	, LoadTimeline([](const FSoftObjectPath& Path) -> UGSTN_CombatTimeline*
	{
		UObject* Object = Path.ResolveObject();
		return Cast<UGSTN_CombatTimeline>(Object ? Object : Path.TryLoad());
	})
	, LoadMove([](const FSoftObjectPath& Path) -> UGSTN_MoveDefinition*
	{
		UObject* Object = Path.ResolveObject();
		return Cast<UGSTN_MoveDefinition>(Object ? Object : Path.TryLoad());
	})
{
}

int32 UGSTN_CombatTableSet::AddTimelineClass(TSubclassOf<UGSTN_GA_BaseCombat> TimelineClass, int32 Tier, int32 DefaultOverrideFrames, bool bShareExisting, UGSTN_CombatTimeline* Override, FName NamedKey,
	UGSTN_MoveDefinition* Move)
{
	if (!TimelineClass)
	{
		return INDEX_NONE;
	}
	if (bShareExisting)
	{
		for (int32 Existing = 0; Existing < TimelineRegistry.Num(); ++Existing)
		{
			const FName ExistingNamedKey = TimelineNamedKeys.IsValidIndex(Existing) ? TimelineNamedKeys[Existing] : NAME_None;
			const UGSTN_MoveDefinition* ExistingMove = TimelineMoves.IsValidIndex(Existing) ? TimelineMoves[Existing].Get() : nullptr;
			if (TimelineRegistry[Existing] == TimelineClass && TimelineOverrides[Existing] == Override && ExistingNamedKey == NamedKey && ExistingMove == Move)
			{
				return Existing;
			}
		}
	}
	const int32 Index = TimelineRegistry.Add(TimelineClass);
	TimelineOverrides.Add(Override);
	TimelineNamedKeys.Add(NamedKey);
	TimelineMoves.Add(Move);
	TimelineTier.Add(Tier);
	TimelineDefaultOverride.Add(DefaultOverrideFrames);

	// Soft content the timeline needs in memory before its first frame, loaded here and never in a tick, kept by this set. The class
	// default's content is loaded even for an overridden entry: an adoption by class and the ability's own preload still read it
	TimelineClass->GetDefaultObject<UGSTN_GA_BaseCombat>()->LoadTimelineContent(TimelineContent);
	if (Override)
	{
		TimelineContent.AddUnique(Override);
		UGSTN_GA_BaseCombat::LoadTimelineDataContent(Override->Data, TimelineContent);
	}
	return Index;
}

const FGSTN_CombatTimelineData* UGSTN_CombatTableSet::GetTimelineData(int32 Index) const
{
	if (!TimelineRegistry.IsValidIndex(Index) || !TimelineRegistry[Index])
	{
		return nullptr;
	}
	if (const UGSTN_CombatTimeline* Override = TimelineOverrides.IsValidIndex(Index) ? TimelineOverrides[Index].Get() : nullptr)
	{
		return &Override->Data;
	}
	const UGSTN_GA_BaseCombat* Default = TimelineRegistry[Index]->GetDefaultObject<UGSTN_GA_BaseCombat>();
	const FName NamedKey = TimelineNamedKeys.IsValidIndex(Index) ? TimelineNamedKeys[Index] : NAME_None;
	if (!NamedKey.IsNone())
	{
		return Default->NamedTimelines.Find(NamedKey);
	}
	return &Default->GetTimelineData();
}

uint8 UGSTN_CombatTableSet::MakeReactionFlags(const UClass* AbilityClass)
{
	return MakeReactionFlags(AbilityClass && AbilityClass->IsChildOf(UGameplayAbility::StaticClass()) ? AbilityClass->GetDefaultObject<UGameplayAbility>() : nullptr);
}

const UGSTN_MoveDefinition* UGSTN_CombatTableSet::GetMoveDefinition(int32 Index) const
{
	return TimelineMoves.IsValidIndex(Index) ? TimelineMoves[Index].Get() : nullptr;
}

void UGSTN_CombatTableSet::GetEntryTags(int32 Index, FGameplayTagContainer& OutTags) const
{
	if (TimelineRegistry.IsValidIndex(Index) && TimelineRegistry[Index])
	{
		OutTags.AppendTags(TimelineRegistry[Index]->GetDefaultObject<UGSTN_GA_BaseCombat>()->GetAssetTags());
	}
	if (const UGSTN_MoveDefinition* Move = GetMoveDefinition(Index))
	{
		OutTags.AppendTags(Move->MoveTags);
	}
}

uint8 UGSTN_CombatTableSet::MakeReactionFlags(const UGameplayAbility* Default, const UGSTN_MoveDefinition* Move)
{
	uint8 Flags = MakeReactionFlags(Default);
	Flags |= Move && Move->MoveTags.HasTagExact(GSTNCombatTags::Ability_IgnoreHitstunOnActivation.GetTag()) ? ReactionIgnoresHitstun : 0;
	return Flags;
}

uint8 UGSTN_CombatTableSet::MakeReactionFlags(const UGameplayAbility* Default)
{
	if (!Default)
	{
		return 0;
	}
	uint8 Flags = 0;
	Flags |= Default->GetAssetTags().HasTagExact(GSTNCombatTags::Ability_IgnoreHitstunOnActivation.GetTag()) ? ReactionIgnoresHitstun : 0;
	const UGSTN_GA_Base* Combat = Cast<UGSTN_GA_Base>(Default);
	Flags |= Combat && Combat->bEndReactionOnActivation ? ReactionEndsReaction : 0;
	return Flags;
}

void UGSTN_CombatTableSet::DeriveFromBindings(const UGSTN_InputSettings& InputSettings, const UGSTN_CombatSettings& CombatSettings)
{
	TimelineRegistry.Reset();
	TimelineOverrides.Reset();
	TimelineNamedKeys.Reset();
	TimelineMoves.Reset();
	TimelineContent.Reset();
	BindingTimeline.Reset();
	BindingMoveEntry.Reset();
	BindingJumpRole.Reset();
	BindingReaction.Reset();
	TableJumpData = nullptr;
	TimelineTier.Reset();
	TimelineDefaultOverride.Reset();

	for (const FGSTN_CompiledBinding& Binding : Table.Bindings)
	{
		const TSubclassOf<UGSTN_GA_BaseCombat> TimelineClass = Binding.Ability.Get() && Binding.Ability->IsChildOf(UGSTN_GA_BaseCombat::StaticClass())
			? TSubclassOf<UGSTN_GA_BaseCombat>(Binding.Ability.Get()) : nullptr;
		int32 Index = INDEX_NONE;
		if (TimelineClass && IsHostClass(TimelineClass))
		{
			// A host plays no timeline of its own on activation: its binding is a plain ability (it ends the running timeline, as a stance does).
			// It still gets a registry slot, so AppendPlayableTimelines finds it and registers what it plays
			AddTimelineClass(TimelineClass, 0, 0, true);
		}
		else if (TimelineClass)
		{
			const int32 Tier = Table.Commands.IsValidIndex(Binding.CommandIndex) ? InputSettings.GetCommandTier(Table.Commands[Binding.CommandIndex].Tag) : 0;
			Index = AddTimelineClass(TimelineClass, Tier, CombatSettings.GetDefaultOverrideFrames(Tier), true);
		}
		BindingTimeline.Add(static_cast<int16>(Index));

		const UClass* AbilityClass = Binding.Ability.Get();
		const UGSTN_GA_PlatformJump* JumpDefault = AbilityClass && AbilityClass->IsChildOf(UGSTN_GA_PlatformJump::StaticClass()) ? AbilityClass->GetDefaultObject<UGSTN_GA_PlatformJump>() : nullptr;
		BindingJumpRole.Add(JumpDefault ? static_cast<uint8>(JumpDefault->Role) + 1 : 0);
		BindingReaction.Add(UGSTN_CombatTableSet::MakeReactionFlags(AbilityClass));
		if (JumpDefault && JumpDefault->Role == EGSTN_PlatformJumpRole::Jump && !TableJumpData)
		{
			TableJumpData = JumpDefault;
		}
	}
	ApplyCoyoteFlags();
}

void UGSTN_CombatTableSet::ApplyCoyoteFlags()
{
	// After the registry loaded the timelines' content: the frame data read here is the one the move runs, the same on every machine
	for (int32 BindingIndex = 0; BindingIndex < Table.Bindings.Num(); ++BindingIndex)
	{
		const FGSTN_CombatTimelineData* Data = BindingTimeline.IsValidIndex(BindingIndex) ? GetTimelineData(BindingTimeline[BindingIndex]) : nullptr;
		Table.Bindings[BindingIndex].Requirements.bGroundedInCoyote = Data && Data->AllowsTakeoff();
	}
}

void UGSTN_CombatTableSet::AppendAdoptable(TConstArrayView<TSubclassOf<UGSTN_GA_BaseCombat>> Adoptable)
{
	for (const TSubclassOf<UGSTN_GA_BaseCombat>& TimelineClass : Adoptable)
	{
		if (TimelineClass && !TimelineRegistry.Contains(TimelineClass))
		{
			AddTimelineClass(TimelineClass, 0, 0, false);
		}
	}
	AppendPlayableTimelines();
	AppendFollowUps();
}

bool UGSTN_CombatTableSet::IsHostClass(const UClass* AbilityClass)
{
	const UGSTN_GA_BaseCombat* Default = AbilityClass && AbilityClass->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()) ? AbilityClass->GetDefaultObject<UGSTN_GA_BaseCombat>() : nullptr;
	return Default && !Default->bPlayTimelineOnActivation;
}

void UGSTN_CombatTableSet::AppendPlayableTimelines()
{
	// Only the classes registered before this call host: the played entries added here share their class, so the scan stops at the old end
	const int32 Hosts = TimelineRegistry.Num();
	for (int32 Index = 0; Index < Hosts; ++Index)
	{
		const TSubclassOf<UGSTN_GA_BaseCombat> Class = TimelineRegistry[Index];
		const UGSTN_GA_BaseCombat* Default = Class ? Class->GetDefaultObject<UGSTN_GA_BaseCombat>() : nullptr;
		if (!Default)
		{
			continue;
		}
		for (const TSoftObjectPtr<UGSTN_CombatTimeline>& Playable : Default->PlayableTimelines)
		{
			if (TimelineRegistry.Num() >= FGSTN_CompiledBindingTable::MaxRegistryEntries)
			{
				return;
			}
			// Loaded with the class's content (UGSTN_GA_BaseCombat::LoadTimelineContent), so Get is enough; never loaded in a tick
			UGSTN_CombatTimeline* Timeline = Playable.Get();
			if (Timeline && FindPlayEntry(Class, Timeline) == INDEX_NONE)
			{
				AddTimelineClass(Class, 0, 0, true, Timeline);
			}
		}

		// Inline named phases (NamedTimelines): sorted lexically by key so every machine assigns the exact same registry indices regardless of map insertion order
		TArray<FName> NamedKeys;
		Default->NamedTimelines.GetKeys(NamedKeys);
		NamedKeys.Sort(FNameLexicalLess());
		for (const FName& PhaseName : NamedKeys)
		{
			if (PhaseName.IsNone())
			{
				continue;
			}
			if (TimelineRegistry.Num() >= FGSTN_CompiledBindingTable::MaxRegistryEntries)
			{
				return;
			}
			if (FindNamedPlayEntry(Class, PhaseName) == INDEX_NONE)
			{
				AddTimelineClass(Class, 0, 0, true, nullptr, PhaseName);
			}
		}
	}
}

int32 UGSTN_CombatTableSet::FindPlayEntry(const UClass* AbilityClass, const UGSTN_CombatTimeline* Timeline) const
{
	if (!AbilityClass || !Timeline)
	{
		return INDEX_NONE;
	}
	int32 DefaultEntry = INDEX_NONE;
	for (int32 Index = 0; Index < TimelineRegistry.Num(); ++Index)
	{
		if (TimelineRegistry[Index].Get() != AbilityClass)
		{
			continue;
		}
		const UGSTN_CombatTimeline* Override = TimelineOverrides.IsValidIndex(Index) ? TimelineOverrides[Index].Get() : nullptr;
		if (Override == Timeline)
		{
			return Index;
		}
		const bool bIsNamed = TimelineNamedKeys.IsValidIndex(Index) && !TimelineNamedKeys[Index].IsNone();
		if (!Override && !bIsNamed && DefaultEntry == INDEX_NONE)
		{
			DefaultEntry = Index;
		}
	}
	// The class's own timeline asset, played by name: its entry without override runs exactly that data
	const UGSTN_GA_BaseCombat* Default = AbilityClass->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()) ? AbilityClass->GetDefaultObject<UGSTN_GA_BaseCombat>() : nullptr;
	return Default && DefaultEntry != INDEX_NONE && !Default->TimelineAsset.IsNull() && Default->TimelineAsset.Get() == Timeline ? DefaultEntry : INDEX_NONE;
}

int32 UGSTN_CombatTableSet::FindNamedPlayEntry(const UClass* AbilityClass, FName PhaseName) const
{
	if (!AbilityClass || PhaseName.IsNone())
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < TimelineRegistry.Num(); ++Index)
	{
		if (TimelineRegistry[Index].Get() == AbilityClass && TimelineNamedKeys.IsValidIndex(Index) && TimelineNamedKeys[Index] == PhaseName)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 UGSTN_CombatTableSet::FindMoveEntry(const UClass* AbilityClass) const
{
	if (!AbilityClass)
	{
		return INDEX_NONE;
	}
	int32 FirstWithMove = INDEX_NONE;
	for (int32 Index = 0; Index < TimelineRegistry.Num(); ++Index)
	{
		const bool bIsNamed = TimelineNamedKeys.IsValidIndex(Index) && !TimelineNamedKeys[Index].IsNone();
		if (TimelineRegistry[Index].Get() != AbilityClass || bIsNamed)
		{
			continue;
		}
		// A move asset's entry is that move's, not the class's: a kit of class bindings never has one, so its answer is what it always was
		if (!GetMoveDefinition(Index))
		{
			return Index;
		}
		FirstWithMove = FirstWithMove == INDEX_NONE ? Index : FirstWithMove;
	}
	return FirstWithMove;
}

int32 UGSTN_CombatTableSet::FindMoveEntryForMove(const UGSTN_MoveDefinition* Move, FName VariantLabel) const
{
	if (!Move)
	{
		return INDEX_NONE;
	}
	const FGSTN_MoveVariant* Variant = Move->ResolveVariant(VariantLabel);
	const FSoftObjectPath Wanted = Variant ? Variant->Timeline.ToSoftObjectPath() : FSoftObjectPath();
	int32 First = INDEX_NONE;
	for (int32 Index = 0; Index < TimelineRegistry.Num(); ++Index)
	{
		if (GetMoveDefinition(Index) != Move)
		{
			continue;
		}
		const UGSTN_CombatTimeline* Override = TimelineOverrides.IsValidIndex(Index) ? TimelineOverrides[Index].Get() : nullptr;
		if (Override && FSoftObjectPath(Override) == Wanted)
		{
			return Index;
		}
		First = First == INDEX_NONE ? Index : First;
	}
	return First;
}

int32 UGSTN_CombatTableSet::FindPhaseEntry(const UClass* AbilityClass, const UGSTN_MoveDefinition* Move, FName Phase) const
{
	const FGSTN_MoveVariant* Variant = Move ? Move->ResolveVariant() : nullptr;
	if (!Variant || !AbilityClass)
	{
		return INDEX_NONE;
	}
	const TSoftObjectPtr<UGSTN_CombatTimeline>* Timeline = Phase.IsNone() ? &Variant->Timeline : Variant->Phases.Find(Phase);
	if (!Timeline || Timeline->IsNull())
	{
		return INDEX_NONE;
	}
	const FSoftObjectPath Wanted = Timeline->ToSoftObjectPath();
	for (int32 Index = 0; Index < TimelineRegistry.Num(); ++Index)
	{
		const UGSTN_CombatTimeline* Override = TimelineOverrides.IsValidIndex(Index) ? TimelineOverrides[Index].Get() : nullptr;
		if (TimelineRegistry[Index].Get() == AbilityClass && GetMoveDefinition(Index) == Move && Override && FSoftObjectPath(Override) == Wanted)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool UGSTN_CombatTableSet::IsMoveBound(const UGSTN_MoveDefinition* Move) const
{
	for (int32 Binding = 0; Move && Binding < BindingMoveEntry.Num(); ++Binding)
	{
		if (GetMoveDefinition(BindingMoveEntry[Binding]) == Move)
		{
			return true;
		}
	}
	return false;
}

int32 UGSTN_CombatTableSet::ResolveChainedEntry(int32 FromEntry, const UClass* Class) const
{
	if (!Class)
	{
		return INDEX_NONE;
	}
	if (const UGSTN_MoveDefinition* From = GetMoveDefinition(FromEntry))
	{
		const UGSTN_MoveDefinition* Chosen = nullptr;
		int32 Count = 0;
		for (const TSoftObjectPtr<UGSTN_MoveDefinition>& Reachable : From->ReachableMoves)
		{
			// Loaded with the set (the compile loaded every reachable move), so Get is enough and nothing loads here
			const UGSTN_MoveDefinition* Candidate = Reachable.Get();
			if (Candidate && Candidate->GetBehaviourPath() == FSoftObjectPath(Class))
			{
				Chosen = Count == 0 ? Candidate : Chosen;
				++Count;
			}
		}
		const int32 Entry = Count == 1 ? FindMoveEntryForMove(Chosen) : INDEX_NONE;
		if (Entry != INDEX_NONE)
		{
			return Entry;
		}
	}
	return FindMoveEntry(Class);
}

void UGSTN_CombatTableSet::CollectAdoptionCandidates(int32 RunningEntry, TFunctionRef<bool(const UClass*)> IsAwaiting, TArray<int32, TInlineAllocator<8>>& OutAwaiting) const
{
	OutAwaiting.Reset();
	const UClass* RunningClass = TimelineRegistry.IsValidIndex(RunningEntry) ? TimelineRegistry[RunningEntry].Get() : nullptr;
	for (int32 Index = 0; Index < TimelineRegistry.Num(); ++Index)
	{
		const UClass* Class = TimelineRegistry[Index].Get();
		if (!Class)
		{
			continue;
		}
		// Only at the class's first entry: the later ones name the same spec
		bool bSeen = false;
		for (int32 Earlier = 0; Earlier < Index && !bSeen; ++Earlier)
		{
			bSeen = TimelineRegistry[Earlier].Get() == Class;
		}
		if (bSeen || !IsAwaiting(Class))
		{
			continue;
		}
		const int32 MoveEntry = FindMoveEntry(Class);
		OutAwaiting.Add(Class == RunningClass ? RunningEntry : (MoveEntry != INDEX_NONE ? MoveEntry : Index));
	}
}

namespace
{
	/** The follow-up class of a timeline's data when it is a combat timeline ability (loaded with the timeline's content, so Get is enough) */
	UClass* ResolveFollowUpClass(const FGSTN_CombatTimelineData* Data)
	{
		UClass* Class = Data && !Data->FollowUpTimeline.IsNull() ? Data->FollowUpTimeline.Get() : nullptr;
		return Class && Class->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()) ? Class : nullptr;
	}

	/**
	 * The ContinueMove class of a Landing or Ledge Check track (loaded with the timeline's content like a follow-up), null when it is not one or
	 * has none
	 */
	UClass* ResolveLandingContinueClass(const FGSTN_CombatTimelineData* Data, int32 TrackIndex)
	{
		const FGSTN_TimelineTrack_Landing* Landing = Data && Data->Tracks.IsValidIndex(TrackIndex) ? Data->Tracks[TrackIndex].GetPtr<FGSTN_TimelineTrack_Landing>() : nullptr;
		UClass* Class = Landing && Landing->Action == EGSTN_LandingAction::ContinueWithMove && !Landing->ContinueMove.IsNull() ? Landing->ContinueMove.Get() : nullptr;
		if (!Landing && Data)
		{
			const TSoftClassPtr<UObject>* LedgeContinue = FGSTN_LedgeRules::GetContinueMove(*Data, TrackIndex);
			Class = LedgeContinue ? LedgeContinue->Get() : nullptr;
		}
		return Class && Class->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()) ? Class : nullptr;
	}

	/** The Hit Bounce track's bounce move (the backflip clip), registered like a follow-up so the kit need not grant it. Loaded with the move's content */
	UClass* ResolveHitBounceClass(const FGSTN_CombatTimelineData* Data, int32 TrackIndex)
	{
		const FGSTN_TimelineTrack_HitBounce* Bounce = Data && Data->Tracks.IsValidIndex(TrackIndex) ? Data->Tracks[TrackIndex].GetPtr<FGSTN_TimelineTrack_HitBounce>() : nullptr;
		UClass* Class = Bounce && !Bounce->BounceMove.IsNull() ? Bounce->BounceMove.Get() : nullptr;
		return Class && Class->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()) ? Class : nullptr;
	}
}

void UGSTN_CombatTableSet::AppendFollowUps()
{
	// The registry grows inside the loop: a follow-up's own follow-up is reached by the same scan
	for (int32 Index = 0; Index < TimelineRegistry.Num() && Index < FGSTN_CompiledBindingTable::MaxRegistryEntries; ++Index)
	{
		const FGSTN_CombatTimelineData* Data = GetTimelineData(Index);
		TArray<UClass*, TInlineAllocator<4>> Chained;
		Chained.Add(ResolveFollowUpClass(Data));
		for (int32 TrackIndex = 0; Data && TrackIndex < Data->Tracks.Num(); ++TrackIndex)
		{
			Chained.Add(ResolveLandingContinueClass(Data, TrackIndex));
			Chained.Add(ResolveHitBounceClass(Data, TrackIndex));
		}
		for (UClass* FollowUp : Chained)
		{
			if (FollowUp && FindMoveEntry(FollowUp) == INDEX_NONE && TimelineRegistry.Num() < FGSTN_CompiledBindingTable::MaxRegistryEntries)
			{
				AddTimelineClass(TSubclassOf<UGSTN_GA_BaseCombat>(FollowUp), 0, 0, false);
			}
		}
	}
}

int32 UGSTN_CombatTableSet::FindLandingContinueEntry(int32 Index, int32 TrackIndex) const
{
	return ResolveChainedEntry(Index, ResolveLandingContinueClass(GetTimelineData(Index), TrackIndex));
}

int32 UGSTN_CombatTableSet::FindFollowUpEntry(int32 Index) const
{
	// Per entry (move-as-asset phase 1): the running move's own reachable move first, then the class's entry. The first registry index of the class
	// it was before is the same answer for a kit of class bindings, whose class entries are not named phases
	return ResolveChainedEntry(Index, ResolveFollowUpClass(GetTimelineData(Index)));
}

uint32 UGSTN_CombatTableSet::ComputeChecksum() const
{
	TArray<uint8> Bytes;
	FMemoryWriter Ar(Bytes);

	int32 RevisionCopy = Revision;
	Ar << RevisionCopy;

	TArray<uint8> CompiledBytes;
	Compiled.WriteBytes(CompiledBytes);
	Ar << CompiledBytes;

	int32 Count = Table.Commands.Num();
	Ar << Count;
	for (const FGSTN_CommandTable::FCommand& Command : Table.Commands)
	{
		WriteTag(Ar, Command.Tag);
		int32 PriorityOffset = Command.Slot ? Command.Slot->PriorityOffset : MIN_int32;
		Ar << PriorityOffset;
	}

	Count = Table.Bindings.Num();
	Ar << Count;
	for (int32 Index = 0; Index < Table.Bindings.Num(); ++Index)
	{
		const FGSTN_CompiledBinding& Binding = Table.Bindings[Index];
		WriteTag(Ar, Table.Commands.IsValidIndex(Binding.CommandIndex) ? Table.Commands[Binding.CommandIndex].Tag : FGameplayTag());
		uint32 Mask = Binding.SourceMask;
		Ar << Mask;
		WriteString(Ar, Binding.Ability ? Binding.Ability->GetPathName() : FString());
		int32 Registry = BindingTimeline.IsValidIndex(Index) ? BindingTimeline[Index] : INDEX_NONE;
		Ar << Registry;
		uint8 Role = BindingJumpRole.IsValidIndex(Index) ? BindingJumpRole[Index] : 0;
		Ar << Role;
		int32 HasOwnSlot = Binding.Slot ? 1 : 0;
		Ar << HasOwnSlot;
	}

	Count = TimelineRegistry.Num();
	Ar << Count;
	for (int32 Index = 0; Index < TimelineRegistry.Num(); ++Index)
	{
		WriteString(Ar, TimelineRegistry[Index] ? TimelineRegistry[Index]->GetPathName() : FString());
		WriteString(Ar, TimelineOverrides.IsValidIndex(Index) && TimelineOverrides[Index] ? TimelineOverrides[Index]->GetPathName() : FString());
		WriteString(Ar, TimelineNamedKeys.IsValidIndex(Index) && !TimelineNamedKeys[Index].IsNone() ? TimelineNamedKeys[Index].ToString() : FString());
		int32 Tier = TimelineTier.IsValidIndex(Index) ? TimelineTier[Index] : 0;
		Ar << Tier;
		int32 DefaultOverride = TimelineDefaultOverride.IsValidIndex(Index) ? TimelineDefaultOverride[Index] : 0;
		Ar << DefaultOverride;
		const FGSTN_CombatTimelineData* Data = GetTimelineData(Index);
		int32 TotalFrames = Data ? Data->TotalFrames : 0;
		Ar << TotalFrames;
	}

	Count = WeaponStats.Num();
	Ar << Count;
	for (const FGSTN_WeaponStatsEntry& Entry : WeaponStats)
	{
		WriteString(Ar, Entry.Effect ? Entry.Effect->GetPathName() : FString());
		int32 StatCount = Entry.Stats.Num();
		Ar << StatCount;
		for (const FGSTN_StatValue& Stat : Entry.Stats)
		{
			WriteTag(Ar, Stat.Stat);
			float Magnitude = Stat.Value;
			Ar << Magnitude;
		}
	}

	// The ricochet fallbacks: what changes the recoil two machines would play (the movement is not part of it: one curve and a flag decide the push)
	auto WriteRicochet = [&Ar](const FGSTN_RicochetResponse& Response)
	{
		int32 Frames = Response.RecoilFrames;
		Ar << Frames;
		uint8 bMovement = Response.bHasMovement ? 1 : 0;
		Ar << bMovement;
		WriteString(Ar, Response.RecoilMontage.ToSoftObjectPath().ToString());
		WriteTag(Ar, Response.CueTag);
	};
	Count = WeaponRicochet.Num();
	Ar << Count;
	for (const FGSTN_RicochetResponse& Response : WeaponRicochet)
	{
		WriteRicochet(Response);
	}
	WriteRicochet(KitRicochet);
	WriteRicochet(SwingRicochet);
	WriteRicochet(StabRicochet);

	uint32 ExtensionCrc = ReservedExtension.IsEmpty() ? 0 : FCrc::MemCrc32(ReservedExtension.GetData(), ReservedExtension.Num());
	Ar << ExtensionCrc;

	// The move of each entry, only when one has a move: a set of class bindings keeps the checksum it had
	if (TimelineMoves.ContainsByPredicate([](const TObjectPtr<UGSTN_MoveDefinition>& Move) { return Move != nullptr; }))
	{
		for (int32 Index = 0; Index < TimelineRegistry.Num(); ++Index)
		{
			const UGSTN_MoveDefinition* Move = GetMoveDefinition(Index);
			WriteString(Ar, Move ? Move->GetPathName() : FString());
		}
	}
	return FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
}

void FGSTN_CombatTableConverter::RegisterExtension(FName Id, FExtension Extension)
{
	Extensions().Add(Id, MoveTemp(Extension));
}

void FGSTN_CombatTableConverter::UnregisterExtension(FName Id)
{
	Extensions().Remove(Id);
}

UGSTN_CombatTableSet* FGSTN_CombatTableConverter::Convert(UObject* Outer, const FGSTN_CompiledBindingTable& Compiled, const FGSTN_CombatTableConvertInput& Input, FGSTN_CompileReport* OutReport)
{
	check(Input.InputSettings && Input.CombatSettings);
	UGSTN_CombatTableSet* Set = NewObject<UGSTN_CombatTableSet>(Outer ? Outer : GetTransientPackage());
	Set->Revision = Compiled.Revision;
	Set->Compiled = Compiled;
	Set->WeaponStats = Input.WeaponStats;
	Set->WeaponRicochet = Input.WeaponRicochet;
	Set->KitRicochet = Input.KitRicochet;
	// The recoil montages are played from plain pointers by the simulation: loaded here, kept by the set, never loaded in a tick
	for (const FGSTN_RicochetResponse& Response : Set->WeaponRicochet)
	{
		if (Response.IsAuthored())
		{
			UGSTN_GA_BaseCombat::LoadRecoilContent(Response, Set->TimelineContent);
		}
	}
	if (Set->KitRicochet.IsAuthored())
	{
		UGSTN_GA_BaseCombat::LoadRecoilContent(Set->KitRicochet, Set->TimelineContent);
	}
	Set->SwingRicochet = Input.CombatSettings->SwingRicochetDefault;
	Set->StabRicochet = Input.CombatSettings->StabRicochetDefault;
	for (const FGSTN_RicochetResponse* Response : { &Set->SwingRicochet, &Set->StabRicochet })
	{
		if (Response->IsAuthored())
		{
			UGSTN_GA_BaseCombat::LoadRecoilContent(*Response, Set->TimelineContent);
		}
	}
	Set->ReservedExtension = Input.ReservedExtension;

	auto Error = [OutReport](const FString& Text)
	{
		if (OutReport)
		{
			OutReport->AddError(Text);
		}
	};

	// 1. The ability class of each entry, loaded once. An entry that cannot be started is dropped here, before it can take an index
	const int32 NumEntries = Compiled.Entries.Num();
	TArray<UClass*> EntryClass;
	EntryClass.Init(nullptr, NumEntries);
	TArray<int32> Kept;
	for (int32 Index = 0; Index < NumEntries; ++Index)
	{
		const FGSTN_CompiledEntry& Entry = Compiled.Entries[Index];
		UClass* Class = Entry.Ability.IsNull() ? nullptr : Input.LoadClass(Entry.Ability);
		if (!Class || !Class->IsChildOf(UGameplayAbility::StaticClass()))
		{
			Error(FString::Printf(TEXT("Entry %d (%s): ability %s does not load and is dropped"), Index, *Entry.Command.ToString(), *Entry.Ability.ToString()));
			continue;
		}
		FString Reason;
		if (!UGSTN_CommandBindingSet::IsBindableAbility(Class->GetDefaultObject<UGameplayAbility>(), &Reason))
		{
			Error(FString::Printf(TEXT("Entry %d (%s) is dropped: %s"), Index, *Entry.Command.ToString(), *Reason));
			continue;
		}
		if (GSTNEntrySourceMask::Bit(Entry.Source, Entry.SourceIndex) == 0)
		{
			Error(FString::Printf(TEXT("Entry %d (%s): source index %d has no mask bit and is dropped"), Index, *Entry.Command.ToString(), static_cast<int32>(Entry.SourceIndex)));
			continue;
		}
		if (!Compiled.Slots.IsValidIndex(Entry.SlotIndex))
		{
			Error(FString::Printf(TEXT("Entry %d (%s): no slot and is dropped"), Index, *Entry.Command.ToString()));
			continue;
		}
		EntryClass[Index] = Class;
		Kept.Add(Index);
	}

	// 2. Bindings sorted by (command name, entry order): a stable sort of the entry order keeps equal commands in the Core order
	Algo::StableSort(Kept, [&Compiled](int32 A, int32 B) { return TagNameLess(Compiled.Entries[A].Command, Compiled.Entries[B].Command); });
	if (Kept.Num() > FGSTN_CommandTable::MaxBindings)
	{
		Error(FString::Printf(TEXT("%d bindings, only the first %d are used"), Kept.Num(), FGSTN_CommandTable::MaxBindings));
		Kept.SetNum(FGSTN_CommandTable::MaxBindings);
	}

	// 3. Commands and bindings. The command's slot is the first entry's, shared by every entry of the command
	TArray<int32> BindingEntry;
	for (const int32 EntryIndex : Kept)
	{
		const FGSTN_CompiledEntry& Entry = Compiled.Entries[EntryIndex];
		if (Set->Table.Commands.IsEmpty() || Set->Table.Commands.Last().Tag != Entry.Command)
		{
			FGSTN_CommandTable::FCommand& NewCommand = Set->Table.Commands.AddDefaulted_GetRef();
			NewCommand.Tag = Entry.Command;
			NewCommand.Slot = &Set->Compiled.Slots[Entry.SlotIndex];
			NewCommand.LockTags = UGSTN_CommandLocks::GetLockTagsForCommand(Entry.Command);
			NewCommand.FirstBinding = Set->Table.Bindings.Num();
		}
		++Set->Table.Commands.Last().NumBindings;

		FGSTN_CompiledBinding& Binding = Set->Table.Bindings.AddDefaulted_GetRef();
		Binding.CommandIndex = Set->Table.Commands.Num() - 1;
		Binding.Requirements = Entry.Requirements;
		Binding.Ability = EntryClass[EntryIndex];
		Binding.SourceMask = GSTNEntrySourceMask::Bit(Entry.Source, Entry.SourceIndex);
		if (Entry.PriorityOffset != 0 || Entry.BufferFramesOverride >= 0)
		{
			Set->OwnedSlots.Add(MakeUnique<FGSTN_InputSlotSpec>(Compiled.MakeEffectiveSlot(Entry)));
			Binding.Slot = Set->OwnedSlots.Last().Get();
		}
		BindingEntry.Add(EntryIndex);
	}

	// 3b. Query commands (the run boost): commands with a slot and no binding, after the bound ones. They are never candidates (step 7
	// takes only commands with bindings), so they start nothing; the simulation asks WasCommandEnteredWithin about them
	for (const FGSTN_CompiledBindingTable::FQueryCommand& Query : Set->Compiled.QueryCommands)
	{
		if (!Set->Compiled.Slots.IsValidIndex(Query.SlotIndex) || Set->Table.FindCommand(Query.Command) != INDEX_NONE)
		{
			continue;
		}
		FGSTN_CommandTable::FCommand& NewCommand = Set->Table.Commands.AddDefaulted_GetRef();
		NewCommand.Tag = Query.Command;
		NewCommand.Slot = &Set->Compiled.Slots[Query.SlotIndex];
		NewCommand.LockTags = UGSTN_CommandLocks::GetLockTagsForCommand(Query.Command);
		NewCommand.FirstBinding = Set->Table.Bindings.Num();
	}

	// 4. The timeline registry in the compiled order, then the adoptable timelines. Compiled.Registry entries that are not combat
	// timelines keep no slot; the remap sends their bindings to "plain ability"
	TArray<int32> RegistryRemap;
	RegistryRemap.Init(INDEX_NONE, Compiled.Registry.Num());
	if (Compiled.Registry.Num() > FGSTN_CompiledBindingTable::MaxRegistryEntries)
	{
		Error(FString::Printf(TEXT("%d timeline registry entries, the limit is %d"), Compiled.Registry.Num(), FGSTN_CompiledBindingTable::MaxRegistryEntries));
	}
	for (int32 Index = 0; Index < Compiled.Registry.Num() && Index < FGSTN_CompiledBindingTable::MaxRegistryEntries; ++Index)
	{
		const FGSTN_TimelineRegistryEntry& RegistryEntry = Compiled.Registry[Index];
		UClass* Class = Input.LoadClass(RegistryEntry.Ability);
		if (Class && Class->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()))
		{
			// The entry's own timeline (a binding's TimelineOverride, a kit mod's derived timeline). One that does not load keeps the
			// entry on its class default's data: the move still exists, only its change is lost, and the report says so
			UGSTN_CombatTimeline* Override = nullptr;
			if (RegistryEntry.TimelineOverride.IsValid())
			{
				Override = Input.LoadTimeline ? Input.LoadTimeline(RegistryEntry.TimelineOverride) : nullptr;
				if (!Override)
				{
					Error(FString::Printf(TEXT("Timeline registry entry %d (%s): override %s does not load, the class default's timeline is used"),
						Index, *RegistryEntry.Ability.ToString(), *RegistryEntry.TimelineOverride.ToString()));
				}
			}
			// The move asset of the entry: what is per move on a shared class (cost, cooldown, tags) is read from it
			UGSTN_MoveDefinition* Move = nullptr;
			if (RegistryEntry.Move.IsValid())
			{
				Move = Input.LoadMove ? Input.LoadMove(RegistryEntry.Move) : nullptr;
				if (!Move)
				{
					Error(FString::Printf(TEXT("Timeline registry entry %d (%s): move %s does not load, the entry runs without its move's cost, cooldown and tags"),
						Index, *RegistryEntry.Ability.ToString(), *RegistryEntry.Move.ToString()));
				}
			}
			RegistryRemap[Index] = Set->AddTimelineClass(Class, 0, 0, false, Override, NAME_None, Move);
		}
		else
		{
			Error(FString::Printf(TEXT("Timeline registry entry %d (%s) is not a combat timeline ability and is dropped"), Index, *Compiled.Registry[Index].Ability.ToString()));
		}
	}

	// 5. The per-binding facts, and the tier of each registry entry from the first command bound to it
	TArray<bool> TierSet;
	TierSet.Init(false, Set->TimelineRegistry.Num());
	for (int32 BindingIndex = 0; BindingIndex < Set->Table.Bindings.Num(); ++BindingIndex)
	{
		const FGSTN_CompiledEntry& Entry = Compiled.Entries[BindingEntry[BindingIndex]];
		const FGSTN_CompiledBinding& Binding = Set->Table.Bindings[BindingIndex];
		int32 Registry = RegistryRemap.IsValidIndex(Entry.TimelineIndex) ? RegistryRemap[Entry.TimelineIndex] : INDEX_NONE;
		// The move of the binding, also for a host (remapped to a plain ability just below): its graph plays the move's phases
		Set->BindingMoveEntry.Add(static_cast<int16>(Set->GetMoveDefinition(Registry) ? Registry : INDEX_NONE));
		// A host keeps its registry slot (AppendPlayableTimelines reads it) but is bound as a plain ability: it plays no timeline on activation
		if (Registry != INDEX_NONE && UGSTN_CombatTableSet::IsHostClass(Set->TimelineRegistry[Registry]))
		{
			Registry = INDEX_NONE;
		}
		Set->BindingTimeline.Add(static_cast<int16>(Registry));
		if (Registry != INDEX_NONE && !TierSet[Registry])
		{
			TierSet[Registry] = true;
			const int32 Tier = Input.InputSettings->GetCommandTier(Entry.Command);
			Set->TimelineTier[Registry] = Tier;
			Set->TimelineDefaultOverride[Registry] = Input.CombatSettings->GetDefaultOverrideFrames(Tier);
		}

		const UClass* AbilityClass = Binding.Ability.Get();
		if (UGSTN_CombatTableSet::IsHostClass(AbilityClass))
		{
			// A host bound with no registry entry of its own still needs one for AppendPlayableTimelines (after the remapped entries: TierSet
			// only indexes those)
			Set->AddTimelineClass(TSubclassOf<UGSTN_GA_BaseCombat>(const_cast<UClass*>(AbilityClass)), 0, 0, true);
		}
		const UGSTN_GA_PlatformJump* JumpDefault = AbilityClass->IsChildOf(UGSTN_GA_PlatformJump::StaticClass()) ? AbilityClass->GetDefaultObject<UGSTN_GA_PlatformJump>() : nullptr;
		Set->BindingJumpRole.Add(JumpDefault ? static_cast<uint8>(JumpDefault->Role) + 1 : 0);
		// The move of the binding's entry adds its own identity tags (the reaction flags, the CommandExecuted event)
		const UGSTN_MoveDefinition* BindingMove = Set->GetMoveDefinition(Registry != INDEX_NONE ? Registry : RegistryRemap.IsValidIndex(Entry.TimelineIndex) ? RegistryRemap[Entry.TimelineIndex] : INDEX_NONE);
		Set->BindingReaction.Add(UGSTN_CombatTableSet::MakeReactionFlags(AbilityClass->GetDefaultObject<UGameplayAbility>(), BindingMove));
		if (BindingMove)
		{
			Set->Table.Bindings[BindingIndex].EventTags = BindingMove->MoveTags;
		}
		if (JumpDefault && JumpDefault->Role == EGSTN_PlatformJumpRole::Jump && !Set->TableJumpData)
		{
			Set->TableJumpData = JumpDefault;
		}
	}
	Set->AppendAdoptable(Input.Adoptable);
	Set->ApplyCoyoteFlags();

	// 6. The watched tags of the reset rules: the host's global rules, sorted by name, at most 64 (a bit mask in the sync state)
	{
		FGameplayTagContainer Collected;
		FGSTN_BufferResetRules::GetWatchedTags(Input.GlobalResetRules, Collected);
		for (const FGameplayTag& Tag : Collected)
		{
			Set->Table.WatchedTags.Add(Tag);
		}
		Set->Table.WatchedTags.Sort(TagNameLess);
		if (Set->Table.WatchedTags.Num() > FGSTN_CommandTable::MaxWatchedTags)
		{
			Error(FString::Printf(TEXT("%d watched tags, only the first %d are watched"), Set->Table.WatchedTags.Num(), FGSTN_CommandTable::MaxWatchedTags));
			Set->Table.WatchedTags.SetNum(FGSTN_CommandTable::MaxWatchedTags);
		}
	}

	// 7. Extensions in id order, then the candidates (after them, so an extension's bindings count)
	TArray<FName> ExtensionIds;
	Extensions().GetKeys(ExtensionIds);
	ExtensionIds.Sort([](const FName& A, const FName& B) { return A.Compare(B) < 0; });
	for (const FName& Id : ExtensionIds)
	{
		Extensions()[Id](Compiled, *Set);
	}
	for (int32 CommandIndex = 0; CommandIndex < Set->Table.Commands.Num(); ++CommandIndex)
	{
		if (Set->Table.Commands[CommandIndex].NumBindings > 0)
		{
			Set->Table.CandidateSlots.Add(Set->Table.Commands[CommandIndex].Slot);
			Set->Table.CandidateCommands.Add(CommandIndex);
		}
	}

	Set->Checksum = Set->ComputeChecksum();
	return Set;
}
