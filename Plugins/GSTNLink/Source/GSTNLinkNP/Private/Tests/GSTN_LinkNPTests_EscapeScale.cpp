// Links, Network Prediction half: the grabbed side's escape frame under its grabber's escape time scale (owner 2026-12-01: a lifted enemy does
// not escape while its grabber aims). No world: the link tick's rule on a fragment, frame by frame as the tick runs it.

#include "GSTN_LinkNPTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GSTN_LinkWatchdog.h"
#include "Movement/GSTN_LinkThrownFlight.h"
#include "Sim/GSTN_LinkMash.h"
#include "Sim/GSTN_LinkSnapshotExt.h"
#include "State/GSTN_LinkEscapeScale.h"
#include "State/GSTN_LinkMath.h"

namespace GSTNLinkNPTests_EscapeScale
{

using namespace GSTNLinkNPTest;

constexpr int32 LinkFrame = 2000;
constexpr int32 GrabberId = 11;
constexpr int32 InitialFrames = 70;

/** The frame the grabbed side escapes on when its grabber's scale is ScaleQ during [AimFrom, AimTo) and normal outside; INDEX_NONE if never by Last */
int32 EscapeFrame(uint8 ScaleQ, int32 AimFrom, int32 AimTo, int32 Last)
{
	FGSTN_LinkFragment Grabbed = MakeLinked(1, 2, GrabberId, 1, LinkFrame);
	Grabbed.Links.Body.EndFrame = LinkFrame + InitialFrames;
	for (int32 Frame = LinkFrame + 1; Frame <= Last; ++Frame)
	{
		const uint8 Scale = Frame >= AimFrom && Frame < AimTo ? ScaleQ : FGSTN_LinkEscapeScale::NormalQ;
		FGSTN_LinkMash::DelayEscape(Grabbed, Scale, Frame);
		if (UGSTN_LinkMath::MashEscaped(Grabbed.Links.Body.EndFrame, Frame))
		{
			return Frame;
		}
	}
	return INDEX_NONE;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LinkNPEscapeScaleStopTest, "GSTNLink.NP.EscapeScale.StoppedWhileAiming", Flags)

bool FGSTN_LinkNPEscapeScaleStopTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("no aim: the escape frame of the formation"), EscapeFrame(0, 0, 0, LinkFrame + 400), LinkFrame + InitialFrames);
	// Aim from frame +20 for 120 frames (past the 70-frame escape): no escape while aiming, then the 50 frames that were left
	TestEqual(TEXT("aiming 120 frames at scale 0: escapes 120 frames later"), EscapeFrame(0, LinkFrame + 20, LinkFrame + 140, LinkFrame + 400),
		LinkFrame + InitialFrames + 120);
	TestEqual(TEXT("scale 1 (normal) while aiming: unchanged"), EscapeFrame(FGSTN_LinkEscapeScale::NormalQ, LinkFrame + 20, LinkFrame + 140, LinkFrame + 400),
		LinkFrame + InitialFrames);
	const int32 Half = EscapeFrame(FGSTN_LinkEscapeScale::Quantize(0.5f), LinkFrame + 1, LinkFrame + 400, LinkFrame + 400);
	TestTrue(FString::Printf(TEXT("half speed from the grab: about twice the time (escaped %d frames after the grab)"), Half == INDEX_NONE ? -1 : Half - LinkFrame),
		Half >= LinkFrame + 2 * InitialFrames - 3 && Half <= LinkFrame + 2 * InitialFrames + 3);

	// Past the escape frame nothing pushes it any more (the watchdog breaks on it)
	FGSTN_LinkFragment Escaped = MakeLinked(1, 2, GrabberId, 1, LinkFrame);
	Escaped.Links.Body.EndFrame = LinkFrame + 5;
	TestFalse(TEXT("an escape already reached is not delayed"), FGSTN_LinkMash::DelayEscape(Escaped, 0, LinkFrame + 5));
	TestEqual(TEXT("and keeps its frame"), Escaped.Links.Body.EndFrame, LinkFrame + 5);

	// A link without a mash (EndFrame 0) stays without one
	FGSTN_LinkFragment NoMash = MakeLinked(1, 2, GrabberId, 1, LinkFrame);
	TestFalse(TEXT("no mash: nothing"), FGSTN_LinkMash::DelayEscape(NoMash, 0, LinkFrame + 10));

	// The snapshot carries the scale in a byte of the blob, normal by default
	FGSTN_LinkSnapshotExt Ext;
	TestEqual(TEXT("the snapshot's default is the normal scale"), Ext.EscapeScaleQ, FGSTN_LinkEscapeScale::NormalQ);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LinkNPThrownFlightTest, "GSTNLink.NP.ThrownFlight.FollowsTheShotArc", Flags)

