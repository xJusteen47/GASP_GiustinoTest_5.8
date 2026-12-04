// Pure combat logic (no GAS, no Network Prediction).

#include "Loadout/GSTN_CompiledBindingTable.h"
#include "Input/GSTN_CombatCommandTags.h"
#include "Input/GSTN_CombatSettings.h"
#include "Input/GSTN_InputSettings.h"
#include "Input/GSTN_MovementSlots.h"
#include "Input/GSTN_InputSlotValidation.h"
#include "Kits/GSTN_SuperInputScheme.h"
#include "NativeGameplayTags.h"
#include "Containers/StringConv.h"

namespace
{
	// The commands of the super slots. They are command vocabulary like the families next to them, so they are native here
	// and the tier of Command.Super ranks them. A kit with more super slots than this has no command for the extra ones.
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SuperSlot1, "Command.Super.Slot1", "Command of the first super slot; started by the kit's super input scheme");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SuperSlot2, "Command.Super.Slot2", "Command of the second super slot");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SuperSlot3, "Command.Super.Slot3", "Command of the third super slot");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SuperSlot4, "Command.Super.Slot4", "Command of the fourth super slot");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SuperSlot5, "Command.Super.Slot5", "Command of the fifth super slot");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SuperSlot6, "Command.Super.Slot6", "Command of the sixth super slot");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SuperSlot7, "Command.Super.Slot7", "Command of the seventh super slot");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SuperSlot8, "Command.Super.Slot8", "Command of the eighth super slot");

	const FNativeGameplayTag* const SuperSlotTags[FGSTN_BindingTableCompiler::MaxSuperSlots] = {
		&SuperSlot1, &SuperSlot2, &SuperSlot3, &SuperSlot4, &SuperSlot5, &SuperSlot6, &SuperSlot7, &SuperSlot8
	};

	/** Case-sensitive on purpose: the order must not depend on how the platform folds case */
	int32 ComparePaths(const FSoftObjectPath& A, const FSoftObjectPath& B)
	{
		return A.ToString().Compare(B.ToString(), ESearchCase::CaseSensitive);
	}

	bool CommandLess(const FGameplayTag& A, const FGameplayTag& B)
	{
		return A.GetTagName().Compare(B.GetTagName()) < 0;
	}

	/** Two slots are the same slot when everything they hold is the same, which their exported text says */
	FString SlotKey(const FGSTN_InputSlotSpec& Spec)
	{
		FString Text;
		FGSTN_InputSlotSpec::StaticStruct()->ExportText(Text, &Spec, nullptr, nullptr, PPF_None, nullptr);
		return Text;
	}

	/** A row on its way to the table: the slot is pooled and the registry index set once every row is known */
	struct FPendingEntry
	{
		FGSTN_CompiledEntry Entry;
		FGSTN_InputSlotSpec Slot;
		FSoftObjectPath TimelineOverride;
		/** The move asset the row's binding named (empty for a class) */
		FSoftObjectPath Move;
	};

	/**
	 * Dodge input method (owner 2026-11-25) for the rows of one source: CrouchJump and Both add, for every Command.Defence.Dodge row, a twin under
	 * Command.Defence.Dodge.CrouchJump with the crouch-jump slot (same ability, requirements, priority, buffer and timeline); Button and Both keep
	 * the button rows, CrouchJump drops them. A source that binds the crouch-jump command itself keeps its own rows and gets no twin. Pure
	 */
	void ApplyDodgeInputMethod(TArray<FPendingEntry>& Own, EGSTN_DodgeInputMethod Method)
	{
		const FGameplayTag Dodge = GSTNCommandTags::Defence_Dodge.GetTag();
		const FGameplayTag CrouchJump = GSTNCommandTags::Defence_Dodge_CrouchJump.GetTag();
		const bool bHasOwnCrouchJump = Own.ContainsByPredicate([&CrouchJump](const FPendingEntry& Pending) { return Pending.Entry.Command == CrouchJump; });
		TArray<FPendingEntry> Twins;
		if (Method != EGSTN_DodgeInputMethod::Button && !bHasOwnCrouchJump)
		{
			const FGSTN_InputSlotSpec Slot = UGSTN_MovementSlots::MakeDodgeCrouchJumpSlot();
			for (const FPendingEntry& Pending : Own)
			{
				if (Pending.Entry.Command == Dodge)
				{
					FPendingEntry& Twin = Twins.Add_GetRef(Pending);
					Twin.Entry.Command = CrouchJump;
					Twin.Slot = Slot;
				}
			}
		}
		if (Method == EGSTN_DodgeInputMethod::CrouchJump)
		{
			Own.RemoveAll([&Dodge](const FPendingEntry& Pending) { return Pending.Entry.Command == Dodge; });
		}
		Own.Append(MoveTemp(Twins));
	}

	/** Whenever Narrow is satisfied, Broad is too: Broad requires a subset and ignores a subset */
	bool Covers(const FGSTN_TagRequirements& Broad, const FGSTN_TagRequirements& Narrow)
	{
		return Narrow.RequireTags.HasAllExact(Broad.RequireTags) && Narrow.IgnoreTags.HasAllExact(Broad.IgnoreTags);
	}

	/**
	 * Missing-move fallback (owner 2026-11-17) for the rows of one source. For each fallback list in order, a row of a fallback command is copied
	 * under the missing command (the missing command's slot, the borrowed move's requirements, ability and timeline) unless a row of the missing
	 * command, real or already borrowed, in this source or in Others, already covers its context: so a real binding is never shadowed and the
	 * nearest fallback wins. Only real rows are borrowed (never a copy of a copy). Pure: the same input gives the same rows on every machine
	 */
	void FillMissingMoves(TArray<FPendingEntry>& Own, TConstArrayView<const TArray<FPendingEntry>*> Others, TConstArrayView<FGSTN_CommandFallback> Fallbacks,
		const TMap<FGameplayTag, const FGSTN_InputSlotSpec*>& SetByCommand, const FGameplayTagContainer& Removed, TConstArrayView<FGSTN_ExclusiveTagGroup> Groups)
	{
		const TArray<FPendingEntry> Real = Own;
		for (const FGSTN_CommandFallback& Fallback : Fallbacks)
		{
			const FGameplayTag Missing = Fallback.Command;
			const FGSTN_InputSlotSpec* const* Slot = SetByCommand.Find(Missing);
			if (!Missing.IsValid() || Removed.HasTagExact(Missing) || !Slot)
			{
				continue;
			}
			TArray<FGSTN_TagRequirements> Present;
			const auto Collect = [&Present, &Missing](const TArray<FPendingEntry>& Rows)
			{
				for (const FPendingEntry& Row : Rows)
				{
					if (Row.Entry.Command == Missing)
					{
						Present.Add(Row.Entry.Requirements);
					}
				}
			};
			Collect(Own);
			for (const TArray<FPendingEntry>* Other : Others)
			{
				Collect(*Other);
			}
			for (const FGameplayTag& From : Fallback.Fallbacks)
			{
				if (From == Missing)
				{
					continue;
				}
				for (const FPendingEntry& Row : Real)
				{
					// Skipped when a present row already answers its context, or would tie with it (both can hold with as many required tags:
					// the binding validator's "arbitrary choice"), so borrowing never adds a conflict
					const FGSTN_TagRequirements& Wanted = Row.Entry.Requirements;
					if (Row.Entry.Command != From
						|| Present.ContainsByPredicate([&Wanted, Groups](const FGSTN_TagRequirements& Existing)
							{
								return Covers(Existing, Wanted)
									|| (Existing.GetRequiredCount() == Wanted.GetRequiredCount() && Existing.CanHoldTogether(Wanted, Groups));
							}))
					{
						continue;
					}
					FPendingEntry& Borrowed = Own.Add_GetRef(Row);
					Borrowed.Entry.Command = Missing;
					Borrowed.Slot = **Slot;
					Present.Add(Row.Entry.Requirements);
				}
			}
		}
	}

	void SortByCommand(TArray<FPendingEntry>& Pending)
	{
		// Stable: rows of one command keep the order the data lists them in
		Pending.StableSort([](const FPendingEntry& A, const FPendingEntry& B) { return CommandLess(A.Entry.Command, B.Entry.Command); });
	}

	/** Appends integers and length-prefixed UTF-8 strings: the byte form of a table */
	struct FByteSink
	{
		TArray<uint8>& Bytes;

		void Int(int32 Value) { Bytes.Append(reinterpret_cast<const uint8*>(&Value), sizeof(Value)); }

		void Str(const FString& Text)
		{
			const FTCHARToUTF8 Utf8(*Text);
			Int(Utf8.Length());
			Bytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
		}

		void Path(const FSoftObjectPath& Value) { Str(Value.ToString()); }

		void Tag(const FGameplayTag& Value) { Str(Value.IsValid() ? Value.GetTagName().ToString() : FString()); }

		/** Name order, so the order tags were added in does not change the bytes */
		void Tags(const FGameplayTagContainer& Value)
		{
			TArray<FName> Names;
			for (const FGameplayTag& Entry : Value)
			{
				Names.Add(Entry.GetTagName());
			}
			Names.Sort([](const FName& A, const FName& B) { return A.Compare(B) < 0; });
			Int(Names.Num());
			for (const FName& Name : Names)
			{
				Str(Name.ToString());
			}
		}
	};
}

