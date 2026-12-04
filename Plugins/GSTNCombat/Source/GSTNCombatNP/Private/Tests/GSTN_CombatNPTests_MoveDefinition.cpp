// Automation tests of the move as an asset (move-as-asset plan, phase 1): a kit binding names a UGSTN_MoveDefinition instead of an ability class,
// the loadout assembly resolves it into (Behaviour, the active variant's timeline, the move) and the compiled registry and the combat table set
// carry the move per entry. The pass criterion: a kit with a move plays the same as the old kit with the class. Pure: transient kits, moves and
// timelines, the real assembly, compiler and converter, no world and no ability system (the network scenario move_definition_kit runs the rest).

#include "Input/GSTN_CombatCommandTags.h"
#include "Input/GSTN_CombatSettings.h"
#include "Input/GSTN_InputSettings.h"
#include "Input/GSTN_StandardSlots.h"
#include "Abilities/GSTN_GA_BaseCombat.h"
#include "GameplayEffect.h"
#include "GSTN_CombatTags.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Loadout/GSTN_CompiledBindingTable.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Misc/AutomationTest.h"
#include "NativeGameplayTags.h"
#include "Presentation/GSTN_MoveCosmetics.h"
#include "Presentation/GSTN_MoveCosmeticsComponent.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "Tests/GSTN_TimelinePlayTestTypes.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_NP_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// A named namespace: the unity build merges anonymous ones across test files
namespace GSTNMoveDefinitionTest
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(MoveTagJab, "Move.NPMoveDefTest.Jab", "Test-only tag of the GSTNCombatNP move definition automation tests");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(MoveTagSpin, "Move.NPMoveDefTest.Spin", "Test-only tag of the GSTNCombatNP move definition automation tests");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OwnedTag, "State.NPMoveDefTest.Running", "Test-only tag of the GSTNCombatNP move definition automation tests");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(BlockTag, "State.NPMoveDefTest.Blocked", "Test-only tag of the GSTNCombatNP move definition automation tests");

	UGSTN_CombatTimeline* MakeTimeline(const TCHAR* Name, int32 TotalFrames, UClass* FollowUp = nullptr)
	{
		UGSTN_CombatTimeline* Asset = NewObject<UGSTN_CombatTimeline>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGSTN_CombatTimeline::StaticClass(), Name), RF_Transient);
		Asset->Data.TotalFrames = TotalFrames;
		Asset->Data.FirstActionableFrame = TotalFrames - 4;
		Asset->Data.OverrideFrames = 2;
		if (FollowUp)
		{
			Asset->Data.FollowUpTimeline = TSoftClassPtr<UObject>(FollowUp);
		}
		return Asset;
	}

	/** A move with one variant per timeline given (labels v1, v2...), the first active unless Active names another */
	UGSTN_MoveDefinition* MakeMove(const TCHAR* Name, TArray<UGSTN_CombatTimeline*> Timelines, UClass* Behaviour = nullptr, FName Active = NAME_None)
	{
		UGSTN_MoveDefinition* Move = NewObject<UGSTN_MoveDefinition>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGSTN_MoveDefinition::StaticClass(), Name), RF_Transient);
		for (int32 Index = 0; Index < Timelines.Num(); ++Index)
		{
			FGSTN_MoveVariant& Variant = Move->Variants.AddDefaulted_GetRef();
			Variant.Label = FName(*FString::Printf(TEXT("v%d"), Index + 1));
			Variant.Timeline = Timelines[Index];
		}
		if (Behaviour)
		{
			Move->Behaviour = TSoftClassPtr<UGameplayAbility>(Behaviour);
			Move->Kind = EGSTN_MoveKind::WithGraph;
		}
		Move->ActiveVariant = Active;
		return Move;
	}

	FGSTN_AbilityBinding ClassBinding(const FGameplayTag& Command, UClass* Ability, UGSTN_CombatTimeline* Override)
	{
		FGSTN_AbilityBinding Binding;
		Binding.Command = Command;
		Binding.Ability = TSoftClassPtr<UGameplayAbility>(Ability);
		Binding.TimelineOverride = Override;
		return Binding;
	}

	FGSTN_AbilityBinding MoveBinding(const FGameplayTag& Command, UGSTN_MoveDefinition* Move)
	{
		FGSTN_AbilityBinding Binding;
		Binding.Command = Command;
		Binding.Move = Move;
		return Binding;
	}

	/** A kit in memory with the standard slots as its command set, compiled through the real assembly and converted through the real converter */
	struct FKit
	{
		TStrongObjectPtr<UGSTN_InputSlotSet> Base{ NewObject<UGSTN_InputSlotSet>(GetTransientPackage()) };
		TStrongObjectPtr<UGSTN_PrimaryKitDefinition> Kit{ NewObject<UGSTN_PrimaryKitDefinition>(GetTransientPackage()) };
		TStrongObjectPtr<UGSTN_InputSettings> Input{ NewObject<UGSTN_InputSettings>(GetTransientPackage()) };
		TStrongObjectPtr<UGSTN_CombatSettings> Combat{ NewObject<UGSTN_CombatSettings>(GetTransientPackage()) };

		explicit FKit(TArray<FGSTN_AbilityBinding> Bindings)
		{
			for (const FGSTN_InputSlotSpec& Spec : UGSTN_StandardSlots::Build())
			{
				Base->Slots.AddDefaulted_GetRef().Inline = Spec;
			}
			Kit->CommandSet.BaseSet = TSoftObjectPtr<UGSTN_InputSlotSet>(Base.Get());
			Kit->KitBindings = MoveTemp(Bindings);
		}

		FGSTN_CompiledBindingTable Compile(FGSTN_CompileReport* Report = nullptr) const
		{
			FGSTN_ResolvedLoadout Resolved;
			Resolved.Kit = Kit.Get();
			FGSTN_CompileInput CompileInput;
			FGSTN_LoadoutAssembly::BuildCompileInput(Resolved, 3, CompileInput);
			return FGSTN_BindingTableCompiler::Compile(CompileInput, *Input, Report);
		}

		TStrongObjectPtr<UGSTN_CombatTableSet> Convert(const FGSTN_CompiledBindingTable& Compiled, FGSTN_CompileReport* Report = nullptr) const
		{
			FGSTN_CombatTableConvertInput ConvertInput([](const FSoftObjectPath& Path) { return TSoftClassPtr<UObject>(Path).LoadSynchronous(); });
			// In memory only: the test timelines and moves are transient objects
			ConvertInput.LoadTimeline = [](const FSoftObjectPath& Path) { return Cast<UGSTN_CombatTimeline>(Path.ResolveObject()); };
			ConvertInput.LoadMove = [](const FSoftObjectPath& Path) { return Cast<UGSTN_MoveDefinition>(Path.ResolveObject()); };
			ConvertInput.InputSettings = Input.Get();
			ConvertInput.CombatSettings = Combat.Get();
			return TStrongObjectPtr<UGSTN_CombatTableSet>(FGSTN_CombatTableConverter::Convert(GetTransientPackage(), Compiled, ConvertInput, Report));
		}
	};

	/** The registry entry of a set whose override is Timeline and whose move is Move (null = no move); INDEX_NONE when none */
	int32 FindEntry(const UGSTN_CombatTableSet& Set, const UGSTN_CombatTimeline* Timeline, const UGSTN_MoveDefinition* Move)
	{
		for (int32 Index = 0; Index < Set.TimelineRegistry.Num(); ++Index)
		{
			if (Set.TimelineOverrides[Index] == Timeline && Set.GetMoveDefinition(Index) == Move)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	FSoftObjectPath TimelineMovePath() { return FSoftObjectPath(UGSTN_GA_TimelineMove::StaticClass()); }

	/** The rows of one command (the registered loadout extensions add rows of their own, the shared dodge, shield and grab, to every kit) */
	TArray<const FGSTN_CompiledEntry*> RowsOf(const FGSTN_CompiledBindingTable& Table, const FGameplayTag& Command)
	{
		TArray<const FGSTN_CompiledEntry*> Rows;
		for (const FGSTN_CompiledEntry& Entry : Table.Entries)
		{
			if (Entry.Command == Command)
			{
				Rows.Add(&Entry);
			}
		}
		return Rows;
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPMoveDefEquivalenceTest, "GSTNCombat.NP.MoveDefinition.KitPlaysLikeClassKit", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPMoveDefEquivalenceTest::RunTest(const FString& Parameters)
{
	// The old kit binds UGSTN_GA_TimelineMove with a timeline override per command; the new one binds a data-only move (no Behaviour) per command
	TStrongObjectPtr<UGSTN_CombatTimeline> Jab1(MakeTimeline(TEXT("MdEqJab1"), 30));
	TStrongObjectPtr<UGSTN_CombatTimeline> Jab2(MakeTimeline(TEXT("MdEqJab2"), 36));
	TStrongObjectPtr<UGSTN_MoveDefinition> MoveJab1(MakeMove(TEXT("MD_EqJab1"), { Jab1.Get() }));
	TStrongObjectPtr<UGSTN_MoveDefinition> MoveJab2(MakeMove(TEXT("MD_EqJab2"), { Jab2.Get() }));
	const FKit Old({ ClassBinding(GSTNCommandTags::Strong_Neutral, UGSTN_GA_TimelineMove::StaticClass(), Jab1.Get()),
		ClassBinding(GSTNCommandTags::Special_Neutral, UGSTN_GA_TimelineMove::StaticClass(), Jab2.Get()) });
	const FKit New({ MoveBinding(GSTNCommandTags::Strong_Neutral, MoveJab1.Get()), MoveBinding(GSTNCommandTags::Special_Neutral, MoveJab2.Get()) });

	FGSTN_CompileReport OldReport;
	FGSTN_CompileReport NewReport;
	const FGSTN_CompiledBindingTable OldTable = Old.Compile(&OldReport);
	const FGSTN_CompiledBindingTable NewTable = New.Compile(&NewReport);
	TestEqual(TEXT("the old kit compiles without error"), OldReport.Errors.Num(), 0);
	TestEqual(TEXT("the move kit compiles without error"), NewReport.Errors.Num(), 0);

	// The rows: same commands, slots, priorities, ability and registry index
	if (!TestEqual(TEXT("same rows"), NewTable.Entries.Num(), OldTable.Entries.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < OldTable.Entries.Num(); ++Index)
	{
		const FGSTN_CompiledEntry& A = OldTable.Entries[Index];
		const FGSTN_CompiledEntry& B = NewTable.Entries[Index];
		TestTrue(*FString::Printf(TEXT("row %d: same command, slot, ability, registry index and priority"), Index), A.Command == B.Command && A.SlotIndex == B.SlotIndex
			&& A.Ability == B.Ability && A.TimelineIndex == B.TimelineIndex && A.Priority.Scores == B.Priority.Scores);
	}
	// The registry: the same (class, timeline) pairs in the same order; each new entry also names its move
	if (!TestEqual(TEXT("same registry size"), NewTable.Registry.Num(), OldTable.Registry.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < OldTable.Registry.Num(); ++Index)
	{
		const FGSTN_TimelineRegistryEntry& A = OldTable.Registry[Index];
		const FGSTN_TimelineRegistryEntry& B = NewTable.Registry[Index];
		TestTrue(*FString::Printf(TEXT("registry %d: same class and timeline"), Index), A.Ability == B.Ability && A.TimelineOverride == B.TimelineOverride);
		TestTrue(*FString::Printf(TEXT("registry %d: the old entry has no move, the new one names its move"), Index), A.Move.IsNull() && !B.Move.IsNull());
	}
	TestTrue(TEXT("a data-only move runs on UGSTN_GA_TimelineMove"), NewTable.Registry.Num() > 0 && NewTable.Registry[0].Ability == TimelineMovePath());
	TestTrue(TEXT("the same abilities are granted"), NewTable.GrantedAbilities == OldTable.GrantedAbilities);

	// The bytes: with the moves taken off, the move kit's table is the old kit's, byte for byte (a kit without moves keeps its bytes and checksum)
	FGSTN_CompiledBindingTable Stripped = NewTable;
	for (FGSTN_TimelineRegistryEntry& Entry : Stripped.Registry)
	{
		Entry.Move.Reset();
	}
	TArray<uint8> OldBytes;
	TArray<uint8> StrippedBytes;
	TArray<uint8> NewBytes;
	OldTable.WriteBytes(OldBytes);
	Stripped.WriteBytes(StrippedBytes);
	NewTable.WriteBytes(NewBytes);
	TestTrue(TEXT("without its moves the table is the old kit's, byte for byte"), StrippedBytes == OldBytes);
	TestTrue(TEXT("the moves are part of the table's bytes"), NewBytes != OldBytes);

	// The combat tables: the same timelines run, the same bindings point at the same entries, the moves are kept per entry
	const TStrongObjectPtr<UGSTN_CombatTableSet> OldSet = Old.Convert(OldTable);
	FGSTN_CompileReport ConvertReport;
	const TStrongObjectPtr<UGSTN_CombatTableSet> NewSet = New.Convert(NewTable, &ConvertReport);
	TestEqual(TEXT("the move kit converts without error"), ConvertReport.Errors.Num(), 0);
	if (!TestEqual(TEXT("same combat registry"), NewSet->TimelineRegistry.Num(), OldSet->TimelineRegistry.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < OldSet->TimelineRegistry.Num(); ++Index)
	{
		TestTrue(*FString::Printf(TEXT("entry %d: same class and the same frame data"), Index), OldSet->TimelineRegistry[Index] == NewSet->TimelineRegistry[Index]
			&& OldSet->GetTimelineData(Index) == NewSet->GetTimelineData(Index) && OldSet->TimelineTier[Index] == NewSet->TimelineTier[Index]);
	}
	TestTrue(TEXT("the bindings point at the same entries"), OldSet->BindingTimeline == NewSet->BindingTimeline);
	TestTrue(TEXT("the same reaction flags"), OldSet->BindingReaction == NewSet->BindingReaction);
	const int32 EntryJab1 = FindEntry(*NewSet, Jab1.Get(), MoveJab1.Get());
	const int32 EntryJab2 = FindEntry(*NewSet, Jab2.Get(), MoveJab2.Get());
	TestTrue(TEXT("each entry knows its move"), EntryJab1 != INDEX_NONE && EntryJab2 != INDEX_NONE && EntryJab1 != EntryJab2);
	TestTrue(TEXT("the old entries have none"), OldSet->GetMoveDefinition(0) == nullptr && OldSet->GetMoveDefinition(1) == nullptr);
	TestEqual(TEXT("a move is found by its asset"), NewSet->FindMoveEntryForMove(MoveJab2.Get()), EntryJab2);

	// Deterministic: compiled and converted again, the same bytes and checksum; the checksum tells the two kits apart (the move is data of the table)
	TArray<uint8> AgainBytes;
	New.Compile().WriteBytes(AgainBytes);
	TestTrue(TEXT("a second compile gives the same bytes"), AgainBytes == NewBytes);
	TestEqual(TEXT("and the same checksum"), New.Convert(New.Compile())->Checksum, NewSet->Checksum);
	TestNotEqual(TEXT("the move kit's checksum is its own"), NewSet->Checksum, OldSet->Checksum);
	TestEqual(TEXT("the old kit's checksum is stable"), Old.Convert(Old.Compile())->Checksum, OldSet->Checksum);

	// A move with a Behaviour runs on it, like the old binding of that class with the override
	TStrongObjectPtr<UGSTN_MoveDefinition> WithGraph(MakeMove(TEXT("MD_EqGraph"), { Jab1.Get() }, UGSTN_TestTimelineMove::StaticClass()));
	const FKit GraphKit({ MoveBinding(GSTNCommandTags::Strong_Neutral, WithGraph.Get()) });
	const FKit GraphOld({ ClassBinding(GSTNCommandTags::Strong_Neutral, UGSTN_TestTimelineMove::StaticClass(), Jab1.Get()) });
	const FGSTN_CompiledBindingTable GraphTable = GraphKit.Compile();
	const TArray<const FGSTN_CompiledEntry*> GraphRows = RowsOf(GraphTable, GSTNCommandTags::Strong_Neutral);
	TestTrue(TEXT("a move's Behaviour is the row's ability"), GraphRows.Num() == 1 && GraphRows[0]->Ability == FSoftObjectPath(UGSTN_TestTimelineMove::StaticClass()));
	const FGSTN_CompiledBindingTable GraphOldTable = GraphOld.Compile();
	const int32 GraphEntry = GraphTable.FindRegistryIndex(FSoftObjectPath(UGSTN_TestTimelineMove::StaticClass()), FSoftObjectPath(Jab1.Get()), FSoftObjectPath(WithGraph.Get()));
	TestTrue(TEXT("and the registry pair of the class binding"), GraphEntry != INDEX_NONE
		&& GraphOldTable.FindRegistryIndex(FSoftObjectPath(UGSTN_TestTimelineMove::StaticClass()), FSoftObjectPath(Jab1.Get())) == GraphEntry);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPMoveDefRegistryTest, "GSTNCombat.NP.MoveDefinition.VariantsPhasesReachable", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPMoveDefRegistryTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UGSTN_CombatTimeline> V1(MakeTimeline(TEXT("MdRegV1"), 30));
	TStrongObjectPtr<UGSTN_CombatTimeline> V2(MakeTimeline(TEXT("MdRegV2"), 34));
	TStrongObjectPtr<UGSTN_CombatTimeline> PhaseA(MakeTimeline(TEXT("MdRegPhaseA"), 10));
	TStrongObjectPtr<UGSTN_CombatTimeline> PhaseB(MakeTimeline(TEXT("MdRegPhaseB"), 12));
	TStrongObjectPtr<UGSTN_CombatTimeline> Reach(MakeTimeline(TEXT("MdRegReach"), 20));
	TStrongObjectPtr<UGSTN_CombatTimeline> StanceTl(MakeTimeline(TEXT("MdRegStance"), 16));
	TStrongObjectPtr<UGSTN_MoveDefinition> Main(MakeMove(TEXT("MD_RegMain"), { V1.Get(), V2.Get() }));
	TStrongObjectPtr<UGSTN_MoveDefinition> Reached(MakeMove(TEXT("MD_RegReached"), { Reach.Get() }));
	TStrongObjectPtr<UGSTN_MoveDefinition> StanceMove(MakeMove(TEXT("MD_RegStanceMove"), { StanceTl.Get() }));
	Main->Variants[0].Phases.Add(TEXT("B"), PhaseB.Get());
	Main->Variants[0].Phases.Add(TEXT("A"), PhaseA.Get());
	Main->ReachableMoves.Add(Reached.Get());
	// A cycle: the reached move reaches the main one back; the assembly visits each move once
	Reached->ReachableMoves.Add(Main.Get());
	Main->StanceMoves.Add(MoveBinding(GSTNCommandTags::Attack_Neutral, StanceMove.Get()));

	FKit Kit({ MoveBinding(GSTNCommandTags::Strong_Neutral, Main.Get()) });
	FGSTN_CompileReport Report;
	const FGSTN_CompiledBindingTable Table = Kit.Compile(&Report);
	TestEqual(TEXT("no error"), Report.Errors.Num(), 0);
	auto Has = [&Table](const UGSTN_CombatTimeline* Timeline, const UGSTN_MoveDefinition* Move)
	{
		return Table.FindRegistryIndex(TimelineMovePath(), FSoftObjectPath(Timeline), FSoftObjectPath(Move)) != INDEX_NONE;
	};
	TestTrue(TEXT("the active variant (the first: no Active Variant) is the bound row's entry"), Has(V1.Get(), Main.Get()) && !Has(V2.Get(), Main.Get()));
	TestTrue(TEXT("its phases enter the registry, on the move's Behaviour"), Has(PhaseA.Get(), Main.Get()) && Has(PhaseB.Get(), Main.Get()));
	TestTrue(TEXT("a reachable move enters with its timeline"), Has(Reach.Get(), Reached.Get()));
	TestTrue(TEXT("a stance move enters with its timeline"), Has(StanceTl.Get(), StanceMove.Get()));
	int32 MoveEntries = 0;
	for (const FGSTN_TimelineRegistryEntry& Entry : Table.Registry)
	{
		MoveEntries += Entry.Move.IsNull() ? 0 : 1;
	}
	TestEqual(TEXT("five entries of moves, the cycle visited once"), MoveEntries, 5);
	TestEqual(TEXT("one row of the move: phases, reachable and stance moves have no command of their own"), RowsOf(Table, GSTNCommandTags::Strong_Neutral).Num()
		+ RowsOf(Table, GSTNCommandTags::Attack_Neutral).Num(), 1);
	bool bSorted = true;
	for (int32 Index = 1; Index < Table.Registry.Num(); ++Index)
	{
		const FString Prev = Table.Registry[Index - 1].Ability.ToString() + TEXT("|") + Table.Registry[Index - 1].TimelineOverride.ToString();
		const FString Next = Table.Registry[Index].Ability.ToString() + TEXT("|") + Table.Registry[Index].TimelineOverride.ToString();
		bSorted &= Prev.Compare(Next, ESearchCase::CaseSensitive) < 0;
	}
	TestTrue(TEXT("the registry is sorted by path, phases included (their map order never reaches it)"), bSorted);
	TestTrue(TEXT("the shared Behaviour is granted"), Table.GrantedAbilities.Contains(TimelineMovePath()));

	// Deterministic, and the variant is data of the table: another active variant is another table
	TArray<uint8> First;
	TArray<uint8> Second;
	Table.WriteBytes(First);
	Kit.Compile().WriteBytes(Second);
	TestTrue(TEXT("a second compile gives the same bytes"), First == Second);
	Main->ActiveVariant = TEXT("v2");
	const FGSTN_CompiledBindingTable Switched = Kit.Compile();
	TestTrue(TEXT("Active Variant v2 binds the v2 timeline"), Switched.FindRegistryIndex(TimelineMovePath(), FSoftObjectPath(V2.Get()), FSoftObjectPath(Main.Get())) != INDEX_NONE
		&& Switched.FindRegistryIndex(TimelineMovePath(), FSoftObjectPath(V1.Get()), FSoftObjectPath(Main.Get())) == INDEX_NONE);
	TArray<uint8> SwitchedBytes;
	Switched.WriteBytes(SwitchedBytes);
	TestTrue(TEXT("and changes the table"), SwitchedBytes != First);
	Main->ActiveVariant = TEXT("nope");
	TestTrue(TEXT("an unknown Active Variant runs the first variant"), Kit.Compile().FindRegistryIndex(TimelineMovePath(), FSoftObjectPath(V1.Get()), FSoftObjectPath(Main.Get())) != INDEX_NONE);
	TArray<FText> Errors;
	TArray<FText> Warnings;
	Main->Validate(Errors, Warnings);
	TestTrue(TEXT("and the validator warns about it"), Errors.IsEmpty() && Warnings.Num() == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPMoveDefPerEntryDataTest, "GSTNCombat.NP.MoveDefinition.PerEntryData", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPMoveDefPerEntryDataTest::RunTest(const FString& Parameters)
{
	// Two data-only moves on the one shared class, with different cost, cooldown and tags: each entry reads its own move
	TStrongObjectPtr<UGSTN_CombatTimeline> Jab(MakeTimeline(TEXT("MdDataJab"), 30));
	TStrongObjectPtr<UGSTN_CombatTimeline> Spin(MakeTimeline(TEXT("MdDataSpin"), 40));
	TStrongObjectPtr<UGSTN_MoveDefinition> MoveJab(MakeMove(TEXT("MD_DataJab"), { Jab.Get() }));
	TStrongObjectPtr<UGSTN_MoveDefinition> MoveSpin(MakeMove(TEXT("MD_DataSpin"), { Spin.Get() }));
	MoveJab->MoveTags.AddTag(MoveTagJab);
	MoveJab->ActivationOwnedTags.AddTag(OwnedTag);
	MoveJab->CostEffect = UGameplayEffect::StaticClass();
	MoveSpin->MoveTags.AddTag(MoveTagSpin);
	MoveSpin->MoveTags.AddTag(GSTNCombatTags::Ability_IgnoreHitstunOnActivation);
	MoveSpin->ActivationBlockedTags.AddTag(BlockTag);
	MoveSpin->CooldownEffect = UGameplayEffect::StaticClass();
	FGSTN_MoveCosmeticsExt Cosmetics;
	Cosmetics.CosmeticWindows.AddDefaulted_GetRef().StartFrame = 7;
	MoveSpin->Extensions.Add(FInstancedStruct::Make(Cosmetics));

	const FKit Kit({ MoveBinding(GSTNCommandTags::Strong_Neutral, MoveJab.Get()), MoveBinding(GSTNCommandTags::Special_Neutral, MoveSpin.Get()) });
	const TStrongObjectPtr<UGSTN_CombatTableSet> Set = Kit.Convert(Kit.Compile());
	const int32 EntryJab = FindEntry(*Set, Jab.Get(), MoveJab.Get());
	const int32 EntrySpin = FindEntry(*Set, Spin.Get(), MoveSpin.Get());
	if (!TestTrue(TEXT("two entries"), EntryJab != INDEX_NONE && EntrySpin != INDEX_NONE))
	{
		return false;
	}
	TestTrue(TEXT("of one class"), Set->TimelineRegistry[EntryJab] == Set->TimelineRegistry[EntrySpin]);
	TestTrue(TEXT("each with its own cost and cooldown"), Set->GetMoveDefinition(EntryJab)->CostEffect && !Set->GetMoveDefinition(EntryJab)->CooldownEffect
		&& !Set->GetMoveDefinition(EntrySpin)->CostEffect && Set->GetMoveDefinition(EntrySpin)->CooldownEffect);

	// Identity: the entry's tags are the class's asset tags plus the move's (the move events, the hit descriptions, GetCurrentMoveTags read them)
	FGameplayTagContainer JabTags;
	FGameplayTagContainer SpinTags;
	Set->GetEntryTags(EntryJab, JabTags);
	Set->GetEntryTags(EntrySpin, SpinTags);
	TestTrue(TEXT("the jab entry carries the jab's tags and the class's"), JabTags.HasTagExact(MoveTagJab) && !JabTags.HasTagExact(MoveTagSpin)
		&& JabTags.HasTagExact(GSTNCombatTags::Ability_Timeline.GetTag()));
	TestTrue(TEXT("the spin entry carries the spin's"), SpinTags.HasTagExact(MoveTagSpin) && !SpinTags.HasTagExact(MoveTagJab));

	// Per binding: the reaction flags and the CommandExecuted event take the move's tags
	int32 BindingJab = INDEX_NONE;
	int32 BindingSpin = INDEX_NONE;
	for (int32 Binding = 0; Binding < Set->BindingTimeline.Num(); ++Binding)
	{
		BindingJab = Set->BindingTimeline[Binding] == EntryJab ? Binding : BindingJab;
		BindingSpin = Set->BindingTimeline[Binding] == EntrySpin ? Binding : BindingSpin;
	}
	if (!TestTrue(TEXT("both bound"), BindingJab != INDEX_NONE && BindingSpin != INDEX_NONE))
	{
		return false;
	}
	TestTrue(TEXT("only the spin may start in a hit reaction (its move says so)"), (Set->BindingReaction[BindingSpin] & UGSTN_CombatTableSet::ReactionIgnoresHitstun) != 0
		&& (Set->BindingReaction[BindingJab] & UGSTN_CombatTableSet::ReactionIgnoresHitstun) == 0);
	TestTrue(TEXT("the CommandExecuted event of each binding carries its move's tags"), Set->Table.Bindings[BindingJab].EventTags.HasTagExact(MoveTagJab)
		&& Set->Table.Bindings[BindingSpin].EventTags.HasTagExact(MoveTagSpin));

	// The move's own activation tags, checked on the entry that starts
	FGameplayTagContainer Owned;
	TestTrue(TEXT("nothing owned: the spin may start"), MoveSpin->AreActivationTagsMet(Owned));
	Owned.AddTag(BlockTag);
	FGameplayTagContainer Relevant;
	TestFalse(TEXT("its blocked tag stops it"), MoveSpin->AreActivationTagsMet(Owned, &Relevant));
	TestTrue(TEXT("and is reported"), Relevant.HasTagExact(BlockTag));
	TestTrue(TEXT("the jab ignores the spin's blocked tag"), MoveJab->AreActivationTagsMet(Owned));
	MoveJab->ActivationRequiredTags.AddTag(OwnedTag);
	TestFalse(TEXT("a required tag the owner lacks stops the jab"), MoveJab->AreActivationTagsMet(Owned));
	Owned.AddTag(OwnedTag);
	TestTrue(TEXT("and lets it start once owned"), MoveJab->AreActivationTagsMet(Owned));

	// Cosmetics: the spin's own windows, the jab's class's (none)
	TestEqual(TEXT("the spin plays its move's cosmetic windows"), UGSTN_MoveCosmeticsComponent::ResolveWindows(Set.Get(), EntrySpin, GetDefault<UGSTN_GA_BaseCombat>(Set->TimelineRegistry[EntrySpin])).Num(), 1);
	TestEqual(TEXT("the jab its class's"), UGSTN_MoveCosmeticsComponent::ResolveWindows(Set.Get(), EntryJab, GetDefault<UGSTN_GA_BaseCombat>(Set->TimelineRegistry[EntryJab])).Num(),
		GetDefault<UGSTN_GA_BaseCombat>(Set->TimelineRegistry[EntryJab])->CosmeticWindows.Num());

	// Two moves with the same class and the same timeline are still two entries (their costs differ)
	TStrongObjectPtr<UGSTN_MoveDefinition> Twin(MakeMove(TEXT("MD_DataTwin"), { Jab.Get() }));
	const FKit TwinKit({ MoveBinding(GSTNCommandTags::Strong_Neutral, MoveJab.Get()), MoveBinding(GSTNCommandTags::Attack_Neutral, Twin.Get()) });
	const TStrongObjectPtr<UGSTN_CombatTableSet> TwinSet = TwinKit.Convert(TwinKit.Compile());
	TestTrue(TEXT("one timeline, two moves, two entries"), FindEntry(*TwinSet, Jab.Get(), MoveJab.Get()) != FindEntry(*TwinSet, Jab.Get(), Twin.Get())
		&& FindEntry(*TwinSet, Jab.Get(), Twin.Get()) != INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPMoveDefFollowUpTest, "GSTNCombat.NP.MoveDefinition.FollowUpPerEntry", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPMoveDefFollowUpTest::RunTest(const FString& Parameters)
{
	// Two data-only moves whose timelines both follow up into "UGSTN_GA_TimelineMove": by class that is ambiguous (every data-only move runs on it).
	// Each move names its landing in Reachable Moves, so each entry follows up into its own
	UClass* Shared = UGSTN_GA_TimelineMove::StaticClass();
	TStrongObjectPtr<UGSTN_CombatTimeline> DiveA(MakeTimeline(TEXT("MdFuDiveA"), 20, Shared));
	TStrongObjectPtr<UGSTN_CombatTimeline> DiveB(MakeTimeline(TEXT("MdFuDiveB"), 22, Shared));
	TStrongObjectPtr<UGSTN_CombatTimeline> LandA(MakeTimeline(TEXT("MdFuLandA"), 8));
	TStrongObjectPtr<UGSTN_CombatTimeline> LandB(MakeTimeline(TEXT("MdFuLandB"), 9));
	TStrongObjectPtr<UGSTN_MoveDefinition> MoveLandA(MakeMove(TEXT("MD_FuLandA"), { LandA.Get() }));
	TStrongObjectPtr<UGSTN_MoveDefinition> MoveLandB(MakeMove(TEXT("MD_FuLandB"), { LandB.Get() }));
	TStrongObjectPtr<UGSTN_MoveDefinition> MoveDiveA(MakeMove(TEXT("MD_FuDiveA"), { DiveA.Get() }));
	TStrongObjectPtr<UGSTN_MoveDefinition> MoveDiveB(MakeMove(TEXT("MD_FuDiveB"), { DiveB.Get() }));
	MoveDiveA->ReachableMoves.Add(MoveLandA.Get());
	MoveDiveB->ReachableMoves.Add(MoveLandB.Get());

	const FKit Kit({ MoveBinding(GSTNCommandTags::Strong_Neutral, MoveDiveA.Get()), MoveBinding(GSTNCommandTags::Special_Neutral, MoveDiveB.Get()) });
	FGSTN_CompileReport Report;
	const TStrongObjectPtr<UGSTN_CombatTableSet> Set = Kit.Convert(Kit.Compile(), &Report);
	TestEqual(TEXT("no error"), Report.Errors.Num(), 0);
	const int32 EntryDiveA = FindEntry(*Set, DiveA.Get(), MoveDiveA.Get());
	const int32 EntryDiveB = FindEntry(*Set, DiveB.Get(), MoveDiveB.Get());
	const int32 EntryLandA = FindEntry(*Set, LandA.Get(), MoveLandA.Get());
	const int32 EntryLandB = FindEntry(*Set, LandB.Get(), MoveLandB.Get());
	TestTrue(TEXT("the landings entered the registry as reachable moves"), EntryLandA != INDEX_NONE && EntryLandB != INDEX_NONE);
	TestEqual(TEXT("dive A follows up into its own landing"), Set->FindFollowUpEntry(EntryDiveA), EntryLandA);
	TestEqual(TEXT("dive B into its own"), Set->FindFollowUpEntry(EntryDiveB), EntryLandB);
	TestEqual(TEXT("no class entry of the shared class was added for the follow-ups"), Set->TimelineRegistry.Num(), 4);

	// A kit of class bindings keeps the answer it had: the follow-up class's entry (the class default's, no move)
	TStrongObjectPtr<UGSTN_CombatTimeline> ClassDive(MakeTimeline(TEXT("MdFuClassDive"), 20, UGSTN_TestTimelineMove::StaticClass()));
	const FKit ClassKit({ ClassBinding(GSTNCommandTags::Strong_Neutral, UGSTN_GA_TimelineMove::StaticClass(), ClassDive.Get()) });
	const TStrongObjectPtr<UGSTN_CombatTableSet> ClassSet = ClassKit.Convert(ClassKit.Compile());
	const int32 ClassDiveEntry = FindEntry(*ClassSet, ClassDive.Get(), nullptr);
	const int32 ClassFollowUp = ClassSet->FindFollowUpEntry(ClassDiveEntry);
	TestTrue(TEXT("the class follow-up is registered by AppendFollowUps and found by class"), ClassFollowUp != INDEX_NONE
		&& ClassSet->TimelineRegistry[ClassFollowUp] == UGSTN_TestTimelineMove::StaticClass() && ClassSet->GetMoveDefinition(ClassFollowUp) == nullptr);
	TestEqual(TEXT("as FindMoveEntry finds it"), ClassFollowUp, ClassSet->FindMoveEntry(UGSTN_TestTimelineMove::StaticClass()));

	// By class, a move's entry is the class's only when the class has no entry without a move
	TestEqual(TEXT("the shared class, only moves: the first move's entry"), Set->FindMoveEntry(Shared), FMath::Min(FMath::Min(EntryDiveA, EntryDiveB), FMath::Min(EntryLandA, EntryLandB)));
	return true;
}

} // namespace GSTNMoveDefinitionTest

#endif
