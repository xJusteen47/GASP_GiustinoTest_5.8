// The Jolt half of FGSTN_JoltScene: bodies, queries, hash (Jolt plan J1/J2). The rest is in GSTN_JoltScene.cpp.

// Jolt's headers come right after CoreMinimal, as in GSTN_JoltWorld.cpp (the J0 build proved that combination); the Engine headers of
// GSTN_JoltScene.h come after them, so no Engine or Chaos macro is ever defined while Jolt's headers are parsed.
#include "CoreMinimal.h"

THIRD_PARTY_INCLUDES_START
PRAGMA_PUSH_PLATFORM_DEFAULT_PACKING
#include "Jolt/Jolt.h"
#include "Jolt/Physics/Body/BodyCreationSettings.h"
#include "Jolt/Physics/Body/BodyFilter.h"
#include "Jolt/Physics/Body/BodyLock.h"
#include "Jolt/Physics/Collision/CastResult.h"
#include "Jolt/Physics/Collision/CollideShape.h"
#include "Jolt/Physics/Collision/CollisionCollectorImpl.h"
#include "Jolt/Physics/Collision/ObjectLayer.h"
#include "Jolt/Physics/Collision/RayCast.h"
#include "Jolt/Physics/Collision/ShapeCast.h"
#include "Jolt/Physics/Collision/Shape/BoxShape.h"
#include "Jolt/Physics/Collision/Shape/CapsuleShape.h"
#include "Jolt/Physics/Collision/Shape/ConvexHullShape.h"
#include "Jolt/Physics/Collision/Shape/HeightFieldShape.h"
#include "Jolt/Physics/Collision/Shape/MeshShape.h"
#include "Jolt/Physics/Collision/Shape/SphereShape.h"
#include "Jolt/Physics/PhysicsSystem.h"
PRAGMA_POP_PLATFORM_DEFAULT_PACKING
THIRD_PARTY_INCLUDES_END

#include "GSTN_JoltConvert.h"
#include "GSTN_JoltScene.h"
#include "GSTN_JoltWorld.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNJoltScene, Log, All);

namespace GSTNJoltScene
{
	/** ECollisionChannel has 32 usable values (ECC_OverlapAll_Deprecated and ECC_MAX are not object types) */
	static constexpr JPH::uint NumObjectLayers = 32;
	static constexpr JPH::BroadPhaseLayer StaticBroadPhase(0);

	/** Nothing simulates, so one broadphase layer for static and kinematic bodies; queries filter on object layers and bodies */
	class FBroadPhaseLayers final : public JPH::BroadPhaseLayerInterface
	{
	public:
		virtual JPH::uint GetNumBroadPhaseLayers() const override { return 1; }
		virtual JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer /*Layer*/) const override { return StaticBroadPhase; }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
		virtual const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer /*Layer*/) const override { return "Static"; }
#endif
	};

	/** The scene never steps: no pair of layers collides in a simulation sense */
	class FNoSimObjectVsBroadPhase final : public JPH::ObjectVsBroadPhaseLayerFilter
	{
	public:
		virtual bool ShouldCollide(JPH::ObjectLayer, JPH::BroadPhaseLayer) const override { return false; }
	};

	class FNoSimObjectPairs final : public JPH::ObjectLayerPairFilter
	{
	public:
		virtual bool ShouldCollide(JPH::ObjectLayer, JPH::ObjectLayer) const override { return false; }
	};

	/** Shape sizes below this (cm) are clamped: Jolt asserts on zero radii and extents */
	static constexpr double MinSize = 0.01;

	struct FRawHit
	{
		JPH::BodyID BodyId;
		int32 Body = INDEX_NONE;
		uint32 SubShape = 0;
		float Fraction = 1.f;
		/** Shape casts only: contact point on the body, penetration axis (shape -> body), depth; metres in Jolt axes */
		JPH::Vec3 ContactOnBody = JPH::Vec3::sZero();
		JPH::Vec3 Axis = JPH::Vec3::sZero();
		float Depth = 0.f;
		bool bBlocking = false;
	};
}

struct FGSTN_JoltScene::FImpl
{
	GSTNJoltScene::FBroadPhaseLayers BroadPhaseLayers;
	GSTNJoltScene::FNoSimObjectVsBroadPhase ObjectVsBroadPhase;
	GSTNJoltScene::FNoSimObjectPairs ObjectPairs;
	JPH::PhysicsSystem System;
	int32 MaxBodies = 0;

	struct FBody
	{
		JPH::BodyID Id;
		EGSTN_JoltShapeType Type = EGSTN_JoltShapeType::Box;
		JPH::RefConst<JPH::Shape> Shape;
		FGSTN_JoltBodyFilter Filter;
		bool bKinematic = false;
		/** False once a kinematic body was removed: the index stays, Jolt no longer has the body */
		bool bAlive = true;
		/** A height field built as a triangle mesh: its source samples and scale, which is what the hash covers for it */
		bool bHeightFieldMesh = false;
		int32 SampleCount = 0;
		FVector3f SampleScale = FVector3f::ZeroVector;
		TArray<float> Heights;
	};
	TArray<FBody> Bodies;
	int32 NumAlive = 0;

