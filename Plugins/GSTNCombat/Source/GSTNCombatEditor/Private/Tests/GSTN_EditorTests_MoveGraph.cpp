// Move-as-asset phase 2: the rules of a move asset against what the graph of its Behaviour asks of it (FGSTN_MoveGraphRules), pure: the graph's
// references are written by hand, so no Blueprint is compiled.

#include "Input/GSTN_CombatCommandTags.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Misc/AutomationTest.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "UObject/StrongObjectPtr.h"
#include "Validation/GSTN_MoveGraphRules.h"
#include "Validation/GSTN_ValidationReport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNMoveGraphTest
{
	// Any three valid tags stand for parameters (native tags cannot be declared in an editor module): the rules compare tags, not their roots
	FGameplayTag ParamTag(int32 Index)
	{
		const FGameplayTag Tags[] = { GSTNCommandTags::Attack_Neutral, GSTNCommandTags::Strong_Neutral, GSTNCommandTags::Special_Neutral };
		return Tags[Index];
	}

	int32 Count(const FGSTN_ValidationReport& Report, FName Code, EGSTN_Severity Severity)
	{
		int32 N = 0;
		for (const FGSTN_ValidationFinding& Finding : Report.Findings)
		{
			N += Finding.Code == Code && Finding.Severity == Severity ? 1 : 0;
		}
		return N;
	}

	UGSTN_MoveDefinition* MakeMove(const TCHAR* Name, UGSTN_CombatTimeline* Main)
	{
		UGSTN_MoveDefinition* Move = NewObject<UGSTN_MoveDefinition>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGSTN_MoveDefinition::StaticClass(), Name), RF_Transient);
		FGSTN_MoveVariant& Variant = Move->Variants.AddDefaulted_GetRef();
		Variant.Label = TEXT("v1");
		Variant.Timeline = Main;
		return Move;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_MoveGraphRulesTest, "GSTNCombat.Editor.MoveAsset.GraphRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_MoveGraphRulesTest::RunTest(const FString& Parameters)
{
	using namespace GSTNMoveGraphTest;
	const FGameplayTag ParamDeclared = ParamTag(0);
	const FGameplayTag ParamOverride = ParamTag(1);
	const FGameplayTag ParamMissing = ParamTag(2);
	TStrongObjectPtr<UGSTN_CombatTimeline> Main(NewObject<UGSTN_CombatTimeline>(GetTransientPackage()));
	TStrongObjectPtr<UGSTN_CombatTimeline> Charge(NewObject<UGSTN_CombatTimeline>(GetTransientPackage()));
	TStrongObjectPtr<UGSTN_MoveDefinition> Move(MakeMove(TEXT("MD_EdGraph"), Main.Get()));
	TStrongObjectPtr<UGSTN_MoveDefinition> Reached(MakeMove(TEXT("MD_EdGraphReached"), Main.Get()));
	TStrongObjectPtr<UGSTN_MoveDefinition> Stray(MakeMove(TEXT("MD_EdGraphStray"), Main.Get()));
	Move->Kind = EGSTN_MoveKind::Phased;
	Move->Variants[0].Phases.Add(TEXT("Carica"), Charge.Get());
	Move->Variants[0].ParameterOverrides.Add(ParamOverride, 2.f);
	Move->Parameters.Add(ParamDeclared, 30.f);
	FGSTN_MoveVariableDecl& Variable = Move->Variables.AddDefaulted_GetRef();
	Variable.Name = TEXT("Charged");
	Move->ReachableMoves.Add(Reached.Get());

	// What the graph asks and the move has: nothing to say
	FGSTN_MoveGraphRefs Good;
	Good.Phases = { TEXT("Carica") };
	Good.Params = { ParamDeclared, ParamOverride };
	Good.Variables = { TEXT("Charged") };
	Good.StartedMoves = { FSoftObjectPath(Reached.Get()) };
	FGSTN_ValidationReport Clean;
	FGSTN_MoveGraphRules::CheckMove(*Move, Good, Clean);
	TestEqual(TEXT("a graph that asks for what the move has: no finding"), Clean.Findings.Num(), 0);

	// What it lacks
	FGSTN_MoveGraphRefs Bad;
	Bad.Phases = { TEXT("RilascioPieno") };
	Bad.Params = { ParamMissing };
	Bad.Variables = { TEXT("Released") };
	Bad.StartedMoves = { FSoftObjectPath(Stray.Get()) };
	FGSTN_ValidationReport Report;
	FGSTN_MoveGraphRules::CheckMove(*Move, Bad, Report);
	TestEqual(TEXT("a phase the active variant lacks is an error"), Count(Report, TEXT("Move.PhaseMissing"), EGSTN_Severity::Error), 1);
	TestEqual(TEXT("an undeclared parameter is a warning"), Count(Report, TEXT("Move.ParamUndeclared"), EGSTN_Severity::Warning), 1);
	TestEqual(TEXT("an undeclared variable is an error"), Count(Report, TEXT("Move.VariableUndeclared"), EGSTN_Severity::Error), 1);
	TestEqual(TEXT("a started move not in Reachable Moves is an error"), Count(Report, TEXT("Move.NotReachable"), EGSTN_Severity::Error), 1);

	// The asset's own rules come through the same report: a stance with no way out
	Move->Kind = EGSTN_MoveKind::Stance;
	Move->StanceEnterPhase = NAME_None;
	Move->StanceLoopPhase = TEXT("Carica");
	FGSTN_ValidationReport Stance;
	FGSTN_MoveGraphRules::CheckMove(*Move, FGSTN_MoveGraphRefs(), Stance);
	TestEqual(TEXT("a stance with no way out is reported"), Count(Stance, TEXT("Move.Asset"), EGSTN_Severity::Error), 1);

	// A kit whose move starts a move the kit also binds: a warning (usually a cancel window)
	TMap<FSoftObjectPath, TArray<FSoftObjectPath>> Started;
	Started.Add(FSoftObjectPath(Move.Get()), { FSoftObjectPath(Reached.Get()) });
	FGSTN_ValidationReport Kit;
	FGSTN_MoveGraphRules::CheckKitStarts({ FSoftObjectPath(Move.Get()) }, Started, Kit);
	TestEqual(TEXT("a start of a move the kit does not bind: nothing"), Kit.Findings.Num(), 0);
	FGSTN_MoveGraphRules::CheckKitStarts({ FSoftObjectPath(Move.Get()), FSoftObjectPath(Reached.Get()) }, Started, Kit);
	TestEqual(TEXT("a start of a move the kit binds: a warning"), Count(Kit, TEXT("Move.StartOfBoundMove"), EGSTN_Severity::Warning), 1);
	return true;
}

#endif