FGameplayTag FGSTN_BindingTableCompiler::GetSuperSlotCommand(int32 Index)
{
	return Index >= 0 && Index < MaxSuperSlots ? SuperSlotTags[Index]->GetTag() : FGameplayTag();
}

FGSTN_InputSlotSpec FGSTN_CompiledBindingTable::MakeEffectiveSlot(const FGSTN_CompiledEntry& Entry) const
{
	FGSTN_InputSlotSpec Spec = Slots.IsValidIndex(Entry.SlotIndex) ? Slots[Entry.SlotIndex] : FGSTN_InputSlotSpec();
	Spec.PriorityOffset += Entry.PriorityOffset;
	if (Entry.BufferFramesOverride >= 0)
	{
		Spec.BufferFramesOverride = Entry.BufferFramesOverride;
	}
	return Spec;
}

int32 FGSTN_CompiledBindingTable::FindRegistryIndex(const FSoftObjectPath& Ability, const FSoftObjectPath& TimelineOverride, const FSoftObjectPath& Move) const
{
	return Registry.IndexOfByPredicate([&](const FGSTN_TimelineRegistryEntry& Entry)
	{
		return Entry.Ability == Ability && Entry.TimelineOverride == TimelineOverride && Entry.Move == Move;
	});
}

void FGSTN_CompiledBindingTable::WriteBytes(TArray<uint8>& OutBytes) const
{
	OutBytes.Reset();
	FByteSink Sink{ OutBytes };

	Sink.Int(Revision);
	Sink.Int(WeaponCount);

	Sink.Int(Slots.Num());
	for (const FGSTN_InputSlotSpec& Slot : Slots)
	{
		Sink.Str(SlotKey(Slot));
	}

	Sink.Int(Entries.Num());
	for (const FGSTN_CompiledEntry& Entry : Entries)
	{
		Sink.Int(static_cast<int32>(Entry.Source));
		Sink.Int(Entry.SourceIndex);
		Sink.Tag(Entry.Command);
		Sink.Tags(Entry.Requirements.RequireTags);
		Sink.Tags(Entry.Requirements.IgnoreTags);
		Sink.Int(Entry.SlotIndex);
		Sink.Path(Entry.Ability);
		Sink.Int(Entry.TimelineIndex);
		Sink.Int(Entry.PriorityOffset);
		Sink.Int(Entry.BufferFramesOverride);
		Sink.Int(Entry.Priority.Scores.Num());
		for (const int32 Score : Entry.Priority.Scores)
		{
			Sink.Int(Score);
		}
	}

	Sink.Int(Registry.Num());
	for (const FGSTN_TimelineRegistryEntry& Entry : Registry)
	{
		Sink.Path(Entry.Ability);
		Sink.Path(Entry.TimelineOverride);
	}

	Sink.Int(GrantedAbilities.Num());
	for (const FSoftObjectPath& Ability : GrantedAbilities)
	{
		Sink.Path(Ability);
	}

	// Only when there are some, so the bytes of a table without query commands stay what they were
	if (QueryCommands.Num() > 0)
	{
		Sink.Int(QueryCommands.Num());
		for (const FQueryCommand& Query : QueryCommands)
		{
			Sink.Tag(Query.Command);
			Sink.Int(Query.SlotIndex);
		}
	}

	// The move of each registry entry, only when one has a move: a table of class bindings keeps the bytes (and the checksum) it had
	if (Registry.ContainsByPredicate([](const FGSTN_TimelineRegistryEntry& Entry) { return !Entry.Move.IsNull(); }))
	{
		Sink.Str(TEXT("Moves"));
		for (const FGSTN_TimelineRegistryEntry& Entry : Registry)
		{
			Sink.Path(Entry.Move);
		}
	}
}

