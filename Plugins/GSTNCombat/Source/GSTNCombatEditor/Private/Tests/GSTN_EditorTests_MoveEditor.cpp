// Move-as-asset phase 3: the move editor's operations without a window. The factory's move assets (each template), the variant operations
// (duplicate, make active, state, approve with the hash), the approval check and the read-only model, the Kind / approval / draft rules of the
// validator, and the menu and compile check of Get Move Param. Every asset is made in a /Temp package of its own and let go at the end.

#include "Abilities/GSTN_GA_BaseCombat.h"
#include "Abilities/GSTN_GA_StanceBase.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Graph/GSTN_MoveGraphAuthoring.h"
#include "Graph/GSTN_MoveParamPins.h"
#include "Input/GSTN_CombatCommandTags.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Moves/GSTN_CombatMoveAuthoring.h"
#include "Moves/GSTN_MoveVariantOps.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "Timeline/GSTN_TimelineEditContext.h"
#include "Timeline/GSTN_TimelineEditorModel.h"
#include "Timeline/GSTN_TimelineEditorToolkit.h"
#include "Framework/Application/SlateApplication.h"
#include "Editor.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#include "Validation/GSTN_MoveGraphRules.h"
#include "Validation/GSTN_ValidationReport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNMoveEditorTest
{
	/** A /Temp folder of its own, so two runs never share a name */
	FString MakeRoot()
	{
		return FString::Printf(TEXT("/Temp/GSTNMoveEd_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	}

	/** Lets go of everything made under Root: no longer standalone or public, packages clean, so the editor does not offer to save them */
	void Release(const FString& Root)
	{
		for (TObjectIterator<UObject> It; It; ++It)
		{
			UPackage* Package = It->GetOutermost();
			if (Package && Package->GetName().StartsWith(Root))
			{
				It->ClearFlags(RF_Standalone | RF_Public);
				Package->ClearDirtyFlag();
			}
		}
	}

	UGSTN_MoveDefinition* MakeMove(const FString& Root, const TCHAR* Name, const FGSTN_NewMoveAssetOptions& Options, FString& OutReport, FString& OutError)
	{
		UPackage* Package = CreatePackage(*(Root / Name));
		return UGSTN_CombatMoveAuthoring::CreateMoveAssetIn(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional, Options, OutReport, OutError);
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

	bool IsHost(const UClass* Class)
	{
		const UGSTN_GA_BaseCombat* Defaults = Class ? Cast<UGSTN_GA_BaseCombat>(Class->GetDefaultObject()) : nullptr;
		return Defaults && Defaults->IsHost();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_MoveAssetFactoryTest, "GSTNCombat.Editor.MoveAsset.Factory", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_MoveAssetFactoryTest::RunTest(const FString& Parameters)
{
	using namespace GSTNMoveEditorTest;
	const FString Root = MakeRoot();
	FString Report;
	FString Error;

	// Colpo: data only, no class, v1 in Bozza and active, the strike timeline
	FGSTN_NewMoveAssetOptions Strike;
	UGSTN_MoveDefinition* Data = MakeMove(Root, TEXT("MD_EdStrike"), Strike, Report, Error);
	if (!TestNotNull(TEXT("the data move is made: ") + Error, Data))
	{
		Release(Root);
		return false;
	}
	TestEqual(TEXT("Colpo is Kind Data"), Data->Kind, EGSTN_MoveKind::Data);
	TestTrue(TEXT("a data move has no class of its own"), Data->Behaviour.IsNull());
	TestEqual(TEXT("one variant"), Data->Variants.Num(), 1);
	TestEqual(TEXT("named v1"), Data->Variants[0].Label, FName(TEXT("v1")));
	TestEqual(TEXT("in Bozza"), Data->Variants[0].State, EGSTN_MoveVariantState::Draft);
	TestEqual(TEXT("and active"), Data->ActiveVariant, FName(TEXT("v1")));
	const UGSTN_CombatTimeline* StrikeTimeline = Data->Variants[0].Timeline.Get();
	TestTrue(TEXT("its timeline TL_EdStrike_v1 is next to it"), StrikeTimeline && StrikeTimeline->GetName() == TEXT("TL_EdStrike_v1") && StrikeTimeline->GetOutermost()->GetName().StartsWith(Root));
	TestTrue(TEXT("with the strike's hitbox track"), StrikeTimeline && StrikeTimeline->Data.Tracks.Num() == 1 && StrikeTimeline->Data.TotalFrames == 30);
	TestTrue(TEXT("no phase"), Data->Variants[0].Phases.IsEmpty());

	// Con grafo: a new Blueprint child of the combat ability that plays its timeline on activation
	FGSTN_NewMoveAssetOptions Graph;
	Graph.Template = EGSTN_MoveAssetTemplate::WithGraph;
	UGSTN_MoveDefinition* WithGraph = MakeMove(Root, TEXT("MD_EdGraph"), Graph, Report, Error);
	TestNotNull(TEXT("the graph move is made: ") + Error, WithGraph);
	if (WithGraph)
	{
		const UClass* Class = WithGraph->Behaviour.Get();
		TestEqual(TEXT("Con grafo is Kind WithGraph"), WithGraph->Kind, EGSTN_MoveKind::WithGraph);
		TestTrue(TEXT("its class GA_EdGraph derives from the combat ability"), Class && Class->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()) && Class->GetName().StartsWith(TEXT("GA_EdGraph")));
		TestTrue(TEXT("and is a Blueprint next to the move"), Class && Cast<UBlueprint>(Class->ClassGeneratedBy) && Class->GetOutermost()->GetName().StartsWith(Root));
		TestFalse(TEXT("a graph move plays its own timeline (not a host)"), IsHost(Class));
	}

	// A fasi: a host class and one timeline per phase
	FGSTN_NewMoveAssetOptions Phased;
	Phased.Template = EGSTN_MoveAssetTemplate::Phased;
	UGSTN_MoveDefinition* PhasedMove = MakeMove(Root, TEXT("MD_EdPhased"), Phased, Report, Error);
	TestNotNull(TEXT("the phased move is made: ") + Error, PhasedMove);
	if (PhasedMove)
	{
		TestEqual(TEXT("A fasi is Kind Phased"), PhasedMove->Kind, EGSTN_MoveKind::Phased);
		TestTrue(TEXT("its class is a host"), IsHost(PhasedMove->Behaviour.Get()));
		const TMap<FName, TSoftObjectPtr<UGSTN_CombatTimeline>>& Phases = PhasedMove->Variants[0].Phases;
		TestTrue(TEXT("phases Carica and Rilascio, each with a timeline"), Phases.Num() == 2 && Phases.Contains(TEXT("Carica")) && Phases.Contains(TEXT("Rilascio"))
			&& Phases.FindChecked(TEXT("Carica")).Get() && Phases.FindChecked(TEXT("Rilascio")).Get() && Phases.FindChecked(TEXT("Carica")).Get() != Phases.FindChecked(TEXT("Rilascio")).Get());
	}

	// Stance: a child of the stance base, Entra and Loop, a way out
	FGSTN_NewMoveAssetOptions Stance;
	Stance.Template = EGSTN_MoveAssetTemplate::Stance;
	UGSTN_MoveDefinition* StanceMove = MakeMove(Root, TEXT("MD_EdStance"), Stance, Report, Error);
	TestNotNull(TEXT("the stance move is made: ") + Error, StanceMove);
	if (StanceMove)
	{
		TestEqual(TEXT("Stance is Kind Stance"), StanceMove->Kind, EGSTN_MoveKind::Stance);
		const UClass* Class = StanceMove->Behaviour.Get();
		TestTrue(TEXT("its class derives from GSTN_GA_StanceBase"), Class && Class->IsChildOf(UGSTN_GA_StanceBase::StaticClass()));
		TestTrue(TEXT("phases Entra and Loop"), StanceMove->Variants[0].Phases.Contains(StanceMove->StanceEnterPhase) && StanceMove->Variants[0].Phases.Contains(StanceMove->StanceLoopPhase));
		TestTrue(TEXT("it can leave the stance"), StanceMove->HasStanceExit());
		FGSTN_ValidationReport Rules;
		FGSTN_MoveGraphRules::CheckKindAndApprovals(*StanceMove, Class, Rules);
		TestEqual(TEXT("the made stance passes the Kind rules"), Rules.Findings.Num(), 0);
		TArray<FText> Errors;
		TArray<FText> Warnings;
		StanceMove->Validate(Errors, Warnings);
		TestEqual(TEXT("and its own validation"), Errors.Num(), 0);
	}

	// Reuse: an existing class is named, no new Blueprint
	FGSTN_NewMoveAssetOptions Reuse;
	Reuse.Template = EGSTN_MoveAssetTemplate::WithGraph;
	Reuse.ExistingBehaviour = UGSTN_GA_BaseCombat::StaticClass();
	UGSTN_MoveDefinition* Reused = MakeMove(Root, TEXT("MD_EdReuse"), Reuse, Report, Error);
	TestTrue(TEXT("a move can reuse a class"), Reused && Reused->Behaviour.Get() == UGSTN_GA_BaseCombat::StaticClass());
	TestNull(TEXT("and no GA_EdReuse is made"), FindObject<UPackage>(nullptr, *(Root / TEXT("GA_EdReuse"))));

	Release(Root);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_MoveVariantOpsTest, "GSTNCombat.Editor.MoveAsset.Variants", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_MoveVariantOpsTest::RunTest(const FString& Parameters)
{
	using namespace GSTNMoveEditorTest;
	using Ops = FGSTN_MoveVariantOps;
	TestEqual(TEXT("a copy drops the source label"), Ops::MakeTimelineCopyName(TEXT("TL_Jab_v1"), TEXT("v1"), TEXT("v2")), FString(TEXT("TL_Jab_v2")));
	TestEqual(TEXT("and adds the new one"), Ops::MakeTimelineCopyName(TEXT("TL_Jab"), TEXT("v9"), TEXT("v10")), FString(TEXT("TL_Jab_v10")));

	const FString Root = MakeRoot();
	FString Report;
	FString Error;
	FGSTN_NewMoveAssetOptions Options;
	Options.Template = EGSTN_MoveAssetTemplate::Phased;
	Options.ExistingBehaviour = UGSTN_GA_BaseCombat::StaticClass();
	Options.PhaseNames = { TEXT("Carica") };
	UGSTN_MoveDefinition* Move = MakeMove(Root, TEXT("MD_EdVariants"), Options, Report, Error);
	if (!TestNotNull(TEXT("the move is made: ") + Error, Move))
	{
		Release(Root);
		return false;
	}
	UGSTN_CombatTimeline* V1Main = Move->Variants[0].Timeline.Get();
	UGSTN_CombatTimeline* V1Phase = Move->Variants[0].Phases.FindChecked(TEXT("Carica")).Get();

	// The hash: the bake's description plus the data, deterministic, and sensitive to a change of the data
	const FString Hash = Ops::HashTimeline(V1Main->Data);
	TestEqual(TEXT("the hash is 8 hex digits"), Hash.Len(), 8);
	TestEqual(TEXT("the same data hashes the same"), Ops::HashTimeline(V1Main->Data), Hash);
	FGSTN_CombatTimelineData Changed = V1Main->Data;
	Changed.FirstActionableFrame += 1;
	TestNotEqual(TEXT("a changed frame changes it"), Ops::HashTimeline(Changed), Hash);
	TestEqual(TEXT("a Draft needs no approval check"), Ops::CheckApproval(Move->Variants[0]), EGSTN_ApprovalCheck::NotApproved);

	// The frame data of the compare strip
	const FGSTN_VariantFrameData Frames = Ops::GetFrameData(Move->Variants[0]);
	TestTrue(TEXT("the frame data reads the main timeline"), Frames.bHasTimeline && Frames.Total == 30 && Frames.FirstActionable == 24);
	TestTrue(TEXT("and a phase"), Ops::GetFrameData(Move->Variants[0], TEXT("Carica")).bHasTimeline);
	TestFalse(TEXT("a phase it does not have reads nothing"), Ops::GetFrameData(Move->Variants[0], TEXT("Nope")).bHasTimeline);

	// In review and back, then approve: the hash is stored and the variant is closed
	FText Message;
	TestTrue(TEXT("Bozza -> In review"), Ops::SetState(*Move, TEXT("v1"), EGSTN_MoveVariantState::InReview, Message));
	TestTrue(TEXT("approve"), Ops::Approve(*Move, TEXT("v1"), Message));
	TestEqual(TEXT("approved"), Move->Variants[0].State, EGSTN_MoveVariantState::Approved);
	TestEqual(TEXT("with its hash"), Move->Variants[0].ApprovalHash.Len(), 8);
	TestEqual(TEXT("which matches"), Ops::CheckApproval(Move->Variants[0]), EGSTN_ApprovalCheck::Valid);
	TestTrue(TEXT("an approved variant is read-only"), Ops::IsReadOnly(Move->Variants[0]));
	TestFalse(TEXT("its state stays"), Ops::SetState(*Move, TEXT("v1"), EGSTN_MoveVariantState::Draft, Message));
	TestFalse(TEXT("it is not approved twice"), Ops::Approve(*Move, TEXT("v1"), Message));
	UGSTN_MoveDefinition* ApprovedBy = nullptr;
	FName ApprovedLabel;
	TestTrue(TEXT("its timeline is known as approved"), Ops::IsTimelineApproved(V1Main, &ApprovedBy, &ApprovedLabel) && ApprovedBy == Move && ApprovedLabel == TEXT("v1"));
	TestTrue(TEXT("its phase timeline too"), Ops::IsTimelineApproved(V1Phase));

	// The timeline editor's model on an approved timeline refuses every edit
	{
		FGSTN_TimelineEditorModel Model(FGSTN_TimelineEditContext::ForAsset(V1Main));
		Model.SetReadOnly(true, FText::FromString(TEXT("test")));
		const int32 Before = V1Main->Data.FirstActionableFrame;
		TestFalse(TEXT("read-only: the first actionable frame does not move"), Model.SetFirstActionableFrame(Before - 2));
		TestEqual(TEXT("and the data is the same"), V1Main->Data.FirstActionableFrame, Before);
		Model.SetReadOnly(false);
		TestTrue(TEXT("writable again it moves (the test then puts it back)"), Model.SetFirstActionableFrame(Before - 2));
		TestEqual(TEXT("an edit after the approval breaks it"), Ops::CheckApproval(Move->Variants[0]), EGSTN_ApprovalCheck::Mismatch);
		FGSTN_ValidationReport Rules;
		FGSTN_MoveGraphRules::CheckKindAndApprovals(*Move, Move->Behaviour.Get(), Rules);
		TestEqual(TEXT("and the validator says so"), Count(Rules, TEXT("Move.ApprovalHash"), EGSTN_Severity::Error), 1);
		Model.SetFirstActionableFrame(Before);
		TestEqual(TEXT("the same data again matches again"), Ops::CheckApproval(Move->Variants[0]), EGSTN_ApprovalCheck::Valid);
	}

	// Duplica variante: a Draft copy with copies of the timelines; the approval is not copied
	TArray<UGSTN_CombatTimeline*> Created;
	const FName V2 = Ops::DuplicateVariant(*Move, TEXT("v1"), Message, &Created);
	TestEqual(TEXT("the copy is v2"), V2, FName(TEXT("v2")));
	const int32 V2Index = Ops::FindVariantIndex(*Move, V2);
	if (TestTrue(TEXT("and is in the move"), Move->Variants.IsValidIndex(V2Index)))
	{
		const FGSTN_MoveVariant& Copy = Move->Variants[V2Index];
		TestEqual(TEXT("in Bozza"), Copy.State, EGSTN_MoveVariantState::Draft);
		TestTrue(TEXT("without the approval"), Copy.ApprovalHash.IsEmpty());
		TestEqual(TEXT("two new timelines (main and phase)"), Created.Num(), 2);
		const UGSTN_CombatTimeline* CopyMain = Copy.Timeline.Get();
		TestTrue(TEXT("its main timeline is a new TL_ next to the old one"), CopyMain && CopyMain != V1Main && CopyMain->GetName() == TEXT("TL_EdVariants_v2")
			&& FPackageName::GetLongPackagePath(CopyMain->GetOutermost()->GetName()) == FPackageName::GetLongPackagePath(V1Main->GetOutermost()->GetName()));
		TestTrue(TEXT("with the same data"), CopyMain && Ops::HashTimeline(CopyMain->Data) == Ops::HashTimeline(V1Main->Data));
		const UGSTN_CombatTimeline* CopyPhase = Copy.Phases.FindRef(TEXT("Carica")).Get();
		TestTrue(TEXT("its phase is a copy too"), CopyPhase && CopyPhase != V1Phase);
		TestFalse(TEXT("the copy is writable"), Ops::IsReadOnly(Copy));
		TestFalse(TEXT("and its timeline is not approved"), Ops::IsTimelineApproved(CopyMain));
	}
	TestEqual(TEXT("the next label is v3"), Ops::MakeNewLabel(*Move), FName(TEXT("v3")));
	TestTrue(TEXT("a missing source is refused"), Ops::DuplicateVariant(*Move, TEXT("v7"), Message).IsNone() && !Message.IsEmpty());

	// Rendi attiva
	TestTrue(TEXT("v2 becomes active"), Ops::MakeActive(*Move, V2));
	TestEqual(TEXT("the kits run v2"), Move->ResolveVariant()->Label, V2);
	TestFalse(TEXT("again: nothing to do"), Ops::MakeActive(*Move, V2));
	TestFalse(TEXT("an unknown label is refused"), Ops::MakeActive(*Move, TEXT("v9")));

	Release(Root);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_MoveKindRulesTest, "GSTNCombat.Editor.MoveAsset.KindRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_MoveKindRulesTest::RunTest(const FString& Parameters)
{
	using namespace GSTNMoveEditorTest;
	TStrongObjectPtr<UGSTN_CombatTimeline> Timeline(NewObject<UGSTN_CombatTimeline>(GetTransientPackage()));
	auto Make = [&Timeline](EGSTN_MoveKind Kind, UClass* Behaviour)
	{
		UGSTN_MoveDefinition* Move = NewObject<UGSTN_MoveDefinition>(GetTransientPackage(), NAME_None, RF_Transient);
		Move->Kind = Kind;
		Move->Behaviour = Behaviour;
		FGSTN_MoveVariant& Variant = Move->Variants.AddDefaulted_GetRef();
		Variant.Label = TEXT("v1");
		Variant.Timeline = Timeline.Get();
		return TStrongObjectPtr<UGSTN_MoveDefinition>(Move);
	};
	auto Rules = [](const UGSTN_MoveDefinition& Move)
	{
		FGSTN_ValidationReport Report;
		FGSTN_MoveGraphRules::CheckKindAndApprovals(Move, Move.Behaviour.Get(), Report);
		return Report;
	};

	TestEqual(TEXT("Data with no class: nothing"), Rules(*Make(EGSTN_MoveKind::Data, nullptr)).Findings.Num(), 0);
	TestEqual(TEXT("Data with a class of its own: warning"), Count(Rules(*Make(EGSTN_MoveKind::Data, UGSTN_GA_BaseCombat::StaticClass())), TEXT("Move.KindDataWithBehaviour"), EGSTN_Severity::Warning), 1);
	TestEqual(TEXT("Stance on the combat ability: error"), Count(Rules(*Make(EGSTN_MoveKind::Stance, UGSTN_GA_BaseCombat::StaticClass())), TEXT("Move.StanceWithoutStanceBase"), EGSTN_Severity::Error), 1);
	TestEqual(TEXT("Stance with no class: error"), Count(Rules(*Make(EGSTN_MoveKind::Stance, nullptr)), TEXT("Move.StanceWithoutStanceBase"), EGSTN_Severity::Error), 1);
	TestEqual(TEXT("Stance on the stance base: nothing"), Rules(*Make(EGSTN_MoveKind::Stance, UGSTN_GA_StanceBase::StaticClass())).Findings.Num(), 0);

	// Approved by hand (no hash): an error that points at Approva
	TStrongObjectPtr<UGSTN_MoveDefinition> ByHand = Make(EGSTN_MoveKind::Data, nullptr);
	ByHand->Variants[0].State = EGSTN_MoveVariantState::Approved;
	TestEqual(TEXT("approved with no hash"), FGSTN_MoveVariantOps::CheckApproval(ByHand->Variants[0]), EGSTN_ApprovalCheck::NoHash);
	TestEqual(TEXT("is an error"), Count(Rules(*ByHand), TEXT("Move.ApprovalHash"), EGSTN_Severity::Error), 1);

	// A draft in a game kit is a warning; in a test kit, or once in review, nothing
	TStrongObjectPtr<UGSTN_MoveDefinition> Draft = Make(EGSTN_MoveKind::Data, nullptr);
	const TArray<const UGSTN_MoveDefinition*> Moves = { Draft.Get() };
	FGSTN_ValidationReport GameKit;
	FGSTN_MoveGraphRules::CheckDraftMoves(TEXT("/Game/Characters/Overlord/KIT_Overlord"), Moves, GameKit);
	TestEqual(TEXT("a Bozza in a game kit"), Count(GameKit, TEXT("Move.DraftInGameKit"), EGSTN_Severity::Warning), 1);
	FGSTN_ValidationReport TestKit;
	FGSTN_MoveGraphRules::CheckDraftMoves(TEXT("/Game/GSTN/_Test/Combat/KIT_Test_Phase2"), Moves, TestKit);
	TestEqual(TEXT("a Bozza in a _Test kit"), TestKit.Findings.Num(), 0);
	Draft->Variants[0].State = EGSTN_MoveVariantState::InReview;
	FGSTN_ValidationReport InReview;
	FGSTN_MoveGraphRules::CheckDraftMoves(TEXT("/Game/Characters/Overlord/KIT_Overlord"), Moves, InReview);
	TestEqual(TEXT("In review in a game kit"), InReview.Findings.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_MoveParamPinsTest, "GSTNCombat.Editor.MoveAsset.ParamPins", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_MoveParamPinsTest::RunTest(const FString& Parameters)
{
	using namespace GSTNMoveEditorTest;
	using Lib = UGSTN_MoveGraphAuthoring;
	// Any valid tags stand for parameters (an editor module cannot declare native tags): the check compares tags, not their roots
	const FGameplayTag Declared = GSTNCommandTags::Strong_Neutral;
	const FGameplayTag Undeclared = GSTNCommandTags::Attack_Neutral;
	const FString Root = MakeRoot();
	UPackage* Package = CreatePackage(*(Root / TEXT("GA_EdParams")));
	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(UGSTN_GA_BaseCombat::StaticClass(), Package, TEXT("GA_EdParams"), BPTYPE_Normal, UBlueprint::StaticClass(),
		UBlueprintGeneratedClass::StaticClass(), FName(TEXT("GSTNMoveParamTest")));
	if (!TestNotNull(TEXT("the Blueprint is made"), Blueprint))
	{
		Release(Root);
		return false;
	}
	FString Error;
	TArray<FString> Messages;
	TestEqual(TEXT("it compiles empty"), Lib::CompileAndReport(Blueprint, Messages), 0);
	const FString Get = Lib::AddCallNode(Blueprint, FString(), TEXT("GetMoveParam"), 0, 0, Error);
	const FString SetVariable = Lib::AddCallNode(Blueprint, FString(), TEXT("SetMoveVariable"), 0, 200, Error);
	if (!TestTrue(TEXT("the nodes are made: ") + Error, !Get.IsEmpty() && !SetVariable.IsEmpty()))
	{
		Release(Root);
		return false;
	}
	TestTrue(TEXT("the parameter is set"), Lib::SetPinDefault(Blueprint, Get, TEXT("Param"), FString::Printf(TEXT("(TagName=\"%s\")"), *Undeclared.ToString()), Error));
	TestTrue(TEXT("the variable is set"), Lib::SetPinDefault(Blueprint, SetVariable, TEXT("Name"), TEXT("Charged"), Error));

	// No move names the class yet: nothing to check against, it compiles
	TestEqual(TEXT("no move: no finding"), FGSTN_MoveParamPins::FindUndeclared(*Blueprint, {}).Num(), 0);
	TestEqual(TEXT("no move: it compiles"), Lib::CompileAndReport(Blueprint, Messages), 0);

	// A move of the class declares one parameter and no variable
	UPackage* MovePackage = CreatePackage(*(Root / TEXT("MD_EdParams")));
	UGSTN_MoveDefinition* Move = NewObject<UGSTN_MoveDefinition>(MovePackage, TEXT("MD_EdParams"), RF_Public | RF_Standalone);
	Move->Behaviour = Blueprint->GeneratedClass.Get();
	Move->Parameters.Add(Declared, 30.f);
	const TArray<UGSTN_MoveDefinition*> Moves = FGSTN_MoveParamPins::FindMovesOf(Blueprint);
	TestTrue(TEXT("the move is found from the class"), Moves.Contains(Move));
	const TArray<FGSTN_DeclaredMoveName> Params = FGSTN_MoveParamPins::CollectDeclared(EGSTN_MoveNameKind::Param, Moves);
	TestTrue(TEXT("the menu lists the declared parameter"), Params.Num() == 1 && Params[0].Label.ToString() == Declared.ToString());
	TestEqual(TEXT("both literal names are undeclared"), FGSTN_MoveParamPins::FindUndeclared(*Blueprint, Moves).Num(), 2);
	AddExpectedError(TEXT("which no move asset of this class declares"), EAutomationExpectedErrorFlags::Contains, -1);
	TestTrue(TEXT("so it does not compile"), Lib::CompileAndReport(Blueprint, Messages) > 0);

	// Declared: it compiles
	Move->Parameters.Add(Undeclared, 1.f);
	FGSTN_MoveVariableDecl& Variable = Move->Variables.AddDefaulted_GetRef();
	Variable.Name = TEXT("Charged");
	Variable.Type = EGSTN_MoveVariableType::Bool;
	TestEqual(TEXT("declared: no finding"), FGSTN_MoveParamPins::FindUndeclared(*Blueprint, Moves).Num(), 0);
	TestEqual(TEXT("declared: it compiles"), Lib::CompileAndReport(Blueprint, Messages), 0);
	TestEqual(TEXT("the variable menu lists Charged"), FGSTN_MoveParamPins::CollectDeclared(EGSTN_MoveNameKind::Variable, Moves).Num(), 1);

	Move->ClearFlags(RF_Standalone | RF_Public);
	Release(Root);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_MoveEditorTabTest, "GSTNCombat.Editor.MoveAsset.ToolkitTab", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_MoveEditorTabTest::RunTest(const FString& Parameters)
{
	// The crash of 2026-12-05: hovering the tab of a move editor asked the base toolkit for its one editing object, and a move editor edits two
	// (the move and its timeline): EditingObjects.Num() == 1 asserted. The tab's name and tooltip of an open move editor must not ask that
	using namespace GSTNMoveEditorTest;
	if (!GEditor || !FSlateApplication::IsInitialized())
	{
		AddInfo(TEXT("no editor UI: nothing to open"));
		return true;
	}
	const FString Root = MakeRoot();
	FString Report;
	FString Error;
	UGSTN_MoveDefinition* Move = MakeMove(Root, TEXT("MD_EdTab"), FGSTN_NewMoveAssetOptions(), Report, Error);
	if (!TestNotNull(TEXT("the move is made: ") + Error, Move))
	{
		Release(Root);
		return false;
	}
	TestTrue(TEXT("the move editor opens"), FGSTN_TimelineEditorToolkit::OpenForMove(EToolkitMode::Standalone, nullptr, Move));
	const TSharedPtr<FGSTN_TimelineEditorToolkit> Toolkit = FGSTN_TimelineEditorToolkit::FindOpenForMove(Move);
	if (TestTrue(TEXT("and is found by its move"), Toolkit.IsValid()))
	{
		TestEqual(TEXT("it edits the move and its timeline"), Toolkit->GetObjectsCurrentlyBeingEdited()->Num(), 2);
		TestTrue(TEXT("the tab's tooltip names the move (no assert)"), Toolkit->GetToolkitToolTipText().ToString().Contains(TEXT("MD_EdTab")));
		TestTrue(TEXT("the tab's name names the move"), Toolkit->GetToolkitName().ToString().Contains(TEXT("MD_EdTab")));
		Toolkit->CloseWindow(EAssetEditorCloseReason::AssetEditorHostClosed);
	}
	Release(Root);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
