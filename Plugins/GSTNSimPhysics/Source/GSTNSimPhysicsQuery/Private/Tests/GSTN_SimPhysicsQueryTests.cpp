// J1/J2/J3 tests on a throwaway game world: the level copy picks up a static collider, Jolt answers a ray, a sweep and a MoveComponent
// where Chaos does (within the compare mode's tolerances), on the same world, and Movable colliders follow their components as kinematic
// bodies.

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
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
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_SimPhysicsLevelCopyTest, "GSTNSimPhysics.Query.LevelCopy", GSTNSimPhysicsQueryTests::Flags)
bool FGSTN_SimPhysicsLevelCopyTest::RunTest(const FString& Parameters)
{
	FRig Rig;
	const TUniquePtr<FGSTN_SimPhysicsWorldScene> Scene = FGSTN_SimPhysicsWorldScene::Build(*Rig.World);
	const TUniquePtr<FGSTN_SimPhysicsWorldScene> Again = FGSTN_SimPhysicsWorldScene::Build(*Rig.World);
	TestEqual(TEXT("Building the same world twice gives the same hash"), Again->GetHash(), Scene->GetHash());

	bool bFloorCopied = false;
	bool bBallStatic = false;
	for (int32 Body = 0; Body < Scene->GetNumStaticBodies(); ++Body)
	{
		bFloorCopied |= Scene->GetBodyComponent(Body) == Rig.Floor;
		bBallStatic |= Scene->GetBodyComponent(Body) == Rig.Ball;
	}
	TestTrue(TEXT("The static floor is in the level copy"), bFloorCopied);
	TestFalse(TEXT("The movable ball is not in the level copy"), bBallStatic);
	TestTrue(TEXT("...it is a kinematic body (J3)"), Scene->HasKinematicBodies(Rig.Ball));
	TestFalse(TEXT("...and the floor is not"), Scene->HasKinematicBodies(Rig.Floor));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_SimPhysicsAgreesWithChaosTest, "GSTNSimPhysics.Query.AgreesWithChaos", GSTNSimPhysicsQueryTests::Flags)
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

