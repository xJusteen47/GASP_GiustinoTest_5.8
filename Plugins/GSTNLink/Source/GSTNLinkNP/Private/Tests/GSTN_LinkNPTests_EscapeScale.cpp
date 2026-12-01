// Links, Network Prediction half: the grabbed side's escape frame under its grabber's escape time scale (owner 2026-12-01: a lifted enemy does
// not escape while its grabber aims). No world: the link tick's rule on a fragment, frame by frame as the tick runs it.

#include "GSTN_LinkNPTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS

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

} // namespace GSTNLinkNPTests_EscapeScale

#endif
