// Automation tests of two "data only" moves on ONE ability class (move-as-asset plan, phase 0): two registry entries of the same class with
// different TimelineOverride, as a modded kit compiles them today. Jab1 (entry 0) cancels into Jab2 (entry 1) inside its cancel window, with a
// hitstop that starts in Jab1 and runs on after the change, a rollback in the middle, and the adoption of an activation of that class. Pure: the
// table set is converted from a compiled table with injected loaders, and the frame is the combat tick's timeline steps in the tick's order.
//
// What the ability system does with the requests is the pre-tick's (UGSTN_CombatSimComponent::HandleAbilitySimulationPreTick): a CancelTimeline
// and a CancelAbility cancel the SPEC of the entry's class, the input request then activates the new entry's class. With one class for both
// entries, a CancelTimeline of Jab1 followed by the activation of Jab2 is the retrigger of one spec; a CancelAbility that resolves to the class
// of the move just adopted would cancel that move.

#include "Input/GSTN_CombatSettings.h"
#include "Input/GSTN_InputSettings.h"
#include "Loadout/GSTN_EntrySourceMask.h"
#include "Misc/AutomationTest.h"
#include "NativeGameplayTags.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "Simulation/GSTN_CombatTimelineLogic.h"
#include "Tests/GSTN_ReviewTestTypes.h"
#include "Tests/GSTN_TimelinePlayTestTypes.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_NP_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// A named namespace: the unity build merges anonymous ones across test files
namespace GSTNSameClassChainTest
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(CommandJab1, "Command.NPSameClass.Jab1", "Test-only tag of the GSTNCombatNP same class chain automation tests");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(CommandJab2, "Command.NPSameClass.Jab2", "Test-only tag of the GSTNCombatNP same class chain automation tests");

	constexpr int32 EntryJab1 = 0;
	constexpr int32 EntryJab2 = 1;

	/** Jab1: 30 frames, free from 20, commits at frame 8 (an 8 frame startup window), cancel window [8, 14) into the Jab2 command */
	UGSTN_CombatTimeline* MakeJab1()
	{
		UGSTN_CombatTimeline* Asset = NewObject<UGSTN_CombatTimeline>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGSTN_CombatTimeline::StaticClass(), TEXT("SccJab1")), RF_Transient);
		Asset->Data.TotalFrames = 30;
		Asset->Data.FirstActionableFrame = 20;
		Asset->Data.OverrideFrames = 8;
		FGSTN_TimelineTrack_CancelWindow Window;
		Window.StartFrame = 8;
		Window.EndFrame = 14;
		Window.IntoCommands = FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(CommandJab2));
		Asset->Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_CancelWindow>(Window));
		return Asset;
	}

	/** Jab2: 36 frames, free from 26, commits at frame 2 */
	UGSTN_CombatTimeline* MakeJab2()
	{
		UGSTN_CombatTimeline* Asset = NewObject<UGSTN_CombatTimeline>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGSTN_CombatTimeline::StaticClass(), TEXT("SccJab2")), RF_Transient);
		Asset->Data.TotalFrames = 36;
		Asset->Data.FirstActionableFrame = 26;
		Asset->Data.OverrideFrames = 2;
		return Asset;
	}

	FSoftObjectPath ClassPath() { return FSoftObjectPath(UGSTN_TestMontageTimelineAbility::StaticClass()); }

	FGSTN_CompiledEntry MakeEntry(const FGameplayTag& Command, int32 SlotIndex, int32 TimelineIndex)
	{
		FGSTN_CompiledEntry Entry;
		Entry.Source = EGSTN_EntrySource::Kit;
		Entry.Command = Command;
		Entry.Ability = ClassPath();
		Entry.SlotIndex = SlotIndex;
		Entry.TimelineIndex = static_cast<int16>(TimelineIndex);
		return Entry;
	}

	/** Two commands, one ability class: registry 0 = (class, Jab1), registry 1 = (class, Jab2), as the compiler makes them for a modded kit */
	struct FChainSet
	{
		TStrongObjectPtr<UGSTN_InputSettings> Input{ NewObject<UGSTN_InputSettings>(GetTransientPackage()) };
		TStrongObjectPtr<UGSTN_CombatSettings> Combat{ NewObject<UGSTN_CombatSettings>(GetTransientPackage()) };
		TStrongObjectPtr<UGSTN_CombatTimeline> Jab1{ MakeJab1() };
		TStrongObjectPtr<UGSTN_CombatTimeline> Jab2{ MakeJab2() };
		TStrongObjectPtr<UGSTN_CombatTableSet> Set;

		FChainSet()
		{
			FGSTN_CompiledBindingTable Compiled;
			Compiled.Revision = 7;
			Compiled.Slots.AddDefaulted_GetRef().Command = CommandJab1;
			Compiled.Slots.AddDefaulted_GetRef().Command = CommandJab2;
			Compiled.Entries.Add(MakeEntry(CommandJab1, 0, EntryJab1));
			Compiled.Entries.Add(MakeEntry(CommandJab2, 1, EntryJab2));
			FGSTN_TimelineRegistryEntry& First = Compiled.Registry.AddDefaulted_GetRef();
			First.Ability = ClassPath();
			First.TimelineOverride = FSoftObjectPath(Jab1.Get());
			FGSTN_TimelineRegistryEntry& Second = Compiled.Registry.AddDefaulted_GetRef();
			Second.Ability = ClassPath();
			Second.TimelineOverride = FSoftObjectPath(Jab2.Get());

			FGSTN_CombatTableConvertInput ConvertInput([](const FSoftObjectPath& Path) { return Cast<UClass>(Path.ResolveObject()); });
			// In memory only: the test timelines are transient objects
			ConvertInput.LoadTimeline = [](const FSoftObjectPath& Path) { return Cast<UGSTN_CombatTimeline>(Path.ResolveObject()); };
			ConvertInput.InputSettings = Input.Get();
			ConvertInput.CombatSettings = Combat.Get();
			Set.Reset(FGSTN_CombatTableConverter::Convert(GetTransientPackage(), Compiled, ConvertInput, nullptr));
		}

		bool IsValid() const
		{
			return Set && Set->TimelineRegistry.Num() == 2 && Set->TimelineRegistry[EntryJab1] == Set->TimelineRegistry[EntryJab2]
				&& Set->GetTimelineData(EntryJab1) && Set->GetTimelineData(EntryJab1)->TotalFrames == 30
				&& Set->GetTimelineData(EntryJab2) && Set->GetTimelineData(EntryJab2)->TotalFrames == 36;
		}

		const FGSTN_CombatTimelineData* Data(int32 Entry) const { return Set->GetTimelineData(Entry); }
		int32 DefaultOverride(int32 Entry) const { return Set->TimelineDefaultOverride.IsValidIndex(Entry) ? Set->TimelineDefaultOverride[Entry] : 0; }
	};

	/** What the player does: Jab1 on StartA, the Jab2 command on PressB, a hitstop of HitstopFrames frames opened on HitstopOpen (as the debug button) */
	struct FChainScript
	{
		int32 StartA = 100;
		int32 PressB = INDEX_NONE;
		int32 HitstopOpen = INDEX_NONE;
		int32 HitstopFrames = 0;
	};

	/**
	 * One combat tick, the timeline steps in the component's order: prune, hitstop clock, step 2 (the running entry's clock on its own data), the
	 * commands of the frame (step 8: Start + EvaluateStart of the new entry), then the debug hitstop button. The ability is always active
	 */
	void StepFrame(FGSTN_CombatSyncCore& Core, FGSTN_TimelineOutput& Output, const FChainSet& Chain, int32 Frame, const FChainScript& Script)
	{
		Core.Requests.PruneBefore(Frame);
		const bool bHitstopFrame = Core.AdvanceHitstopClock(Frame);
		const int32 Running = Core.ActiveTimeline;
		FGSTN_CombatTimelineLogic::AdvanceClock(Core, Frame, Chain.Data(Running), Chain.DefaultOverride(Running), true, Output, bHitstopFrame);

		auto StartEntry = [&](int32 Entry)
		{
			FGSTN_CombatTimelineLogic::Start(Core, Frame, Entry, EGSTN_ActivationSource::Command);
			FGSTN_CombatTimelineLogic::EvaluateStart(Core, Frame, *Chain.Data(Entry), Chain.DefaultOverride(Entry), Output);
		};
		if (Frame == Script.StartA)
		{
			StartEntry(EntryJab1);
		}
		if (Frame == Script.PressB && FGSTN_CombatTimelineLogic::IsCommandAllowed(Core, Chain.Data(Core.ActiveTimeline), Output, CommandJab2, 0, 0))
		{
			StartEntry(EntryJab2);
		}
		if (Frame == Script.HitstopOpen && !Core.IsInHitstop(Frame))
		{
			Core.HitstopStartFrame = Frame;
			Core.HitstopEndFrame = Frame + Script.HitstopFrames;
		}
	}

	/** The registry class a request's entry resolves to in the pre-tick (null for an index outside the registry) */
	const UClass* ClassOf(const UGSTN_CombatTableSet& Set, int32 Entry)
	{
		return Set.TimelineRegistry.IsValidIndex(Entry) ? Set.TimelineRegistry[Entry].Get() : nullptr;
	}

	/** Requests of Frame whose pre-tick cancels the spec of Class (a CancelTimeline or a CancelAbility of any entry of that class) */
	int32 CountCancelsOfClass(const FGSTN_CombatSyncCore& Core, const UGSTN_CombatTableSet& Set, int32 Frame, const UClass* Class)
	{
		int32 Count = 0;
		for (const FGSTN_CombatRequest& Slot : Core.Requests.Slots)
		{
			const bool bCancel = Slot.Type == EGSTN_RequestType::CancelTimeline || Slot.Type == EGSTN_RequestType::CancelAbility;
			Count += bCancel && Slot.Frame == Frame && ClassOf(Set, Slot.Arg) == Class ? 1 : 0;
		}
		return Count;
	}

