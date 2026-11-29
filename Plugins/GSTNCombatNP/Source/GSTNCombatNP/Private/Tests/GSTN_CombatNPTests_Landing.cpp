// Automation tests of the landing sync state behind the walking Blueprint's sticky landing (FGSTN_LandingMover). No world: the window
// test and the wire round trip only.

#include "Misc/AutomationTest.h"
#include "Movement/GSTN_LandingSyncState.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_NP_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// The class name differs from the Core landing test's FGSTN_LandingWindowTest: automation registers tests by class name
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_NPLandingStickyWindowTest, "GSTNCombat.NP.Movement.Landing.StickyWindow", GSTN_NP_TEST_FLAGS)
bool FGSTN_NPLandingStickyWindowTest::RunTest(const FString& Parameters)
{
	FGSTN_LandingSyncState State;
	TestFalse(TEXT("no state: not just landed"), FGSTN_LandingMover::IsJustLanded(nullptr, 100, 6));
	TestFalse(TEXT("in the air: not just landed"), FGSTN_LandingMover::IsJustLanded(&State, 100, 6));

	State.bOnGround = true;
	TestFalse(TEXT("on the ground with no landing recorded: not sticky"), FGSTN_LandingMover::IsJustLanded(&State, 100, 6));
	State.LandedFrame = 94;
	TestTrue(TEXT("the frame after the landing"), FGSTN_LandingMover::IsJustLanded(&State, 95, 6));
	TestTrue(TEXT("the last frame of the window"), FGSTN_LandingMover::IsJustLanded(&State, 100, 6));
	TestFalse(TEXT("past the window"), FGSTN_LandingMover::IsJustLanded(&State, 101, 6));
	TestFalse(TEXT("window 0: never sticky"), FGSTN_LandingMover::IsJustLanded(&State, 95, 0));

	FBitWriter Writer(256, true);
	bool bOk = false;
	State.NetSerialize(Writer, nullptr, bOk);
	FGSTN_LandingSyncState Loaded;
	FBitReader Reader(Writer.GetData(), Writer.GetNumBits());
	Loaded.NetSerialize(Reader, nullptr, bOk);
	TestFalse(TEXT("the wire read cleanly"), Reader.IsError());
	TestTrue(TEXT("on the ground survives the wire"), Loaded.bOnGround);
	TestEqual(TEXT("the landing frame survives the wire"), Loaded.LandedFrame, 94);
	TestFalse(TEXT("a loaded copy does not ask for a reconcile"), Loaded.ShouldReconcile(State));
	Loaded.LandedFrame = 95;
	TestTrue(TEXT("another landing frame does"), Loaded.ShouldReconcile(State));
	return true;
}

#endif
