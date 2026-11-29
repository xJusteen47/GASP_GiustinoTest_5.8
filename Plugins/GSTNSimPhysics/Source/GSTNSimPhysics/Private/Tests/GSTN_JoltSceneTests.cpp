// J1/J2/J3 tests of the Jolt scene: UE's filter rule, query results in Unreal units, the order of multi results, MoveComponent's hit
// choice and pull-back, the body setup conversion, the scene hash, landscape height fields and kinematic bodies. No world: hand-built
// scenes with known answers.

#include "GSTN_JoltScene.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/AggregateGeom.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNJoltSceneTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	/** Jolt holds metres in floats: a few hundredths of a millimetre is the honest tolerance at these distances */
	constexpr double LocationTolerance = 0.01;
	constexpr double NormalTolerance = 1e-3;
	constexpr double TimeTolerance = 1e-4;

	FGSTN_JoltBodyFilter BlockAll(ECollisionChannel ObjectType = ECC_WorldStatic)
	{
		FGSTN_JoltBodyFilter Filter;
		Filter.ObjectType = ObjectType;
		Filter.Responses.SetAllChannels(ECR_Block);
		return Filter;
	}

	FGSTN_JoltShapeDesc Box(const FVector& Center, const FVector& Half)
	{
		FGSTN_JoltShapeDesc Shape;
		Shape.Type = EGSTN_JoltShapeType::Box;
		Shape.Location = Center;
		Shape.HalfExtent = Half;
		return Shape;
	}

	FGSTN_JoltShapeDesc Sphere(const FVector& Center, float Radius)
	{
		FGSTN_JoltShapeDesc Shape;
		Shape.Type = EGSTN_JoltShapeType::Sphere;
		Shape.Location = Center;
		Shape.Radius = Radius;
		return Shape;
	}

	FGSTN_JoltQueryFilter Channel(ECollisionChannel QueryChannel)
	{
		return FGSTN_JoltQueryFilter::ByChannel(QueryChannel, FCollisionQueryParams::DefaultQueryParam, FCollisionResponseParams::DefaultResponseParam);
	}

	/**
	 * Body 0 floor (top at Z 0), 1 sphere, 2 vertical capsule, 3 convex cube, 4 a glass pane (WorldDynamic, ignores Visibility).
	 * Every answer below is worked out by hand from these numbers
	 */
	void BuildLevel(FGSTN_JoltScene& Scene)
	{
		Scene.AddStaticBody(Box(FVector(0, 0, -50), FVector(1000, 1000, 50)), BlockAll());
		Scene.AddStaticBody(Sphere(FVector(500, 0, 100), 50.f), BlockAll());

		FGSTN_JoltShapeDesc Capsule;
		Capsule.Type = EGSTN_JoltShapeType::Capsule;
		Capsule.Location = FVector(-500, 0, 100);
		Capsule.Radius = 40.f;
		Capsule.HalfLength = 60.f;
		Scene.AddStaticBody(Capsule, BlockAll());

		FGSTN_JoltShapeDesc Cube;
		Cube.Type = EGSTN_JoltShapeType::Convex;
		Cube.Location = FVector(0, 500, 50);
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			Cube.Points.Add(FVector(Corner & 1 ? 50 : -50, Corner & 2 ? 50 : -50, Corner & 4 ? 50 : -50));
		}
		Scene.AddStaticBody(Cube, BlockAll());

		FGSTN_JoltBodyFilter Glass = BlockAll(ECC_WorldDynamic);
		Glass.Responses.SetResponse(ECC_Visibility, ECR_Ignore);
		Scene.AddStaticBody(Box(FVector(0, -500, 100), FVector(5, 100, 100)), Glass);
		Scene.Finish();
	}

	bool Single(const FGSTN_JoltScene& Scene, const FVector& Start, const FVector& End, const FCollisionShape& Shape, ECollisionChannel QueryChannel,
		FGSTN_JoltSceneHit& OutHit)
	{
		TArray<FGSTN_JoltSceneHit> Hits;
		const bool bHit = Scene.Trace(Start, End, FQuat::Identity, Shape, Channel(QueryChannel), EGSTN_JoltQueryMode::Single, Hits);
		OutHit = Hits.Num() > 0 ? Hits[0] : FGSTN_JoltSceneHit();
		return bHit && Hits.Num() == 1;
	}
}

