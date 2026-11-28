#include "GSTN_JoltWorld.h"

#include "HAL/UnrealMemory.h"
#include "Logging/LogMacros.h"

THIRD_PARTY_INCLUDES_START
PRAGMA_PUSH_PLATFORM_DEFAULT_PACKING
#include "Jolt/Jolt.h"
#include "Jolt/RegisterTypes.h"
#include "Jolt/Core/Factory.h"
#include "Jolt/Core/IssueReporting.h"
#include "Jolt/Core/JobSystemSingleThreaded.h"
#include "Jolt/Core/Memory.h"
#include "Jolt/Core/TempAllocator.h"
#include "Jolt/Physics/Body/BodyCreationSettings.h"
#include "Jolt/Physics/Body/BodyLock.h"
#include "Jolt/Physics/Collision/CastResult.h"
#include "Jolt/Physics/Collision/CollisionCollectorImpl.h"
#include "Jolt/Physics/Collision/RayCast.h"
#include "Jolt/Physics/Collision/ShapeCast.h"
#include "Jolt/Physics/Collision/Shape/BoxShape.h"
#include "Jolt/Physics/Collision/Shape/CapsuleShape.h"
#include "Jolt/Physics/Collision/Shape/MeshShape.h"
#include "Jolt/Physics/Collision/Shape/SphereShape.h"
#include "Jolt/Physics/PhysicsSettings.h"
#include "Jolt/Physics/PhysicsSystem.h"
#include "Jolt/Physics/StateRecorderImpl.h"
PRAGMA_POP_PLATFORM_DEFAULT_PACKING
THIRD_PARTY_INCLUDES_END

#include <cstdarg>
#include <cstdio>

DEFINE_LOG_CATEGORY_STATIC(LogGSTNJolt, Log, All);

namespace GSTNJolt
{
	namespace Layers
	{
		static constexpr JPH::ObjectLayer Static = 0;
		static constexpr JPH::ObjectLayer Moving = 1;
		static constexpr JPH::uint Num = 2;
	}

	namespace BroadPhaseLayers
	{
		static constexpr JPH::BroadPhaseLayer Static(0);
		static constexpr JPH::BroadPhaseLayer Moving(1);
		static constexpr JPH::uint Num = 2;
	}

	class FBroadPhaseLayers final : public JPH::BroadPhaseLayerInterface
	{
	public:
		virtual JPH::uint GetNumBroadPhaseLayers() const override { return BroadPhaseLayers::Num; }
		virtual JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer Layer) const override
		{
			return Layer == Layers::Static ? BroadPhaseLayers::Static : BroadPhaseLayers::Moving;
		}
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
		virtual const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer Layer) const override
		{
			return Layer == BroadPhaseLayers::Static ? "Static" : "Moving";
		}