	/** Body filter of one query: UE's response rule on the body's user data (its index). BlockingOnly for Test and Single */
	class FBodyFilter final : public JPH::BodyFilter
	{
	public:
		FBodyFilter(const FImpl& InScene, const FGSTN_JoltQueryFilter& InQuery, bool bInBlockingOnly)
			: Scene(InScene), Query(InQuery), bBlockingOnly(bInBlockingOnly) {}

		virtual bool ShouldCollideLocked(const JPH::Body& Body) const override
		{
			const int32 Index = int32(Body.GetUserData());
			if (!Scene.Bodies.IsValidIndex(Index) || !Scene.Bodies[Index].bAlive)
			{
				return false;
			}
			const ECollisionResponse Response = Query.GetResponse(Scene.Bodies[Index].Filter);
			return bBlockingOnly ? Response == ECR_Block : Response != ECR_Ignore;
		}

	private:
		const FImpl& Scene;
		const FGSTN_JoltQueryFilter& Query;
		bool bBlockingOnly;
	};

	/** Object layer = object type: drops whole channels before any body is looked at */
	class FLayerFilter final : public JPH::ObjectLayerFilter
	{
	public:
		explicit FLayerFilter(const FGSTN_JoltQueryFilter& InQuery) : Query(InQuery) {}
		virtual bool ShouldCollide(JPH::ObjectLayer Layer) const override
		{
			return Layer < GSTNJoltScene::NumObjectLayers && Query.CanHitObjectType(ECollisionChannel(Layer));
		}

	private:
		const FGSTN_JoltQueryFilter& Query;
	};

	int32 BodyIndex(const JPH::BodyID& Id) const
	{
		return int32(System.GetBodyInterfaceNoLock().GetUserData(Id));
	}

	bool IsBlocking(int32 Body, const FGSTN_JoltQueryFilter& Query) const
	{
		return Bodies.IsValidIndex(Body) && Query.GetResponse(Bodies[Body].Filter) == ECR_Block;
	}

	FVector SurfaceNormal(const JPH::BodyID& Id, const JPH::SubShapeID& SubShape, JPH::Vec3Arg Point) const
	{
		JPH::BodyLockRead Lock(System.GetBodyLockInterfaceNoLock(), Id);
		if (!Lock.Succeeded())
		{
			return FVector::ZeroVector;
		}
		return GSTNJolt::FromJoltDirection(Lock.GetBody().GetWorldSpaceSurfaceNormal(SubShape, JPH::RVec3(Point)));
	}

	/** The query shape, or null for a line. Unreal's capsule half height includes the hemispheres, Jolt's is the cylinder only */
	static JPH::Ref<JPH::Shape> MakeQueryShape(const FCollisionShape& Shape)
	{
		using namespace GSTNJoltScene;
		switch (Shape.ShapeType)
		{
		case ECollisionShape::Sphere:
			return new JPH::SphereShape(float(FMath::Max(double(Shape.GetSphereRadius()), MinSize) / 100.0));
		case ECollisionShape::Box:
		{
			const FVector Half = Shape.GetBox().ComponentMax(FVector(MinSize));
			return new JPH::BoxShape(GSTNJolt::ToJoltExtent(Half), 0.f);
		}
		case ECollisionShape::Capsule:
		{
			const double Radius = FMath::Max(double(Shape.GetCapsuleRadius()), MinSize);
			const double CylinderHalf = double(Shape.GetCapsuleHalfHeight()) - Radius;
			if (CylinderHalf <= MinSize)
			{
				return new JPH::SphereShape(float(Radius / 100.0));
			}
			return new JPH::CapsuleShape(float(CylinderHalf / 100.0), float(Radius / 100.0));
		}
		default:
			return nullptr;
		}
	}

	/**
	 * The Jolt shape of a body (static or kinematic). Static scene shapes have no convex radius: UE's boxes and hulls have sharp edges, a
	 * radius would round them by up to 5 cm. OutBody gets the type and, for a height field built as a mesh, what its hash covers
	 */
	static JPH::Ref<JPH::Shape> MakeBodyShape(const FGSTN_JoltShapeDesc& Desc, FBody& OutBody)
	{
		using namespace GSTNJoltScene;
		JPH::Ref<JPH::Shape> Shape;
		OutBody.Type = Desc.Type == EGSTN_JoltShapeType::Capsule && double(Desc.HalfLength) <= MinSize ? EGSTN_JoltShapeType::Sphere : Desc.Type;
		switch (Desc.Type)
		{
		case EGSTN_JoltShapeType::Sphere:
			Shape = new JPH::SphereShape(float(FMath::Max(double(Desc.Radius), MinSize) / 100.0));
			break;
		case EGSTN_JoltShapeType::Box:
			Shape = new JPH::BoxShape(GSTNJolt::ToJoltExtent(Desc.HalfExtent.GetAbs().ComponentMax(FVector(MinSize))), 0.f);
			break;
		case EGSTN_JoltShapeType::Capsule:
			if (double(Desc.HalfLength) <= MinSize)
			{
				Shape = new JPH::SphereShape(float(FMath::Max(double(Desc.Radius), MinSize) / 100.0));
			}
			else
			{
				Shape = new JPH::CapsuleShape(float(double(Desc.HalfLength) / 100.0), float(FMath::Max(double(Desc.Radius), MinSize) / 100.0));
			}
			break;
		case EGSTN_JoltShapeType::Convex:
		{
			JPH::Array<JPH::Vec3> Points;
			Points.reserve(size_t(Desc.Points.Num()));
			for (const FVector& Point : Desc.Points)
			{
				Points.push_back(GSTNJolt::ToJolt(Point));
			}
			JPH::ConvexHullShapeSettings Settings(Points, 0.f);
			JPH::ShapeSettings::ShapeResult Result = Settings.Create();
			if (Result.HasError())
			{
				UE_LOG(LogGSTNJoltScene, Warning, TEXT("Convex hull of %d points rejected: %hs"), Desc.Points.Num(), Result.GetError().c_str());
				return nullptr;
			}
			Shape = Result.Get();
			break;
		}
		case EGSTN_JoltShapeType::HeightField:
			Shape = MakeHeightFieldShape(Desc, OutBody);
			break;
		}
		return Shape;
	}

