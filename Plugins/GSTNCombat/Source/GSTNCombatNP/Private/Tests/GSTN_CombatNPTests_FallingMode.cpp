// UGSTN_FallingMode (owner 2026-11-25, dropkick bounce too early; 2026-11-26 every air frame but the first): when the snap is blocked, an exact zero vertical start speed (after a
// hitstop freeze, at a held apex) is handed to Mover's falling mode as a tiny downward speed, so its start-of-fall floor snap (up to 40 cm, a
// landing with no contact) does not run. The pure rules here; the in-game check is a capture on the desktop (handover dropkick-bounce-window).

#include "Misc/AutomationTest.h"
#include "Movement/GSTN_FallingMode.h"
#include "Timeline/GSTN_TimelineTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_FallingModeHitboxGateTest, "GSTNCombat.NP.FallingMode.HitboxGate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FGSTN_FallingModeHitboxGateTest::RunTest(const FString& Parameters)
{
	FGSTN_CombatTimelineData Data;
	Data.TotalFrames = 60;
	FGSTN_TimelineTrack_Hitbox Kick;
	Kick.StartFrame = 15;
	Kick.EndFrame = 28;
	Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_Hitbox>(Kick));
	FGSTN_TimelineTrack_Hurtbox Hurt;
	Hurt.StartFrame = 0;
	Hurt.EndFrame = 60;
	Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_Hurtbox>(Hurt));

	TestFalse(TEXT("no timeline"), UGSTN_FallingMode::IsAttackHitboxActive(nullptr, 20));
	TestFalse(TEXT("no frame"), UGSTN_FallingMode::IsAttackHitboxActive(&Data, INDEX_NONE));
	TestFalse(TEXT("startup: only a hurtbox track holds it"), UGSTN_FallingMode::IsAttackHitboxActive(&Data, 5));
	TestTrue(TEXT("first active frame"), UGSTN_FallingMode::IsAttackHitboxActive(&Data, 15));
	TestTrue(TEXT("last active frame"), UGSTN_FallingMode::IsAttackHitboxActive(&Data, 27));
	TestFalse(TEXT("end is exclusive"), UGSTN_FallingMode::IsAttackHitboxActive(&Data, 28));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_FallingModeNudgeTest, "GSTNCombat.NP.FallingMode.StartVelocityNudge",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FGSTN_FallingModeNudgeTest::RunTest(const FString& Parameters)
{
	const FVector Up(0.0, 0.0, 1.0);
	const FVector Frozen(120.0, 0.0, 0.0);
	const FVector Nudged = UGSTN_FallingMode::NudgeStartVelocity(Frozen, Up, 0.01f);
	TestEqual(TEXT("horizontal kept"), Nudged.X, 120.0);
	TestTrue(TEXT("downward, past the parent's nearly-zero test"), Nudged.Z < 0.0 && !FMath::IsNearlyZero(Nudged.Dot(Up)));
	TestTrue(TEXT("tiny"), Nudged.Z > -0.02);
	const FVector Falling(0.0, 0.0, -300.0);
	TestTrue(TEXT("already falling: unchanged"), UGSTN_FallingMode::NudgeStartVelocity(Falling, Up, 0.01f).Equals(Falling, 0.0));
	const FVector Rising(0.0, 0.0, 50.0);
	TestTrue(TEXT("rising: unchanged"), UGSTN_FallingMode::NudgeStartVelocity(Rising, Up, 0.01f).Equals(Rising, 0.0));
	// Another gravity: the component along that up is the one nudged
	const FVector SideUp(1.0, 0.0, 0.0);
	const FVector Side = UGSTN_FallingMode::NudgeStartVelocity(FVector(0.0, 0.0, 200.0), SideUp, 0.01f);
	TestTrue(TEXT("nudged along the local up"), Side.X < 0.0 && FMath::IsNearlyEqual(Side.Z, 200.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_FallingModePolicyTest, "GSTNCombat.NP.FallingMode.SnapPolicy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FGSTN_FallingModePolicyTest::RunTest(const FString& Parameters)
{
	// Owner 2026-11-26: armor hitstop, a victim's hitstop, a grab release or a wind must not snap either. Default: only the step (first air frame)
	TestTrue(TEXT("default is the first air frame only"), GetDefault<UGSTN_FallingMode>()->FallStartSnap == EGSTN_FallStartSnap::FirstAirFrameOnly);
	TestFalse(TEXT("first air frame: the step snap runs"), UGSTN_FallingMode::ShouldBlockSnap(EGSTN_FallStartSnap::FirstAirFrameOnly, true, false));
	TestTrue(TEXT("later air frame, no hitbox (armor, victim, grab, wind): blocked"), UGSTN_FallingMode::ShouldBlockSnap(EGSTN_FallStartSnap::FirstAirFrameOnly, false, false));
	TestTrue(TEXT("later air frame with a hitbox: blocked"), UGSTN_FallingMode::ShouldBlockSnap(EGSTN_FallStartSnap::FirstAirFrameOnly, false, true));
	TestTrue(TEXT("hitbox rule: blocked with a hitbox"), UGSTN_FallingMode::ShouldBlockSnap(EGSTN_FallStartSnap::NotWhileHitboxActive, false, true));
	TestFalse(TEXT("hitbox rule: not without one"), UGSTN_FallingMode::ShouldBlockSnap(EGSTN_FallStartSnap::NotWhileHitboxActive, false, false));
	TestFalse(TEXT("stock: never blocked"), UGSTN_FallingMode::ShouldBlockSnap(EGSTN_FallStartSnap::Stock, false, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_FallingModeAirNudgeTest, "GSTNCombat.NP.FallingMode.AirNudges",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FGSTN_FallingModeAirNudgeTest::RunTest(const FString& Parameters)
{
	// Owner 2026-11-29: corner and ledge correction. The pure rules; the swept behaviour is checked in game on the desktop
	const FVector Up(0.0, 0.0, 1.0);

	// The search: the smallest clear step, in a fixed order, the last one clamped to the maximum
	TestEqual(TEXT("first clear step"), UGSTN_FallingMode::FindNudgeDistance(14.f, 2.f, [](float D) { return D >= 5.f; }), 6.f);
	TestEqual(TEXT("last step clamped to the max"), UGSTN_FallingMode::FindNudgeDistance(13.f, 2.f, [](float D) { return D >= 12.5f; }), 13.f);
	TestEqual(TEXT("nothing clear: -1"), UGSTN_FallingMode::FindNudgeDistance(14.f, 2.f, [](float) { return false; }), -1.f);
	TestEqual(TEXT("off: -1"), UGSTN_FallingMode::FindNudgeDistance(0.f, 2.f, [](float) { return true; }), -1.f);

	// Ceiling edges: the sweep normal tells the side; a flat underside right above the axis is a real bonk
	const FVector EdgeOnLeft = FVector(1.0, 0.0, -1.0).GetSafeNormal();
	TestTrue(TEXT("an edge above is a ceiling hit"), UGSTN_FallingMode::IsCeilingHit(EdgeOnLeft, Up));
	TestFalse(TEXT("a wall is not a ceiling hit"), UGSTN_FallingMode::IsCeilingHit(FVector(1.0, 0.0, 0.0), Up));
	TestTrue(TEXT("nudged away from the edge"), UGSTN_FallingMode::CornerNudgeDirection(EdgeOnLeft, Up).Equals(FVector(1.0, 0.0, 0.0), 1e-6));
	TestTrue(TEXT("flat underside: no side"), UGSTN_FallingMode::CornerNudgeDirection(FVector(0.0, 0.0, -1.0), Up).IsZero());
	TestTrue(TEXT("tilted gravity: the side is across local up"),
		UGSTN_FallingMode::CornerNudgeDirection(FVector(0.0, 1.0, -1.0).GetSafeNormal(), FVector(0.0, 0.0, 1.0)).Equals(FVector(0.0, 1.0, 0.0), 1e-6));

	// Ledges: faces only, and only tops within the pop height
	TestTrue(TEXT("a wall face"), UGSTN_FallingMode::IsLedgeFace(FVector(-1.0, 0.0, 0.0), Up));
	TestFalse(TEXT("a floor is not a ledge face"), UGSTN_FallingMode::IsLedgeFace(FVector(0.0, 0.0, 1.0), Up));
	const FVector Bottom(0.0, 0.0, 100.0);
	TestEqual(TEXT("top 12 cm above the feet: lift 13"), UGSTN_FallingMode::LedgeLift(Bottom, FVector(40.0, 0.0, 112.0), Up, 25.f), 13.f);
	TestEqual(TEXT("top too high: none"), UGSTN_FallingMode::LedgeLift(Bottom, FVector(40.0, 0.0, 130.0), Up, 25.f), -1.f);
	TestEqual(TEXT("top under the feet: none"), UGSTN_FallingMode::LedgeLift(Bottom, FVector(40.0, 0.0, 95.0), Up, 25.f), -1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_FallingModeLongHitstopTest, "GSTNCombat.NP.FallingMode.LandingAfterLongHitstop",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FGSTN_FallingModeLongHitstopTest::RunTest(const FString& Parameters)
{
	// UX-3 regression (2026-12-04): an aerial frozen by a long hitstop (here 3 s, every frame at exactly zero vertical speed, hitbox on or off)
	// near the floor never takes the start-of-fall snap, on any frame of the freeze, and the fall after it is left alone
	const FVector Up(0.0, 0.0, 1.0);
	const EGSTN_FallStartSnap Policy = GetDefault<UGSTN_FallingMode>()->FallStartSnap;
	const float Nudge = GetDefault<UGSTN_FallingMode>()->StartNudgeSpeed;
	TestFalse(TEXT("the step off a ledge still snaps (first air frame)"), UGSTN_FallingMode::ShouldBlockSnap(Policy, true, false));
	bool bAllBlocked = true;
	bool bAllNudged = true;
	for (int32 Frame = 1; Frame <= 180; ++Frame)
	{
		const bool bHitbox = Frame % 2 == 0;
		bAllBlocked &= UGSTN_FallingMode::ShouldBlockSnap(Policy, false, bHitbox);
		const FVector Start = UGSTN_FallingMode::NudgeStartVelocity(FVector(35.0, 0.0, 0.0), Up, Nudge);
		bAllNudged &= Start.Z < 0.0 && Start.Z > -0.1 && FMath::IsNearlyEqual(Start.X, 35.0);
	}
	TestTrue(TEXT("every frozen frame blocks the snap"), bAllBlocked);
	TestTrue(TEXT("every frozen frame starts with a tiny downward speed, horizontal kept"), bAllNudged);
	const FVector Resumed(35.0, 0.0, -420.0);
	TestTrue(TEXT("the fall after the freeze is unchanged"), UGSTN_FallingMode::NudgeStartVelocity(Resumed, Up, Nudge).Equals(Resumed, 0.0));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