#endif
	};

	class FObjectVsBroadPhase final : public JPH::ObjectVsBroadPhaseLayerFilter
	{
	public:
		virtual bool ShouldCollide(JPH::ObjectLayer Layer, JPH::BroadPhaseLayer BroadLayer) const override
		{
			return Layer == Layers::Moving || BroadLayer == BroadPhaseLayers::Moving;
		}
	};

	class FObjectPairs final : public JPH::ObjectLayerPairFilter
	{
	public:
		virtual bool ShouldCollide(JPH::ObjectLayer A, JPH::ObjectLayer B) const override
		{
			return A == Layers::Moving || B == Layers::Moving;
		}
	};

	// Conversions: double -> float rounding and the * / by 100 are IEEE operations with one result, so the same input gives the same bits
	// on every machine. The axis swap is a reflection, which is why the quaternion's vector part also changes sign.
	static JPH::Vec3 ToJolt(const FVector& V)
	{
		return JPH::Vec3(float(V.X / 100.0), float(V.Z / 100.0), float(V.Y / 100.0));
	}
	static JPH::Vec3 ToJoltExtent(const FVector& V)
	{
		return JPH::Vec3(float(FMath::Abs(V.X) / 100.0), float(FMath::Abs(V.Z) / 100.0), float(FMath::Abs(V.Y) / 100.0));
	}
	static FVector FromJolt(JPH::Vec3Arg V)
	{
		return FVector(double(V.GetX()) * 100.0, double(V.GetZ()) * 100.0, double(V.GetY()) * 100.0);
	}
	static FVector FromJoltDirection(JPH::Vec3Arg V)
	{
		return FVector(double(V.GetX()), double(V.GetZ()), double(V.GetY()));
	}
	static JPH::Quat ToJolt(const FQuat& Q)
	{
		return JPH::Quat(float(-Q.X), float(-Q.Z), float(-Q.Y), float(Q.W)).Normalized();
	}
	static FQuat FromJolt(JPH::QuatArg Q)
	{
		return FQuat(-double(Q.GetX()), -double(Q.GetZ()), -double(Q.GetY()), double(Q.GetW()));
	}

	// Jolt's allocations go through FMemory, so they show in Unreal's memory reports
	static void* Allocate(size_t Size) { return FMemory::Malloc(Size); }
	static void* Reallocate(void* Block, size_t /*OldSize*/, size_t NewSize) { return FMemory::Realloc(Block, NewSize); }
	static void Free(void* Block) { FMemory::Free(Block); }
	static void* AlignedAllocate(size_t Size, size_t Alignment) { return FMemory::Malloc(Size, uint32(Alignment)); }
	static void AlignedFree(void* Block) { FMemory::Free(Block); }

	static void Trace(const char* Format, ...)
	{
		char Buffer[1024];
		va_list Args;
		va_start(Args, Format);
		vsnprintf(Buffer, sizeof(Buffer), Format, Args);
		va_end(Args);
		UE_LOG(LogGSTNJolt, Log, TEXT("%hs"), Buffer);
	}

#ifdef JPH_ENABLE_ASSERTS
	static bool AssertFailed(const char* Expression, const char* Message, const char* File, JPH::uint Line)
	{
		UE_LOG(LogGSTNJolt, Error, TEXT("Jolt assert %hs (%hs) at %hs:%u"), Expression, Message ? Message : "", File, Line);
		return true;
	}
#endif

	static bool bStarted = false;
}

struct FGSTN_JoltWorld::FImpl
{
	GSTNJolt::FBroadPhaseLayers BroadPhaseLayers;
	GSTNJolt::FObjectVsBroadPhase ObjectVsBroadPhase;
	GSTNJolt::FObjectPairs ObjectPairs;
	JPH::TempAllocatorImpl TempAllocator{ 16 * 1024 * 1024 };
	JPH::JobSystemSingleThreaded JobSystem{ JPH::cMaxPhysicsJobs };
	JPH::PhysicsSystem System;
	/** Body index -> Jolt id; the index is also the body's user data, so a hit maps back without a search */
	TArray<JPH::BodyID> Bodies;
	int32 MaxBodies = 0;