namespace GSTNSimPhysicsQueryTests
{
	/** A pawn-like actor: a Movable capsule root (radius 34, half height 88) blocking everything, at Location */
	UCapsuleComponent* SpawnPawnCapsule(UWorld& World, const FVector& Location, const TCHAR* Name)
	{
		AActor* Actor = World.SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		UCapsuleComponent* Capsule = NewObject<UCapsuleComponent>(Actor, Name);
		Capsule->SetMobility(EComponentMobility::Movable);
		Capsule->InitCapsuleSize(34.f, 88.f);
		Capsule->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Capsule->SetWorldLocation(Location);
		Actor->SetRootComponent(Capsule);
		Capsule->RegisterComponent();
		return Capsule;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_SimPhysicsKinematicTest, "GSTNSimPhysics.Query.Kinematic", GSTNSimPhysicsQueryTests::Flags)
bool FGSTN_SimPhysicsKinematicTest::RunTest(const FString& Parameters)
{
	FRig Rig;
	UCapsuleComponent* Pawn = SpawnPawnCapsule(*Rig.World, FVector(0.0, 300.0, 120.0), TEXT("PawnCapsule"));
	const TUniquePtr<FGSTN_SimPhysicsWorldScene> Scene = FGSTN_SimPhysicsWorldScene::Build(*Rig.World);
	TestTrue(TEXT("The pawn capsule is a kinematic body"), Scene->HasKinematicBodies(Pawn));
	const uint32 LevelHash = Scene->GetHash();

	// A 10 cm sphere swept along X through the capsule's centre height: it touches the capsule 44 cm before its axis
	const FVector Start(-400.0, 300.0, 120.0);
	const FVector End(400.0, 300.0, 120.0);
	const FCollisionShape Probe = FCollisionShape::MakeSphere(10.f);
	FCollisionQueryParams Params;
	Params.AddIgnoredComponent(Rig.Ball);
	auto ExpectCapsuleAt = [&](const TCHAR* What, double CapsuleX)
	{
		FHitResult Jolt;
		const bool bJolt = Scene->SweepSingleByChannel(Jolt, Start, End, FQuat::Identity, ECC_Pawn, Probe, Params, FCollisionResponseParams::DefaultResponseParam);
		if (TestTrue(*FString::Printf(TEXT("%s: Jolt hits the capsule"), What), bJolt))
		{
			TestTrue(*FString::Printf(TEXT("%s: the capsule component"), What), Jolt.GetComponent() == Pawn);
			TestEqual(*FString::Printf(TEXT("%s: distance"), What), double(Jolt.Distance), CapsuleX - 44.0 - Start.X, JoltDistanceTolerance);
		}
		// Chaos on the same world, for the log (its scene follows the component on its own)
		FHitResult Chaos;
		const bool bChaos = Rig.World->SweepSingleByChannel(Chaos, Start, End, FQuat::Identity, ECC_Pawn, Probe, Params);
		AddInfo(FString::Printf(TEXT("%s: Chaos hit %d distance %.3f, Jolt hit %d distance %.3f"), What, int32(bChaos), Chaos.Distance, int32(bJolt),
			Jolt.Distance));
	};
	ExpectCapsuleAt(TEXT("At spawn"), 0.0);
	const uint32 FirstPlaceHash = Scene->GetKinematicHash();

	// 1. Teleported outside MoveComponent (a rollback restore, a spawn point): the next query finds the body at the new place
	Pawn->SetWorldLocation(FVector(200.0, 300.0, 120.0));
	ExpectCapsuleAt(TEXT("Teleported"), 200.0);
	TestNotEqual(TEXT("The kinematic hash follows the capsule"), Scene->GetKinematicHash(), FirstPlaceHash);

	// 2. Moved through the backend's MoveComponent: the body follows at once
	FHitResult MoveHit;
	Scene->MoveComponent(*Pawn, FVector(-100.0, 0.0, 0.0), Pawn->GetComponentQuat(), true, &MoveHit, MOVECOMP_NoFlags, ETeleportType::None);
	TestTrue(TEXT("MoveComponent: nothing in the way"), !MoveHit.bBlockingHit);
	ExpectCapsuleAt(TEXT("Moved"), 100.0);

	// Back where it started: the same kinematic hash; the level hash never moved
	Pawn->SetWorldLocation(FVector(0.0, 300.0, 120.0));
	TestEqual(TEXT("Same place, same kinematic hash"), Scene->GetKinematicHash(), FirstPlaceHash);
	TestEqual(TEXT("The scene hash covers the level only"), Scene->GetHash(), LevelHash);

	// A pawn's own sweeps never see its own capsule: they ignore their owner (Mover's queries, MoveComponent), so a sweep that starts inside
	// the capsule is not a start-penetrating hit on it
	const FCollisionQueryParams SelfParams(NAME_None, false, Pawn->GetOwner());
	TestFalse(TEXT("A sweep ignoring the pawn's actor passes through its own capsule"), Scene->SweepTestByChannel(FVector(0.0, 300.0, 120.0),
		FVector(0.0, 300.0, 170.0), FQuat::Identity, ECC_Pawn, Probe, SelfParams, FCollisionResponseParams::DefaultResponseParam));
	TestTrue(TEXT("...and the same sweep without the ignore starts inside it"), Scene->SweepTestByChannel(FVector(0.0, 300.0, 120.0),
		FVector(0.0, 300.0, 170.0), FQuat::Identity, ECC_Pawn, Probe, FCollisionQueryParams::DefaultQueryParam, FCollisionResponseParams::DefaultResponseParam));

	// 3. Spawned after the build: found on the next refresh (its components exist by then)
	Scene->OnBeginFrame();
	UCapsuleComponent* Late = SpawnPawnCapsule(*Rig.World, FVector(0.0, -300.0, 120.0), TEXT("LateCapsule"));
	TestFalse(TEXT("Spawned: not known before a refresh"), Scene->HasKinematicBodies(Late));
	FHitResult LateHit;
	TestTrue(TEXT("Spawned: the next query sees it"), Scene->SweepSingleByChannel(LateHit, FVector(-400.0, -300.0, 120.0), FVector(400.0, -300.0, 120.0),
		FQuat::Identity, ECC_Pawn, Probe, Params, FCollisionResponseParams::DefaultResponseParam) && LateHit.GetComponent() == Late);

	// 4. Collision switched off and on again (a pawn that dies and respawns): no body while off, a body again when on
	Pawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FHitResult OffHit;
	TestFalse(TEXT("Collision off: no hit"), Scene->SweepSingleByChannel(OffHit, Start, End, FQuat::Identity, ECC_Pawn, Probe, Params,
		FCollisionResponseParams::DefaultResponseParam));
	Pawn->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	ExpectCapsuleAt(TEXT("Collision on again"), 0.0);

	// 5. Destroyed: its bodies go on the next refresh
	Pawn->DestroyComponent();
	Scene->OnBeginFrame();
	TestFalse(TEXT("Destroyed: no bodies"), Scene->HasKinematicBodies(Pawn));
	FHitResult GoneHit;
	TestFalse(TEXT("Destroyed: the sweep passes"), Scene->SweepSingleByChannel(GoneHit, Start, End, FQuat::Identity, ECC_Pawn, Probe, Params,
		FCollisionResponseParams::DefaultResponseParam));
	TestTrue(TEXT("The late capsule is still there"), Scene->HasKinematicBodies(Late));
	return true;
}

#endif