FGSTN_CompiledBindingTable FGSTN_BindingTableCompiler::Compile(const FGSTN_CompileInput& Input, const UGSTN_InputSettings& Settings, FGSTN_CompileReport* OutReport)
{
	FGSTN_CompileReport LocalReport;
	FGSTN_CompileReport& Report = OutReport ? *OutReport : LocalReport;

	FGSTN_CompiledBindingTable Table;
	Table.Revision = Input.Revision;
	Table.WeaponCount = Input.Weapons.Num();

	// The kit's command set: base minus removed plus added. Compose keeps the slots alive inside the base asset and the kit
	TArray<const FGSTN_InputSlotSpec*> SetSpecs;
	Input.Kit.CommandSet.Compose(Input.Kit.BaseSet, SetSpecs);
	TMap<FGameplayTag, const FGSTN_InputSlotSpec*> SetByCommand;
	for (const FGSTN_InputSlotSpec* Spec : SetSpecs)
	{
		if (Spec->Command.IsValid() && !SetByCommand.Contains(Spec->Command))
		{
			SetByCommand.Add(Spec->Command, Spec);
		}
	}

	const auto AddBindings = [&](EGSTN_EntrySource Source, int32 SourceIndex, const TArray<FGSTN_BindingInput>& Bindings, const FString& Owner, TArray<FPendingEntry>& Out)
	{
		for (int32 Index = 0; Index < Bindings.Num(); ++Index)
		{
			const FGSTN_BindingInput& Binding = Bindings[Index];
			const FString Where = FString::Printf(TEXT("%s binding %d"), *Owner, Index);

			if (!Binding.Command.IsValid())
			{
				Report.AddError(FString::Printf(TEXT("%s has no command and is skipped."), *Where));
				continue;
			}
			if (Binding.Ability.IsNull())
			{
				// Binds nothing: it only hides what a parent bound, so there is no row for it
				continue;
			}
			if (Input.Kit.CommandSet.RemovedCommands.HasTagExact(Binding.Command))
			{
				Report.AddError(FString::Printf(TEXT("%s binds %s, which the kit's command set removes, and is skipped."), *Where, *Binding.Command.ToString()));
				continue;
			}

			const FGSTN_InputSlotSpec* Slot = nullptr;
			if (Binding.bHasSlotOverride)
			{
				if (Binding.SlotOverride.Command != Binding.Command)
				{
					Report.AddError(FString::Printf(TEXT("%s overrides the slot with another command (%s) than it binds (%s) and is skipped."), *Where, *Binding.SlotOverride.Command.ToString(), *Binding.Command.ToString()));
					continue;
				}
				Slot = &Binding.SlotOverride;
			}
			else if (const FGSTN_InputSlotSpec* const* Found = SetByCommand.Find(Binding.Command))
			{
				Slot = *Found;
			}
			if (!Slot)
			{
				Report.AddError(FString::Printf(TEXT("%s binds %s, which is not in the kit's command set and has no slot override, and is skipped."), *Where, *Binding.Command.ToString()));
				continue;
			}

			FPendingEntry& Pending = Out.AddDefaulted_GetRef();
			Pending.Slot = *Slot;
			Pending.TimelineOverride = Binding.TimelineOverride;
			Pending.Move = Binding.Move;
			Pending.Entry.Source = Source;
			Pending.Entry.SourceIndex = static_cast<uint8>(SourceIndex);
			Pending.Entry.Command = Binding.Command;
			Pending.Entry.Requirements = Binding.Requirements;
			Pending.Entry.Ability = Binding.Ability;
			Pending.Entry.PriorityOffset = Binding.PriorityOffset;
			Pending.Entry.BufferFramesOverride = Binding.BufferFramesOverride;
		}
	};

	TArray<FPendingEntry> KitEntries;
	AddBindings(EGSTN_EntrySource::Kit, 0, Input.Kit.Bindings, TEXT("Kit"), KitEntries);

	TArray<TArray<FPendingEntry>> WeaponEntries;
	WeaponEntries.SetNum(Input.Weapons.Num());
	for (int32 Weapon = 0; Weapon < Input.Weapons.Num(); ++Weapon)
	{
		AddBindings(EGSTN_EntrySource::Weapon, Weapon, Input.Weapons[Weapon].Bindings, FString::Printf(TEXT("Weapon %d"), Weapon), WeaponEntries[Weapon]);
	}

	// Customisations swap the ability of every row the weapon has for the command (all its contexts), keeping the row's slot,
	// requirements and timeline override. Whether the alternative is allowed is the loadout rules' question, not the compiler's
	for (int32 Index = 0; Index < Input.Customisations.Num(); ++Index)
	{
		const FGSTN_SlotCustomisation& Customisation = Input.Customisations[Index];
		const FSoftObjectPath Alternative = Customisation.AlternativeAbility.ToSoftObjectPath();
		if (!Customisation.Command.IsValid() || Alternative.IsNull())
		{
			Report.AddWarning(FString::Printf(TEXT("Customisation %d names no command or no ability and is ignored."), Index));
			continue;
		}
		if (!WeaponEntries.IsValidIndex(Customisation.WeaponIndex))
		{
			Report.AddWarning(FString::Printf(TEXT("Customisation %d is for weapon %d, but the loadout has %d, and is ignored."), Index, Customisation.WeaponIndex, WeaponEntries.Num()));
			continue;
		}
		int32 Replaced = 0;
		for (FPendingEntry& Pending : WeaponEntries[Customisation.WeaponIndex])
		{
			if (Pending.Entry.Command == Customisation.Command)
			{
				Pending.Entry.Ability = Alternative;
				// The alternative is a class: the row's move (and its cost, cooldown and tags) is not what runs any more
				Pending.Move.Reset();
				++Replaced;
			}
		}
		if (Replaced == 0)
		{
			Report.AddWarning(FString::Printf(TEXT("Customisation %d swaps %s on weapon %d, which binds nothing to it, and is ignored."), Index, *Customisation.Command.ToString(), Customisation.WeaponIndex));
		}
	}

	// Dodge input method (owner 2026-11-25): every dodge row gets a twin entered as crouch + stick + jump (Command.Defence.Dodge.CrouchJump, same
	// ability, requirements and timeline), and/or loses its button row. Before the fallbacks, so a borrowed move never takes the dodge's place
	{
		const EGSTN_DodgeInputMethod Method = Input.DodgeInputOverride.IsSet() ? Input.DodgeInputOverride.GetValue() : UGSTN_CombatSettings::Get().DodgeInput;
		ApplyDodgeInputMethod(KitEntries, Method);
		for (TArray<FPendingEntry>& Weapon : WeaponEntries)
		{
			ApplyDodgeInputMethod(Weapon, Method);
		}
	}

	// Missing-move fallback (owner 2026-11-17), after the customisations so a swapped move is what gets borrowed. Weapons first (the attacks
	// live there), each counting the kit's real rows as present; then the kit, counting every weapon's rows, so a kit row is never borrowed
	// over a weapon's real or borrowed move
	{
		TArray<FGSTN_CommandFallback> Fallbacks;
		Input.Kit.CommandSet.GetFallbacks(Fallbacks);
		if (!Fallbacks.IsEmpty())
		{
			const FGameplayTagContainer& Removed = Input.Kit.CommandSet.RemovedCommands;
			const TArray<FGSTN_ExclusiveTagGroup> Groups = Settings.GetAllExclusiveContextGroups();
			const TArray<const TArray<FPendingEntry>*> KitOnly = { &KitEntries };
			for (TArray<FPendingEntry>& Weapon : WeaponEntries)
			{
				FillMissingMoves(Weapon, KitOnly, Fallbacks, SetByCommand, Removed, Groups);
			}
			TArray<const TArray<FPendingEntry>*> AllWeapons;
			for (const TArray<FPendingEntry>& Weapon : WeaponEntries)
			{
				AllWeapons.Add(&Weapon);
			}
			FillMissingMoves(KitEntries, AllWeapons, Fallbacks, SetByCommand, Removed, Groups);
		}
	}

	// Super slots. Fixed: the scheme's slot decides the input. PerSuperCode: the scheme's entry steps, then the super's own code
	TArray<FPendingEntry> SuperEntries;
	for (int32 Slot = 0; Slot < Input.Supers.Num(); ++Slot)
	{
		const FGSTN_SuperCompileInput& Super = Input.Supers[Slot];
		if (!Super.bPresent)
		{
			continue;
		}
		if (Slot >= Input.Kit.SuperSlotCount || Slot >= MaxSuperSlots)
		{
			Report.AddWarning(FString::Printf(TEXT("Super slot %d is beyond the kit's %d slots and is ignored."), Slot, Input.Kit.SuperSlotCount));
			continue;
		}
		if (Super.Ability.IsNull())
		{
			Report.AddWarning(FString::Printf(TEXT("The super in slot %d has no ability and is ignored."), Slot));
			continue;
		}
		if (!Input.SuperScheme)
		{
			Report.AddError(FString::Printf(TEXT("The super in slot %d cannot be entered: the kit has no super input scheme."), Slot));
			continue;
		}

		FGSTN_InputSlotSpec SlotSpec;
		if (Input.SuperScheme->Mode == EGSTN_SuperInputMode::FixedSlots)
		{
			if (!Input.SuperScheme->FixedSlots.IsValidIndex(Slot))
			{
				Report.AddError(FString::Printf(TEXT("The super input scheme has %d fixed slots and none for super slot %d."), Input.SuperScheme->FixedSlots.Num(), Slot));
				continue;
			}
			SlotSpec = Input.SuperScheme->FixedSlots[Slot];
			if (!SlotSpec.Command.IsValid())
			{
				SlotSpec.Command = GetSuperSlotCommand(Slot);
			}
		}
		else
		{
			SlotSpec = Input.SuperScheme->CodeEntry;
			SlotSpec.Command = GetSuperSlotCommand(Slot);
			SlotSpec.Pattern.Steps.Append(Super.InputCode.Steps);
		}

		FPendingEntry& Pending = SuperEntries.AddDefaulted_GetRef();
		Pending.TimelineOverride = Super.TimelineOverride;
		Pending.Entry.Source = EGSTN_EntrySource::Super;
		Pending.Entry.SourceIndex = static_cast<uint8>(Slot);
		Pending.Entry.Command = SlotSpec.Command;
		Pending.Entry.Requirements = Super.Requirements;
		Pending.Entry.Ability = Super.Ability;
		Pending.Slot = MoveTemp(SlotSpec);
	}

	// Order: kit, weapon 0..N, super slots; by command name inside each
	TArray<FPendingEntry> All;
	SortByCommand(KitEntries);
	All.Append(MoveTemp(KitEntries));
	for (TArray<FPendingEntry>& Weapon : WeaponEntries)
	{
		SortByCommand(Weapon);
		All.Append(MoveTemp(Weapon));
	}
	SortByCommand(SuperEntries);
	All.Append(MoveTemp(SuperEntries));

	// Timeline registry: the distinct pairs of the timeline rows, then what the kit and the weapons grant that is a timeline
	// ability, sorted and de-duplicated. Without a predicate only a row with an override is a timeline row
	const auto IsTimeline = [&Input](const FSoftObjectPath& Ability, const FSoftObjectPath& Override)
	{
		return Input.IsTimelineAbility ? Input.IsTimelineAbility(Ability) : Override.IsValid();
	};

	TArray<FGSTN_TimelineRegistryEntry> Candidates;
	for (const FPendingEntry& Pending : All)
	{
		if (IsTimeline(Pending.Entry.Ability, Pending.TimelineOverride))
		{
			Candidates.Add({ Pending.Entry.Ability, Pending.TimelineOverride, Pending.Move });
		}
	}
	for (const FGSTN_TimelineRegistryEntry& Extra : Input.ExtraTimelines)
	{
		if (!Extra.Ability.IsNull() && IsTimeline(Extra.Ability, Extra.TimelineOverride))
		{
			Candidates.Add(Extra);
		}
	}
	if (Input.IsTimelineAbility)
	{
		const auto AddGranted = [&](const TArray<FSoftObjectPath>& Abilities)
		{
			for (const FSoftObjectPath& Ability : Abilities)
			{
				if (!Ability.IsNull() && Input.IsTimelineAbility(Ability))
				{
					Candidates.Add({ Ability, FSoftObjectPath() });
				}
			}
		};
		AddGranted(Input.Kit.TriggeredAbilities);
		AddGranted(Input.Kit.Passives);
		for (const FGSTN_WeaponCompileInput& Weapon : Input.Weapons)
		{
			AddGranted(Weapon.PassivesWhileActive);
		}
	}
	Candidates.Sort([](const FGSTN_TimelineRegistryEntry& A, const FGSTN_TimelineRegistryEntry& B)
	{
		const int32 ByAbility = ComparePaths(A.Ability, B.Ability);
		if (ByAbility != 0)
		{
			return ByAbility < 0;
		}
		const int32 ByOverride = ComparePaths(A.TimelineOverride, B.TimelineOverride);
		return ByOverride != 0 ? ByOverride < 0 : ComparePaths(A.Move, B.Move) < 0;
	});
	for (const FGSTN_TimelineRegistryEntry& Candidate : Candidates)
	{
		const FGSTN_TimelineRegistryEntry* Last = Table.Registry.IsEmpty() ? nullptr : &Table.Registry.Last();
		if (!Last || !(Last->Ability == Candidate.Ability && Last->TimelineOverride == Candidate.TimelineOverride && Last->Move == Candidate.Move))
		{
			Table.Registry.Add(Candidate);
		}
	}
	if (Table.Registry.Num() > FGSTN_CompiledBindingTable::MaxRegistryEntries)
	{
		Report.AddError(FString::Printf(TEXT("The loadout needs %d timeline registry entries and the sync state indexes %d."), Table.Registry.Num(), FGSTN_CompiledBindingTable::MaxRegistryEntries));
		Table.Registry.SetNum(FGSTN_CompiledBindingTable::MaxRegistryEntries);
	}

	// Rows: pool the slots in first-use order, rank, link the registry
	TMap<FString, int32> SlotIndexByKey;
	for (FPendingEntry& Pending : All)
	{
		// IO-2c: slots store the defaults of their layout functions; the buttons come from the active button layout (the match's
		// GameRules piece, the same on every machine), so the set and kit assets follow the rules and never bake a layout in. The
		// player's input profile goes on top (F1 handshake): it travels in the loadout, so every machine applies the same one
		Pending.Slot.ApplyActivePlayerInput(Input.InputProfile);
		const FString Key = SlotKey(Pending.Slot);
		int32* Existing = SlotIndexByKey.Find(Key);
		if (!Existing)
		{
			Existing = &SlotIndexByKey.Add(Key, Table.Slots.Num());
			Table.Slots.Add(Pending.Slot);
		}
		FGSTN_CompiledEntry Entry = MoveTemp(Pending.Entry);
		Entry.SlotIndex = *Existing;
		if (IsTimeline(Entry.Ability, Pending.TimelineOverride))
		{
			const int32 RegistryIndex = Table.FindRegistryIndex(Entry.Ability, Pending.TimelineOverride, Pending.Move);
			Entry.TimelineIndex = RegistryIndex == INDEX_NONE ? static_cast<int16>(INDEX_NONE) : static_cast<int16>(RegistryIndex);
		}
		Entry.Priority = Table.MakeEffectiveSlot(Entry).GetPriority(Settings);
		Table.Entries.Add(MoveTemp(Entry));
	}

	// Query commands: a slot from the command set, no row. A command a row already has is skipped (the table has it anyway)
	{
		TArray<FGameplayTag> Queries;
		for (const FGameplayTag& Command : Input.Kit.QueryCommands)
		{
			if (Command.IsValid() && !Queries.Contains(Command)
				&& !Table.Entries.ContainsByPredicate([&Command](const FGSTN_CompiledEntry& Entry) { return Entry.Command == Command; }))
			{
				Queries.Add(Command);
			}
		}
		Queries.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return CommandLess(A, B); });
		for (const FGameplayTag& Command : Queries)
		{
			const FGSTN_InputSlotSpec* const* Found = Input.Kit.CommandSet.RemovedCommands.HasTagExact(Command) ? nullptr : SetByCommand.Find(Command);
			if (!Found)
			{
				Report.AddWarning(FString::Printf(TEXT("Query command %s is not in the kit's command set: the simulation never sees it."), *Command.ToString()));
				continue;
			}
			FGSTN_InputSlotSpec Slot = **Found;
			Slot.ApplyActivePlayerInput(Input.InputProfile);
			const FString Key = SlotKey(Slot);
			int32* Existing = SlotIndexByKey.Find(Key);
			if (!Existing)
			{
				Existing = &SlotIndexByKey.Add(Key, Table.Slots.Num());
				Table.Slots.Add(Slot);
			}
			Table.QueryCommands.Add({ Command, *Existing });
		}
	}

	// Grants: the abilities of the rows and of the kit
	TSet<FSoftObjectPath> Granted;
	for (const FGSTN_CompiledEntry& Entry : Table.Entries)
	{
		Granted.Add(Entry.Ability);
	}
	for (const FSoftObjectPath& Ability : Input.Kit.TriggeredAbilities)
	{
		if (!Ability.IsNull())
		{
			Granted.Add(Ability);
		}
	}
	for (const FSoftObjectPath& Ability : Input.Kit.Passives)
	{
		if (!Ability.IsNull())
		{
			Granted.Add(Ability);
		}
	}
	// A move's phases and the moves it reaches run on their own Behaviour, which no row may bind
	for (const FGSTN_TimelineRegistryEntry& Extra : Input.ExtraTimelines)
	{
		if (!Extra.Ability.IsNull())
		{
			Granted.Add(Extra.Ability);
		}
	}
	Table.GrantedAbilities = Granted.Array();
	Table.GrantedAbilities.Sort([](const FSoftObjectPath& A, const FSoftObjectPath& B) { return ComparePaths(A, B) < 0; });
	return Table;
}

