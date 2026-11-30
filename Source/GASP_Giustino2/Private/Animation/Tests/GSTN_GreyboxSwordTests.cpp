// Pure checks of the greybox greatsword helpers (GSTN.Greybox.Sword.*): which names match, and how the hand sword is turned.

#include "Animation/GSTN_GreyboxSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNGreyboxSwordTest
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GreyboxSwordNamesTest, "GSTN.Greybox.Sword.Names", GSTNGreyboxSwordTest::TestFlags)
bool FGSTN_GreyboxSwordNamesTest::RunTest(const FString&)
{
	const FString Moves = TEXT("OverlordRef_FS, OverlordRef_NS,");
	TestTrue(TEXT("F.S montage wields"), UGSTN_GreyboxSubsystem::NameHasPart(TEXT("AM_OverlordRef_FSGanon"), Moves));
	TestTrue(TEXT("F.S Aerial montage wields"), UGSTN_GreyboxSubsystem::NameHasPart(TEXT("AM_OverlordRef_FSAirIke"), Moves));
	TestTrue(TEXT("case-insensitive"), UGSTN_GreyboxSubsystem::NameHasPart(TEXT("am_overlordref_nsike"), Moves));
	TestFalse(TEXT("the kick nair does not"), UGSTN_GreyboxSubsystem::NameHasPart(TEXT("AM_OverlordRef_NLAirGanon"), Moves));
	TestFalse(TEXT("empty list never"), UGSTN_GreyboxSubsystem::NameHasPart(TEXT("AM_OverlordRef_FSGanon"), TEXT(" , ")));
	TestTrue(TEXT("kit rule unchanged"), UGSTN_GreyboxSubsystem::KitCarriesSword(TEXT("KIT_Test_Overlord"), TEXT("Overlord")));
	TestFalse(TEXT("playtest kit has no back sword"), UGSTN_GreyboxSubsystem::KitCarriesSword(TEXT("KIT_Test_Playtest"), TEXT("Overlord")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GreyboxSwordRotationTest, "GSTN.Greybox.Sword.Rotation", GSTNGreyboxSwordTest::TestFlags)
bool FGSTN_GreyboxSwordRotationTest::RunTest(const FString&)
{
	// A vertical chop straight ahead: blade forward (+X), turning about the right (+Y) axis. The blade (local Z) is the forearm and the width
	// (local X) lies in the cut's plane (X-Z), so the edge leads downward
	const FQuat Chop = UGSTN_GreyboxSubsystem::HandSwordRotation(FVector::ForwardVector, FVector::RightVector, FVector::RightVector);
	TestTrue(TEXT("blade along the forearm"), Chop.GetAxisZ().Equals(FVector::ForwardVector, 1e-4));
	TestTrue(TEXT("width in the swing plane"), FMath::IsNearlyZero(Chop.GetAxisX().Y, 1e-4));
	TestTrue(TEXT("width across the blade"), FMath::IsNearlyZero(Chop.GetAxisX().X, 1e-4));

	// A horizontal swing: turning about up, the width is horizontal
	const FQuat Swing = UGSTN_GreyboxSubsystem::HandSwordRotation(FVector::ForwardVector, FVector::UpVector, FVector::RightVector);
	TestTrue(TEXT("horizontal swing: width horizontal"), FMath::IsNearlyZero(Swing.GetAxisX().Z, 1e-4));

	// A normal along the blade (no measurable plane) falls back, and the result is always a proper rotation
	const FQuat Fallback = UGSTN_GreyboxSubsystem::HandSwordRotation(FVector::UpVector, FVector::UpVector, FVector::RightVector);
	TestTrue(TEXT("fallback blade up"), Fallback.GetAxisZ().Equals(FVector::UpVector, 1e-4));
	TestTrue(TEXT("fallback normalised"), Fallback.IsNormalized());
	return true;
}

#endif