using namespace GSTNJoltSceneTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSceneFilterTableTest, "GSTNSimPhysics.Scene.FilterTable", GSTNJoltSceneTests::Flags)
bool FGSTN_JoltSceneFilterTableTest::RunTest(const FString& Parameters)
{
	FGSTN_JoltBodyFilter Body = BlockAll();
	Body.ComponentId = 7;
	Body.ActorId = 9;
	FGSTN_JoltQueryFilter Query = Channel(ECC_Visibility);
	TestEqual(TEXT("Block both ways blocks"), int32(Query.GetResponse(Body)), int32(ECR_Block));

	Body.Responses.SetResponse(ECC_Visibility, ECR_Overlap);
	TestEqual(TEXT("The body only overlaps the channel: a touch"), int32(Query.GetResponse(Body)), int32(ECR_Overlap));
	Body.Responses.SetResponse(ECC_Visibility, ECR_Ignore);
	TestEqual(TEXT("The body ignores the channel"), int32(Query.GetResponse(Body)), int32(ECR_Ignore));
	Body.Responses.SetResponse(ECC_Visibility, ECR_Block);

	Query.QueryResponses.SetResponse(ECC_WorldStatic, ECR_Overlap);
	TestEqual(TEXT("The query only overlaps the body's object type: a touch (the smaller response wins)"), int32(Query.GetResponse(Body)), int32(ECR_Overlap));
	Query.bIgnoreTouches = true;
	TestEqual(TEXT("bIgnoreTouches drops touches"), int32(Query.GetResponse(Body)), int32(ECR_Ignore));
	Query.bIgnoreTouches = false;
	Query.QueryResponses.SetResponse(ECC_WorldStatic, ECR_Ignore);
	TestEqual(TEXT("The query ignores the object type"), int32(Query.GetResponse(Body)), int32(ECR_Ignore));
	TestFalse(TEXT("...and its object layer is skipped before any body"), Query.CanHitObjectType(ECC_WorldStatic));
	Query.QueryResponses.SetResponse(ECC_WorldStatic, ECR_Block);

	Query.bIgnoreBlocks = true;
	TestEqual(TEXT("bIgnoreBlocks drops blocks"), int32(Query.GetResponse(Body)), int32(ECR_Ignore));
	Query.bIgnoreBlocks = false;
	Query.IgnoredComponents.Add(7);
	TestEqual(TEXT("An ignored component is not seen"), int32(Query.GetResponse(Body)), int32(ECR_Ignore));
	Query.IgnoredComponents.Reset();
	Query.IgnoredActors.Add(9);
	TestEqual(TEXT("An ignored actor is not seen"), int32(Query.GetResponse(Body)), int32(ECR_Ignore));

	const FGSTN_JoltQueryFilter Objects = FGSTN_JoltQueryFilter::ByObjectType(FCollisionObjectQueryParams(ECC_WorldDynamic), FCollisionQueryParams::DefaultQueryParam);
	TestEqual(TEXT("Object query: another object type is not seen"), int32(Objects.GetResponse(BlockAll(ECC_WorldStatic))), int32(ECR_Ignore));
	FGSTN_JoltBodyFilter Dynamic = BlockAll(ECC_WorldDynamic);
	Dynamic.Responses.SetAllChannels(ECR_Ignore);
	TestEqual(TEXT("Object query: a matching object type blocks whatever its responses"), int32(Objects.GetResponse(Dynamic)), int32(ECR_Block));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSceneQueriesTest, "GSTNSimPhysics.Scene.Queries", GSTNJoltSceneTests::Flags)
