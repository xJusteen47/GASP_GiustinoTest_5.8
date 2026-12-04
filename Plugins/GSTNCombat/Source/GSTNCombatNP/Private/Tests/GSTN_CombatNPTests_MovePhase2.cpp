// Automation tests of move-as-asset phase 2 (the Blueprint nodes): phases played by name from the move asset, parameters with the variant's
// override, variables by name in the rollback slots, and the standard stance's rules (its commands before the kit's bindings, the pick of a
// stance move, its exits, the exit when hit). Pure: transient kits and moves through the real assembly, compiler and converter, and the rules
// split out of the abilities; the network scenario move_phase2 runs the abilities themselves.

#include "Abilities/GSTN_GA_StanceBase.h"
#include "Input/GSTN_CombatCommandTags.h"
#include "Input/GSTN_CombatSettings.h"
#include "Input/GSTN_InputSettings.h"
#include "Input/GSTN_StandardSlots.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Loadout/GSTN_CompiledBindingTable.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Misc/AutomationTest.h"
#include "NativeGameplayTags.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "Tests/GSTN_TimelinePlayTestTypes.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_NP_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// A named namespace: the unity build merges anonymous ones across test files
namespace GSTNMovePhase2Test
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ParamFrames, "Move.Param.NPPhase2Test.Frames", "Test-only tag of the GSTNCombatNP move phase 2 automation tests");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ParamMul, "Move.Param.NPPhase2Test.Mul", "Test-only tag of the GSTNCombatNP move phase 2 automation tests");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(StateGuard, "State.NPPhase2Test.Guard", "Test-only tag of the GSTNCombatNP move phase 2 automation tests");

	UGSTN_CombatTimeline* MakeTimeline(const TCHAR* Name, int32 TotalFrames)
	{
		UGSTN_CombatTimeline* Asset = NewObject<UGSTN_CombatTimeline>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGSTN_CombatTimeline::StaticClass(), Name), RF_Transient);
		Asset->Data.TotalFrames = TotalFrames;
		Asset->Data.FirstActionableFrame = TotalFrames - 2;
		return Asset;
	}

	UGSTN_MoveDefinition* MakeMove(const TCHAR* Name)
	{
		return NewObject<UGSTN_MoveDefinition>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGSTN_MoveDefinition::StaticClass(), Name), RF_Transient);
	}

	FGSTN_MoveVariant& AddVariant(UGSTN_MoveDefinition& Move, FName Label, UGSTN_CombatTimeline* Main)
	{
		FGSTN_MoveVariant& Variant = Move.Variants.AddDefaulted_GetRef();
		Variant.Label = Label;
		Variant.Timeline = Main;
		return Variant;
	}

	/** A kit in memory with the standard slots, compiled and converted through the real assembly, compiler and converter */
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

		TStrongObjectPtr<UGSTN_CombatTableSet> Build(FGSTN_CompileReport* Report = nullptr) const
		{
			FGSTN_ResolvedLoadout Resolved;
			Resolved.Kit = Kit.Get();
			FGSTN_CompileInput CompileInput;
			FGSTN_LoadoutAssembly::BuildCompileInput(Resolved, 2, CompileInput);
			const FGSTN_CompiledBindingTable Compiled = FGSTN_BindingTableCompiler::Compile(CompileInput, *Input, Report);
			FGSTN_CombatTableConvertInput ConvertInput([](const FSoftObjectPath& Path) { return TSoftClassPtr<UObject>(Path).LoadSynchronous(); });
			ConvertInput.LoadTimeline = [](const FSoftObjectPath& Path) { return Cast<UGSTN_CombatTimeline>(Path.ResolveObject()); };
			ConvertInput.LoadMove = [](const FSoftObjectPath& Path) { return Cast<UGSTN_MoveDefinition>(Path.ResolveObject()); };
			ConvertInput.InputSettings = Input.Get();
			ConvertInput.CombatSettings = Combat.Get();
			return TStrongObjectPtr<UGSTN_CombatTableSet>(FGSTN_CombatTableConverter::Convert(GetTransientPackage(), Compiled, ConvertInput, Report));
		}
	};

	FGSTN_AbilityBinding MoveBinding(const FGameplayTag& Command, UGSTN_MoveDefinition* Move)
	{
		FGSTN_AbilityBinding Binding;
		Binding.Command = Command;
		Binding.Move = Move;
		return Binding;
	}

	/** The binding of a command in a set, INDEX_NONE when none */
	int32 FindBinding(const UGSTN_CombatTableSet& Set, const FGameplayTag& Command)
	{
		const int32 CommandIndex = Set.Table.FindCommand(Command);
		for (int32 Binding = 0; Binding < Set.Table.Bindings.Num(); ++Binding)
		{
			if (Set.Table.Bindings[Binding].CommandIndex == CommandIndex)
			{
				return Binding;
			}
		}
		return INDEX_NONE;
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPPhase2PhasesTest, "GSTNCombat.NP.MovePhase2.PhasesByName", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPPhase2PhasesTest::RunTest(const FString& Parameters)
{
	// A phased move on a host: the graph plays its phases by name, never by timeline; the host's binding still knows the move
	TStrongObjectPtr<UGSTN_CombatTimeline> Main(MakeTimeline(TEXT("P2Main"), 10));
	TStrongObjectPtr<UGSTN_CombatTimeline> Charge(MakeTimeline(TEXT("P2Charge"), 60));
	TStrongObjectPtr<UGSTN_CombatTimeline> Release(MakeTimeline(TEXT("P2Release"), 20));
	TStrongObjectPtr<UGSTN_CombatTimeline> OtherRelease(MakeTimeline(TEXT("P2OtherRelease"), 24));
	TStrongObjectPtr<UGSTN_MoveDefinition> Move(MakeMove(TEXT("MD_P2Charge")));
	Move->Kind = EGSTN_MoveKind::Phased;
	Move->Behaviour = TSoftClassPtr<UGameplayAbility>(UGSTN_TestTimelineHost::StaticClass());
	FGSTN_MoveVariant& Variant = AddVariant(*Move, TEXT("v1"), Main.Get());
	Variant.Phases.Add(TEXT("Carica"), Charge.Get());
	Variant.Phases.Add(TEXT("Rilascio"), Release.Get());
	// The same host serves another move with its own release
	TStrongObjectPtr<UGSTN_MoveDefinition> Other(MakeMove(TEXT("MD_P2Other")));
	Other->Kind = EGSTN_MoveKind::Phased;
	Other->Behaviour = Move->Behaviour;
	AddVariant(*Other, TEXT("v1"), Main.Get()).Phases.Add(TEXT("Rilascio"), OtherRelease.Get());

	const FKit Kit({ MoveBinding(GSTNCommandTags::Strong_Neutral, Move.Get()), MoveBinding(GSTNCommandTags::Special_Neutral, Other.Get()) });
	FGSTN_CompileReport Report;
	const TStrongObjectPtr<UGSTN_CombatTableSet> Set = Kit.Build(&Report);
	TestEqual(TEXT("no error"), Report.Errors.Num(), 0);
	UClass* Host = UGSTN_TestTimelineHost::StaticClass();
	const int32 ChargeEntry = Set->FindPhaseEntry(Host, Move.Get(), TEXT("Carica"));
	const int32 ReleaseEntry = Set->FindPhaseEntry(Host, Move.Get(), TEXT("Rilascio"));
	const int32 OtherReleaseEntry = Set->FindPhaseEntry(Host, Other.Get(), TEXT("Rilascio"));
	TestTrue(TEXT("each phase of the move has its entry"), ChargeEntry != INDEX_NONE && ReleaseEntry != INDEX_NONE && ChargeEntry != ReleaseEntry);
	TestTrue(TEXT("on the move's timeline for that phase"), Set->GetTimelineData(ChargeEntry) == &Charge->Data && Set->GetTimelineData(ReleaseEntry) == &Release->Data);
	TestTrue(TEXT("one class, two moves: the same phase name is each move's own"), OtherReleaseEntry != INDEX_NONE && Set->GetTimelineData(OtherReleaseEntry) == &OtherRelease->Data);
	TestTrue(TEXT("phase None is the variant's main timeline"), Set->FindPhaseEntry(Host, Move.Get(), NAME_None) != INDEX_NONE);
	TestEqual(TEXT("a phase the variant lacks has no entry"), Set->FindPhaseEntry(Host, Move.Get(), TEXT("Nope")), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("another class does not play the move's phases"), Set->FindPhaseEntry(UGSTN_TestTimelineMove::StaticClass(), Move.Get(), TEXT("Carica")), static_cast<int32>(INDEX_NONE));

	// The host's binding is a plain ability (it plays nothing on activation) but keeps its move: the activation finds it
	const int32 Binding = FindBinding(*Set, GSTNCommandTags::Strong_Neutral);
	if (TestTrue(TEXT("the move is bound"), Binding != INDEX_NONE))
	{
		TestEqual(TEXT("a host binding starts no timeline"), static_cast<int32>(Set->BindingTimeline[Binding]), static_cast<int32>(INDEX_NONE));
		TestTrue(TEXT("but names its move's entry"), Set->GetMoveDefinition(Set->GetBindingMoveEntry(Binding)) == Move.Get());
	}
	TestTrue(TEXT("the moves are bound by the kit"), Set->IsMoveBound(Move.Get()) && Set->IsMoveBound(Other.Get()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPPhase2ParamsTest, "GSTNCombat.NP.MovePhase2.ParamsAndVariables", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPPhase2ParamsTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UGSTN_CombatTimeline> Main(MakeTimeline(TEXT("P2PMain"), 10));
	TStrongObjectPtr<UGSTN_MoveDefinition> Move(MakeMove(TEXT("MD_P2Params")));
	AddVariant(*Move, TEXT("v1"), Main.Get());
	AddVariant(*Move, TEXT("v2"), Main.Get()).ParameterOverrides.Add(ParamFrames, 45.f);
	Move->Parameters.Add(ParamFrames, 30.f);
	Move->Parameters.Add(ParamMul, 1.4f);

	// Parameters: the move's value, the active variant's override, the fallback
	TestEqual(TEXT("v1 (active by default) reads the move's value"), Move->GetParameter(ParamFrames), 30.f);
	Move->ActiveVariant = TEXT("v2");
	TestEqual(TEXT("v2 overrides it"), Move->GetParameter(ParamFrames), 45.f);
	TestEqual(TEXT("and keeps the values it does not override"), Move->GetParameter(ParamMul), 1.4f);
	TestEqual(TEXT("a variant asked by label"), Move->GetParameter(ParamFrames, TEXT("v1")), 30.f);
	TestEqual(TEXT("an undeclared parameter gives the fallback"), Move->GetParameter(StateGuard, NAME_None, -1.f), -1.f);

	// Variables: the n-th Int is Int slot n, the n-th Bool is bit n, in declaration order; the slots are the ability's rollback slots
	auto Declare = [&Move](FName Name, EGSTN_MoveVariableType Type)
	{
		FGSTN_MoveVariableDecl& Variable = Move->Variables.AddDefaulted_GetRef();
		Variable.Name = Name;
		Variable.Type = Type;
	};
	Declare(TEXT("Charged"), EGSTN_MoveVariableType::Int);
	Declare(TEXT("Released"), EGSTN_MoveVariableType::Bool);
	Declare(TEXT("Hits"), EGSTN_MoveVariableType::Int);
	EGSTN_MoveVariableType Type = EGSTN_MoveVariableType::Bool;
	int32 Slot = INDEX_NONE;
	TestTrue(TEXT("Charged is Int slot 0"), Move->FindVariable(TEXT("Charged"), Type, Slot) && Type == EGSTN_MoveVariableType::Int && Slot == 0);
	TestTrue(TEXT("Released is Bool bit 0"), Move->FindVariable(TEXT("Released"), Type, Slot) && Type == EGSTN_MoveVariableType::Bool && Slot == 0);
	TestTrue(TEXT("Hits is Int slot 1"), Move->FindVariable(TEXT("Hits"), Type, Slot) && Type == EGSTN_MoveVariableType::Int && Slot == 1);
	TestFalse(TEXT("an undeclared name has no slot"), Move->FindVariable(TEXT("Nope"), Type, Slot));
	TestEqual(TEXT("the slots fit the ability's rollback slots"), UGSTN_MoveDefinition::MaxIntVariables, UGSTN_GA_BaseCombat::MaxMoveIntSlots);
	TestEqual(TEXT("the bools too"), UGSTN_MoveDefinition::MaxBoolVariables, UGSTN_GA_BaseCombat::MaxMoveBoolSlots);

	TArray<FText> Errors;
	TArray<FText> Warnings;
	Move->Validate(Errors, Warnings);
	TestEqual(TEXT("a valid declaration"), Errors.Num(), 0);
	Declare(TEXT("A"), EGSTN_MoveVariableType::Int);
	Declare(TEXT("B"), EGSTN_MoveVariableType::Int);
	Declare(TEXT("C"), EGSTN_MoveVariableType::Int);
	TestFalse(TEXT("the fifth Int has no slot"), Move->FindVariable(TEXT("C"), Type, Slot));
	Errors.Reset();
	Move->Validate(Errors, Warnings);
	TestEqual(TEXT("the validator caps the Int variables"), Errors.Num(), 1);
	Declare(TEXT("Hits"), EGSTN_MoveVariableType::Bool);
	Errors.Reset();
	Move->Validate(Errors, Warnings);
	TestEqual(TEXT("and refuses a name twice"), Errors.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPPhase2StanceTest, "GSTNCombat.NP.MovePhase2.StanceRules", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPPhase2StanceTest::RunTest(const FString& Parameters)
{
	// Its commands before the kit's bindings, only while the stance is in force
	const int32 Own[] = { 4, 9 };
	TestTrue(TEXT("a stance command is claimed in the stance"), FGSTN_StanceRules::ClaimsCommand(true, Own, 9));
	TestFalse(TEXT("another command stays the kit's"), FGSTN_StanceRules::ClaimsCommand(true, Own, 5));
	TestFalse(TEXT("out of the stance nothing is claimed"), FGSTN_StanceRules::ClaimsCommand(false, Own, 4));
	TestFalse(TEXT("a command the table lacks is never claimed"), FGSTN_StanceRules::ClaimsCommand(true, Own, INDEX_NONE));

	// The pick: the first row, in the order of Stance Moves, entered and with its requirements
	FGSTN_StanceRules::FCandidate Rows[3];
	TestEqual(TEXT("nothing entered: no move"), FGSTN_StanceRules::PickStanceMove(Rows), static_cast<int32>(INDEX_NONE));
	Rows[1] = { true, false };
	Rows[2] = { true, true };
	TestEqual(TEXT("a row whose requirements fail is skipped"), FGSTN_StanceRules::PickStanceMove(Rows), 2);
	Rows[0] = { true, true };
	TestEqual(TEXT("the first row wins"), FGSTN_StanceRules::PickStanceMove(Rows), 0);
	FGSTN_TagRequirements Requirements;
	Requirements.RequireTags.AddTag(StateGuard);
	FGameplayTagContainer Owned;
	TestFalse(TEXT("a required tag missing"), FGSTN_StanceRules::AreRequirementsMet(Requirements, Owned));
	Owned.AddTag(StateGuard);
	TestTrue(TEXT("present"), FGSTN_StanceRules::AreRequirementsMet(Requirements, Owned));
	Requirements.IgnoreTags.AddTag(StateGuard);
	TestFalse(TEXT("an ignored tag present"), FGSTN_StanceRules::AreRequirementsMet(Requirements, Owned));

	// Exits: the time limit on the combat clock (0 = none), the exit when hit (default on, a stance may say no), any other cut ends it
	TestFalse(TEXT("no limit"), FGSTN_StanceRules::IsTimeOver(100, 1000, 0));
	TestFalse(TEXT("119 of 120 frames"), FGSTN_StanceRules::IsTimeOver(100, 219, 120));
	TestTrue(TEXT("120 of 120 frames"), FGSTN_StanceRules::IsTimeOver(100, 220, 120));
	TestTrue(TEXT("hit, Exit When Hit on: ends"), FGSTN_StanceRules::ShouldEndAfterCut(true, true));
	TestFalse(TEXT("hit, Exit When Hit off: stays"), FGSTN_StanceRules::ShouldEndAfterCut(false, true));
	TestTrue(TEXT("cut by anything else: ends, whatever it says"), FGSTN_StanceRules::ShouldEndAfterCut(false, false));
	TestTrue(TEXT("the default of a move asset is to exit when hit"), GetDefault<UGSTN_MoveDefinition>()->bStanceExitWhenHit);

	// The validator: a stance needs a way out and the phases it plays
	TStrongObjectPtr<UGSTN_CombatTimeline> Main(MakeTimeline(TEXT("P2SMain"), 10));
	TStrongObjectPtr<UGSTN_CombatTimeline> Loop(MakeTimeline(TEXT("P2SLoop"), 30));
	TStrongObjectPtr<UGSTN_MoveDefinition> Stance(MakeMove(TEXT("MD_P2Stance")));
	Stance->Kind = EGSTN_MoveKind::Stance;
	FGSTN_MoveVariant& Variant = AddVariant(*Stance, TEXT("v1"), Main.Get());
	Variant.Phases.Add(TEXT("Loop"), Loop.Get());
	Stance->StanceEnterPhase = NAME_None;
	TArray<FText> Errors;
	TArray<FText> Warnings;
	Stance->Validate(Errors, Warnings);
	TestEqual(TEXT("a stance with no way out is an error"), Errors.Num(), 1);
	Stance->bStanceExitOnRelease = true;
	Errors.Reset();
	Stance->Validate(Errors, Warnings);
	TestEqual(TEXT("exit on release is a way out"), Errors.Num(), 0);
	Stance->StanceEnterPhase = TEXT("Entra");
	Errors.Reset();
	Stance->Validate(Errors, Warnings);
	TestEqual(TEXT("an entry phase the variant lacks is an error"), Errors.Num(), 1);
	TestTrue(TEXT("Stance Base is a host, and a cut phase does not end it by itself"), !GetDefault<UGSTN_GA_StanceBase>()->bPlayTimelineOnActivation
		&& !GetDefault<UGSTN_GA_StanceBase>()->bEndWhenTimelineInterrupted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPPhase2StanceMovesTest, "GSTNCombat.NP.MovePhase2.StanceMovesInRegistry", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPPhase2StanceMovesTest::RunTest(const FString& Parameters)
{
	// A stance bound to Special with a counter on Attack: the counter enters the registry (Start Combat Move by asset finds it) without a row of
	// its own; the kit's own Attack binding stays (the stance claims the command only while it is in force)
	TStrongObjectPtr<UGSTN_CombatTimeline> Main(MakeTimeline(TEXT("P2RMain"), 10));
	TStrongObjectPtr<UGSTN_CombatTimeline> Enter(MakeTimeline(TEXT("P2REnter"), 8));
	TStrongObjectPtr<UGSTN_CombatTimeline> Loop(MakeTimeline(TEXT("P2RLoop"), 30));
	TStrongObjectPtr<UGSTN_CombatTimeline> CounterTl(MakeTimeline(TEXT("P2RCounter"), 24));
	TStrongObjectPtr<UGSTN_CombatTimeline> JabTl(MakeTimeline(TEXT("P2RJab"), 20));
	TStrongObjectPtr<UGSTN_MoveDefinition> Counter(MakeMove(TEXT("MD_P2Counter")));
	AddVariant(*Counter, TEXT("v1"), CounterTl.Get());
	TStrongObjectPtr<UGSTN_MoveDefinition> Jab(MakeMove(TEXT("MD_P2Jab")));
	AddVariant(*Jab, TEXT("v1"), JabTl.Get());
	TStrongObjectPtr<UGSTN_MoveDefinition> Stance(MakeMove(TEXT("MD_P2RStance")));
	Stance->Kind = EGSTN_MoveKind::Stance;
	Stance->Behaviour = TSoftClassPtr<UGameplayAbility>(UGSTN_GA_StanceBase::StaticClass());
	FGSTN_MoveVariant& Variant = AddVariant(*Stance, TEXT("v1"), Main.Get());
	Variant.Phases.Add(TEXT("Entra"), Enter.Get());
	Variant.Phases.Add(TEXT("Loop"), Loop.Get());
	Stance->StanceMoves.Add(MoveBinding(GSTNCommandTags::Attack_Neutral, Counter.Get()));

	const FKit Kit({ MoveBinding(GSTNCommandTags::Special_Neutral, Stance.Get()), MoveBinding(GSTNCommandTags::Attack_Neutral, Jab.Get()) });
	FGSTN_CompileReport Report;
	const TStrongObjectPtr<UGSTN_CombatTableSet> Set = Kit.Build(&Report);
	TestEqual(TEXT("no error"), Report.Errors.Num(), 0);
	TestTrue(TEXT("the counter is in the registry"), Set->FindMoveEntryForMove(Counter.Get()) != INDEX_NONE);
	TestFalse(TEXT("but not bound to a command (it is the stance's)"), Set->IsMoveBound(Counter.Get()));
	TestTrue(TEXT("the kit's Attack stays bound to its own move"), Set->IsMoveBound(Jab.Get()));
	UClass* StanceClass = UGSTN_GA_StanceBase::StaticClass();
	TestTrue(TEXT("the stance's phases are played by name"), Set->FindPhaseEntry(StanceClass, Stance.Get(), TEXT("Entra")) != INDEX_NONE
		&& Set->FindPhaseEntry(StanceClass, Stance.Get(), TEXT("Loop")) != INDEX_NONE);
	TArray<FText> Errors;
	TArray<FText> Warnings;
	Stance->Validate(Errors, Warnings);
	TestEqual(TEXT("a stance with a stance move has a way out"), Errors.Num(), 0);
	return true;
}

} // namespace GSTNMovePhase2Test

#endif
