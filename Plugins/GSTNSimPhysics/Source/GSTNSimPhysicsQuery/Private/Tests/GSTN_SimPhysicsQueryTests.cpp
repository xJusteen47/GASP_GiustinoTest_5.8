// J1/J2 tests on a throwaway game world: the level copy picks up a static collider, and Jolt answers a ray, a sweep and a MoveComponent
// where Chaos does (within the compare mode's tolerances), on the same world.

#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GSTN_SimPhysicsWorldScene.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNSimPhysicsQueryTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr double JoltDistanceTolerance = 0.5;
	const double NormalDot = FMath::Cos(FMath::DegreesToRadians(2.0));

	/** A throwaway game world (the GSTNLevelObjects tests' rig) with a static floor box, turned and stretched, and a movable sphere above */
	struct FRig
	{
		UWorld* World = nullptr;
		UBoxComponent* Floor = nullptr;
		USphereComponent* Ball = nullptr;

		FRig()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("GSTNSimPhysicsQueryTestWorld"));
			World->AddToRoot();
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());

			AActor* FloorActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
			Floor = NewObject<UBoxComponent>(FloorActor, TEXT("Floor"));
			Floor->SetMobility(EComponentMobility::Static);
			Floor->SetBoxExtent(FVector(500.0, 500.0, 20.0), false);
			Floor->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Floor->SetWorldTransform(FTransform(FRotator(0.0, 30.0, 0.0), FVector(0.0, 0.0, -20.0), FVector(1.0, 2.0, 1.0)));
			FloorActor->SetRootComponent(Floor);
			Floor->RegisterComponent();

			AActor* BallActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
			Ball = NewObject<USphereComponent>(BallActor, TEXT("Ball"));
			Ball->SetMobility(EComponentMobility::Movable);
			Ball->InitSphereRadius(20.f);
			Ball->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Ball->SetWorldLocation(FVector(100.0, 100.0, 200.0));
			BallActor->SetRootComponent(Ball);
			Ball->RegisterComponent();
		}

		~FRig()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
			World->RemoveFromRoot();
		}
	};
}

using namespace GSTNSimPhysicsQueryTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_SimPhysicsLevelCopyTest, "GSTNSimPhysics.Query.LevelCopy", GSTNSimPhysicsQueryTests::TestFlags)
bool FGSTN_SimPhysicsLevelCopyTest::RunTest(const FString& Parameters)
{
	FRig Rig;
	const TUniquePtr<FGSTN_SimPhysicsWorldScene> Scene = FGSTN_SimPhysicsWorldScene::Build(*Rig.World);
	const TUniquePtr<FGSTN_SimPhysicsWorldScene> Again = FGSTN_SimPhysicsWorldScene::Build(*Rig.World);
	TestEqual(TEXT("Building the same world twice gives the same hash"), Again->GetHash(), Scene->GetHash());

	bool bFloorCopied = false;
	bool bBallCopied = false;
	for (int32 Body = 0; Body < Scene->GetNumBodies(); ++Body)
	{
		bFloorCopied |= Scene->GetBodyComponent(Body) == Rig.Floor;
		bBallCopied |= Scene->GetBodyComponent(Body) == Rig.Ball;
	}
	TestTrue(TEXT("The static floor is in the scene"), bFloorCopied);
	TestFalse(TEXT("The movable ball is not (moving bodies are J3)"), bBallCopied);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_SimPhysicsAgreesWithChaosTest, "GSTNSimPhysics.Query.AgreesWithChaos", GSTNSimPhysicsQueryTests::TestFlags)