// The tests stay inside the namespace too: no using-directive leaks into the next file of a unity blob

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPSameClassChainCancelTest, "GSTNCombat.NP.SameClassChain.CancelWindowChain", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPSameClassChainCancelTest::RunTest(const FString& Parameters)
{
	const FChainSet Chain;
	if (!TestTrue(TEXT("two entries of one class with their own data"), Chain.IsValid()))
	{
		return false;
	}
	FGSTN_TimelineOutput Output;
	Output.Reserve(*Chain.Data(EntryJab1));

	// Too early: before the cancel window the Jab2 command (same tier) does not replace Jab1
	{
		FChainScript Early;
		Early.PressB = 105;
		FGSTN_CombatSyncCore Core;
		for (int32 Frame = 100; Frame <= 106; ++Frame)
		{
			StepFrame(Core, Output, Chain, Frame, Early);
		}
		TestEqual(TEXT("a press before the window leaves Jab1 running"), static_cast<int32>(Core.ActiveTimeline), EntryJab1);
		TestEqual(TEXT("from its own start"), Core.TimelineStartFrame, 100);
	}

	// In the window, on the very frame Jab1 commits (its frame 8)
	FChainScript Script;
	Script.PressB = 108;
	FGSTN_CombatSyncCore Core;
	for (int32 Frame = 100; Frame <= 108; ++Frame)
	{
		StepFrame(Core, Output, Chain, Frame, Script);
	}
	const FGSTN_CombatRequest* Cancel = Core.Requests.Find(EGSTN_RequestType::CancelTimeline, 108);
	TestTrue(TEXT("CancelTimeline names Jab1's entry"), Cancel && Cancel->Arg == EntryJab1);
	TestTrue(TEXT("which is the class Jab2 runs on: the pre-tick cancels the spec, then the command activates it again (a retrigger)"),
		Cancel && ClassOf(*Chain.Set, Cancel->Arg) == ClassOf(*Chain.Set, Core.ActiveTimeline));
	TestEqual(TEXT("the state runs Jab2's entry"), static_cast<int32>(Core.ActiveTimeline), EntryJab2);
	TestEqual(TEXT("from the press frame"), Core.TimelineStartFrame, 108);
	TestEqual(TEXT("with no paused frames"), Core.TimelinePausedFrames, 0);
	TestTrue(TEXT("started by the command"), Core.ActiveSource == EGSTN_ActivationSource::Command && Core.ActionState == EGSTN_ActionState::InTimeline);
	TestTrue(TEXT("Jab1's commit of this frame is dropped (it never paid)"), Core.Requests.Find(EGSTN_RequestType::CommitTimeline, 108, EntryJab1) == nullptr);
	TestEqual(TEXT("one cancel of the class on the frame, no CancelAbility"), CountCancelsOfClass(Core, *Chain.Set, 108, ClassOf(*Chain.Set, EntryJab2)), 1);

	// Jab2 runs its own frame data: its commit at its frame 2, its end at its 36th frame
	int32 CommitB = INDEX_NONE;
	int32 EndB = INDEX_NONE;
	int32 CommitsA = 0;
	for (int32 Frame = 109; Frame < 200 && EndB == INDEX_NONE; ++Frame)
	{
		StepFrame(Core, Output, Chain, Frame, Script);
		CommitsA += Core.Requests.Find(EGSTN_RequestType::CommitTimeline, Frame, EntryJab1) ? 1 : 0;
		if (CommitB == INDEX_NONE && Core.Requests.Find(EGSTN_RequestType::CommitTimeline, Frame, EntryJab2))
		{
			CommitB = Frame;
		}
		if (Core.ActionState != EGSTN_ActionState::InTimeline)
		{
			EndB = Frame;
		}
	}
	TestEqual(TEXT("Jab2 commits at its own frame 2"), CommitB, 110);
	TestEqual(TEXT("Jab1 never commits"), CommitsA, 0);
	TestEqual(TEXT("Jab2 ends after its own 36 frames (not Jab1's 30)"), EndB, 144);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPSameClassChainHitstopTest, "GSTNCombat.NP.SameClassChain.HitstopAcrossChange", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPSameClassChainHitstopTest::RunTest(const FString& Parameters)
{
	const FChainSet Chain;
	if (!TestTrue(TEXT("two entries of one class with their own data"), Chain.IsValid()))
	{
		return false;
	}
	// Jab1 from 100 commits at 108; a 5 frame hitstop opened on 108 holds frames 109..112; the Jab2 press lands on 110, inside it
	FChainScript Script;
	Script.HitstopOpen = 108;
	Script.HitstopFrames = 5;
	Script.PressB = 110;
	FGSTN_TimelineOutput Output;
	Output.Reserve(*Chain.Data(EntryJab1));
	FGSTN_CombatSyncCore Core;
	int32 CommitA = INDEX_NONE;
	for (int32 Frame = 100; Frame <= 109; ++Frame)
	{
		StepFrame(Core, Output, Chain, Frame, Script);
		CommitA = Core.Requests.Find(EGSTN_RequestType::CommitTimeline, Frame, EntryJab1) ? Frame : CommitA;
	}
	TestEqual(TEXT("Jab1 commits at its frame 8, before the change"), CommitA, 108);
	TestEqual(TEXT("Jab1 stands on frame 8 in the hitstop"), Output.Frame, 8);

	StepFrame(Core, Output, Chain, 110, Script);
	TestEqual(TEXT("the press inside the hitstop starts Jab2 (Jab1's cancel window is open on its frozen frame)"), static_cast<int32>(Core.ActiveTimeline), EntryJab2);
	TestTrue(TEXT("the hitstop window is not touched by the change"), Core.HitstopStartFrame == 108 && Core.HitstopEndFrame == 113);
	TestEqual(TEXT("Jab2 begins on its frame 0"), Output.Frame, 0);

	int32 CommitB = INDEX_NONE;
	int32 EndB = INDEX_NONE;
	for (int32 Frame = 111; Frame < 220 && EndB == INDEX_NONE; ++Frame)
	{
		StepFrame(Core, Output, Chain, Frame, Script);
		if (Frame <= 112)
		{
			TestEqual(*FString::Printf(TEXT("Jab2's clock stands still in the hitstop on %d"), Frame), Output.Frame, 0);
			TestTrue(*FString::Printf(TEXT("Jab2 does not commit in the hitstop on %d"), Frame), Core.Requests.Find(EGSTN_RequestType::CommitTimeline, Frame, EntryJab2) == nullptr);
		}
		if (Frame == 113)
		{
			TestEqual(TEXT("Jab2 moves on after the hitstop"), Output.Frame, 1);
		}
		if (CommitB == INDEX_NONE && Core.Requests.Find(EGSTN_RequestType::CommitTimeline, Frame, EntryJab2))
		{
			CommitB = Frame;
			TestEqual(TEXT("two of Jab2's frames were paused"), Core.TimelinePausedFrames, 2);
		}
		if (Core.ActionState != EGSTN_ActionState::InTimeline)
		{
			EndB = Frame;
		}
	}
	TestEqual(TEXT("Jab2's commit moves by the 2 hitstop frames it lived through (112 without them)"), CommitB, 114);
	TestEqual(TEXT("Jab2 ends 2 frames later too (146 without them)"), EndB, 148);
	TestEqual(TEXT("the combat clock counted the 4 hitstop frames"), Core.PausedFramesTotal, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPSameClassChainRollbackTest, "GSTNCombat.NP.SameClassChain.RollbackResim", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPSameClassChainRollbackTest::RunTest(const FString& Parameters)
{
	const FChainSet Chain;
	if (!TestTrue(TEXT("two entries of one class with their own data"), Chain.IsValid()))
	{
		return false;
	}
	FChainScript Script;
	Script.HitstopOpen = 108;
	Script.HitstopFrames = 5;
	Script.PressB = 110;
	constexpr int32 First = 100;
	constexpr int32 Last = 160;

	// The first simulation, with the state at the end of every frame
	TArray<FGSTN_CombatSyncCore> States;
	{
		FGSTN_TimelineOutput Output;
		FGSTN_CombatSyncCore Core;
		for (int32 Frame = First; Frame <= Last; ++Frame)
		{
			StepFrame(Core, Output, Chain, Frame, Script);
			States.Add(Core);
		}
	}
	TestEqual(TEXT("the chain happened"), static_cast<int32>(States[110 - First].ActiveTimeline), EntryJab2);

	// A correction restores the state of a frame and simulates the rest again with the same inputs: every frame after it comes out identical.
	// Restored before the hitstop, inside it before the change, on the change frame itself, and inside Jab2 while its clock stands
	for (const int32 Restore : { 104, 108, 109, 110, 111, 113 })
	{
		FGSTN_TimelineOutput Output;
		FGSTN_CombatSyncCore Core = States[Restore - First];
		int32 FirstDiff = INDEX_NONE;
		for (int32 Frame = Restore + 1; Frame <= Last; ++Frame)
		{
			StepFrame(Core, Output, Chain, Frame, Script);
			const FGSTN_CombatSyncCore& Before = States[Frame - First];
			if (FirstDiff == INDEX_NONE && (Core.ShouldReconcile(Before) || Before.ShouldReconcile(Core)))
			{
				FirstDiff = Frame;
			}
		}
		TestEqual(*FString::Printf(TEXT("restored at %d: the re-simulation matches the first run on every frame (first difference)"), Restore), FirstDiff, static_cast<int32>(INDEX_NONE));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPSameClassChainAdoptTest, "GSTNCombat.NP.SameClassChain.AdoptOncePerClass", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPSameClassChainAdoptTest::RunTest(const FString& Parameters)
{
	const FChainSet Chain;
	if (!TestTrue(TEXT("two entries of one class with their own data"), Chain.IsValid()))
	{
		return false;
	}
	UGSTN_CombatTableSet& Set = *Chain.Set;
	// A second class after them (entry 2), so the losers of another class are still cancelled
	const int32 Other = Set.AddTimelineClass(UGSTN_TestTimelineMove::StaticClass(), 0, 0, false);
	if (!TestEqual(TEXT("the other class is entry 2"), Other, 2))
	{
		return false;
	}
	const UClass* JabClass = ClassOf(Set, EntryJab1);
	const UClass* OtherClass = ClassOf(Set, Other);
	auto Awaits = [](std::initializer_list<const UClass*> Classes)
	{
		TArray<const UClass*> List(Classes);
		return [List](const UClass* Class) { return List.Contains(Class); };
	};

	// What the scan used to collect: every entry of a waiting class. Adopt then cancels "the loser" entry 1, which is the winner's own spec
	{
		FGSTN_CombatSyncCore Core;
		const int32 EveryEntry[] = { EntryJab1, EntryJab2 };
		FGSTN_CombatTimelineLogic::Adopt(Core, 50, EveryEntry);
		TestEqual(TEXT("(the old list) cancels the class it adopted"), CountCancelsOfClass(Core, Set, 50, JabClass), 1);
	}

	// Idle, the jab class waits: one candidate, its move entry (the first of the class), and nothing cancels the class
	{
		TArray<int32, TInlineAllocator<8>> Awaiting;
		Set.CollectAdoptionCandidates(INDEX_NONE, Awaits({ JabClass }), Awaiting);
		TestTrue(TEXT("one candidate for the class: its first entry"), Awaiting.Num() == 1 && Awaiting[0] == EntryJab1);
		FGSTN_CombatSyncCore Core;
		TestEqual(TEXT("adopted"), FGSTN_CombatTimelineLogic::Adopt(Core, 50, Awaiting), EntryJab1);
		TestTrue(TEXT("with source Adopted"), Core.ActiveSource == EGSTN_ActivationSource::Adopted && Core.ActionState == EGSTN_ActionState::InTimeline);
		TestEqual(TEXT("no cancel of the adopted class"), CountCancelsOfClass(Core, Set, 50, JabClass), 0);
	}

	// Jab2 runs and its class is activated again from outside: the candidate is the running entry, so Adopt takes the retrigger path (no
	// CancelTimeline: it would cancel the activation being adopted) and the move stays Jab2
	{
		FGSTN_CombatSyncCore Core;
		FGSTN_CombatTimelineLogic::Start(Core, 40, EntryJab2, EGSTN_ActivationSource::Command);
		Core.Requests.PruneBefore(50);
		TArray<int32, TInlineAllocator<8>> Awaiting;
		Set.CollectAdoptionCandidates(Core.ActiveTimeline, Awaits({ JabClass }), Awaiting);
		TestTrue(TEXT("the running entry stands for its class"), Awaiting.Num() == 1 && Awaiting[0] == EntryJab2);
		TestEqual(TEXT("adopted as the running entry"), FGSTN_CombatTimelineLogic::Adopt(Core, 50, Awaiting), EntryJab2);
		TestEqual(TEXT("no cancel of the class"), CountCancelsOfClass(Core, Set, 50, JabClass), 0);
		TestEqual(TEXT("restarted from this frame"), Core.TimelineStartFrame, 50);
	}

	// Both classes wait: one candidate each, in registry order; the other class is the loser and only it is cancelled
	{
		TArray<int32, TInlineAllocator<8>> Awaiting;
		Set.CollectAdoptionCandidates(INDEX_NONE, Awaits({ OtherClass, JabClass }), Awaiting);
		TestTrue(TEXT("one candidate per class, registry order"), Awaiting.Num() == 2 && Awaiting[0] == EntryJab1 && Awaiting[1] == Other);
		FGSTN_CombatSyncCore Core;
		FGSTN_CombatTimelineLogic::Adopt(Core, 50, Awaiting);
		TestEqual(TEXT("the winner's class is not cancelled"), CountCancelsOfClass(Core, Set, 50, JabClass), 0);
		TestEqual(TEXT("the loser's is, once"), CountCancelsOfClass(Core, Set, 50, OtherClass), 1);
	}

	// Nobody waits: no candidate
	{
		TArray<int32, TInlineAllocator<8>> Awaiting;
		Set.CollectAdoptionCandidates(EntryJab1, Awaits({}), Awaiting);
		TestEqual(TEXT("no candidate"), Awaiting.Num(), 0);
	}
	return true;
}

} // namespace GSTNSameClassChainTest

#endif