	/**
	 * Unreal's local sample (X, Y, H) maps to Jolt's local (X, H, Y) like every point (GSTNJolt::ToJolt): sample X runs along Jolt X, sample
	 * Y along Jolt Z, the height along Jolt Y. Jolt's height field is defined as Offset + Scale * (x, h, y), which is exactly that with
	 * Scale = (step X, height unit, step Y) / 100, so the samples go in as they are. Both Jolt's height field and the mesh below split a
	 * cell along (x, y)-(x+1, y+1), as Chaos's height field does, and drop every triangle that uses a no-collision sample
	 */
	static JPH::Ref<JPH::Shape> MakeHeightFieldShape(const FGSTN_JoltShapeDesc& Desc, FBody& OutBody)
	{
		using namespace GSTNJoltScene;
		const int32 Count = Desc.SampleCount;
		if (Count < 4 || Desc.Heights.Num() != Count * Count)
		{
			UE_LOG(LogGSTNJoltScene, Warning, TEXT("Height field rejected: %d samples for a side of %d (at least 4 per side)"), Desc.Heights.Num(), Count);
			return nullptr;
		}
		const JPH::Vec3 Scale(float(FMath::Max(FMath::Abs(Desc.HeightScale.X), MinSize) / 100.0), float(FMath::Max(FMath::Abs(Desc.HeightScale.Z), MinSize) / 100.0),
			float(FMath::Max(FMath::Abs(Desc.HeightScale.Y), MinSize) / 100.0));

		if (!Desc.bHeightFieldAsMesh)
		{
			// Jolt's defaults are its finest compression: blocks of 2 samples, 8 bits per sample
			JPH::HeightFieldShapeSettings Settings(Desc.Heights.GetData(), JPH::Vec3::sZero(), Scale, JPH::uint32(Count));
			JPH::ShapeSettings::ShapeResult Result = Settings.Create();
			if (Result.HasError())
			{
				UE_LOG(LogGSTNJoltScene, Warning, TEXT("Height field of %d x %d rejected: %hs"), Count, Count, Result.GetError().c_str());
				return nullptr;
			}
			return Result.Get();
		}

		JPH::VertexList Vertices;
		Vertices.reserve(size_t(Count) * size_t(Count));
		for (int32 Y = 0; Y < Count; ++Y)
		{
			for (int32 X = 0; X < Count; ++X)
			{
				const float Height = Desc.Heights[Y * Count + X];
				const float Up = Height == FGSTN_JoltShapeDesc::NoHeight ? 0.f : Height * Scale.GetY();
				Vertices.push_back(JPH::Float3(float(X) * Scale.GetX(), Up, float(Y) * Scale.GetZ()));
			}
		}
		JPH::IndexedTriangleList Triangles;
		auto HasCollision = [&Desc, Count](int32 X, int32 Y) { return Desc.Heights[Y * Count + X] != FGSTN_JoltShapeDesc::NoHeight; };
		for (int32 Y = 0; Y + 1 < Count; ++Y)
		{
			for (int32 X = 0; X + 1 < Count; ++X)
			{
				const JPH::uint32 X1Y1 = JPH::uint32(Y * Count + X);
				const JPH::uint32 X2Y1 = X1Y1 + 1;
				const JPH::uint32 X1Y2 = X1Y1 + JPH::uint32(Count);
				const JPH::uint32 X2Y2 = X1Y2 + 1;
				// The height field's two triangles and winding (both face up, Jolt's +Y)
				if (HasCollision(X, Y) && HasCollision(X, Y + 1) && HasCollision(X + 1, Y + 1))
				{
					Triangles.push_back(JPH::IndexedTriangle(X1Y1, X1Y2, X2Y2, 0));
				}
				if (HasCollision(X, Y) && HasCollision(X + 1, Y + 1) && HasCollision(X + 1, Y))
				{
					Triangles.push_back(JPH::IndexedTriangle(X1Y1, X2Y2, X2Y1, 0));
				}
			}
		}
		if (Triangles.empty())
		{
			UE_LOG(LogGSTNJoltScene, Warning, TEXT("Height field mesh of %d x %d has no triangle (all holes)"), Count, Count);
			return nullptr;
		}
		JPH::MeshShapeSettings Settings(MoveTemp(Vertices), MoveTemp(Triangles));
		JPH::ShapeSettings::ShapeResult Result = Settings.Create();
		if (Result.HasError())
		{
			UE_LOG(LogGSTNJoltScene, Warning, TEXT("Height field mesh of %d x %d rejected: %hs"), Count, Count, Result.GetError().c_str());
			return nullptr;
		}
		OutBody.bHeightFieldMesh = true;
		OutBody.SampleCount = Count;
		OutBody.SampleScale = FVector3f(Scale.GetX(), Scale.GetY(), Scale.GetZ());
		OutBody.Heights = Desc.Heights;
		return Result.Get();
	}