bool FGSTN_LinkNPThrownFlightTest::RunTest(const FString& Parameters)
{
	// Owner 2026-12-01, option A: a thrown body flies the shot's arc. The mode adds its own gravity (the fighters' ~3030 cm/s2); the flight
	// adds the difference, so the body's net gravity is the shot's 980
	const FVector Up = FVector::UpVector;
	const FVector MoverGravity(0.0, 0.0, -3030.0);
	const double Dt = 1.0 / 60.0;
	const FVector Correction = FGSTN_LinkThrownFlight::GravityCorrection(Up, 980.f, MoverGravity, Dt);
	TestTrue(TEXT("net gravity per frame is the shot's"), (MoverGravity * Dt + Correction).Equals(FVector(0.0, 0.0, -980.0 * Dt), 1.0e-6));

	// Integrated as Mover's falling mode does (explicit, the frame's velocity then the move), against the shot's ballistic path at the same
	// step: the same velocity, the same gravity, so the same apex and the same time to come back to the launch height
	const FVector Launch(800.0, 0.0, 400.0);
	FVector Body = FVector::ZeroVector;
	FVector Velocity = Launch;
	double Apex = 0.0;
	int32 Frames = 0;
	for (; Frames < 600; ++Frames)
	{
		Velocity += MoverGravity * Dt + Correction;
		Body += Velocity * Dt;
		Apex = FMath::Max(Apex, Body.Z);
		if (Body.Z <= 0.0 && Velocity.Z < 0.0)
		{
			break;
		}
	}
	const double ShotApex = Launch.Z * Launch.Z / (2.0 * 980.0);
	TestTrue(FString::Printf(TEXT("apex of the shot's arc (%.1f vs %.1f cm)"), Apex, ShotApex), FMath::Abs(Apex - ShotApex) < 5.0);
	const double ShotRange = Launch.X * 2.0 * Launch.Z / 980.0;
	TestTrue(FString::Printf(TEXT("lands where the shot lands (%.0f vs %.0f cm)"), Body.X, ShotRange), FMath::Abs(Body.X - ShotRange) < 20.0);

	// The gravity comes from the plugin that throws (registered by source), none = the flag does nothing
	const FName Source(TEXT("GSTNLinkThrownFlightTest"));
	const float Before = FGSTN_LinkThrownFlight::GetGravity();
	FGSTN_LinkThrownFlight::SetGravity(Source, 12345.f);
	TestEqual(TEXT("registered"), FGSTN_LinkThrownFlight::GetGravity(), 12345.f);
	FGSTN_LinkThrownFlight::Clear(Source);
	TestEqual(TEXT("cleared"), FGSTN_LinkThrownFlight::GetGravity(), Before);
	TestTrue(TEXT("its own exit flag bit"), (GSTNLinkExitFlags::ThrownFlight & (GSTNLinkExitFlags::Teleport | GSTNLinkExitFlags::Fallback | GSTNLinkExitFlags::InitiatorPlaced)) == 0);
	return true;
}

} // namespace GSTNLinkNPTests_EscapeScale

#endif