	int32 Add(const JPH::Shape* Shape, const FVector& Center, const FQuat& Rotation, JPH::EMotionType Motion, const FVector& Velocity)
	{
		if (Bodies.Num() >= MaxBodies)
		{
			return INDEX_NONE;
		}
		const bool bStatic = Motion == JPH::EMotionType::Static;
		JPH::BodyCreationSettings Settings(Shape, ToJoltPoint(Center), GSTNJolt::ToJolt(Rotation), Motion,
			bStatic ? GSTNJolt::Layers::Static : GSTNJolt::Layers::Moving);
		Settings.mUserData = JPH::uint64(Bodies.Num());
		Settings.mLinearVelocity = GSTNJolt::ToJolt(Velocity);
		JPH::BodyInterface& Interface = System.GetBodyInterface();
		const JPH::BodyID Id = Interface.CreateAndAddBody(Settings, bStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
		if (Id.IsInvalid())
		{
			return INDEX_NONE;
		}
		return Bodies.Add(Id);
	}

	static JPH::RVec3 ToJoltPoint(const FVector& V) { return JPH::RVec3(GSTNJolt::ToJolt(V)); }

	int32 BodyIndex(const JPH::BodyID& Id) const
	{
		return int32(System.GetBodyInterface().GetUserData(Id));
	}

	bool Sweep(const JPH::Shape* Shape, const FVector& Start, const FVector& End, FGSTN_JoltHit& OutHit) const
	{
		OutHit = FGSTN_JoltHit();
		const JPH::Vec3 From = GSTNJolt::ToJolt(Start);
		const JPH::Vec3 Direction = GSTNJolt::ToJolt(End) - From;
		const JPH::RShapeCast Cast = JPH::RShapeCast::sFromWorldTransform(Shape, JPH::Vec3::sReplicate(1.f),
			JPH::RMat44::sTranslation(JPH::RVec3(From)), Direction);
		JPH::ShapeCastSettings Settings;
		// Mesh winding is not trusted in J0 (Unreal's and Jolt's differ by the reflection), so back faces count: a sweep hits a triangle
		// from either side
		Settings.SetBackFaceMode(JPH::EBackFaceMode::CollideWithBackFaces);
		JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> Collector;
		System.GetNarrowPhaseQuery().CastShape(Cast, Settings, JPH::RVec3::sZero(), Collector);
		if (!Collector.HadHit())
		{
			return false;
		}
		const JPH::ShapeCastResult& Hit = Collector.mHit;
		OutHit.Body = BodyIndex(Hit.mBodyID2);
		OutHit.Time = Hit.mFraction;
		OutHit.Location = GSTNJolt::FromJolt(Hit.mContactPointOn2);
		OutHit.Normal = GSTNJolt::FromJoltDirection(-Hit.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero()));
		OutHit.PenetrationDepth = Hit.mPenetrationDepth * 100.f;
		return true;
	}
};

FGSTN_JoltWorld::FGSTN_JoltWorld(int32 MaxBodies)
	: Impl(MakeUnique<FImpl>())
{
	check(GSTNJolt::bStarted);
	Impl->MaxBodies = MaxBodies;
	Impl->System.Init(JPH::uint(MaxBodies), 0, JPH::uint(MaxBodies), JPH::uint(MaxBodies),
		Impl->BroadPhaseLayers, Impl->ObjectVsBroadPhase, Impl->ObjectPairs);
	Impl->System.SetGravity(JPH::Vec3(0.f, -9.8f, 0.f));
}

FGSTN_JoltWorld::~FGSTN_JoltWorld()
{
	JPH::BodyInterface& Interface = Impl->System.GetBodyInterface();
	for (const JPH::BodyID& Id : Impl->Bodies)
	{
		Interface.RemoveBody(Id);
		Interface.DestroyBody(Id);
	}
}

int32 FGSTN_JoltWorld::AddStaticBox(const FVector& Center, const FQuat& Rotation, const FVector& HalfExtent)
{
	const JPH::Vec3 Extent = GSTNJolt::ToJoltExtent(HalfExtent);
	JPH::Ref<JPH::Shape> Shape = new JPH::BoxShape(Extent, FMath::Min(JPH::cDefaultConvexRadius, Extent.ReduceMin()));
	return Impl->Add(Shape, Center, Rotation, JPH::EMotionType::Static, FVector::ZeroVector);
}

int32 FGSTN_JoltWorld::AddStaticMesh(const TArray<FVector>& Vertices, const TArray<int32>& Indices)
{
	JPH::TriangleList Triangles;
	Triangles.reserve(Indices.Num() / 3);
	for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
	{
		Triangles.push_back(JPH::Triangle(GSTNJolt::ToJolt(Vertices[Indices[Index]]), GSTNJolt::ToJolt(Vertices[Indices[Index + 1]]),
			GSTNJolt::ToJolt(Vertices[Indices[Index + 2]])));
	}
	JPH::MeshShapeSettings Settings(Triangles);
	JPH::ShapeSettings::ShapeResult Result = Settings.Create();
	if (Result.HasError())
	{
		UE_LOG(LogGSTNJolt, Error, TEXT("AddStaticMesh: %hs"), Result.GetError().c_str());
		return INDEX_NONE;
	}
	return Impl->Add(Result.Get(), FVector::ZeroVector, FQuat::Identity, JPH::EMotionType::Static, FVector::ZeroVector);
}