	/** One body's part of the scene and kinematic hashes. J1's bytes for the shape types it had: J2's SceneHash value must not move */
	void HashBody(FGSTN_BitHash& Hash, const FBody& Body) const
	{
		const JPH::BodyInterface& Interface = System.GetBodyInterfaceNoLock();
		Hash.Add(uint8(Body.Filter.ObjectType));
		for (int32 Channel = 0; Channel < int32(GSTNJoltScene::NumObjectLayers); ++Channel)
		{
			Hash.Add(uint8(Body.Filter.Responses.GetResponse(ECollisionChannel(Channel))));
		}
		Hash.Add(uint8(Body.Type));
		switch (Body.Type)
		{
		case EGSTN_JoltShapeType::Sphere:
			Hash.Add(static_cast<const JPH::SphereShape*>(Body.Shape.GetPtr())->GetRadius());
			break;
		case EGSTN_JoltShapeType::Box:
		{
			const JPH::Vec3 Half = static_cast<const JPH::BoxShape*>(Body.Shape.GetPtr())->GetHalfExtent();
			Hash.Add(Half.GetX()); Hash.Add(Half.GetY()); Hash.Add(Half.GetZ());
			break;
		}
		case EGSTN_JoltShapeType::Capsule:
		{
			const JPH::CapsuleShape* Capsule = static_cast<const JPH::CapsuleShape*>(Body.Shape.GetPtr());
			Hash.Add(Capsule->GetHalfHeightOfCylinder()); Hash.Add(Capsule->GetRadius());
			break;
		}
		case EGSTN_JoltShapeType::Convex:
		{
			const JPH::ConvexHullShape* Hull = static_cast<const JPH::ConvexHullShape*>(Body.Shape.GetPtr());
			Hash.Add(uint32(Hull->GetNumPoints()));
			for (JPH::uint Point = 0; Point < Hull->GetNumPoints(); ++Point)
			{
				const JPH::Vec3 P = Hull->GetPoint(Point);
				Hash.Add(P.GetX()); Hash.Add(P.GetY()); Hash.Add(P.GetZ());
			}
			const JPH::Vec3 Com = Hull->GetCenterOfMass();
			Hash.Add(Com.GetX()); Hash.Add(Com.GetY()); Hash.Add(Com.GetZ());
			break;
		}
		case EGSTN_JoltShapeType::HeightField:
			if (Body.bHeightFieldMesh)
			{
				// The mesh is built from these numbers alone, by deterministic code: hashing them is hashing the mesh
				Hash.Add(uint8(1));
				Hash.Add(Body.SampleCount);
				Hash.Add(Body.SampleScale.X); Hash.Add(Body.SampleScale.Y); Hash.Add(Body.SampleScale.Z);
				Hash.Bytes(Body.Heights.GetData(), Body.Heights.Num() * int32(sizeof(float)));
			}
			else
			{
				// Every sample as the height field holds it after Jolt's compression (holes as a 0 byte)
				const JPH::HeightFieldShape* Field = static_cast<const JPH::HeightFieldShape*>(Body.Shape.GetPtr());
				const JPH::uint Count = Field->GetSampleCount();
				Hash.Add(uint8(0));
				Hash.Add(uint32(Count));
				for (JPH::uint Y = 0; Y < Count; ++Y)
				{
					for (JPH::uint X = 0; X < Count; ++X)
					{
						if (Field->IsNoCollision(X, Y))
						{
							Hash.Add(uint8(0));
							continue;
						}
						const JPH::Vec3 P = Field->GetPosition(X, Y);
						Hash.Add(uint8(1));
						Hash.Add(P.GetX()); Hash.Add(P.GetY()); Hash.Add(P.GetZ());
					}
				}
			}
			break;
		}
		const JPH::RVec3 Position = Interface.GetPosition(Body.Id);
		const JPH::Quat Rotation = Interface.GetRotation(Body.Id);
		const float Values[] = { float(Position.GetX()), float(Position.GetY()), float(Position.GetZ()),
			Rotation.GetX(), Rotation.GetY(), Rotation.GetZ(), Rotation.GetW() };
		Hash.Bytes(Values, sizeof(Values));
	}

