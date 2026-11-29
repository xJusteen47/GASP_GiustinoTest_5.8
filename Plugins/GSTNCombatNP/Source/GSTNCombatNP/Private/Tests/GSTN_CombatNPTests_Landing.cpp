// Automation tests of the landing sync state behind the walking Blueprint's sticky landing (FGSTN_LandingMover). No world: the window
// test and the wire round trip only.

#include "Misc/AutomationTest.h"
#include "Movement/GSTN_LandingSyncState.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_NP_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LandingWindowTest, "GSTNCombat.NP.Movement.Landing.StickyWindow", GSTN_NP_TEST_FLAGS)
bool FGSTN_LandingWindowTest::RunTest(const FString& Parameters)
{
	FGSTN_LandingSyncState State;
	TestFalse(TEXT("no state: not just landed"), FGSTN_LandingMover::IsJustLanded(nullptr, 100.f));
	TestFalse(TEXT("in the air: not just landed"), FGSTN_LandingMover::IsJustLanded(&State, 100.f));

	State.bOnGround = true;
	State.GroundMs = 9.2f;
	TestTrue(TEXT("on the ground inside the window"), FGSTN_LandingMover::IsJustLanded(&State, 100.f));
	TestFalse(TEXT("window 0: never sticky"), FGSTN_LandingMover::IsJustLanded(&State, 0.f));
	State.GroundMs = 100.f;
	TestFalse(TEXT("the window is open on the right"), FGSTN_LandingMover::IsJustLanded(&State, 100.f));

	// The server's exact time reaches the client: a client resimulating from a correction compares the same bits against the window
	State.GroundMs = 99.6f;
	FBitWriter Writer(256, true);
	bool bOk = false;
	State.NetSerialize(Writer, nullptr, bOk);
	FGSTN_LandingSyncState Loaded;
	FBitReader Reader(Writer.GetData(), Writer.GetNumBits());
	Loaded.NetSerialize(Reader, nullptr, bOk);
	TestFalse(TEXT("the wire read cleanly"), Reader.IsError());
	TestTrue(TEXT("on the ground survives the wire"), Loaded.bOnGround);
	TestEqual(TEXT("the ground time survives the wire exactly"), Loaded.GroundMs, 99.6f);
	TestFalse(TEXT("a loaded copy does not ask for a reconcile"), Loaded.ShouldReconcile(State));
	return true;
}

#endif
