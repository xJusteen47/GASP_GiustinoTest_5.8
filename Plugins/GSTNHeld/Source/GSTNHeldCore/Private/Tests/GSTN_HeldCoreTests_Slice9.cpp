// Held objects, pure core tests of slice 9 (GSTNHeld.Core.*): the plan's G9 thrown enemies (lift rules, the enemy throw slot).

#include "GSTN_HeldSettings.h"
#include "GSTN_HeldSlots.h"
#include "GSTN_HeldTags.h"
#include "GSTN_HeldTypes.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_HeldEnemyLiftTest, "GSTNHeld.Core.EnemyLift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGSTN_HeldEnemyLiftTest::RunTest(const FString& Parameters)
{
	FGSTN_EnemyThrowTuning Tuning;
	Tuning.DefaultEnemyWeight = 40.f;
	Tuning.LiftRule = EGSTN_EnemyLiftRule::WeightVsCapacity;
	TestTrue(TEXT("weight within capacity lifts"), FGSTN_EnemyLiftRules::CanLift(Tuning, 45.f, 50.f, false));
	TestTrue(TEXT("weight equal to capacity lifts"), FGSTN_EnemyLiftRules::CanLift(Tuning, 50.f, 50.f, false));
	TestFalse(TEXT("heavier than the capacity does not"), FGSTN_EnemyLiftRules::CanLift(Tuning, 51.f, 50.f, false));
	TestTrue(TEXT("no weight attribute: the default weight"), FGSTN_EnemyLiftRules::CanLift(Tuning, 0.f, 50.f, false));
	TestFalse(TEXT("the default weight over a weak grabber"), FGSTN_EnemyLiftRules::CanLift(Tuning, 0.f, 30.f, false));
	TestFalse(TEXT("the no-lift tag forbids it"), FGSTN_EnemyLiftRules::CanLift(Tuning, 1.f, 50.f, true));

	Tuning.LiftRule = EGSTN_EnemyLiftRule::AnyGrabbed;
	TestTrue(TEXT("any grabbed: weight ignored"), FGSTN_EnemyLiftRules::CanLift(Tuning, 500.f, 50.f, false));
	TestFalse(TEXT("any grabbed: the tag still forbids"), FGSTN_EnemyLiftRules::CanLift(Tuning, 1.f, 50.f, true));

	Tuning.bEnabled = false;
	TestFalse(TEXT("off: never"), FGSTN_EnemyLiftRules::CanLift(Tuning, 1.f, 50.f, false));

	Tuning.FullLoadSpeedScale = 0.5f;
	TestEqual(TEXT("no load: full speed"), FGSTN_EnemyLiftRules::SpeedScale(Tuning, 0.f), 1.f);
	TestEqual(TEXT("full load: the setting"), FGSTN_EnemyLiftRules::SpeedScale(Tuning, 1.f), 0.5f);
	TestEqual(TEXT("over full load clamps"), FGSTN_EnemyLiftRules::SpeedScale(Tuning, 3.f), 0.5f);
	TestEqual(TEXT("the attribute wins over the default"), FGSTN_EnemyLiftRules::EnemyWeight(Tuning, 70.f), 70.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_HeldEnemyThrowSlotTest, "GSTNHeld.Core.EnemyThrowSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGSTN_HeldEnemyThrowSlotTest::RunTest(const FString& Parameters)
{
	using namespace GSTNHeldTags;
	const TArray<FGSTN_InputSlotSpec> Slots = UGSTN_HeldSlots::Build();
	const TArray<FGSTN_HeldSlotBinding> Bindings = UGSTN_HeldSlots::DefaultBindings();
	const FGSTN_InputSlotSpec* Enemy = Slots.FindByPredicate([](const FGSTN_InputSlotSpec& S) { return S.Command == Command_Held_ThrowEnemy.GetTag(); });
	const FGSTN_InputSlotSpec* Object = Slots.FindByPredicate([](const FGSTN_InputSlotSpec& S) { return S.Command == Command_Held_Throw.GetTag(); });
	if (!TestNotNull(TEXT("an enemy throw slot"), Enemy) || !TestNotNull(TEXT("an object throw slot"), Object))
	{
		return false;
	}
	TestTrue(TEXT("its own priority, never ambiguous with the object throw"), Enemy->PriorityOffset != Object->PriorityOffset);
	TestTrue(TEXT("above the grab's kit throws (link role offset 100)"), Enemy->PriorityOffset > 100);
	const FGSTN_HeldSlotBinding* Binding = Bindings.FindByPredicate([](const FGSTN_HeldSlotBinding& B) { return B.Command == Command_Held_ThrowEnemy.GetTag(); });
	TestTrue(TEXT("requires a lifted enemy, not an object"), Binding && Binding->Requirements.RequireTags.HasTagExact(Held_CarryingEnemy)
		&& Binding->Requirements.IgnoreTags.HasTagExact(Held_Carrying));
	TestTrue(TEXT("the thrown enemy source is a thrown source"), Source_ThrownEnemy.GetTag().MatchesTag(FGameplayTag::RequestGameplayTag(TEXT("Combat.Source.Thrown"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_HeldAimingEnemyTest, "GSTNHeld.Core.AimingEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGSTN_HeldAimingEnemyTest::RunTest(const FString& Parameters)
{
	// Owner 2026-12-01 (option A): Combat.Held.AimingEnemy = lifting + the throw button held past AimHoldFrames; it stops the escape timer
	FGSTN_HeldThrowInput Input;
	Input.AimHoldFrames = 12;
	TestFalse(TEXT("a tap is not an aim"), FGSTN_HeldRules::IsAimingLiftedEnemy(true, true, 11, Input));
	TestTrue(TEXT("held AimHoldFrames while lifting aims"), FGSTN_HeldRules::IsAimingLiftedEnemy(true, true, 12, Input));
	TestFalse(TEXT("released: no aim"), FGSTN_HeldRules::IsAimingLiftedEnemy(true, false, 200, Input));
	TestFalse(TEXT("not lifting (an object, or nothing): no aim of an enemy"), FGSTN_HeldRules::IsAimingLiftedEnemy(false, true, 200, Input));
	TestEqual(TEXT("the code default stops the timer while aiming (owner's test value)"), FGSTN_EnemyThrowTuning().EscapeTimeScaleWhileAiming, 0.f);
	TestTrue(TEXT("the tag is native"), GSTNHeldTags::Held_AimingEnemy.GetTag().IsValid());

	// Owner 2026-12-01, option A: the thrown body follows the shot, with the shot's gravity unless the tuning names its own
	FGSTN_EnemyThrowTuning Tuning;
	TestTrue(TEXT("the body follows the shot by default"), Tuning.bBodyFollowsShot);
	TestEqual(TEXT("with the shot's gravity"), Tuning.GetBodyFlightGravity(), static_cast<float>(Tuning.Throw.GravityAccel.Size()));
	Tuning.BodyFlightGravity = 1500.f;
	TestEqual(TEXT("or the tuning's"), Tuning.GetBodyFlightGravity(), 1500.f);
	Tuning.bBodyFollowsShot = false;
	TestEqual(TEXT("off: none"), Tuning.GetBodyFlightGravity(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_HeldEnemyBodyShotTest, "GSTNHeld.Core.EnemyBodyShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGSTN_HeldEnemyBodyShotTest::RunTest(const FString& Parameters)
{
	const int32 Takeoff = FGSTN_EnemyLiftRules::BodyShotTakeoffFrames;
	TestTrue(TEXT("body gone: the shot ends"), FGSTN_EnemyLiftRules::ShouldEndBodyShot(false, true, true, 5));
	TestFalse(TEXT("still parked on the throw frame: the shot flies"), FGSTN_EnemyLiftRules::ShouldEndBodyShot(true, false, false, 0));
	TestFalse(TEXT("still parked within the takeoff: the shot flies"), FGSTN_EnemyLiftRules::ShouldEndBodyShot(true, false, false, Takeoff));
	TestTrue(TEXT("never took off: the shot ends"), FGSTN_EnemyLiftRules::ShouldEndBodyShot(true, false, false, Takeoff + 1));
	TestFalse(TEXT("flying: the shot flies"), FGSTN_EnemyLiftRules::ShouldEndBodyShot(true, true, true, 40));
	TestFalse(TEXT("first falling frame after the takeoff window: the shot flies"), FGSTN_EnemyLiftRules::ShouldEndBodyShot(true, false, true, Takeoff + 5));
	TestTrue(TEXT("landed: the shot ends"), FGSTN_EnemyLiftRules::ShouldEndBodyShot(true, true, false, 41));
	return true;
}

#endif
