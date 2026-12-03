// Links, pure core tests of the escape time scale (GSTNLink.Core.EscapeScale.*): owner 2026-12-01, a lifted enemy does not escape while its
// grabber aims.

#include "GSTN_LinkTestUtils.h"
#include "Misc/AutomationTest.h"
#include "NativeGameplayTags.h"
#include "State/GSTN_LinkEscapeScale.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TestEscapeSlowTag, "Test.Link.EscapeScale.Slow");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TestEscapeStopTag, "Test.Link.EscapeScale.Stop");

	int32 DelayOver(uint8 ScaleQ, int32 First, int32 Frames)
	{
		int32 Total = 0;
		for (int32 Frame = First; Frame < First + Frames; ++Frame)
		{
			Total += FGSTN_LinkEscapeScale::DelayFrames(ScaleQ, Frame);
		}
		return Total;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LinkEscapeScaleDelayTest, "GSTNLink.Core.EscapeScale.DelayFrames", GSTNLinkTest::Flags)

bool FGSTN_LinkEscapeScaleDelayTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("0 quantises to 0"), FGSTN_LinkEscapeScale::Quantize(0.f), static_cast<uint8>(0));
	TestEqual(TEXT("1 quantises to normal"), FGSTN_LinkEscapeScale::Quantize(1.f), FGSTN_LinkEscapeScale::NormalQ);
	TestEqual(TEXT("out of range clamps"), FGSTN_LinkEscapeScale::Quantize(-3.f), static_cast<uint8>(0));
	TestEqual(TEXT("stopped: one frame added every frame (120 frames held = 120 later)"), DelayOver(0, 1000, 120), 120);
	TestEqual(TEXT("normal: nothing"), DelayOver(FGSTN_LinkEscapeScale::NormalQ, 1000, 120), 0);
	// Half speed (128 of 255): the timer advances ~half a frame per frame, so ~half of the frames are given back, spread over the frames
	const int32 Half = DelayOver(FGSTN_LinkEscapeScale::Quantize(0.5f), 1000, 510);
	TestTrue(TEXT("half speed gives back about half"), Half >= 253 && Half <= 256);
	for (int32 Frame = 1; Frame < 600; ++Frame)
	{
		const int32 Delay = FGSTN_LinkEscapeScale::DelayFrames(FGSTN_LinkEscapeScale::Quantize(0.5f), Frame);
		if (Delay < 0 || Delay > 1)
		{
			AddError(FString::Printf(TEXT("never more than one frame at a time (frame %d: %d)"), Frame, Delay));
			break;
		}
	}
	TestEqual(TEXT("the same frame gives the same answer (a resimulation delays exactly as before)"),
		FGSTN_LinkEscapeScale::DelayFrames(77, 4321), FGSTN_LinkEscapeScale::DelayFrames(77, 4321));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LinkEscapeScaleRegistryTest, "GSTNLink.Core.EscapeScale.Registry", GSTNLinkTest::Flags)

bool FGSTN_LinkEscapeScaleRegistryTest::RunTest(const FString& Parameters)
{
	const FName Source(TEXT("GSTNLinkEscapeScaleTest"));
	FGSTN_LinkEscapeScale::Set(Source, TestEscapeSlowTag, 0.5f);
	FGSTN_LinkEscapeScale::Set(Source, TestEscapeStopTag, 0.f);
	FGameplayTagContainer Tags;
	TestEqual(TEXT("no registered tag: normal"), FGSTN_LinkEscapeScale::QuantizedFor(Tags), FGSTN_LinkEscapeScale::NormalQ);
	Tags.AddTag(TestEscapeSlowTag);
	TestEqual(TEXT("the slow tag"), FGSTN_LinkEscapeScale::QuantizedFor(Tags), FGSTN_LinkEscapeScale::Quantize(0.5f));
	Tags.AddTag(TestEscapeStopTag);
	TestEqual(TEXT("two tags: the slowest wins"), FGSTN_LinkEscapeScale::QuantizedFor(Tags), static_cast<uint8>(0));
	FGSTN_LinkEscapeScale::Set(Source, TestEscapeStopTag, 1.f);
	TestEqual(TEXT("Set replaces the source's own pair"), FGSTN_LinkEscapeScale::QuantizedFor(Tags), FGSTN_LinkEscapeScale::Quantize(0.5f));
	FGSTN_LinkEscapeScale::Clear(Source);
	TestEqual(TEXT("cleared: normal again"), FGSTN_LinkEscapeScale::QuantizedFor(Tags), FGSTN_LinkEscapeScale::NormalQ);
	return true;
}

#endif