int32 FGSTN_JoltWorld::AddDynamicBox(const FVector& Center, const FQuat& Rotation, const FVector& HalfExtent, const FVector& Velocity)
{
	const JPH::Vec3 Extent = GSTNJolt::ToJoltExtent(HalfExtent);
	JPH::Ref<JPH::Shape> Shape = new JPH::BoxShape(Extent, FMath::Min(JPH::cDefaultConvexRadius, Extent.ReduceMin()));
	return Impl->Add(Shape, Center, Rotation, JPH::EMotionType::Dynamic, Velocity);
}

int32 FGSTN_JoltWorld::AddDynamicSphere(const FVector& Center, float Radius, const FVector& Velocity)
{
	JPH::Ref<JPH::Shape> Shape = new JPH::SphereShape(Radius / 100.f);
	return Impl->Add(Shape, Center, FQuat::Identity, JPH::EMotionType::Dynamic, Velocity);
}

void FGSTN_JoltWorld::OptimizeBroadPhase()
{
	Impl->System.OptimizeBroadPhase();
}

void FGSTN_JoltWorld::Step(float DeltaSeconds)
{
	const JPH::EPhysicsUpdateError Error = Impl->System.Update(DeltaSeconds, 1, &Impl->TempAllocator, &Impl->JobSystem);
	if (Error != JPH::EPhysicsUpdateError::None)
	{
		UE_LOG(LogGSTNJolt, Warning, TEXT("Step: Jolt update error %u (raise MaxBodies: pairs or contacts ran out)"), uint32(Error));
	}
}

bool FGSTN_JoltWorld::RayCast(const FVector& Start, const FVector& End, FGSTN_JoltHit& OutHit) const
{
	OutHit = FGSTN_JoltHit();
	const JPH::Vec3 From = GSTNJolt::ToJolt(Start);
	const JPH::RRayCast Ray(JPH::RVec3(From), GSTNJolt::ToJolt(End) - From);
	JPH::RayCastSettings Settings;
	Settings.SetBackFaceMode(JPH::EBackFaceMode::CollideWithBackFaces);
	JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> Collector;
	Impl->System.GetNarrowPhaseQuery().CastRay(Ray, Settings, Collector);
	if (!Collector.HadHit())
	{
		return false;
	}
	const JPH::RayCastResult& Hit = Collector.mHit;
	const JPH::RVec3 Point = Ray.GetPointOnRay(Hit.mFraction);
	OutHit.Body = Impl->BodyIndex(Hit.mBodyID);
	OutHit.Time = Hit.mFraction;
	OutHit.Location = GSTNJolt::FromJolt(Point);
	JPH::BodyLockRead Lock(Impl->System.GetBodyLockInterface(), Hit.mBodyID);
	if (Lock.Succeeded())
	{
		OutHit.Normal = GSTNJolt::FromJoltDirection(Lock.GetBody().GetWorldSpaceSurfaceNormal(Hit.mSubShapeID2, Point));
	}
	return true;
}

bool FGSTN_JoltWorld::SweepCapsule(const FVector& Start, const FVector& End, float Radius, float HalfHeight, FGSTN_JoltHit& OutHit) const
{
	// Unreal's half height includes the hemispheres, Jolt's is the cylinder only; Jolt's capsule axis is its Y, which is Unreal's Z
	const float CylinderHalf = FMath::Max(HalfHeight - Radius, 0.01f) / 100.f;
	JPH::Ref<JPH::Shape> Shape = new JPH::CapsuleShape(CylinderHalf, Radius / 100.f);
	return Impl->Sweep(Shape, Start, End, OutHit);
}

bool FGSTN_JoltWorld::SweepSphere(const FVector& Start, const FVector& End, float Radius, FGSTN_JoltHit& OutHit) const
{
	JPH::Ref<JPH::Shape> Shape = new JPH::SphereShape(Radius / 100.f);
	return Impl->Sweep(Shape, Start, End, OutHit);
}