bool FGSTN_JoltSceneQueriesTest::RunTest(const FString& Parameters)
{
	FGSTN_JoltScene Scene(16);
	BuildLevel(Scene);
	TestEqual(TEXT("Five bodies"), Scene.GetNumBodies(), 5);
	FGSTN_JoltSceneHit Hit;

	// Ray down onto the floor
	if (TestTrue(TEXT("Ray hits the floor"), Single(Scene, FVector(0, 0, 500), FVector(0, 0, -500), FCollisionShape(), ECC_Visibility, Hit)))
	{
		TestEqual(TEXT("Ray: floor body"), Hit.Body, 0);
		TestEqual(TEXT("Ray: time"), Hit.Hit.Time, 0.5f, float(TimeTolerance));
		TestTrue(TEXT("Ray: impact point"), FVector(Hit.Hit.ImpactPoint).Equals(FVector(0, 0, 0), LocationTolerance));
		TestTrue(TEXT("Ray: location is the impact point"), FVector(Hit.Hit.Location).Equals(FVector(Hit.Hit.ImpactPoint), LocationTolerance));
		TestTrue(TEXT("Ray: normal up"), FVector(Hit.Hit.Normal).Equals(FVector::UpVector, NormalTolerance));
		TestEqual(TEXT("Ray: distance"), Hit.Hit.Distance, 500.f, float(LocationTolerance));
		TestTrue(TEXT("Ray: blocking"), bool(Hit.Hit.bBlockingHit));
		TestFalse(TEXT("Ray: not start penetrating"), bool(Hit.Hit.bStartPenetrating));
		TestTrue(TEXT("Ray: trace start kept"), FVector(Hit.Hit.TraceStart).Equals(FVector(0, 0, 500)));
	}

	// Ray across the capsule's side
	if (TestTrue(TEXT("Ray hits the capsule"), Single(Scene, FVector(-800, 0, 100), FVector(-200, 0, 100), FCollisionShape(), ECC_Visibility, Hit)))
	{
		TestEqual(TEXT("Capsule: body"), Hit.Body, 2);
		TestEqual(TEXT("Capsule: time"), Hit.Hit.Time, 260.f / 600.f, float(TimeTolerance));
		TestTrue(TEXT("Capsule: normal faces the ray"), FVector(Hit.Hit.Normal).Equals(-FVector::XAxisVector, NormalTolerance));
	}

	// Ray down onto the convex cube's top
	if (TestTrue(TEXT("Ray hits the convex cube"), Single(Scene, FVector(0, 500, 300), FVector(0, 500, -300), FCollisionShape(), ECC_Visibility, Hit)))
	{
		TestEqual(TEXT("Convex: body"), Hit.Body, 3);
		TestEqual(TEXT("Convex: time"), Hit.Hit.Time, 200.f / 600.f, float(TimeTolerance));
		TestTrue(TEXT("Convex: impact on the top face"), FVector(Hit.Hit.ImpactPoint).Equals(FVector(0, 500, 100), LocationTolerance));
		TestTrue(TEXT("Convex: normal up"), FVector(Hit.Hit.ImpactNormal).Equals(FVector::UpVector, NormalTolerance));
	}

	// Sphere swept down onto the floor: Location is the sphere's centre at contact, ImpactPoint on the floor
	if (TestTrue(TEXT("Sphere sweep hits the floor"), Single(Scene, FVector(0, 0, 200), FVector(0, 0, 0), FCollisionShape::MakeSphere(10.f), ECC_Pawn, Hit)))
	{
		TestEqual(TEXT("Sphere sweep: time"), Hit.Hit.Time, 0.95f, float(TimeTolerance));
		TestTrue(TEXT("Sphere sweep: centre at contact"), FVector(Hit.Hit.Location).Equals(FVector(0, 0, 10), LocationTolerance));
		TestTrue(TEXT("Sphere sweep: impact on the floor"), FVector(Hit.Hit.ImpactPoint).Equals(FVector(0, 0, 0), LocationTolerance));
		TestTrue(TEXT("Sphere sweep: normal opposes the sweep"), FVector(Hit.Hit.Normal).Equals(FVector::UpVector, NormalTolerance));
		TestTrue(TEXT("Sphere sweep: surface normal"), FVector(Hit.Hit.ImpactNormal).Equals(FVector::UpVector, NormalTolerance));
	}

	// Sphere swept into the sphere body: the normal points from the impact toward the swept sphere's centre
	if (TestTrue(TEXT("Sphere sweep hits the sphere"), Single(Scene, FVector(300, 0, 100), FVector(700, 0, 100), FCollisionShape::MakeSphere(10.f), ECC_Pawn, Hit)))
	{
		TestEqual(TEXT("Sphere vs sphere: body"), Hit.Body, 1);
		TestEqual(TEXT("Sphere vs sphere: time"), Hit.Hit.Time, 140.f / 400.f, float(TimeTolerance));
		TestTrue(TEXT("Sphere vs sphere: impact point"), FVector(Hit.Hit.ImpactPoint).Equals(FVector(450, 0, 100), LocationTolerance));
		TestTrue(TEXT("Sphere vs sphere: normal"), FVector(Hit.Hit.Normal).Equals(-FVector::XAxisVector, NormalTolerance));
	}

	// Box swept down onto the floor
	if (TestTrue(TEXT("Box sweep hits the floor"), Single(Scene, FVector(200, 200, 100), FVector(200, 200, -100), FCollisionShape::MakeBox(FVector(10)), ECC_Pawn, Hit)))
	{
		TestEqual(TEXT("Box sweep: time"), Hit.Hit.Time, 0.45f, float(TimeTolerance));
		TestEqual(TEXT("Box sweep: impact on the floor plane"), Hit.Hit.ImpactPoint.Z, 0.0, LocationTolerance);
		TestTrue(TEXT("Box sweep: normal up"), FVector(Hit.Hit.Normal).Equals(FVector::UpVector, NormalTolerance));
	}

	// Capsule swept sideways into the capsule body (both vertical): contact when the axes are 70 cm apart
	if (TestTrue(TEXT("Capsule sweep hits the capsule"), Single(Scene, FVector(-800, 0, 150), FVector(-300, 0, 150), FCollisionShape::MakeCapsule(30.f, 90.f), ECC_Pawn, Hit)))
	{
		TestEqual(TEXT("Capsule sweep: body"), Hit.Body, 2);
		TestEqual(TEXT("Capsule sweep: time"), Hit.Hit.Time, 230.f / 500.f, float(TimeTolerance));
		TestTrue(TEXT("Capsule sweep: normal"), FVector(Hit.Hit.Normal).Equals(-FVector::XAxisVector, NormalTolerance));
	}

	// A sphere that starts 10 cm into the floor and moves up (out): still reported, at time 0, with the way out and the depth
	if (TestTrue(TEXT("Start penetrating is reported"), Single(Scene, FVector(200, -200, 10), FVector(200, -200, 110), FCollisionShape::MakeSphere(20.f), ECC_Pawn, Hit)))
	{
		TestTrue(TEXT("Start penetrating: flag"), bool(Hit.Hit.bStartPenetrating));
		TestEqual(TEXT("Start penetrating: time 0"), Hit.Hit.Time, 0.f);
		TestTrue(TEXT("Start penetrating: location is the start"), FVector(Hit.Hit.Location).Equals(FVector(200, -200, 10), LocationTolerance));
		TestTrue(TEXT("Start penetrating: normal is the way out"), FVector(Hit.Hit.Normal).Equals(FVector::UpVector, NormalTolerance));
		TestTrue(TEXT("Start penetrating: impact normal too"), FVector(Hit.Hit.ImpactNormal).Equals(FVector::UpVector, NormalTolerance));
		TestEqual(TEXT("Start penetrating: depth"), Hit.Hit.PenetrationDepth, 10.f, 0.1f);
	}

	// Channels: the glass ignores Visibility, blocks Camera
	TArray<FGSTN_JoltSceneHit> Hits;
	TestFalse(TEXT("Visibility passes through the glass"), Scene.Trace(FVector(0, -700, 100), FVector(0, -300, 100), FQuat::Identity, FCollisionShape(),
		Channel(ECC_Visibility), EGSTN_JoltQueryMode::Single, Hits));
	if (TestTrue(TEXT("Camera stops at the glass"), Single(Scene, FVector(0, -700, 100), FVector(0, -300, 100), FCollisionShape(), ECC_Camera, Hit)))
	{
		TestEqual(TEXT("Glass: body"), Hit.Body, 4);
		TestEqual(TEXT("Glass: time"), Hit.Hit.Time, 0.25f, float(TimeTolerance));
		TestTrue(TEXT("Glass: normal"), FVector(Hit.Hit.Normal).Equals(-FVector::YAxisVector, NormalTolerance));
	}
	TestTrue(TEXT("Test mode answers without a hit list"), Scene.Trace(FVector(0, 0, 500), FVector(0, 0, -500), FQuat::Identity, FCollisionShape(),
		Channel(ECC_Visibility), EGSTN_JoltQueryMode::Test, Hits));
	TestFalse(TEXT("A zero-length line hits nothing"), Scene.Trace(FVector(0, 0, -10), FVector(0, 0, -10), FQuat::Identity, FCollisionShape(),
		Channel(ECC_Visibility), EGSTN_JoltQueryMode::Single, Hits));

	// Overlaps
	TArray<FGSTN_JoltSceneOverlap> Overlaps;
	TestTrue(TEXT("Overlap touching the sphere body"), Scene.Overlap(FVector(560, 0, 100), FQuat::Identity, FCollisionShape::MakeSphere(20.f),
		Channel(ECC_Pawn), EGSTN_JoltQueryMode::Multi, Overlaps));
	TestTrue(TEXT("...exactly the sphere body, blocking"), Overlaps.Num() == 1 && Overlaps[0].Body == 1 && Overlaps[0].bBlocking);
	TestFalse(TEXT("Overlap in the air"), Scene.Overlap(FVector(0, 0, 300), FQuat::Identity, FCollisionShape::MakeSphere(20.f),
		Channel(ECC_Pawn), EGSTN_JoltQueryMode::Test, Overlaps));
	TestTrue(TEXT("A rotated box overlap reaches the floor"), Scene.Overlap(FVector(0, 0, 12), FQuat(FVector::XAxisVector, UE_DOUBLE_PI / 4.0),
		FCollisionShape::MakeBox(FVector(10)), Channel(ECC_Pawn), EGSTN_JoltQueryMode::Test, Overlaps));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSceneMultiOrderTest, "GSTNSimPhysics.Scene.MultiOrder", GSTNJoltSceneTests::Flags)