void FGSTN_BindingTableCompiler::FindConflicts(const FGSTN_CompiledBindingTable& Table, const UGSTN_InputSettings& Settings, FGSTN_CompileReport& OutReport)
{
	const TArray<FGSTN_ExclusiveTagGroup> Groups = Settings.GetAllExclusiveContextGroups();

	TSet<FString> Reported;
	const auto Report = [&](bool bError, const FString& Message)
	{
		if (Reported.Contains(Message))
		{
			return;
		}
		Reported.Add(Message);
		if (bError)
		{
			OutReport.AddError(Message);
		}
		else
		{
			OutReport.AddWarning(Message);
		}
	};

	// A player is in the kit, one active weapon and the supers at once; weapons never compete with each other
	const int32 Contexts = FMath::Max(Table.WeaponCount, 1);
	for (int32 Weapon = 0; Weapon < Contexts; ++Weapon)
	{
		TArray<const FGSTN_CompiledEntry*> Active;
		for (const FGSTN_CompiledEntry& Entry : Table.Entries)
		{
			if (Entry.Source != EGSTN_EntrySource::Weapon || Entry.SourceIndex == Weapon)
			{
				Active.Add(&Entry);
			}
		}

		// One slot per pooled slot, ranked as its first row ranks it: rows of one command differ by context, not by input
		TArray<FGSTN_InputSlotSpec> Effective;
		TSet<int32> Pooled;
		for (const FGSTN_CompiledEntry* Entry : Active)
		{
			if (!Pooled.Contains(Entry->SlotIndex))
			{
				Pooled.Add(Entry->SlotIndex);
				Effective.Add(Table.MakeEffectiveSlot(*Entry));
			}
		}
		TArray<const FGSTN_InputSlotSpec*> Pointers;
		for (const FGSTN_InputSlotSpec& Spec : Effective)
		{
			Pointers.Add(&Spec);
		}
		for (const FGSTN_SlotConflict& Conflict : UGSTN_InputSlotValidation::FindConflicts(Pointers, Settings))
		{
			Report(Conflict.IsError(), Conflict.Message);
		}

		TArray<FGSTN_BindingKey> Keys;
		for (const FGSTN_CompiledEntry* Entry : Active)
		{
			Keys.Add({ Entry->Command, &Entry->Requirements });
		}
		const FString Context = Table.WeaponCount > 0 ? FString::Printf(TEXT("With weapon %d: "), Weapon) : FString(TEXT("Kit: "));
		for (const FGSTN_BindingConflict& Conflict : UGSTN_CommandBindingUtils::FindBindingConflicts(Keys, Groups))
		{
			Report(true, Context + Conflict.Message);
		}
		for (const FGSTN_BindingConflict& Impossible : UGSTN_CommandBindingUtils::FindImpossibleBindings(Keys, Groups))
		{
			Report(true, Context + Impossible.Message);
		}
	}
}
