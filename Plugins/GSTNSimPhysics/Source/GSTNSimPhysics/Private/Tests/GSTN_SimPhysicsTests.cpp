// J0 determinism tests for the Jolt world. Each test logs its hashes on a line "GSTNJOLT <name> 0x<hash>", so the logs of two machines can be
// compared line by line (the cross-machine check of the plan): same build flags, same scene, same steps must give the same numbers.
// Inside one run the tests already check what one machine can: two worlds built the same way agree, and a restore replays the same steps.

#include "GSTN_JoltWorld.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNSimPhysicsTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr float StepSeconds = 1.f / 60.f;

	/** A seeded generator with no library behind it: the same numbers on every compiler (FRandomStream would do too; this one is visible) */
	struct FLcg
	{
		uint32 State;
		explicit FLcg(uint32 Seed) : State(Seed) {}
		uint32 Next() { State = State * 1664525u + 1013904223u; return State; }
		/** [Min, Max) from the top 24 bits: exact in a float, no rounding that a compiler could do differently */
		double Range(double Min, double Max) { return Min + (Max - Min) * double(Next() >> 8) / double(1u << 24); }
		FVector Point(double Extent, double MinZ, double MaxZ) { return FVector(Range(-Extent, Extent), Range(-Extent, Extent), Range(MinZ, MaxZ)); }
	};

	/** The fixed level: a floor, four walls, ramps and pillars at seeded spots, and a triangle mesh step, so queries hit every shape kind */
	void BuildLevel(FGSTN_JoltWorld& World)
	{
		World.AddStaticBox(FVector(0, 0, -50), FQuat::Identity, FVector(5000, 5000, 50));
		World.AddStaticBox(FVector(5000, 0, 500), FQuat::Identity, FVector(50, 5000, 500));
		World.AddStaticBox(FVector(-5000, 0, 500), FQuat::Identity, FVector(50, 5000, 500));
		World.AddStaticBox(FVector(0, 5000, 500), FQuat::Identity, FVector(5000, 50, 500));
		World.AddStaticBox(FVector(0, -5000, 500), FQuat::Identity, FVector(5000, 50, 500));
		FLcg Rng(1234u);
		for (int32 Index = 0; Index < 40; ++Index)
		{
			const FQuat Rotation(FRotator(Rng.Range(-30, 30), Rng.Range(0, 360), Rng.Range(-30, 30)));
			World.AddStaticBox(Rng.Point(4000, 50, 400), Rotation, FVector(Rng.Range(50, 400), Rng.Range(50, 400), Rng.Range(20, 200)));
		}
		const TArray<FVector> Vertices = { FVector(-500, -500, 0), FVector(500, -500, 0), FVector(500, 500, 150), FVector(-500, 500, 150) };
		const TArray<int32> Indices = { 0, 1, 2, 0, 2, 3 };
		World.AddStaticMesh(Vertices, Indices);
		World.OptimizeBroadPhase();
	}

	void AddFallingBodies(FGSTN_JoltWorld& World, int32 Count)
	{
		FLcg Rng(777u);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector Location = Rng.Point(800, 300, 1500);
			const FVector Velocity = Rng.Point(300, -100, 100);
			if (Index % 2 == 0)
			{
				World.AddDynamicSphere(Location, float(Rng.Range(20, 60)), Velocity);
			}
			else
			{
				const FQuat Rotation(FRotator(Rng.Range(0, 360), Rng.Range(0, 360), Rng.Range(0, 360)));
				World.AddDynamicBox(Location, Rotation, FVector(Rng.Range(15, 60), Rng.Range(15, 60), Rng.Range(15, 60)), Velocity);
			}
		}
	}

	/** 10000 seeded rays and sweeps; the hash covers every hit field, so one different bit anywhere changes it */
	uint32 HashQueries(const FGSTN_JoltWorld& World, int32& OutHits)
	{
		FGSTN_BitHash Hash;
		FLcg Rng(42u);
		OutHits = 0;
		for (int32 Index = 0; Index < 10000; ++Index)
		{
			const FVector Start = Rng.Point(4500, 20, 1200);
			const FVector End = Start + Rng.Point(1500, -1500, 300);
			FGSTN_JoltHit Hit;
			switch (Index % 3)
			{
			case 0: World.RayCast(Start, End, Hit); break;
			case 1: World.SweepSphere(Start, End, 30.f, Hit); break;
			default: World.SweepCapsule(Start, End, 35.f, 90.f, Hit); break;
			}
			OutHits += Hit.IsHit() ? 1 : 0;
			Hash.Add(Hit);
		}
		return Hash.Value;
	}

	void Report(FAutomationTestBase& Test, const TCHAR* Name, uint32 Hash)
	{
		const FString Line = FString::Printf(TEXT("GSTNJOLT %s 0x%08x"), Name, Hash);
		Test.AddInfo(Line);
		UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltQueryHashTest, "GSTNSimPhysics.Determinism.QueryHash", GSTNSimPhysicsTests::Flags)
