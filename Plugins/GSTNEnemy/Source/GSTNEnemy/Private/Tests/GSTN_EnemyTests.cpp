#include "GSTN_EnemyArchetype.h"
#include "GSTN_EnemyStateTree.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_ENEMY_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_EnemySteeringMathTest, "GSTNEnemy.SteeringMath", GSTN_ENEMY_TEST_FLAGS)
bool FGSTN_EnemySteeringMathTest::RunTest(const FString& Parameters)
{
	// Planar target metrics ignore Z difference when Up is +Z
	float DistanceCm = 0.f;
	float FacingErrorDeg = 0.f;
	FVector Direction = FVector::ZeroVector;
	FGSTN_EnemySteeringMath::ComputePlanarTargetMetrics(
		FVector(0.f, 0.f, 0.f), FVector(1.f, 0.f, 0.f), FVector::UpVector,
		FVector(0.f, 200.f, 500.f), DistanceCm, FacingErrorDeg, Direction);
	TestTrue(TEXT("Planar distance ignores Z"), FMath::IsNearlyEqual(DistanceCm, 200.f, 0.1f));
	TestTrue(TEXT("90 deg facing error to +Y"), FMath::IsNearlyEqual(FacingErrorDeg, 90.f, 0.1f));
	TestTrue(TEXT("Direction points +Y"), Direction.Equals(FVector(0.f, 1.f, 0.f), 1.e-3f));

	// Turn rate clamping limits angle step per frame
	const FVector Clamped = FGSTN_EnemySteeringMath::ClampTurnDirection(
		FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), FVector::UpVector, 90.f, 0.1f);
	const float ClampedAngle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(FVector(1.f, 0.f, 0.f), Clamped)));
	TestTrue(TEXT("Turn clamped to 9 deg"), FMath::IsNearlyEqual(ClampedAngle, 9.f, 0.1f));

	// Stick conversion maps world +X -> Stick.Y and world +Y -> Stick.X
	const FVector2D StickForward = FGSTN_EnemySteeringMath::DirectionToStick(FVector(1.f, 0.f, 0.f), 0.5f);
	TestTrue(TEXT("World +X maps to Stick.Y=0.5"), StickForward.Equals(FVector2D(0.f, 0.5f), 1.e-4f));

	// Orbit / retreat directions
	const FVector Left = FGSTN_EnemySteeringMath::ComputeOrbitOrRetreatDirection(FVector(100.f, 0.f, 0.f), FVector::UpVector, 0);
	const FVector Right = FGSTN_EnemySteeringMath::ComputeOrbitOrRetreatDirection(FVector(100.f, 0.f, 0.f), FVector::UpVector, 1);
	const FVector Back = FGSTN_EnemySteeringMath::ComputeOrbitOrRetreatDirection(FVector(100.f, 0.f, 0.f), FVector::UpVector, 2);
	TestTrue(TEXT("Orbit left orthogonal"), FMath::IsNearlyZero(FVector::DotProduct(Left, FVector(1.f, 0.f, 0.f)), 1.e-3f));
	TestTrue(TEXT("Orbit right opposite to left"), Right.Equals(-Left, 1.e-3f));
	TestTrue(TEXT("Retreat opposite to target"), Back.Equals(FVector(-1.f, 0.f, 0.f), 1.e-3f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_EnemyArchetypeTest, "GSTNEnemy.Archetype", GSTN_ENEMY_TEST_FLAGS)
bool FGSTN_EnemyArchetypeTest::RunTest(const FString& Parameters)
{
	UGSTN_EnemyArchetype* Archetype = NewObject<UGSTN_EnemyArchetype>(GetTransientPackage());
	TestNotNull(TEXT("Archetype instantiated"), Archetype);
	TestEqual(TEXT("Default team is 1"), static_cast<int32>(Archetype->Team), 1);

	UGSTN_EnemyConfigComponent* Config = NewObject<UGSTN_EnemyConfigComponent>(GetTransientPackage());
	Config->Archetype = Archetype;
	TestTrue(TEXT("Config component holds Archetype"), Config->Archetype == Archetype);

	// StateTree task/condition descriptors expose instance data types
	const FGSTN_STTask_ApproachTarget ApproachTask;
	const FGSTN_STTask_RequestCommand CommandTask;
	const FGSTN_STCond_TargetInRange RangeCond;
	TestTrue(TEXT("ApproachTask has InstanceDataType"), ApproachTask.GetInstanceDataType() == FGSTN_STTask_ApproachTargetData::StaticStruct());
	TestTrue(TEXT("CommandTask has InstanceDataType"), CommandTask.GetInstanceDataType() == FGSTN_STTask_RequestCommandData::StaticStruct());
	TestTrue(TEXT("RangeCond has InstanceDataType"), RangeCond.GetInstanceDataType() == FGSTN_STCond_TargetInRangeData::StaticStruct());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