int32 FGSTN_JoltWorld::GetNumBodies() const
{
	return Impl->Bodies.Num();
}

FTransform FGSTN_JoltWorld::GetBodyTransform(int32 Body) const
{
	if (!Impl->Bodies.IsValidIndex(Body))
	{
		return FTransform::Identity;
	}
	const JPH::BodyInterface& Interface = Impl->System.GetBodyInterface();
	const JPH::BodyID Id = Impl->Bodies[Body];
	return FTransform(GSTNJolt::FromJolt(Interface.GetRotation(Id)), GSTNJolt::FromJolt(Interface.GetPosition(Id)));
}

FVector FGSTN_JoltWorld::GetBodyVelocity(int32 Body) const
{
	if (!Impl->Bodies.IsValidIndex(Body))
	{
		return FVector::ZeroVector;
	}
	return GSTNJolt::FromJolt(Impl->System.GetBodyInterface().GetLinearVelocity(Impl->Bodies[Body]));
}

uint32 FGSTN_JoltWorld::HashState() const
{
	// Jolt's own numbers, not the converted ones: the hash checks Jolt, and the conversion would only add rounding on top
	FGSTN_BitHash Hash;
	const JPH::BodyInterface& Interface = Impl->System.GetBodyInterface();
	for (const JPH::BodyID& Id : Impl->Bodies)
	{
		const JPH::RVec3 Position = Interface.GetPosition(Id);
		const JPH::Quat Rotation = Interface.GetRotation(Id);
		const JPH::Vec3 Linear = Interface.GetLinearVelocity(Id);
		const JPH::Vec3 Angular = Interface.GetAngularVelocity(Id);
		const float Values[] = {
			float(Position.GetX()), float(Position.GetY()), float(Position.GetZ()),
			Rotation.GetX(), Rotation.GetY(), Rotation.GetZ(), Rotation.GetW(),
			Linear.GetX(), Linear.GetY(), Linear.GetZ(),
			Angular.GetX(), Angular.GetY(), Angular.GetZ() };
		Hash.Bytes(Values, sizeof(Values));
	}
	return Hash.Value;
}

TArray<uint8> FGSTN_JoltWorld::SaveState() const
{
	JPH::StateRecorderImpl Recorder;
	Impl->System.SaveState(Recorder);
	const std::string Data = Recorder.GetData();
	TArray<uint8> Out;
	Out.Append(reinterpret_cast<const uint8*>(Data.data()), int32(Data.size()));
	return Out;
}

bool FGSTN_JoltWorld::RestoreState(const TArray<uint8>& Data)
{
	JPH::StateRecorderImpl Recorder;
	Recorder.WriteBytes(Data.GetData(), size_t(Data.Num()));
	return Impl->System.RestoreState(Recorder);
}

void FGSTN_JoltWorld::StartupJolt()
{
	if (GSTNJolt::bStarted)
	{
		return;
	}
	JPH::Allocate = &GSTNJolt::Allocate;
	JPH::Reallocate = &GSTNJolt::Reallocate;
	JPH::Free = &GSTNJolt::Free;
	JPH::AlignedAllocate = &GSTNJolt::AlignedAllocate;
	JPH::AlignedFree = &GSTNJolt::AlignedFree;
	JPH::Trace = &GSTNJolt::Trace;
#ifdef JPH_ENABLE_ASSERTS
	JPH::AssertFailed = &GSTNJolt::AssertFailed;
#endif
	JPH::Factory::sInstance = new JPH::Factory();
	JPH::RegisterTypes();
	GSTNJolt::bStarted = true;
}

void FGSTN_JoltWorld::ShutdownJolt()
{
	if (!GSTNJolt::bStarted)
	{
		return;
	}
	JPH::UnregisterTypes();
	delete JPH::Factory::sInstance;
	JPH::Factory::sInstance = nullptr;
	GSTNJolt::bStarted = false;
}