bool FGSTN_JoltQueryHashTest::RunTest(const FString& Parameters)
{
	using namespace GSTNSimPhysicsTests;
	FGSTN_JoltWorld First;
	FGSTN_JoltWorld Second;
	BuildLevel(First);
	BuildLevel(Second);
	int32 HitsFirst = 0;
	int32 HitsSecond = 0;
	const uint32 HashFirst = HashQueries(First, HitsFirst);
	const uint32 HashSecond = HashQueries(Second, HitsSecond);
	TestEqual(TEXT("Two worlds built the same way answer the same"), HashSecond, HashFirst);
	// A scene this dense must stop most queries: a near-zero count would mean the conversion or the layers are wrong, not a pass
	TestTrue(FString::Printf(TEXT("Queries hit the level (%d of 10000)"), HitsFirst), HitsFirst > 3000);
	Report(*this, TEXT("QueryHash"), HashFirst);
	AddInfo(FString::Printf(TEXT("GSTNJOLT QueryHits %d"), HitsFirst));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSimHashTest, "GSTNSimPhysics.Determinism.SimHash", GSTNSimPhysicsTests::Flags)
bool FGSTN_JoltSimHashTest::RunTest(const FString& Parameters)
{
	using namespace GSTNSimPhysicsTests;
	FGSTN_JoltWorld First;
	FGSTN_JoltWorld Second;
	for (FGSTN_JoltWorld* World : { &First, &Second })
	{
		BuildLevel(*World);
		AddFallingBodies(*World, 30);
	}
	for (int32 Step = 0; Step < 300; ++Step)
	{
		First.Step(StepSeconds);
		Second.Step(StepSeconds);
		if (Step == 59 || Step == 299)
		{
			Report(*this, Step == 59 ? TEXT("SimHash60") : TEXT("SimHash300"), First.HashState());
		}
	}
	TestEqual(TEXT("Two worlds stepped the same way end the same"), Second.HashState(), First.HashState());
	// Bodies dropped from up to 15 m must be resting near the floor after 5 s, not falling through it
	const FTransform Body0 = First.GetBodyTransform(First.GetNumBodies() - 30);
	TestTrue(FString::Printf(TEXT("First body landed (z %.1f)"), Body0.GetLocation().Z), Body0.GetLocation().Z > -10.0 && Body0.GetLocation().Z < 700.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_JoltSaveRestoreTest, "GSTNSimPhysics.Rollback.SaveRestore", GSTNSimPhysicsTests::Flags)
bool FGSTN_JoltSaveRestoreTest::RunTest(const FString& Parameters)
{
	using namespace GSTNSimPhysicsTests;
	FGSTN_JoltWorld World;
	BuildLevel(World);
	AddFallingBodies(World, 30);
	for (int32 Step = 0; Step < 60; ++Step)
	{
		World.Step(StepSeconds);
	}
	// The rollback case: save at frame 60, run on, go back, run the same frames again (as a resimulation would) and compare
	const TArray<uint8> Saved = World.SaveState();
	const uint32 AtSave = World.HashState();
	for (int32 Step = 0; Step < 30; ++Step)
	{
		World.Step(StepSeconds);
	}
	const uint32 Ahead = World.HashState();
	TestTrue(TEXT("Restore succeeded"), World.RestoreState(Saved));
	TestEqual(TEXT("Restore gives back the saved state"), World.HashState(), AtSave);
	for (int32 Step = 0; Step < 30; ++Step)
	{
		World.Step(StepSeconds);
	}
	TestEqual(TEXT("The same 30 steps after a restore end the same (contact cache restored too)"), World.HashState(), Ahead);
	Report(*this, TEXT("SaveRestore"), Ahead);
	AddInfo(FString::Printf(TEXT("GSTNJOLT StateBytes %d"), Saved.Num()));
	return true;
}

#endif