	/** Creates and adds one body; INDEX_NONE when full or the shape is rejected */
	int32 AddBody(const FGSTN_JoltShapeDesc& Desc, const FGSTN_JoltBodyFilter& Filter, bool bKinematic)
	{
		using namespace GSTNJoltScene;
		if (NumAlive >= MaxBodies || int32(Filter.ObjectType) >= int32(NumObjectLayers))
		{
			return INDEX_NONE;
		}
		if (bKinematic && Desc.Type == EGSTN_JoltShapeType::HeightField)
		{
			return INDEX_NONE;
		}
		FBody NewBody;
		const JPH::Ref<JPH::Shape> Shape = MakeBodyShape(Desc, NewBody);
		if (!Shape)
		{
			return INDEX_NONE;
		}

		const int32 Index = Bodies.Num();
		JPH::BodyCreationSettings Settings(Shape, JPH::RVec3(GSTNJolt::ToJolt(Desc.Location)), GSTNJolt::ToJolt(Desc.Rotation),
			bKinematic ? JPH::EMotionType::Kinematic : JPH::EMotionType::Static, JPH::ObjectLayer(Filter.ObjectType));
		Settings.mUserData = JPH::uint64(Index);
		// Never stepped: a kinematic body stays inactive, the broadphase still holds it for queries
		const JPH::BodyID Id = System.GetBodyInterfaceNoLock().CreateAndAddBody(Settings, JPH::EActivation::DontActivate);
		if (Id.IsInvalid())
		{
			return INDEX_NONE;
		}
		NewBody.Id = Id;
		NewBody.Shape = Shape;
		NewBody.Filter = Filter;
		NewBody.bKinematic = bKinematic;
		Bodies.Add(MoveTemp(NewBody));
		++NumAlive;
		return Index;
	}

	bool IsLiveKinematic(int32 Body) const
	{
		return Bodies.IsValidIndex(Body) && Bodies[Body].bAlive && Bodies[Body].bKinematic;
	}

	FHitResult ToRayHit(const GSTNJoltScene::FRawHit& Raw, const FVector& Start, const FVector& End, const JPH::RRayCast& Ray,
		JPH::SubShapeID SubShape) const
	{
		FHitResult Hit(Start, End);
		const double Length = (End - Start).Size();
		Hit.bBlockingHit = Raw.bBlocking;
		Hit.Time = Raw.Fraction;
		Hit.Distance = float(double(Raw.Fraction) * Length);
		Hit.Location = Hit.ImpactPoint = Start + (End - Start) * double(Raw.Fraction);
		if (Raw.Fraction <= 0.f)
		{
			// A line that starts inside a solid: no surface to report, so the normal points back along the line (Chaos does the same for
			// convex shapes; checked against Chaos by backend 2, not by a reference)
			Hit.bStartPenetrating = true;
			Hit.Normal = Hit.ImpactNormal = -(End - Start).GetSafeNormal();
		}
		else
		{
			const FVector Normal = SurfaceNormal(Raw.BodyId, SubShape, Ray.GetPointOnRay(Raw.Fraction));
			Hit.Normal = Hit.ImpactNormal = Normal;
		}
		return Hit;
	}

	FHitResult ToSweepHit(const GSTNJoltScene::FRawHit& Raw, const FVector& Start, const FVector& End, JPH::SubShapeID SubShape) const
	{
		FHitResult Hit(Start, End);
		const FVector Delta = End - Start;
		Hit.bBlockingHit = Raw.bBlocking;
		Hit.Time = Raw.Fraction;
		Hit.Distance = float(double(Raw.Fraction) * Delta.Size());
		Hit.Location = Start + Delta * double(Raw.Fraction);
		Hit.ImpactPoint = GSTNJolt::FromJolt(Raw.ContactOnBody);
		// Jolt's axis points from the cast shape into the body; Unreal's Normal points back out, toward the shape's centre
		const FVector OutOfBody = -GSTNJolt::FromJoltDirection(Raw.Axis.NormalizedOr(JPH::Vec3::sZero()));
		const FVector Normal = OutOfBody.IsNearlyZero() ? -Delta.GetSafeNormal() : OutOfBody;
		Hit.Normal = Normal;
		if (Raw.Fraction <= 0.f)
		{
			// Started inside: Normal is the way out and PenetrationDepth how far; UE sets ImpactNormal to the same direction
			Hit.bStartPenetrating = true;
			Hit.PenetrationDepth = FMath::Max(Raw.Depth, 0.f) * 100.f;
			Hit.ImpactNormal = Normal;
		}
		else
		{
			const FVector Surface = SurfaceNormal(Raw.BodyId, SubShape, Raw.ContactOnBody);
			Hit.ImpactNormal = Surface.IsNearlyZero() ? Normal : Surface;
		}
		return Hit;
	}
};

FGSTN_JoltScene::FGSTN_JoltScene(int32 MaxBodies)
	: Impl(MakeUnique<FImpl>())
{
	FGSTN_JoltWorld::StartupJolt();
	Impl->MaxBodies = FMath::Max(MaxBodies, 1);
	// No simulation: pair and contact buffers stay minimal
	Impl->System.Init(JPH::uint(Impl->MaxBodies), 0, 64, 64, Impl->BroadPhaseLayers, Impl->ObjectVsBroadPhase, Impl->ObjectPairs);
	Impl->Bodies.Reserve(Impl->MaxBodies);
}

FGSTN_JoltScene::~FGSTN_JoltScene()
{
	JPH::BodyInterface& Interface = Impl->System.GetBodyInterfaceNoLock();
	for (const FImpl::FBody& Body : Impl->Bodies)
	{
		if (Body.bAlive)
		{
			Interface.RemoveBody(Body.Id);
			Interface.DestroyBody(Body.Id);
		}
	}
}