bool FGSTN_SimPhysicsAgreesWithChaosTest::RunTest(const FString& Parameters)
{
	FRig Rig;
	const TUniquePtr<FGSTN_SimPhysicsWorldScene> Scene = FGSTN_SimPhysicsWorldScene::Build(*Rig.World);
	FCollisionQueryParams Params;
	Params.AddIgnoredComponent(Rig.Ball);
	Params.bReturnPhysicalMaterial = true;

	auto Agree = [this](const TCHAR* What, bool bChaos, const FHitResult& Chaos, bool bJolt, const FHitResult& Jolt)
	{
		TestEqual(*FString::Printf(TEXT("%s: hit"), What), bJolt, bChaos);
		if (bChaos && bJolt)
		{
			TestTrue(*FString::Printf(TEXT("%s: distance %.3f vs %.3f"), What, Chaos.Distance, Jolt.Distance),
				FMath::Abs(double(Chaos.Distance) - double(Jolt.Distance)) <= JoltDistanceTolerance);
			TestTrue(*FString::Printf(TEXT("%s: normal"), What), FVector::DotProduct(Chaos.Normal, Jolt.Normal) >= NormalDot);
			TestTrue(*FString::Printf(TEXT("%s: component"), What), Chaos.GetComponent() == Jolt.GetComponent());
			TestTrue(*FString::Printf(TEXT("%s: actor handle"), What), Chaos.HitObjectHandle.FetchActor() == Jolt.HitObjectHandle.FetchActor());
		}
	};

	FHitResult Chaos;
	FHitResult Jolt;
	const FVector Start(100.0, 100.0, 300.0);
	const FVector End(100.0, 100.0, -300.0);
	bool bChaos = Rig.World->LineTraceSingleByChannel(Chaos, Start, End, ECC_Visibility, Params);
	bool bJolt = Scene->LineTraceSingleByChannel(Jolt, Start, End, ECC_Visibility, Params, FCollisionResponseParams::DefaultResponseParam);
	Agree(TEXT("Ray"), bChaos, Chaos, bJolt, Jolt);

	bChaos = Rig.World->SweepSingleByChannel(Chaos, Start, End, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30.f, 90.f), Params);
	bJolt = Scene->SweepSingleByChannel(Jolt, Start, End, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30.f, 90.f), Params,
		FCollisionResponseParams::DefaultResponseParam);
	Agree(TEXT("Capsule sweep"), bChaos, Chaos, bJolt, Jolt);

	// MoveComponent: Jolt's placement first (no move), then Chaos really moves the ball; both from the same start
	FHitResult JoltMoveHit;
	FVector JoltLocation;
	const FVector Delta(0.0, 0.0, -400.0);
	Scene->ComputeMove(*Rig.Ball, Delta, Rig.Ball->GetComponentQuat(), true, MOVECOMP_NoFlags, JoltMoveHit, JoltLocation);
	FHitResult ChaosMoveHit;
	Rig.Ball->MoveComponent(Delta, Rig.Ball->GetComponentQuat(), true, &ChaosMoveHit);
	const FVector ChaosLocation = Rig.Ball->GetComponentLocation();
	TestTrue(*FString::Printf(TEXT("Move: end %s vs %s"), *ChaosLocation.ToCompactString(), *JoltLocation.ToCompactString()),
		FVector::Dist(ChaosLocation, JoltLocation) <= JoltDistanceTolerance);
	TestEqual(TEXT("Move: blocked in both"), bool(JoltMoveHit.bBlockingHit), bool(ChaosMoveHit.bBlockingHit));
	// Contact at Z 20 after 180 of 400 cm; pulled back by 1 cm + 0.1 % of 400 cm = 1.4 cm
	TestEqual(TEXT("Move: stops above the floor, pulled back"), JoltLocation.Z, 21.4, 0.05);

	// And Jolt's MoveComponent really places the component there
	Rig.Ball->SetWorldLocation(FVector(100.0, 100.0, 200.0));
	FHitResult PlacedHit;
	TestTrue(TEXT("Jolt move reports movement"), Scene->MoveComponent(*Rig.Ball, Delta, Rig.Ball->GetComponentQuat(), true, &PlacedHit, MOVECOMP_NoFlags,
		ETeleportType::None));
	TestTrue(TEXT("Jolt move: the component is where ComputeMove said"), Rig.Ball->GetComponentLocation().Equals(JoltLocation, 1e-3));
	return true;
}

#endif