bool FGSTN_JoltSceneMultiOrderTest::RunTest(const FString& Parameters)
{
	// Body 0 a wall that blocks; 1 and 2 two touch volumes in the same place in front of it; 3 a touch volume behind it
	FGSTN_JoltScene Scene(8);
	Scene.AddStaticBody(Box(FVector(500, 0, 0), FVector(10, 200, 200)), BlockAll());
	FGSTN_JoltBodyFilter Touch = BlockAll(ECC_WorldDynamic);
	Touch.Responses.SetAllChannels(ECR_Overlap);
	Scene.AddStaticBody(Box(FVector(200, 0, 0), FVector(10, 200, 200)), Touch);
	Scene.AddStaticBody(Box(FVector(200, 0, 0), FVector(10, 200, 200)), Touch);
	Scene.AddStaticBody(Box(FVector(800, 0, 0), FVector(10, 200, 200)), Touch);
	Scene.Finish();

	TArray<FGSTN_JoltSceneHit> Hits;
	TestTrue(TEXT("Multi line: blocked"), Scene.Trace(FVector::ZeroVector, FVector(1000, 0, 0), FQuat::Identity, FCollisionShape(), Channel(ECC_Visibility),
		EGSTN_JoltQueryMode::Multi, Hits));
	if (TestEqual(TEXT("Multi line: two touches and the block, nothing behind the wall"), Hits.Num(), 3))
	{
		TestEqual(TEXT("Same time: lower body index first"), Hits[0].Body, 1);
		TestEqual(TEXT("...then the other"), Hits[1].Body, 2);
		TestEqual(TEXT("The blocking hit last"), Hits[2].Body, 0);
		TestFalse(TEXT("Touches do not block"), bool(Hits[0].Hit.bBlockingHit) || bool(Hits[1].Hit.bBlockingHit));
		TestTrue(TEXT("The wall blocks"), bool(Hits[2].Hit.bBlockingHit));
		TestEqual(TEXT("Touch time"), Hits[0].Hit.Time, 0.19f, float(TimeTolerance));
		TestEqual(TEXT("Block time"), Hits[2].Hit.Time, 0.49f, float(TimeTolerance));
	}

	TestTrue(TEXT("Multi sweep: blocked"), Scene.Trace(FVector::ZeroVector, FVector(1000, 0, 0), FQuat::Identity, FCollisionShape::MakeSphere(10.f),
		Channel(ECC_Visibility), EGSTN_JoltQueryMode::Multi, Hits));
	if (TestEqual(TEXT("Multi sweep: same three"), Hits.Num(), 3))
	{
		TestTrue(TEXT("Multi sweep: order 1, 2, 0"), Hits[0].Body == 1 && Hits[1].Body == 2 && Hits[2].Body == 0);
		TestEqual(TEXT("Multi sweep: block time"), Hits[2].Hit.Time, 0.48f, float(TimeTolerance));
	}

	TestTrue(TEXT("Single ignores touches"), Scene.Trace(FVector::ZeroVector, FVector(1000, 0, 0), FQuat::Identity, FCollisionShape(), Channel(ECC_Visibility),
		EGSTN_JoltQueryMode::Single, Hits));
	TestTrue(TEXT("Single: the wall"), Hits.Num() == 1 && Hits[0].Body == 0);

	TArray<FGSTN_JoltSceneOverlap> Overlaps;
	TestTrue(TEXT("Overlap multi: a blocking body among them"), Scene.Overlap(FVector(300, 0, 0), FQuat::Identity, FCollisionShape::MakeSphere(400.f),
		Channel(ECC_Visibility), EGSTN_JoltQueryMode::Multi, Overlaps));
	if (TestEqual(TEXT("Overlap multi: wall and the two front volumes"), Overlaps.Num(), 3))
	{
		TestTrue(TEXT("Overlap multi: body index order"), Overlaps[0].Body == 0 && Overlaps[1].Body == 1 && Overlaps[2].Body == 2);
		TestTrue(TEXT("Overlap multi: only the wall blocks"), Overlaps[0].bBlocking && !Overlaps[1].bBlocking && !Overlaps[2].bBlocking);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSceneMoveMathTest, "GSTNSimPhysics.Scene.MoveMath", GSTNJoltSceneTests::Flags)
bool FGSTN_JoltSceneMoveMathTest::RunTest(const FString& Parameters)
{
	// Pull-back: 10 % of the move clamped to 0.1..1 cm, plus 0.1 % of the move, as UPrimitiveComponent::MoveComponent
	TestEqual(TEXT("Pull-back of a 100 cm move"), FGSTN_JoltScene::PullBackTime(0.5f, 100.f), 0.489f, 1e-6f);
	TestEqual(TEXT("Pull-back of a 1000 cm move"), FGSTN_JoltScene::PullBackTime(0.5f, 1000.f), 0.498f, 1e-6f);
	TestEqual(TEXT("Pull-back of a 0.5 cm move is capped"), FGSTN_JoltScene::PullBackTime(0.5f, 0.5f), 0.299f, 1e-6f);
	TestEqual(TEXT("Pull-back never goes below 0"), FGSTN_JoltScene::PullBackTime(0.001f, 100.f), 0.f);

	auto MakeHit = [](bool bStartPenetrating, const FVector& ImpactNormal, float Time, bool bBlocking = true)
	{
		FHitResult Hit(FVector::ZeroVector, FVector(100, 0, 0));
		Hit.bBlockingHit = bBlocking;
		Hit.bStartPenetrating = bStartPenetrating;
		Hit.ImpactNormal = ImpactNormal;
		Hit.Normal = ImpactNormal;
		Hit.Time = Time;
		Hit.Distance = Time * 100.f;
		return Hit;
	};
	const FVector Delta(100, 0, 0);
	auto NoExtra = [](const FHitResult&) { return false; };

	TArray<FHitResult> Hits;
	Hits.Add(MakeHit(false, FVector(-1, 0, 0), 0.f, false));     // a touch: never the blocking hit
	Hits.Add(MakeHit(true, FVector(1, 0, 0), 0.f));             // started inside, moving out: ignored
	Hits.Add(MakeHit(true, FVector(-0.6, 0.8, 0), 0.f));        // started inside, moving in
	Hits.Add(MakeHit(true, FVector(-1, 0, 0), 0.f));            // started inside, most opposed: chosen
	Hits.Add(MakeHit(false, FVector(-1, 0, 0), 0.5f));          // the first hit along the move
	TestEqual(TEXT("Start penetrating: the most opposed normal wins"), FGSTN_JoltScene::FindMoveBlockingHit(Hits, Delta, MOVECOMP_NoFlags, NoExtra), 3);
	TestEqual(TEXT("The caller's rule can drop it"), FGSTN_JoltScene::FindMoveBlockingHit(Hits, Delta, MOVECOMP_NoFlags,
		[](const FHitResult& Hit) { return Hit.bStartPenetrating && Hit.ImpactNormal.X < -0.9; }), 2);

	TArray<FHitResult> MovingOut;
	MovingOut.Add(MakeHit(true, FVector(1, 0, 0), 0.f));
	MovingOut.Add(MakeHit(false, FVector(-1, 0, 0), 0.7f));
	TestEqual(TEXT("Moving out of penetration: the next hit along the move"), FGSTN_JoltScene::FindMoveBlockingHit(MovingOut, Delta, MOVECOMP_NoFlags, NoExtra), 1);
	TestEqual(TEXT("NeverIgnoreBlockingOverlaps keeps it"), FGSTN_JoltScene::FindMoveBlockingHit(MovingOut, Delta, MOVECOMP_NeverIgnoreBlockingOverlaps, NoExtra), 0);

	TArray<FHitResult> Touches;
	Touches.Add(MakeHit(false, FVector(-1, 0, 0), 0.3f, false));
	TestEqual(TEXT("Only touches: nothing blocks"), FGSTN_JoltScene::FindMoveBlockingHit(Touches, Delta, MOVECOMP_NoFlags, NoExtra), int32(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSceneAggGeomTest, "GSTNSimPhysics.Scene.AggGeom", GSTNJoltSceneTests::Flags)
bool FGSTN_JoltSceneAggGeomTest::RunTest(const FString& Parameters)
{
	FKAggregateGeom Geom;
	FKBoxElem BoxElem(20.f, 40.f, 60.f);
	BoxElem.Center = FVector(10, 0, 0);
	Geom.BoxElems.Add(BoxElem);
	Geom.SphereElems.Add(FKSphereElem(10.f));
	Geom.SphylElems.Add(FKSphylElem(5.f, 20.f));
	FKConvexElem Convex;
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		Convex.VertexData.Add(FVector(Corner & 1 ? 10 : -10, Corner & 2 ? 10 : -10, Corner & 4 ? 10 : -10));
	}
	Geom.ConvexElems.Add(Convex);
	Geom.TaperedCapsuleElems.Add(FKTaperedCapsuleElem(4.f, 7.f, 20.f));

	// Turned 90 degrees about Z, stretched twice along the component's X
	const FTransform ComponentToWorld(FRotator(0, 90, 0), FVector(100, 0, 0), FVector(2, 1, 1));
	TArray<FGSTN_JoltShapeDesc> Shapes;
	int32 Unsupported = 0;
	FGSTN_JoltScene::AppendShapesFromAggGeom(Geom, ComponentToWorld, Shapes, Unsupported);
	TestEqual(TEXT("The tapered capsule is counted as unsupported"), Unsupported, 1);
	if (!TestEqual(TEXT("Four shapes: sphere, box, capsule, convex"), Shapes.Num(), 4))
	{
		return false;
	}
	TestTrue(TEXT("Sphere first"), Shapes[0].Type == EGSTN_JoltShapeType::Sphere);
	TestEqual(TEXT("Sphere radius takes the smallest scale"), Shapes[0].Radius, 10.f, 1e-4f);
	TestTrue(TEXT("Sphere centre"), Shapes[0].Location.Equals(FVector(100, 0, 0), 1e-4));

	TestTrue(TEXT("Box second"), Shapes[1].Type == EGSTN_JoltShapeType::Box);
	TestTrue(TEXT("Box half extents scaled per component axis"), Shapes[1].HalfExtent.Equals(FVector(20, 20, 30), 1e-4));
	TestTrue(TEXT("Box centre scaled, turned, moved"), Shapes[1].Location.Equals(FVector(100, 20, 0), 1e-4));

	TestTrue(TEXT("Capsule third"), Shapes[2].Type == EGSTN_JoltShapeType::Capsule);
	TestEqual(TEXT("Capsule radius takes the larger of X and Y"), Shapes[2].Radius, 10.f, 1e-4f);
	TestEqual(TEXT("Capsule half length: whole half height along Z minus the radius"), Shapes[2].HalfLength, 5.f, 1e-4f);

	TestTrue(TEXT("Convex last"), Shapes[3].Type == EGSTN_JoltShapeType::Convex);
	TestEqual(TEXT("Convex keeps its points"), Shapes[3].Points.Num(), 8);
	TestTrue(TEXT("Convex points carry the scale"), Shapes[3].Points.Contains(FVector(20, 10, 10)));
	TestTrue(TEXT("Convex body at the component's origin"), Shapes[3].Location.Equals(FVector(100, 0, 0), 1e-4));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSceneHashTest, "GSTNSimPhysics.Scene.Hash", GSTNJoltSceneTests::Flags)
bool FGSTN_JoltSceneHashTest::RunTest(const FString& Parameters)
{
	FGSTN_JoltScene First(16);
	FGSTN_JoltScene Second(16);
	BuildLevel(First);
	BuildLevel(Second);
	const uint32 Hash = First.GetSceneHash();
	TestEqual(TEXT("The same level gives the same hash"), Second.GetSceneHash(), Hash);

	FGSTN_JoltScene Moved(16);
	BuildLevel(Moved);
	Moved.AddStaticBody(Box(FVector(0, 0, 1000), FVector(10)), BlockAll());
	TestNotEqual(TEXT("One more body changes it"), Moved.GetSceneHash(), Hash);

	// Compared between machines like J0's lines (README): same build, same shapes, same bits
	AddInfo(FString::Printf(TEXT("GSTNJOLT SceneHash 0x%08x"), Hash));
	UE_LOG(LogTemp, Display, TEXT("GSTNJOLT SceneHash 0x%08x"), Hash);
	return true;
}

namespace GSTNJoltSceneTests
{
	/**
	 * A 4 x 4 height field rising 10 height units per sample along its X, 1 m between samples, 1 cm per height unit: the plane
	 * Z = Location.Z + 0.1 * local X. Yaw turns the shape's frame about Z
	 */
	FGSTN_JoltShapeDesc Ramp(const FVector& Location, double YawDegrees, bool bAsMesh)
	{
		FGSTN_JoltShapeDesc Shape;
		Shape.Type = EGSTN_JoltShapeType::HeightField;
		Shape.Location = Location;
		Shape.Rotation = FRotator(0.0, YawDegrees, 0.0).Quaternion();
		Shape.SampleCount = 4;
		Shape.HeightScale = FVector(100.0, 100.0, 1.0);
		Shape.bHeightFieldAsMesh = bAsMesh;
		for (int32 Y = 0; Y < 4; ++Y)
		{
			for (int32 X = 0; X < 4; ++X)
			{
				Shape.Heights.Add(10.f * float(X));
			}
		}
		return Shape;
	}

	FGSTN_JoltShapeDesc Capsule(const FVector& Location, float Radius, float HalfLength)
	{
		FGSTN_JoltShapeDesc Shape;
		Shape.Type = EGSTN_JoltShapeType::Capsule;
		Shape.Location = Location;
		Shape.Radius = Radius;
		Shape.HalfLength = HalfLength;
		return Shape;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSceneHeightFieldTest, "GSTNSimPhysics.Scene.HeightField", GSTNJoltSceneTests::Flags)
bool FGSTN_JoltSceneHeightFieldTest::RunTest(const FString& Parameters)
{
	// Jolt compresses height field samples (8 bits per 2x2 block): on this ramp the error is a few hundredths of a millimetre. The mesh
	// variant keeps the floats
	constexpr double HeightTolerance = 0.1;
	constexpr double RampNormalTolerance = 2e-3;
	const FVector RampNormal = FVector(-0.1, 0.0, 1.0).GetSafeNormal();

	for (const bool bAsMesh : { false, true })
	{
		const TCHAR* Kind = bAsMesh ? TEXT("mesh") : TEXT("height field");
		FGSTN_JoltScene Scene(8);
		const int32 Straight = Scene.AddStaticBody(Ramp(FVector(1000.0, 2000.0, 50.0), 0.0, bAsMesh), BlockAll());
		const int32 Turned = Scene.AddStaticBody(Ramp(FVector(-1000.0, -2000.0, 50.0), 90.0, bAsMesh), BlockAll());
		Scene.Finish();
		TestTrue(*FString::Printf(TEXT("%s: both bodies built"), Kind), Straight == 0 && Turned == 1);

		// Local (150, 150): height 15 units = 15 cm above the shape's origin
		FGSTN_JoltSceneHit Hit;
		if (TestTrue(*FString::Printf(TEXT("%s: ray down hits"), Kind), Single(Scene, FVector(1150.0, 2150.0, 500.0), FVector(1150.0, 2150.0, -500.0),
			FCollisionShape(), ECC_Visibility, Hit)))
		{
			TestEqual(*FString::Printf(TEXT("%s: body"), Kind), Hit.Body, 0);
			TestEqual(*FString::Printf(TEXT("%s: hit height in UE units"), Kind), Hit.Hit.ImpactPoint.Z, 65.0, HeightTolerance);
			TestTrue(*FString::Printf(TEXT("%s: normal %s leans back along X"), Kind, *FVector(Hit.Hit.ImpactNormal).ToCompactString()),
				FVector(Hit.Hit.ImpactNormal).Equals(RampNormal, RampNormalTolerance));
			TestTrue(*FString::Printf(TEXT("%s: Normal = ImpactNormal for a line"), Kind), FVector(Hit.Hit.Normal).Equals(FVector(Hit.Hit.ImpactNormal), 1e-4));
		}

		// Turned 90 degrees about Z: local X runs along world +Y, local Y along world -X. Local (150, 150) is world offset (-150, 150)
		if (TestTrue(*FString::Printf(TEXT("%s: ray on the turned field hits"), Kind), Single(Scene, FVector(-1150.0, -1850.0, 500.0),
			FVector(-1150.0, -1850.0, -500.0), FCollisionShape(), ECC_Visibility, Hit)))
		{
			TestEqual(*FString::Printf(TEXT("%s: turned body"), Kind), Hit.Body, 1);
			TestEqual(*FString::Printf(TEXT("%s: turned hit height"), Kind), Hit.Hit.ImpactPoint.Z, 65.0, HeightTolerance);
			TestTrue(*FString::Printf(TEXT("%s: turned normal %s leans back along Y"), Kind, *FVector(Hit.Hit.ImpactNormal).ToCompactString()),
				FVector(Hit.Hit.ImpactNormal).Equals(FVector(0.0, RampNormal.X, RampNormal.Z), RampNormalTolerance));
		}

		// Outside the field (local X beyond 300 cm): nothing
		TArray<FGSTN_JoltSceneHit> Hits;
		TestFalse(*FString::Printf(TEXT("%s: nothing past the edge"), Kind), Scene.Trace(FVector(1350.0, 2150.0, 500.0), FVector(1350.0, 2150.0, -500.0),
			FQuat::Identity, FCollisionShape(), Channel(ECC_Visibility), EGSTN_JoltQueryMode::Single, Hits));

		// A sphere dropped on the ramp: its centre stops one radius from the plane, along the plane's normal
		if (TestTrue(*FString::Printf(TEXT("%s: sphere sweep hits"), Kind), Single(Scene, FVector(1150.0, 2150.0, 300.0), FVector(1150.0, 2150.0, -300.0),
			FCollisionShape::MakeSphere(20.f), ECC_Pawn, Hit)))
		{
			// Plane through (1150, 65) with slope 0.1: a vertical drop meets it when the centre is 20 / cos(atan 0.1) above the plane there
			const double ExpectedZ = 65.0 + 20.0 * FMath::Sqrt(1.0 + 0.01);
			TestEqual(*FString::Printf(TEXT("%s: sphere centre at contact"), Kind), Hit.Hit.Location.Z, ExpectedZ, HeightTolerance);
			TestTrue(*FString::Printf(TEXT("%s: sphere normal"), Kind), FVector(Hit.Hit.Normal).Equals(RampNormal, RampNormalTolerance));
		}
	}

	// Holes: the corner sample (3, 3) has no collision, so both triangles of cell (2, 2) go (each uses that sample)
	for (const bool bAsMesh : { false, true })
	{
		FGSTN_JoltShapeDesc Holed = Ramp(FVector::ZeroVector, 0.0, bAsMesh);
		Holed.Heights[3 * 4 + 3] = FGSTN_JoltShapeDesc::NoHeight;
		FGSTN_JoltScene Scene(4);
		TestEqual(TEXT("Holed field built"), Scene.AddStaticBody(Holed, BlockAll()), 0);
		Scene.Finish();
		TArray<FGSTN_JoltSceneHit> Hits;
		TestFalse(TEXT("The hole lets a ray through"), Scene.Trace(FVector(290.0, 290.0, 500.0), FVector(290.0, 290.0, -500.0), FQuat::Identity,
			FCollisionShape(), Channel(ECC_Visibility), EGSTN_JoltQueryMode::Single, Hits));
		TestTrue(TEXT("Next to the hole there is ground"), Scene.Trace(FVector(150.0, 150.0, 500.0), FVector(150.0, 150.0, -500.0), FQuat::Identity,
			FCollisionShape(), Channel(ECC_Visibility), EGSTN_JoltQueryMode::Single, Hits));
	}

	// The scene hash covers the samples: the same field gives the same hash, one changed sample another, mesh and height field differ
	auto HashOf = [](const FGSTN_JoltShapeDesc& Shape)
	{
		FGSTN_JoltScene Scene(2);
		Scene.AddStaticBody(Shape, BlockAll());
		Scene.Finish();
		return Scene.GetSceneHash();
	};
	const FGSTN_JoltShapeDesc Field = Ramp(FVector::ZeroVector, 0.0, false);
	FGSTN_JoltShapeDesc Raised = Field;
	Raised.Heights[5] += 1.f;
	TestEqual(TEXT("Same height field, same hash"), HashOf(Field), HashOf(Field));
	TestNotEqual(TEXT("One sample raised changes the hash"), HashOf(Raised), HashOf(Field));
	TestNotEqual(TEXT("A mesh hashes apart from a height field"), HashOf(Ramp(FVector::ZeroVector, 0.0, true)), HashOf(Field));

	FGSTN_JoltShapeDesc TooSmall = Field;
	TooSmall.SampleCount = 3;
	TooSmall.Heights.SetNum(9);
	FGSTN_JoltScene Rejecting(2);
	TestEqual(TEXT("Fewer than 4 samples a side is rejected"), Rejecting.AddStaticBody(TooSmall, BlockAll()), int32(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSceneKinematicTest, "GSTNSimPhysics.Scene.Kinematic", GSTNJoltSceneTests::Flags)
bool FGSTN_JoltSceneKinematicTest::RunTest(const FString& Parameters)
{
	// Body 0 the floor (static), 1 a pawn capsule (kinematic, radius 40, centre 100 cm up); a sphere of 10 cm swept along X at Z 100
	FGSTN_JoltScene Scene(8);
	Scene.AddStaticBody(Box(FVector(0, 0, -50), FVector(1000, 1000, 50)), BlockAll());
	Scene.Finish();
	const uint32 LevelHash = Scene.GetSceneHash();
	const uint32 NoKinematicHash = Scene.GetKinematicHash();

	FGSTN_JoltBodyFilter PawnFilter = BlockAll(ECC_Pawn);
	PawnFilter.ComponentId = 42;
	PawnFilter.ActorId = 43;
	const int32 Pawn = Scene.AddKinematicBody(Capsule(FVector(0, 0, 100), 40.f, 50.f), PawnFilter);
	TestEqual(TEXT("The capsule is body 1"), Pawn, 1);
	TestTrue(TEXT("...kinematic"), Scene.IsKinematicBody(Pawn));
	TestEqual(TEXT("Kinematic bodies are not in the scene hash"), Scene.GetSceneHash(), LevelHash);

	const FVector Start(-500, 0, 100);
	const FVector End(500, 0, 100);
	const FCollisionShape Ball = FCollisionShape::MakeSphere(10.f);
	FGSTN_JoltSceneHit Hit;
	auto ExpectHitAt = [&](const TCHAR* What, double CapsuleX)
	{
		if (TestTrue(*FString::Printf(TEXT("%s: the sweep hits the capsule"), What), Single(Scene, Start, End, Ball, ECC_Pawn, Hit)))
		{
			TestEqual(*FString::Printf(TEXT("%s: body"), What), Hit.Body, Pawn);
			TestEqual(*FString::Printf(TEXT("%s: time"), What), double(Hit.Hit.Time), (CapsuleX - 50.0 - Start.X) / 1000.0, TimeTolerance);
		}
	};
	ExpectHitAt(TEXT("Added"), 0.0);
	const uint32 FirstPlaceHash = Scene.GetKinematicHash();
	TestNotEqual(TEXT("The kinematic hash sees the capsule"), FirstPlaceHash, NoKinematicHash);

	// Moved twice between queries, never an Update or Finish: the broadphase follows each move
	Scene.MoveKinematicBody(Pawn, FVector(300, 0, 100), FQuat::Identity);
	ExpectHitAt(TEXT("Moved once"), 300.0);
	TestTrue(TEXT("Moved once: Jolt holds the new place"), Scene.GetBodyTransform(Pawn).GetLocation().Equals(FVector(300, 0, 100), LocationTolerance));
	const uint32 SecondPlaceHash = Scene.GetKinematicHash();
	TestNotEqual(TEXT("The kinematic hash follows the move"), SecondPlaceHash, FirstPlaceHash);
	Scene.MoveKinematicBody(Pawn, FVector(-300, 0, 100), FQuat::Identity);
	ExpectHitAt(TEXT("Moved twice"), -300.0);
	TestEqual(TEXT("Moves leave the scene hash alone"), Scene.GetSceneHash(), LevelHash);
	Scene.MoveKinematicBody(Pawn, FVector(0, 0, 100), FQuat::Identity);
	TestEqual(TEXT("Back at the first place: the first kinematic hash"), Scene.GetKinematicHash(), FirstPlaceHash);

	// Its own component and actor are ignored, as the move of the pawn that owns it ignores itself
	FGSTN_JoltQueryFilter SelfFilter = Channel(ECC_Pawn);
	SelfFilter.IgnoredComponents.Add(42);
	TArray<FGSTN_JoltSceneHit> Hits;
	TestFalse(TEXT("A query ignoring the capsule's component passes through"), Scene.Trace(Start, End, FQuat::Identity, Ball, SelfFilter,
		EGSTN_JoltQueryMode::Single, Hits));

	// A bigger capsule (a pawn that changed size) is hit earlier; responses that ignore Pawn let the sweep through
	FGSTN_JoltShapeDesc Bigger = Capsule(FVector(0, 0, 100), 60.f, 50.f);
	TestTrue(TEXT("Shape replaced"), Scene.SetKinematicShape(Pawn, Bigger));
	if (TestTrue(TEXT("Bigger: hit"), Single(Scene, Start, End, Ball, ECC_Pawn, Hit)))
	{
		TestEqual(TEXT("Bigger: time"), double(Hit.Hit.Time), (0.0 - 70.0 - Start.X) / 1000.0, TimeTolerance);
	}
	FGSTN_JoltBodyFilter Ghost = PawnFilter;
	Ghost.Responses.SetResponse(ECC_Pawn, ECR_Ignore);
	Scene.SetBodyFilter(Pawn, Ghost);
	TestFalse(TEXT("Ignoring Pawn: no hit"), Scene.Trace(Start, End, FQuat::Identity, Ball, Channel(ECC_Pawn), EGSTN_JoltQueryMode::Single, Hits));
	Scene.SetBodyFilter(Pawn, PawnFilter);

	// Removed: gone from queries and from the kinematic hash; the next body does not reuse its index
	Scene.RemoveKinematicBody(Pawn);
	TestFalse(TEXT("Removed: not alive"), Scene.IsBodyAlive(Pawn));
	TestFalse(TEXT("Removed: the sweep passes"), Scene.Trace(Start, End, FQuat::Identity, Ball, Channel(ECC_Pawn), EGSTN_JoltQueryMode::Single, Hits));
	TestEqual(TEXT("Removed: the kinematic hash is the empty one again"), Scene.GetKinematicHash(), NoKinematicHash);
	const int32 Next = Scene.AddKinematicBody(Capsule(FVector(200, 0, 100), 40.f, 50.f), PawnFilter);
	TestEqual(TEXT("A new body takes a new index"), Next, 2);
	ExpectHitAt(TEXT("New body"), 200.0);
	TestEqual(TEXT("A height field cannot be kinematic"), Scene.AddKinematicBody(Ramp(FVector::ZeroVector, 0.0, false), BlockAll()), int32(INDEX_NONE));
	return true;
}

#endif