int32 FGSTN_JoltScene::AddStaticBody(const FGSTN_JoltShapeDesc& Desc, const FGSTN_JoltBodyFilter& Filter)
{
	return Impl->AddBody(Desc, Filter, /*bKinematic*/ false);
}

int32 FGSTN_JoltScene::AddKinematicBody(const FGSTN_JoltShapeDesc& Desc, const FGSTN_JoltBodyFilter& Filter)
{
	return Impl->AddBody(Desc, Filter, /*bKinematic*/ true);
}

void FGSTN_JoltScene::MoveKinematicBody(int32 Body, const FVector& Location, const FQuat& Rotation)
{
	if (!Impl->IsLiveKinematic(Body))
	{
		return;
	}
	// Updates the broadphase (NotifyBodiesAABBChanged) right away: no Update step, the next query sees the new place
	Impl->System.GetBodyInterfaceNoLock().SetPositionAndRotation(Impl->Bodies[Body].Id, JPH::RVec3(GSTNJolt::ToJolt(Location)),
		GSTNJolt::ToJolt(Rotation), JPH::EActivation::DontActivate);
}

bool FGSTN_JoltScene::SetKinematicShape(int32 Body, const FGSTN_JoltShapeDesc& Desc)
{
	if (!Impl->IsLiveKinematic(Body) || Desc.Type == EGSTN_JoltShapeType::HeightField)
	{
		return false;
	}
	FImpl::FBody& Target = Impl->Bodies[Body];
	FImpl::FBody Built;
	const JPH::Ref<JPH::Shape> Shape = FImpl::MakeBodyShape(Desc, Built);
	if (!Shape)
	{
		return false;
	}
	JPH::BodyInterface& Interface = Impl->System.GetBodyInterfaceNoLock();
	Interface.SetShape(Target.Id, Shape, /*inUpdateMassProperties*/ false, JPH::EActivation::DontActivate);
	Interface.SetPositionAndRotation(Target.Id, JPH::RVec3(GSTNJolt::ToJolt(Desc.Location)), GSTNJolt::ToJolt(Desc.Rotation), JPH::EActivation::DontActivate);
	Target.Type = Built.Type;
	Target.Shape = Shape;
	return true;
}

void FGSTN_JoltScene::SetBodyFilter(int32 Body, const FGSTN_JoltBodyFilter& Filter)
{
	if (!Impl->Bodies.IsValidIndex(Body) || !Impl->Bodies[Body].bAlive || int32(Filter.ObjectType) >= int32(GSTNJoltScene::NumObjectLayers))
	{
		return;
	}
	FImpl::FBody& Target = Impl->Bodies[Body];
	if (Target.Filter.ObjectType != Filter.ObjectType)
	{
		Impl->System.GetBodyInterfaceNoLock().SetObjectLayer(Target.Id, JPH::ObjectLayer(Filter.ObjectType));
	}
	Target.Filter = Filter;
}

void FGSTN_JoltScene::RemoveKinematicBody(int32 Body)
{
	if (!Impl->IsLiveKinematic(Body))
	{
		return;
	}
	FImpl::FBody& Target = Impl->Bodies[Body];
	JPH::BodyInterface& Interface = Impl->System.GetBodyInterfaceNoLock();
	Interface.RemoveBody(Target.Id);
	Interface.DestroyBody(Target.Id);
	Target.bAlive = false;
	Target.Shape = JPH::RefConst<JPH::Shape>();
	--Impl->NumAlive;
}

void FGSTN_JoltScene::Finish()
{
	Impl->System.OptimizeBroadPhase();
}

int32 FGSTN_JoltScene::GetNumBodies() const
{
	return Impl->Bodies.Num();
}

bool FGSTN_JoltScene::IsBodyAlive(int32 Body) const
{
	return Impl->Bodies.IsValidIndex(Body) && Impl->Bodies[Body].bAlive;
}

bool FGSTN_JoltScene::IsKinematicBody(int32 Body) const
{
	return Impl->Bodies.IsValidIndex(Body) && Impl->Bodies[Body].bKinematic;
}

const FGSTN_JoltBodyFilter& FGSTN_JoltScene::GetBodyFilter(int32 Body) const
{
	return Impl->Bodies[Body].Filter;
}

FTransform FGSTN_JoltScene::GetBodyTransform(int32 Body) const
{
	if (!IsBodyAlive(Body))
	{
		return FTransform::Identity;
	}
	const JPH::BodyInterface& Interface = Impl->System.GetBodyInterfaceNoLock();
	const JPH::RVec3 Position = Interface.GetPosition(Impl->Bodies[Body].Id);
	return FTransform(GSTNJolt::FromJolt(Interface.GetRotation(Impl->Bodies[Body].Id)),
		GSTNJolt::FromJolt(JPH::Vec3(float(Position.GetX()), float(Position.GetY()), float(Position.GetZ()))));
}

uint32 FGSTN_JoltScene::GetSceneHash() const
{
	// Jolt's own numbers (metres, Y up, after the shapes were built): what every query will see. No ids, no pointers
	FGSTN_BitHash Hash;
	for (const FImpl::FBody& Body : Impl->Bodies)
	{
		if (!Body.bKinematic)
		{
			Impl->HashBody(Hash, Body);
		}
	}
	return Hash.Value;
}

