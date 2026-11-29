// The parts of FGSTN_JoltScene with no Jolt in them: UE's filter rule, body setup shapes, MoveComponent's hit choice. Kept apart from the
// Jolt half (GSTN_JoltSceneJolt.cpp) so Engine's physics headers and Jolt's headers never meet in one file.

#include "GSTN_JoltScene.h"

#include "PhysicsEngine/AggregateGeom.h"

// Filter

FGSTN_JoltQueryFilter FGSTN_JoltQueryFilter::ByChannel(ECollisionChannel InChannel, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
{
	FGSTN_JoltQueryFilter Filter;
	Filter.bObjectQuery = false;
	Filter.Channel = InChannel;
	Filter.QueryResponses = Response.CollisionResponse;
	for (const uint32 Id : Params.GetIgnoredComponents())
	{
		Filter.IgnoredComponents.Add(Id);
	}
	for (const uint32 Id : Params.GetIgnoredSourceObjects())
	{
		Filter.IgnoredActors.Add(Id);
	}
	Filter.bIgnoreBlocks = Params.bIgnoreBlocks;
	Filter.bIgnoreTouches = Params.bIgnoreTouches;
	return Filter;
}

FGSTN_JoltQueryFilter FGSTN_JoltQueryFilter::ByObjectType(const FCollisionObjectQueryParams& ObjectParams, const FCollisionQueryParams& Params)
{
	FGSTN_JoltQueryFilter Filter = ByChannel(ECC_WorldStatic, Params, FCollisionResponseParams::DefaultResponseParam);
	Filter.bObjectQuery = true;
	Filter.ObjectTypes = ObjectParams.GetQueryBitfield();
	return Filter;
}

bool FGSTN_JoltQueryFilter::CanHitObjectType(ECollisionChannel ObjectType) const
{
	if (bObjectQuery)
	{
		return (ObjectTypes & (1 << int32(ObjectType))) != 0;
	}
	return QueryResponses.GetResponse(ObjectType) != ECR_Ignore;
}

ECollisionResponse FGSTN_JoltQueryFilter::GetResponse(const FGSTN_JoltBodyFilter& Body) const
{
	if (IgnoredComponents.Contains(Body.ComponentId) || (Body.ActorId != 0 && IgnoredActors.Contains(Body.ActorId)))
	{
		return ECR_Ignore;
	}
	ECollisionResponse Response = ECR_Ignore;
	if (bObjectQuery)
	{
		Response = CanHitObjectType(Body.ObjectType) ? ECR_Block : ECR_Ignore;
	}
	else
	{
		// Both sides must agree, and the weaker answer wins: a wall that blocks Pawn is only a touch for a query that overlaps WorldStatic
		const ECollisionResponse BodyToQuery = Body.Responses.GetResponse(Channel);
		const ECollisionResponse QueryToBody = QueryResponses.GetResponse(Body.ObjectType);
		Response = ECollisionResponse(FMath::Min(int32(BodyToQuery), int32(QueryToBody)));
	}
	if ((Response == ECR_Block && bIgnoreBlocks) || (Response == ECR_Overlap && bIgnoreTouches))
	{
		return ECR_Ignore;
	}
	return Response;
}

// Body setup shapes

namespace GSTNJoltSceneShapes
{
	bool HasQuery(const FKShapeElem& Elem)
	{
		return CollisionEnabledHasQuery(Elem.GetCollisionEnabled());
	}
}

void FGSTN_JoltScene::AppendShapesFromAggGeom(const FKAggregateGeom& Geom, const FTransform& ComponentToWorld, TArray<FGSTN_JoltShapeDesc>& OutShapes,
	int32& OutUnsupported)
{
	using namespace GSTNJoltSceneShapes;

	const FVector Scale = ComponentToWorld.GetScale3D();
	const FVector AbsScale = Scale.GetAbs();
	const FQuat ComponentRotation = ComponentToWorld.GetRotation();

	// Element centres: TransformPosition scales in component space, then rotates and translates, which is where Chaos puts them too
	for (const FKSphereElem& Elem : Geom.SphereElems)
	{
		const double Radius = double(Elem.Radius) * AbsScale.GetMin();
		if (!HasQuery(Elem) || Radius <= 0.0)
		{
			continue;
		}
		FGSTN_JoltShapeDesc& Shape = OutShapes.AddDefaulted_GetRef();
		Shape.Type = EGSTN_JoltShapeType::Sphere;
		Shape.Location = ComponentToWorld.TransformPosition(Elem.Center);
		Shape.Rotation = ComponentRotation;
		Shape.Radius = float(Radius);
	}
	for (const FKBoxElem& Elem : Geom.BoxElems)
	{
		const FVector Half = FVector(double(Elem.X), double(Elem.Y), double(Elem.Z)) * 0.5 * AbsScale;
		if (!HasQuery(Elem) || Half.GetMin() <= 0.0)
		{
			continue;
		}
		FGSTN_JoltShapeDesc& Shape = OutShapes.AddDefaulted_GetRef();
		Shape.Type = EGSTN_JoltShapeType::Box;
		Shape.Location = ComponentToWorld.TransformPosition(Elem.Center);
		Shape.Rotation = ComponentRotation * Elem.Rotation.Quaternion();
		Shape.HalfExtent = Half;
	}
	for (const FKSphylElem& Elem : Geom.SphylElems)
	{
		// Length is the segment between the hemisphere centres; the whole capsule scales along Z and the radius takes the larger of X and Y
		const double Radius = double(Elem.Radius) * FMath::Max(AbsScale.X, AbsScale.Y);
		const double TotalHalf = (double(Elem.Length) * 0.5 + double(Elem.Radius)) * AbsScale.Z;
		if (!HasQuery(Elem) || Radius <= 0.0)
		{
			continue;
		}
		FGSTN_JoltShapeDesc& Shape = OutShapes.AddDefaulted_GetRef();
		Shape.Type = EGSTN_JoltShapeType::Capsule;
		Shape.Location = ComponentToWorld.TransformPosition(Elem.Center);
		Shape.Rotation = ComponentRotation * Elem.Rotation.Quaternion();
		Shape.Radius = float(Radius);
		Shape.HalfLength = float(FMath::Max(TotalHalf - Radius, 0.0));
	}
	for (const FKConvexElem& Elem : Geom.ConvexElems)
	{
		if (!HasQuery(Elem) || Elem.VertexData.Num() < 4)
		{
			continue;
		}
		// The element's own transform, then the component's scale, both baked into the points; the body sits at the component's origin
		FGSTN_JoltShapeDesc& Shape = OutShapes.AddDefaulted_GetRef();
		Shape.Type = EGSTN_JoltShapeType::Convex;
		Shape.Location = ComponentToWorld.GetLocation();
		Shape.Rotation = ComponentRotation;
		const FTransform ElemTransform = Elem.GetTransform();
		Shape.Points.Reserve(Elem.VertexData.Num());
		for (const FVector& Vertex : Elem.VertexData)
		{
			Shape.Points.Add(ElemTransform.TransformPosition(Vertex) * Scale);
		}
	}
	OutUnsupported += Geom.TaperedCapsuleElems.Num() + Geom.LevelSetElems.Num();
}

// MoveComponent

float FGSTN_JoltScene::PullBackTime(float Time, float MoveDistance)
{
	if (MoveDistance <= 0.f)
	{
		return Time;
	}
	const float DesiredTimeBack = FMath::Clamp(0.1f, 0.1f / MoveDistance, 1.f / MoveDistance) + 0.001f;
	return FMath::Clamp(Time - DesiredTimeBack, 0.f, 1.f);
}

int32 FGSTN_JoltScene::FindMoveBlockingHit(const TArray<FHitResult>& Hits, const FVector& Delta, EMoveComponentFlags MoveFlags,
	TFunctionRef<bool(const FHitResult&)> ExtraIgnore)
{
	// The engine's tolerances (p.HitDistanceTolerance, p.InitialOverlapTolerance) are 0 by default; the project does not change them
	const FVector MoveDirection = Delta.GetSafeNormal();
	int32 BlockingIndex = INDEX_NONE;
	double BlockingNormalDotDelta = UE_BIG_NUMBER;
	for (int32 Index = 0; Index < Hits.Num(); ++Index)
	{
		const FHitResult& Hit = Hits[Index];
		if (!Hit.bBlockingHit)
		{
			continue;
		}
		// Moving out of something it starts inside of: ignore, or the component sticks in walls
		if ((Hit.Distance < 0.f || Hit.bStartPenetrating) && !(MoveFlags & MOVECOMP_NeverIgnoreBlockingOverlaps)
			&& (Hit.ImpactNormal | MoveDirection) > 0.0)
		{
			continue;
		}
		if (ExtraIgnore(Hit))
		{
			continue;
		}
		if (Hit.bStartPenetrating)
		{
			const double NormalDotDelta = Hit.ImpactNormal | Delta;
			if (NormalDotDelta < BlockingNormalDotDelta)
			{
				BlockingNormalDotDelta = NormalDotDelta;
				BlockingIndex = Index;
			}
		}
		else if (BlockingIndex == INDEX_NONE)
		{
			BlockingIndex = Index;
			break;
		}
	}
	return BlockingIndex;
}
