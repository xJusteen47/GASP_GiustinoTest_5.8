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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GreyboxLookTest, "GSTN.Greybox.Look", GSTNGreyboxSwordTest::TestFlags)
bool FGSTN_GreyboxLookTest::RunTest(const FString&)
{
	// #141 T2: one look per pawn, gstn.Greybox.Force > the pawn's component > gstn.Greybox
	using ELook = EGSTN_GreyboxLook;
	TestTrue(TEXT("0 is the real character"), UGSTN_GreyboxSubsystem::LookFromValue(0) == ELook::Real);
	TestTrue(TEXT("1 is the capsule"), UGSTN_GreyboxSubsystem::LookFromValue(1) == ELook::Capsule);
	TestTrue(TEXT("2 is the Rayman"), UGSTN_GreyboxSubsystem::LookFromValue(2) == ELook::Rayman);
	TestTrue(TEXT("any other non-zero value is the capsule, as before the looks"), UGSTN_GreyboxSubsystem::LookFromValue(7) == ELook::Capsule);
	TestTrue(TEXT("no force, no component: the global value"), UGSTN_GreyboxSubsystem::ResolveLook(2, -1, false, ELook::Real) == ELook::Rayman);
	TestTrue(TEXT("the pawn's component beats the global value"), UGSTN_GreyboxSubsystem::ResolveLook(1, -1, true, ELook::Real) == ELook::Real);
	TestTrue(TEXT("a pawn may be greybox when the rest is real"), UGSTN_GreyboxSubsystem::ResolveLook(0, -1, true, ELook::Rayman) == ELook::Rayman);
	TestTrue(TEXT("the force beats the component"), UGSTN_GreyboxSubsystem::ResolveLook(1, 0, true, ELook::Rayman) == ELook::Real);
	TestTrue(TEXT("a force out of range is off"), UGSTN_GreyboxSubsystem::ResolveLook(1, 5, true, ELook::Rayman) == ELook::Rayman);
	return true;
}

#endif