uint32 FGSTN_JoltScene::GetKinematicHash() const
{
	FGSTN_BitHash Hash;
	for (int32 Index = 0; Index < Impl->Bodies.Num(); ++Index)
	{
		const FImpl::FBody& Body = Impl->Bodies[Index];
		if (Body.bKinematic && Body.bAlive)
		{
			Hash.Add(Index);
			Impl->HashBody(Hash, Body);
		}
	}
	return Hash.Value;
}

bool FGSTN_JoltScene::Trace(const FVector& Start, const FVector& End, const FQuat& Rot, const FCollisionShape& Shape, const FGSTN_JoltQueryFilter& Filter,
	EGSTN_JoltQueryMode Mode, TArray<FGSTN_JoltSceneHit>& OutHits) const
{
	using namespace GSTNJoltScene;
	OutHits.Reset();

	const bool bBlockingOnly = Mode != EGSTN_JoltQueryMode::Multi;
	const FImpl::FBodyFilter BodyFilter(*Impl, Filter, bBlockingOnly);
	const FImpl::FLayerFilter LayerFilter(Filter);
	const JPH::BroadPhaseLayerFilter AllBroadPhase;
	const JPH::NarrowPhaseQuery& Query = Impl->System.GetNarrowPhaseQueryNoLock();

	const JPH::Vec3 From = GSTNJolt::ToJolt(Start);
	const JPH::Vec3 Direction = GSTNJolt::ToJolt(End) - From;
	const JPH::Ref<JPH::Shape> QueryShape = Shape.IsNearlyZero() ? JPH::Ref<JPH::Shape>() : FImpl::MakeQueryShape(Shape);

	TArray<FRawHit> Raw;
	auto AddRaw = [this, &Raw, &Filter](const JPH::BodyID& Id, const JPH::SubShapeID& SubShape, float Fraction) -> FRawHit&
	{
		FRawHit& Hit = Raw.AddDefaulted_GetRef();
		Hit.BodyId = Id;
		Hit.Body = Impl->BodyIndex(Id);
		Hit.SubShape = SubShape.GetValue();
		Hit.Fraction = FMath::Max(Fraction, 0.f);
		Hit.bBlocking = Impl->IsBlocking(Hit.Body, Filter);
		return Hit;
	};

	const bool bLine = !QueryShape;
	const JPH::RRayCast Ray(JPH::RVec3(From), Direction);
	if (bLine)
	{
		// UE does not trace a zero-length line
		if ((End - Start).SizeSquared() <= FMath::Square(UE_KINDA_SMALL_NUMBER))
		{
			return false;
		}
		JPH::RayCastSettings Settings;
		// Convex shapes are solid (a line that starts inside hits at 0), entries only; triangles (landscapes) are hit from either side
		Settings.mBackFaceModeTriangles = JPH::EBackFaceMode::CollideWithBackFaces;
		Settings.mBackFaceModeConvex = JPH::EBackFaceMode::IgnoreBackFaces;
		Settings.mTreatConvexAsSolid = true;
		if (Mode == EGSTN_JoltQueryMode::Multi)
		{
			JPH::AllHitCollisionCollector<JPH::CastRayCollector> Collector;
			Query.CastRay(Ray, Settings, Collector, AllBroadPhase, LayerFilter, BodyFilter);
			for (const JPH::RayCastResult& Result : Collector.mHits)
			{
				AddRaw(Result.mBodyID, Result.mSubShapeID2, Result.mFraction);
			}
		}
		else if (Mode == EGSTN_JoltQueryMode::Test)
		{
			JPH::AnyHitCollisionCollector<JPH::CastRayCollector> Collector;
			Query.CastRay(Ray, Settings, Collector, AllBroadPhase, LayerFilter, BodyFilter);
			return Collector.HadHit();
		}
		else
		{
			JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> Collector;
			Query.CastRay(Ray, Settings, Collector, AllBroadPhase, LayerFilter, BodyFilter);
			if (Collector.HadHit())
			{
				AddRaw(Collector.mHit.mBodyID, Collector.mHit.mSubShapeID2, Collector.mHit.mFraction);
			}
		}
	}
	else
	{
		const JPH::RShapeCast Cast = JPH::RShapeCast::sFromWorldTransform(QueryShape, JPH::Vec3::sReplicate(1.f),
			JPH::RMat44::sRotationTranslation(GSTNJolt::ToJolt(Rot), JPH::RVec3(From)), Direction);
		JPH::ShapeCastSettings Settings;
		// Back faces of convex shapes count, so a shape that starts inside a body is reported whichever way it moves (UE always reports
		// an initial overlap); the deepest point gives the depenetration axis and depth of those hits
		Settings.SetBackFaceMode(JPH::EBackFaceMode::CollideWithBackFaces);
		Settings.mReturnDeepestPoint = true;
		auto AddCast = [&AddRaw](const JPH::ShapeCastResult& Result)
		{
			FRawHit& Hit = AddRaw(Result.mBodyID2, Result.mSubShapeID2, Result.mFraction);
			Hit.ContactOnBody = Result.mContactPointOn2;
			Hit.Axis = Result.mPenetrationAxis;
			Hit.Depth = Result.mPenetrationDepth;
		};
		if (Mode == EGSTN_JoltQueryMode::Multi)
		{
			JPH::AllHitCollisionCollector<JPH::CastShapeCollector> Collector;
			Query.CastShape(Cast, Settings, JPH::RVec3::sZero(), Collector, AllBroadPhase, LayerFilter, BodyFilter);
			for (const JPH::ShapeCastResult& Result : Collector.mHits)
			{
				AddCast(Result);
			}
		}
		else if (Mode == EGSTN_JoltQueryMode::Test)
		{
			JPH::AnyHitCollisionCollector<JPH::CastShapeCollector> Collector;
			Query.CastShape(Cast, Settings, JPH::RVec3::sZero(), Collector, AllBroadPhase, LayerFilter, BodyFilter);
			return Collector.HadHit();
		}
		else
		{
			JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> Collector;
			Query.CastShape(Cast, Settings, JPH::RVec3::sZero(), Collector, AllBroadPhase, LayerFilter, BodyFilter);
			if (Collector.HadHit())
			{
				AddCast(Collector.mHit);
			}
		}
	}

	if (Raw.IsEmpty())
	{
		return false;
	}

	// The facade's order (never Jolt's): time, then body index, then sub-shape id
	Raw.Sort([](const FRawHit& A, const FRawHit& B)
	{
		if (A.Fraction != B.Fraction) { return A.Fraction < B.Fraction; }
		if (A.Body != B.Body) { return A.Body < B.Body; }
		return A.SubShape < B.SubShape;
	});

	// Multi: what lies beyond the first blocking hit is not reported (touches at the same time are kept, as are several blocking hits
	// at the same time, e.g. two walls a shape starts inside of)
	float BlockingFraction = TNumericLimits<float>::Max();
	for (const FRawHit& Hit : Raw)
	{
		if (Hit.bBlocking)
		{
			BlockingFraction = Hit.Fraction;
			break;
		}
	}

	bool bBlocking = false;
	for (const FRawHit& Hit : Raw)
	{
		if (Hit.Fraction > BlockingFraction)
		{
			break;
		}
		FGSTN_JoltSceneHit& Out = OutHits.AddDefaulted_GetRef();
		Out.Body = Hit.Body;
		Out.SubShape = Hit.SubShape;
		JPH::SubShapeID SubShapeId;
		SubShapeId.SetValue(Hit.SubShape);
		Out.Hit = bLine ? Impl->ToRayHit(Hit, Start, End, Ray, SubShapeId) : Impl->ToSweepHit(Hit, Start, End, SubShapeId);
		bBlocking |= Hit.bBlocking;
	}
	return bBlocking;
}

bool FGSTN_JoltScene::Overlap(const FVector& Pos, const FQuat& Rot, const FCollisionShape& Shape, const FGSTN_JoltQueryFilter& Filter, EGSTN_JoltQueryMode Mode,
	TArray<FGSTN_JoltSceneOverlap>& OutOverlaps) const
{
	OutOverlaps.Reset();
	const JPH::Ref<JPH::Shape> QueryShape = Shape.IsNearlyZero() ? JPH::Ref<JPH::Shape>() : FImpl::MakeQueryShape(Shape);
	if (!QueryShape)
	{
		return false;
	}

	const bool bBlockingOnly = Mode != EGSTN_JoltQueryMode::Multi;
	const FImpl::FBodyFilter BodyFilter(*Impl, Filter, bBlockingOnly);
	const FImpl::FLayerFilter LayerFilter(Filter);
	const JPH::BroadPhaseLayerFilter AllBroadPhase;
	const JPH::NarrowPhaseQuery& Query = Impl->System.GetNarrowPhaseQueryNoLock();

	const JPH::RMat44 Transform = JPH::RMat44::sRotationTranslation(GSTNJolt::ToJolt(Rot), JPH::RVec3(GSTNJolt::ToJolt(Pos)))
		.PreTranslated(QueryShape->GetCenterOfMass());
	JPH::CollideShapeSettings Settings;
	Settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;

	if (Mode != EGSTN_JoltQueryMode::Multi)
	{
		JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> Collector;
		Query.CollideShape(QueryShape, JPH::Vec3::sReplicate(1.f), Transform, Settings, JPH::RVec3::sZero(), Collector, AllBroadPhase, LayerFilter, BodyFilter);
		if (Collector.HadHit())
		{
			FGSTN_JoltSceneOverlap& Out = OutOverlaps.AddDefaulted_GetRef();
			Out.Body = Impl->BodyIndex(Collector.mHit.mBodyID2);
			Out.bBlocking = true;
		}
		return Collector.HadHit();
	}

	JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> Collector;
	Query.CollideShape(QueryShape, JPH::Vec3::sReplicate(1.f), Transform, Settings, JPH::RVec3::sZero(), Collector, AllBroadPhase, LayerFilter, BodyFilter);
	TArray<int32> Bodies;
	for (const JPH::CollideShapeResult& Result : Collector.mHits)
	{
		Bodies.AddUnique(Impl->BodyIndex(Result.mBodyID2));
	}
	Bodies.Sort();
	bool bBlocking = false;
	for (const int32 Body : Bodies)
	{
		FGSTN_JoltSceneOverlap& Out = OutOverlaps.AddDefaulted_GetRef();
		Out.Body = Body;
		Out.bBlocking = Impl->IsBlocking(Body, Filter);
		bBlocking |= Out.bBlocking;
	}
	return bBlocking;
}
