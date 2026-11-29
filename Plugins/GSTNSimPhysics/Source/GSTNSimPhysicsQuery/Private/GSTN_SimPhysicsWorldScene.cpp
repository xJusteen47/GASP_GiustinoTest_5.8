// A game world's static collision in Jolt, answering the simulation's queries in UWorld's terms (Jolt plan J1/J2).

#include "GSTN_SimPhysicsWorldScene.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GSTN_SimPhysicsLog.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/UnrealType.h"

namespace GSTNSimPhysicsWorldScene
{
	static TAutoConsoleVariable<int32> CVarLandscapeMesh(TEXT("gstn.SimPhysics.LandscapeMesh"), 0,
		TEXT("How worlds that begin play after the change copy landscapes into Jolt: 0 a Jolt height field (default; heights compressed to ")
		TEXT("8 bits per 2x2 block, error up to about 0.4 cm times the slope at 1 m spacing), 1 a triangle mesh of the same triangles (about ")
		TEXT("0.03 mm, more memory). Must be the same on every machine: the scene hash differs between the two."));

	/** Landscape heights are uint16 steps of 1/128 local unit (LANDSCAPE_ZSCALE, Landscape module): samples are rounded to that step */
	static constexpr double LandscapeStepsPerUnit = 128.0;
	/** Local heights of a landscape span [-256, 256): the sampling rays run from +300 to -300 local units */
	static constexpr double LandscapeTraceHalfRange = 300.0;
	/** Border vertices are sampled this fraction of a cell inside the component, so a ray never runs along the height field's edge */
	static constexpr double LandscapeBorderInset = 1.0e-3;
	/** Room for kinematic bodies on top of the level's static ones (live at once; removed ones free their Jolt slot) */
	static constexpr int32 KinematicBodyCapacity = 8192;

	/** Which components are in the J1 copy: static level collision that queries can see */
	bool IsCopied(const UPrimitiveComponent& Component)
	{
		return Component.IsRegistered() && Component.IsQueryCollisionEnabled() && Component.Mobility != EComponentMobility::Movable
			&& !Component.IsSimulatingPhysics();
	}

	struct FCandidate
	{
		FString ActorKey;
		FString ComponentKey;
		UPrimitiveComponent* Component = nullptr;
	};

	struct FPendingBody
	{
		FGSTN_JoltShapeDesc Shape;
		FGSTN_JoltBodyFilter Filter;
		int32 Candidate = INDEX_NONE;
		int32 Item = INDEX_NONE;
	};

	/** Stable order of components: actor path without the PIE prefix (a PIE client and a cooked server agree), then component name */
	void SortCandidates(TArray<FCandidate>& Candidates)
	{
		Candidates.Sort([](const FCandidate& A, const FCandidate& B)
		{
			const int32 ByActor = A.ActorKey.Compare(B.ActorKey, ESearchCase::CaseSensitive);
			return ByActor != 0 ? ByActor < 0 : A.ComponentKey.Compare(B.ComponentKey, ESearchCase::CaseSensitive) < 0;
		});
	}

	FCandidate MakeCandidate(AActor& Actor, UPrimitiveComponent& Component)
	{
		FCandidate Candidate;
		Candidate.ActorKey = UWorld::RemovePIEPrefix(Actor.GetPathName());
		Candidate.ComponentKey = Component.GetName();
		Candidate.Component = &Component;
		return Candidate;
	}

	FGSTN_JoltBodyFilter MakeFilter(const UPrimitiveComponent& Component)
	{
		FGSTN_JoltBodyFilter Filter;
		Filter.ObjectType = Component.GetCollisionObjectType();
		Filter.Responses = Component.GetCollisionResponseToChannels();
		Filter.ComponentId = Component.GetUniqueID();
		Filter.ActorId = Component.GetOwner() ? Component.GetOwner()->GetUniqueID() : 0;
		return Filter;
	}

	bool SameFilter(const FGSTN_JoltBodyFilter& A, const FGSTN_JoltBodyFilter& B)
	{
		if (A.ObjectType != B.ObjectType || A.ComponentId != B.ComponentId || A.ActorId != B.ActorId)
		{
			return false;
		}
		for (int32 Channel = 0; Channel < 32; ++Channel)
		{
			if (A.Responses.GetResponse(ECollisionChannel(Channel)) != B.Responses.GetResponse(ECollisionChannel(Channel)))
			{
				return false;
			}
		}
		return true;
	}

	/** The simple collision shapes of a component in world space (each instance of an instanced mesh), with the item of each */
	void CollectShapes(UPrimitiveComponent& Primitive, const UBodySetup& BodySetup, TArray<FGSTN_JoltShapeDesc>& OutShapes, TArray<int32>& OutItems,
		int32& OutUnsupported)
	{
		auto AddShapes = [&](const FTransform& Transform, int32 Item)
		{
			const int32 First = OutShapes.Num();
			FGSTN_JoltScene::AppendShapesFromAggGeom(BodySetup.AggGeom, Transform, OutShapes, OutUnsupported);
			for (int32 Index = First; Index < OutShapes.Num(); ++Index)
			{
				OutItems.Add(Item);
			}
		};
		if (const UInstancedStaticMeshComponent* Instances = Cast<UInstancedStaticMeshComponent>(&Primitive))
		{
			for (int32 Instance = 0; Instance < Instances->GetInstanceCount(); ++Instance)
			{
				FTransform Transform;
				if (Instances->GetInstanceTransform(Instance, Transform, /*bWorldSpace*/ true))
				{
					AddShapes(Transform, Instance);
				}
			}
		}
		else
		{
			AddShapes(Primitive.GetComponentTransform(), INDEX_NONE);
		}
	}

	/** What a kinematic component's shapes were built from, apart from its body setup: scale and, for a shape component, its size */
	FVector ShapeExtentOf(const UPrimitiveComponent& Component)
	{
		const UShapeComponent* Shape = Cast<UShapeComponent>(&Component);
		return Shape ? Shape->GetCollisionShape().GetExtent() : FVector::ZeroVector;
	}
}

FGSTN_SimPhysicsWorldScene::~FGSTN_SimPhysicsWorldScene()
{
	if (UWorld* World = SceneWorld.Get())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}
}

TUniquePtr<FGSTN_SimPhysicsWorldScene> FGSTN_SimPhysicsWorldScene::Build(const UWorld& World)
{
	using namespace GSTNSimPhysicsWorldScene;
	const double StartSeconds = FPlatformTime::Seconds();

	// 1. Candidates in a stable order: static ones for the level copy, Movable ones for the kinematic bodies
	TArray<FCandidate> Candidates;
	TArray<FCandidate> KinematicCandidates;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor))
		{
			continue;
		}
		TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			if (!IsValid(Primitive))
			{
				continue;
			}
			if (IsCopied(*Primitive))
			{
				Candidates.Add(MakeCandidate(*Actor, *Primitive));
			}
			else if (IsKinematicCandidate(*Primitive))
			{
				KinematicCandidates.Add(MakeCandidate(*Actor, *Primitive));
			}
		}
	}
	SortCandidates(Candidates);
	SortCandidates(KinematicCandidates);

	// 2. Shapes of each candidate, in candidate order, instance order, element order
	TUniquePtr<FGSTN_SimPhysicsWorldScene> Scene = MakeUnique<FGSTN_SimPhysicsWorldScene>();
	const bool bLandscapeAsMesh = CVarLandscapeMesh.GetValueOnGameThread() != 0;
	TArray<FPendingBody> Pending;
	TSet<int32> SkippedCandidates;
	int32 Landscapes = 0;
	for (int32 CandidateIndex = 0; CandidateIndex < Candidates.Num(); ++CandidateIndex)
	{
		UPrimitiveComponent& Primitive = *Candidates[CandidateIndex].Component;
		if (IsLandscapeCollision(Primitive))
		{
			FPendingBody Body;
			if (BuildLandscapeShape(Primitive, Body.Shape))
			{
				Body.Shape.bHeightFieldAsMesh = bLandscapeAsMesh;
				Body.Filter = MakeFilter(Primitive);
				Body.Candidate = CandidateIndex;
				Pending.Add(MoveTemp(Body));
				++Landscapes;
			}
			else
			{
				SkippedCandidates.Add(CandidateIndex);
			}
			continue;
		}
		const UBodySetup* BodySetup = Primitive.GetBodySetup();
		if (!BodySetup)
		{
			continue;
		}
		if (BodySetup->GetCollisionTraceFlag() == CTF_UseComplexAsSimple)
		{
			SkippedCandidates.Add(CandidateIndex);
			continue;
		}

		const FGSTN_JoltBodyFilter Filter = MakeFilter(Primitive);
		TArray<FGSTN_JoltShapeDesc> Shapes;
		TArray<int32> Items;
		int32 Unsupported = 0;
		CollectShapes(Primitive, *BodySetup, Shapes, Items, Unsupported);
		if (Unsupported > 0)
		{
			SkippedCandidates.Add(CandidateIndex);
		}
		for (int32 Index = 0; Index < Shapes.Num(); ++Index)
		{
			FPendingBody& Body = Pending.AddDefaulted_GetRef();
			Body.Shape = MoveTemp(Shapes[Index]);
			Body.Filter = Filter;
			Body.Candidate = CandidateIndex;
			Body.Item = Items[Index];
		}
	}

	// 3. Static Jolt bodies; the body index is the index into BodyRefs
	Scene->Jolt = MakeUnique<FGSTN_JoltScene>(Pending.Num() + KinematicBodyCapacity);
	for (const FPendingBody& Body : Pending)
	{
		const int32 Index = Scene->Jolt->AddStaticBody(Body.Shape, Body.Filter);
		if (Index == INDEX_NONE)
		{
			SkippedCandidates.Add(Body.Candidate);
			continue;
		}
		check(Index == Scene->BodyRefs.Num());
		UPrimitiveComponent* Component = Candidates[Body.Candidate].Component;
		FBodyRef& Ref = Scene->BodyRefs.AddDefaulted_GetRef();
		Ref.Component = Component;
		Ref.Actor = Component->GetOwner();
		Ref.Item = Body.Item;
	}
	Scene->NumStaticBodies = Scene->BodyRefs.Num();

	// 4. Kinematic bodies of the Movable components there already are (J3), after every static body, in the same stable order
	Scene->SceneWorld = const_cast<UWorld*>(&World);
	for (const FCandidate& Candidate : KinematicCandidates)
	{
		Scene->AddKinematic(*Candidate.Component);
	}
	Scene->Jolt->Finish();
	Scene->Hash = Scene->Jolt->GetSceneHash();

	// Spawned actors are looked at on the next refresh, when their components exist (deferred spawns included)
	Scene->ActorSpawnedHandle = Scene->SceneWorld->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda(
		[Spawned = Scene->SpawnedActors](AActor* Actor)
		{
			Spawned->Add(Actor);
		}));

	TArray<int32> SkippedSorted = SkippedCandidates.Array();
	SkippedSorted.Sort();
	for (const int32 CandidateIndex : SkippedSorted)
	{
		Scene->Skipped.Add(Candidates[CandidateIndex].ActorKey + TEXT(".") + Candidates[CandidateIndex].ComponentKey);
	}

	const FString MapName = UWorld::RemovePIEPrefix(World.GetMapName());
	UE_LOG(LogGSTNSimPhysics, Display, TEXT("GSTNSimPhysics: scene %s hash %08x bodies %d skipped %d kinematic %d (landscapes %d as %s, built in %.0f ms)"),
		*MapName, Scene->Hash, Scene->NumStaticBodies, Scene->Skipped.Num(), Scene->GetNumKinematicComponents(), Landscapes,
		bLandscapeAsMesh ? TEXT("meshes") : TEXT("height fields"), (FPlatformTime::Seconds() - StartSeconds) * 1000.0);
	if (Scene->Skipped.Num() > 0)
	{
		// Once per scene: these colliders are invisible to Jolt queries (complex as simple, tapered capsules, rejected shapes)
		constexpr int32 MaxListed = 30;
		FString List;
		for (int32 Index = 0; Index < FMath::Min(Scene->Skipped.Num(), MaxListed); ++Index)
		{
			List += TEXT("\n  ") + Scene->Skipped[Index];
		}
		UE_LOG(LogGSTNSimPhysics, Warning, TEXT("GSTNSimPhysics: %d components of %s are not (or not fully) in the Jolt scene%s%s"),
			Scene->Skipped.Num(), *MapName, *List, Scene->Skipped.Num() > MaxListed ? TEXT("\n  ...") : TEXT(""));
	}
	return Scene;
}

// Landscapes

bool FGSTN_SimPhysicsWorldScene::IsLandscapeCollision(const UPrimitiveComponent& Component)
{
	// Known by class name so this module does not depend on Landscape (ULandscapeMeshCollisionComponent derives from it)
	static const FName LandscapeCollisionName(TEXT("LandscapeHeightfieldCollisionComponent"));
	for (const UClass* Class = Component.GetClass(); Class; Class = Class->GetSuperClass())
	{
		if (Class->GetFName() == LandscapeCollisionName)
		{
			return true;
		}
	}
	return false;
}

bool FGSTN_SimPhysicsWorldScene::BuildLandscapeShape(UPrimitiveComponent& Component, FGSTN_JoltShapeDesc& OutShape)
{
	using namespace GSTNSimPhysicsWorldScene;
	if (!IsLandscapeCollision(Component))
	{
		return false;
	}

	// The collision grid: CollisionSizeQuads cells per side, CollisionScale local units per cell (both UPROPERTYs, kept in cooked builds)
	int32 Quads = 0;
	double Step = 1.0;
	const UClass* Class = Component.GetClass();
	const FNumericProperty* QuadsProperty = CastField<FNumericProperty>(Class->FindPropertyByName(TEXT("CollisionSizeQuads")));
	const FNumericProperty* ScaleProperty = CastField<FNumericProperty>(Class->FindPropertyByName(TEXT("CollisionScale")));
	if (QuadsProperty && QuadsProperty->IsInteger() && ScaleProperty && ScaleProperty->IsFloatingPoint())
	{
		Quads = int32(QuadsProperty->GetSignedIntPropertyValue(QuadsProperty->ContainerPtrToValuePtr<void>(&Component)));
		Step = ScaleProperty->GetFloatingPointPropertyValue(ScaleProperty->ContainerPtrToValuePtr<void>(&Component));
	}
	else
	{
		// The local bounds span the render grid; one sample per local unit is exact for any collision mip (its cells nest in these)
		const FBox LocalBox = Component.CalcBounds(FTransform::Identity).GetBox();
		Quads = FMath::RoundToInt(LocalBox.Max.X - LocalBox.Min.X);
		Step = 1.0;
		UE_LOG(LogGSTNSimPhysics, Warning, TEXT("GSTNSimPhysics: %s has no CollisionSizeQuads/CollisionScale property, sampled from its bounds"),
			*Component.GetPathName());
	}
	if (Quads < 3 || !(Step > 0.0))
	{
		return false;
	}

	const int32 Count = Quads + 1;
	const FTransform& ToWorld = Component.GetComponentTransform();
	const FVector Scale = ToWorld.GetScale3D();
	const double Extent = double(Quads) * Step;
	const double Inset = Step * LandscapeBorderInset;
	const FCollisionQueryParams Params(NAME_None, /*bTraceComplex*/ false);

	OutShape = FGSTN_JoltShapeDesc();
	OutShape.Type = EGSTN_JoltShapeType::HeightField;
	OutShape.Location = ToWorld.GetLocation();
	OutShape.Rotation = ToWorld.GetRotation();
	OutShape.SampleCount = Count;
	OutShape.HeightScale = FVector(Step * FMath::Abs(Scale.X), Step * FMath::Abs(Scale.Y), FMath::Abs(Scale.Z));
	OutShape.Heights.SetNumUninitialized(Count * Count);
	int32 Holes = 0;
	for (int32 Y = 0; Y < Count; ++Y)
	{
		const double LocalY = FMath::Clamp(double(Y) * Step, Inset, Extent - Inset);
		for (int32 X = 0; X < Count; ++X)
		{
			const double LocalX = FMath::Clamp(double(X) * Step, Inset, Extent - Inset);
			const FVector Top = ToWorld.TransformPosition(FVector(LocalX, LocalY, LandscapeTraceHalfRange));
			const FVector Bottom = ToWorld.TransformPosition(FVector(LocalX, LocalY, -LandscapeTraceHalfRange));
			FHitResult Hit;
			float Height = FGSTN_JoltShapeDesc::NoHeight;
			if (Component.LineTraceComponent(Hit, Top, Bottom, Params))
			{
				const double LocalZ = ToWorld.InverseTransformPosition(FVector(Hit.ImpactPoint)).Z;
				Height = float(FMath::RoundToDouble(LocalZ * LandscapeStepsPerUnit) / LandscapeStepsPerUnit);
			}
			else
			{
				++Holes;
			}
			OutShape.Heights[Y * Count + X] = Height;
		}
	}
	if (Holes == Count * Count)
	{
		UE_LOG(LogGSTNSimPhysics, Warning, TEXT("GSTNSimPhysics: no sample of %s hit its own collision (no physics state?)"), *Component.GetPathName());
		return false;
	}
	return true;
}

int32 FGSTN_SimPhysicsWorldScene::GetNumBodies() const
{
	return Jolt ? Jolt->GetNumBodies() : 0;
}

UPrimitiveComponent* FGSTN_SimPhysicsWorldScene::GetBodyComponent(int32 Body) const
{
	return BodyRefs.IsValidIndex(Body) ? BodyRefs[Body].Component.Get() : nullptr;
}

void FGSTN_SimPhysicsWorldScene::FillHit(FHitResult& Hit, int32 Body, const FCollisionQueryParams& Params) const
{
	if (!BodyRefs.IsValidIndex(Body))
	{
		return;
	}
	const FBodyRef& Ref = BodyRefs[Body];
	Hit.Component = Ref.Component;
	Hit.HitObjectHandle = FActorInstanceHandle(Ref.Actor.Get());
	Hit.Item = Ref.Item;
	if (Params.bReturnPhysicalMaterial)
	{
		if (const UPrimitiveComponent* Component = Ref.Component.Get())
		{
			if (const FBodyInstance* BodyInstance = Component->GetBodyInstance())
			{
				Hit.PhysMaterial = BodyInstance->GetSimplePhysicalMaterial();
			}
		}
	}
}

bool FGSTN_SimPhysicsWorldScene::Trace(const FVector& Start, const FVector& End, const FQuat& Rot, const FCollisionShape& Shape,
	const FGSTN_JoltQueryFilter& Filter, const FCollisionQueryParams& Params, EGSTN_JoltQueryMode Mode, TArray<FHitResult>& OutHits) const
{
	RefreshKinematic();
	TArray<FGSTN_JoltSceneHit> Hits;
	const bool bBlocking = Jolt->Trace(Start, End, Rot, Shape, Filter, Mode, Hits);
	OutHits.Reset(Hits.Num());
	for (FGSTN_JoltSceneHit& Hit : Hits)
	{
		FillHit(Hit.Hit, Hit.Body, Params);
		OutHits.Add(MoveTemp(Hit.Hit));
	}
	return bBlocking;
}

bool FGSTN_SimPhysicsWorldScene::Overlap(const FVector& Pos, const FQuat& Rot, const FCollisionShape& Shape, const FGSTN_JoltQueryFilter& Filter,
	EGSTN_JoltQueryMode Mode, TArray<FOverlapResult>& OutOverlaps) const
{
	RefreshKinematic();
	TArray<FGSTN_JoltSceneOverlap> Found;
	const bool bBlocking = Jolt->Overlap(Pos, Rot, Shape, Filter, Mode, Found);
	OutOverlaps.Reset();
	// UE reports a component (and instance) once, however many of its shapes overlap; bodies come in index order, so the first one wins
	for (const FGSTN_JoltSceneOverlap& Overlap : Found)
	{
		if (!BodyRefs.IsValidIndex(Overlap.Body))
		{
			continue;
		}
		const FBodyRef& Ref = BodyRefs[Overlap.Body];
		FOverlapResult* Existing = OutOverlaps.FindByPredicate([&Ref](const FOverlapResult& Result)
		{
			return Result.Component == Ref.Component && Result.ItemIndex == Ref.Item;
		});
		if (Existing)
		{
			if (Overlap.bBlocking)
			{
				Existing->bBlockingHit = true;
			}
			continue;
		}
		FOverlapResult& Result = OutOverlaps.AddDefaulted_GetRef();
		Result.Component = Ref.Component;
		Result.OverlapObjectHandle = FActorInstanceHandle(Ref.Actor.Get());
		Result.ItemIndex = Ref.Item;
		Result.bBlockingHit = Overlap.bBlocking;
	}
	return bBlocking;
}

// Line traces

bool FGSTN_SimPhysicsWorldScene::LineTraceTestByChannel(const FVector& Start, const FVector& End, ECollisionChannel Channel,
	const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const
{
	TArray<FHitResult> Hits;
	return Trace(Start, End, FQuat::Identity, FCollisionShape(), FGSTN_JoltQueryFilter::ByChannel(Channel, Params, Response), Params,
		EGSTN_JoltQueryMode::Test, Hits);
}

bool FGSTN_SimPhysicsWorldScene::LineTraceSingleByChannel(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel,
	const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const
{
	TArray<FHitResult> Hits;
	const bool bHit = Trace(Start, End, FQuat::Identity, FCollisionShape(), FGSTN_JoltQueryFilter::ByChannel(Channel, Params, Response), Params,
		EGSTN_JoltQueryMode::Single, Hits);
	OutHit = Hits.Num() > 0 ? Hits[0] : FHitResult(Start, End);
	return bHit;
}

bool FGSTN_SimPhysicsWorldScene::LineTraceMultiByChannel(TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, ECollisionChannel Channel,
	const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const
{
	return Trace(Start, End, FQuat::Identity, FCollisionShape(), FGSTN_JoltQueryFilter::ByChannel(Channel, Params, Response), Params,
		EGSTN_JoltQueryMode::Multi, OutHits);
}

bool FGSTN_SimPhysicsWorldScene::LineTraceSingleByObjectType(FHitResult& OutHit, const FVector& Start, const FVector& End,
	const FCollisionObjectQueryParams& ObjectParams, const FCollisionQueryParams& Params) const
{
	TArray<FHitResult> Hits;
	const bool bHit = Trace(Start, End, FQuat::Identity, FCollisionShape(), FGSTN_JoltQueryFilter::ByObjectType(ObjectParams, Params), Params,
		EGSTN_JoltQueryMode::Single, Hits);
	OutHit = Hits.Num() > 0 ? Hits[0] : FHitResult(Start, End);
	return bHit;
}

// Sweeps

bool FGSTN_SimPhysicsWorldScene::SweepTestByChannel(const FVector& Start, const FVector& End, const FQuat& Rot, ECollisionChannel Channel,
	const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const
{
	TArray<FHitResult> Hits;
	return Trace(Start, End, Rot, Shape, FGSTN_JoltQueryFilter::ByChannel(Channel, Params, Response), Params, EGSTN_JoltQueryMode::Test, Hits);
}

bool FGSTN_SimPhysicsWorldScene::SweepTestByObjectType(const FVector& Start, const FVector& End, const FQuat& Rot,
	const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) const
{
	TArray<FHitResult> Hits;
	return Trace(Start, End, Rot, Shape, FGSTN_JoltQueryFilter::ByObjectType(ObjectParams, Params), Params, EGSTN_JoltQueryMode::Test, Hits);
}

bool FGSTN_SimPhysicsWorldScene::SweepSingleByChannel(FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
	ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const
{
	TArray<FHitResult> Hits;
	const bool bHit = Trace(Start, End, Rot, Shape, FGSTN_JoltQueryFilter::ByChannel(Channel, Params, Response), Params,
		EGSTN_JoltQueryMode::Single, Hits);
	OutHit = Hits.Num() > 0 ? Hits[0] : FHitResult(Start, End);
	return bHit;
}

bool FGSTN_SimPhysicsWorldScene::SweepMultiByChannel(TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot,
	ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const
{
	return Trace(Start, End, Rot, Shape, FGSTN_JoltQueryFilter::ByChannel(Channel, Params, Response), Params, EGSTN_JoltQueryMode::Multi, OutHits);
}

bool FGSTN_SimPhysicsWorldScene::SweepSingleByObjectType(FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
	const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) const
{
	TArray<FHitResult> Hits;
	const bool bHit = Trace(Start, End, Rot, Shape, FGSTN_JoltQueryFilter::ByObjectType(ObjectParams, Params), Params,
		EGSTN_JoltQueryMode::Single, Hits);
	OutHit = Hits.Num() > 0 ? Hits[0] : FHitResult(Start, End);
	return bHit;
}

// Overlaps

bool FGSTN_SimPhysicsWorldScene::OverlapBlockingTestByChannel(const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
	const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const
{
	TArray<FOverlapResult> Overlaps;
	return Overlap(Pos, Rot, Shape, FGSTN_JoltQueryFilter::ByChannel(Channel, Params, Response), EGSTN_JoltQueryMode::Test, Overlaps);
}

bool FGSTN_SimPhysicsWorldScene::OverlapMultiByChannel(TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
	ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const
{
	return Overlap(Pos, Rot, Shape, FGSTN_JoltQueryFilter::ByChannel(Channel, Params, Response), EGSTN_JoltQueryMode::Multi, OutOverlaps);
}

bool FGSTN_SimPhysicsWorldScene::OverlapMultiByObjectType(TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
	const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) const
{
	Overlap(Pos, Rot, Shape, FGSTN_JoltQueryFilter::ByObjectType(ObjectParams, Params), EGSTN_JoltQueryMode::Multi, OutOverlaps);
	for (FOverlapResult& Result : OutOverlaps)
	{
		Result.bBlockingHit = false;
	}
	return OutOverlaps.Num() > 0;
}

bool FGSTN_SimPhysicsWorldScene::ComponentOverlapMultiByChannel(TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component,
	const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params) const
{
	OutOverlaps.Reset();
	if (!Component)
	{
		return false;
	}
	FComponentQueryParams ParamsWithSelf(Params);
	ParamsWithSelf.AddIgnoredComponent(Component);
	const FCollisionResponseParams Response(Component->GetCollisionResponseToChannels());
	return Overlap(Pos, Rot, Component->GetCollisionShape(), FGSTN_JoltQueryFilter::ByChannel(Channel, ParamsWithSelf, Response),
		EGSTN_JoltQueryMode::Multi, OutOverlaps);
}

// Moves

bool FGSTN_SimPhysicsWorldScene::ComputeMove(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep,
	EMoveComponentFlags MoveFlags, FHitResult& OutHit, FVector& OutLocation) const
{
	const FVector TraceStart = Component.GetComponentLocation();
	const FVector TraceEnd = TraceStart + Delta;
	OutHit.Init(TraceStart, TraceEnd);
	OutLocation = TraceEnd;

	// The engine skips sweeps shorter than this (ComponentSweepMulti does nothing below UE_KINDA_SMALL_NUMBER) and keeps the component put
	const double MinMovementDistSq = bSweep ? FMath::Square(4.0 * UE_KINDA_SMALL_NUMBER) : 0.0;
	const double DeltaSizeSq = (TraceEnd - TraceStart).SizeSquared();
	if (DeltaSizeSq <= MinMovementDistSq)
	{
		OutLocation = TraceStart;
		return !NewRotation.Equals(Component.GetComponentQuat(), SCENECOMPONENT_QUAT_TOLERANCE);
	}

	UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(&Component);
	if (!bSweep || !Primitive || !Primitive->IsQueryCollisionEnabled())
	{
		return true;
	}

	// The parameters MoveComponentImpl builds: ignore the owner, itself and the MoveIgnore lists. Touches are ignored because overlap
	// events are not updated here, and a touch never changes where the component stops
	AActor* Owner = Primitive->GetOwner();
	FCollisionQueryParams Params(NAME_None, false, Owner);
	for (AActor* IgnoredActor : Primitive->GetMoveIgnoreActors())
	{
		Params.AddIgnoredActor(IgnoredActor);
	}
	for (UPrimitiveComponent* IgnoredComponent : Primitive->GetMoveIgnoreComponents())
	{
		Params.AddIgnoredComponent(IgnoredComponent);
	}
	Params.AddIgnoredComponent(Primitive);
	Params.bIgnoreTouches = true;
	const FCollisionResponseParams Response(Primitive->GetCollisionResponseToChannels());

	TArray<FHitResult> Hits;
	Trace(TraceStart, TraceEnd, Primitive->GetComponentQuat(), Primitive->GetCollisionShape(),
		FGSTN_JoltQueryFilter::ByChannel(Primitive->GetCollisionObjectType(), Params, Response), Params, EGSTN_JoltQueryMode::Multi, Hits);

	const float DeltaSize = float(FMath::Sqrt(DeltaSizeSq));
	for (FHitResult& Hit : Hits)
	{
		Hit.Time = FGSTN_JoltScene::PullBackTime(Hit.Time, DeltaSize);
	}

	const int32 BlockingIndex = FGSTN_JoltScene::FindMoveBlockingHit(Hits, Delta, MoveFlags, [Owner, Primitive, MoveFlags](const FHitResult& Hit)
	{
		if ((MoveFlags & MOVECOMP_IgnoreBases) && Owner)
		{
			const AActor* HitActor = Hit.HitObjectHandle.FetchActor();
			if (HitActor && (Owner->IsBasedOnActor(HitActor) || HitActor->IsBasedOnActor(Owner)))
			{
				return true;
			}
		}
		return Primitive->ShouldComponentIgnoreHitResult(Hit, MoveFlags);
	});
	if (BlockingIndex != INDEX_NONE)
	{
		OutHit = Hits[BlockingIndex];
		OutLocation = TraceStart + (TraceEnd - TraceStart) * double(OutHit.Time);
		// No tiny moves that would put the component on or inside a surface
		if ((OutLocation - TraceStart).SizeSquared() <= MinMovementDistSq)
		{
			OutLocation = TraceStart;
			OutHit.Time = 0.f;
		}
	}
	return true;
}

bool FGSTN_SimPhysicsWorldScene::MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep,
	FHitResult* OutHit, EMoveComponentFlags MoveFlags, ETeleportType Teleport) const
{
	FHitResult Hit;
	FVector NewLocation;
	if (!ComputeMove(Component, Delta, NewRotation, bSweep, MoveFlags, Hit, NewLocation))
	{
		// Nothing to do: the engine returns true without touching the component
		if (OutHit)
		{
			*OutHit = Hit;
		}
		return true;
	}
	const FVector OldLocation = Component.GetComponentLocation();
	const FQuat OldRotation = Component.GetComponentQuat();
	Component.SetWorldLocationAndRotation(NewLocation, NewRotation, /*bSweep*/ false, nullptr, Teleport);
	// The moved component's own bodies follow now: the next pawn of the same frame sweeps against where this one ended, as with Chaos
	SyncMovedComponent(Component);
	if (OutHit)
	{
		*OutHit = Hit;
	}
	return !Component.GetComponentLocation().Equals(OldLocation) || !Component.GetComponentQuat().Equals(OldRotation);
}

// Kinematic bodies (J3)

bool FGSTN_SimPhysicsWorldScene::IsKinematicCandidate(UPrimitiveComponent& Component)
{
	if (!Component.IsRegistered() || !Component.IsQueryCollisionEnabled() || Component.Mobility != EComponentMobility::Movable
		|| Component.IsSimulatingPhysics() || Component.IsA<USkinnedMeshComponent>())
	{
		return false;
	}
	// Skinned meshes (physics asset bodies per bone) are left out; complex-as-simple collision has no triangles here (README)
	const UBodySetup* BodySetup = Component.GetBodySetup();
	return BodySetup && BodySetup->GetCollisionTraceFlag() != CTF_UseComplexAsSimple;
}

bool FGSTN_SimPhysicsWorldScene::AddEntryBodies(FKinematicEntry& Entry, UPrimitiveComponent& Component) const
{
	using namespace GSTNSimPhysicsWorldScene;
	const FTransform& Transform = Component.GetComponentTransform();
	const FTransform Unscaled(Transform.GetRotation(), Transform.GetLocation());
	Entry.Filter = MakeFilter(Component);
	Entry.LastLocation = Transform.GetLocation();
	Entry.LastRotation = Transform.GetRotation();
	Entry.LastScale = Transform.GetScale3D();
	Entry.LastShapeExtent = ShapeExtentOf(Component);
	Entry.LastBodySetup = Component.GetBodySetup();
	if (!Entry.LastBodySetup)
	{
		return false;
	}

	TArray<FGSTN_JoltShapeDesc> Shapes;
	TArray<int32> Items;
	int32 Unsupported = 0;
	CollectShapes(Component, *Entry.LastBodySetup, Shapes, Items, Unsupported);
	bool bAdded = false;
	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		const int32 Body = Jolt->AddKinematicBody(Shapes[Index], Entry.Filter);
		if (Body == INDEX_NONE)
		{
			continue;
		}
		check(Body == BodyRefs.Num());
		FBodyRef& Ref = BodyRefs.AddDefaulted_GetRef();
		Ref.Component = &Component;
		Ref.Actor = Component.GetOwner();
		Ref.Item = Items[Index];
		Entry.Bodies.Add(Body);
		Entry.Relative.Add(FTransform(Shapes[Index].Rotation, Shapes[Index].Location).GetRelativeTransform(Unscaled));
		bAdded = true;
	}
	return bAdded;
}

bool FGSTN_SimPhysicsWorldScene::AddKinematic(UPrimitiveComponent& Component) const
{
	const TObjectKey<UPrimitiveComponent> Key(&Component);
	if (KinematicByComponent.Contains(Key))
	{
		return false;
	}
	// Known even without bodies (no simple shape), so it is not looked at again on every move
	FKinematicEntry Entry;
	Entry.Component = &Component;
	Entry.Key = Key;
	const bool bAdded = AddEntryBodies(Entry, Component);
	KinematicByComponent.Add(Key, Kinematic.Add(MoveTemp(Entry)));
	return bAdded;
}

void FGSTN_SimPhysicsWorldScene::RemoveKinematic(FKinematicEntry& Entry) const
{
	for (const int32 Body : Entry.Bodies)
	{
		Jolt->RemoveKinematicBody(Body);
	}
	Entry.Bodies.Reset();
	Entry.Relative.Reset();
}

bool FGSTN_SimPhysicsWorldScene::SyncKinematic(FKinematicEntry& Entry) const
{
	using namespace GSTNSimPhysicsWorldScene;
	if (!Entry.bAlive)
	{
		return false;
	}
	UPrimitiveComponent* Component = Entry.Component.Get();
	if (!Component)
	{
		const bool bHadBodies = Entry.Bodies.Num() > 0;
		RemoveKinematic(Entry);
		Entry.bAlive = false;
		KinematicByComponent.Remove(Entry.Key);
		return bHadBodies;
	}

	// Still a kinematic body? (the body setup's trace flag is not looked at again: it does not change at runtime)
	const bool bQualifies = Component->IsRegistered() && Component->IsQueryCollisionEnabled() && Component->Mobility == EComponentMobility::Movable
		&& !Component->IsSimulatingPhysics();
	if (!bQualifies)
	{
		if (Entry.bDisabled)
		{
			return false;
		}
		const bool bHadBodies = Entry.Bodies.Num() > 0;
		RemoveKinematic(Entry);
		Entry.bDisabled = true;
		return bHadBodies;
	}
	if (Entry.bDisabled)
	{
		// Qualifies again (a respawned pawn's capsule): new bodies, new indices
		Entry.bDisabled = false;
		return AddEntryBodies(Entry, *Component);
	}

	const FTransform& Transform = Component->GetComponentTransform();
	const UShapeComponent* ShapeComponent = Cast<UShapeComponent>(Component);
	const bool bShapeChanged = Transform.GetScale3D() != Entry.LastScale
		|| (ShapeComponent ? ShapeComponent->GetCollisionShape().GetExtent() != Entry.LastShapeExtent : Component->GetBodySetup() != Entry.LastBodySetup);
	if (bShapeChanged)
	{
		// Same number of shapes (a capsule that changed size): the bodies keep their indices; otherwise new bodies
		const UBodySetup* BodySetup = Component->GetBodySetup();
		TArray<FGSTN_JoltShapeDesc> Shapes;
		TArray<int32> Items;
		int32 Unsupported = 0;
		if (BodySetup)
		{
			CollectShapes(*Component, *BodySetup, Shapes, Items, Unsupported);
		}
		if (BodySetup && Shapes.Num() == Entry.Bodies.Num())
		{
			const FTransform Unscaled(Transform.GetRotation(), Transform.GetLocation());
			for (int32 Index = 0; Index < Shapes.Num(); ++Index)
			{
				Jolt->SetKinematicShape(Entry.Bodies[Index], Shapes[Index]);
				Entry.Relative[Index] = FTransform(Shapes[Index].Rotation, Shapes[Index].Location).GetRelativeTransform(Unscaled);
			}
			Entry.LastLocation = Transform.GetLocation();
			Entry.LastRotation = Transform.GetRotation();
			Entry.LastScale = Transform.GetScale3D();
			Entry.LastShapeExtent = ShapeExtentOf(*Component);
			Entry.LastBodySetup = BodySetup;
		}
		else
		{
			RemoveKinematic(Entry);
			AddEntryBodies(Entry, *Component);
			return true;
		}
	}

	const FGSTN_JoltBodyFilter Filter = MakeFilter(*Component);
	if (!SameFilter(Filter, Entry.Filter))
	{
		Entry.Filter = Filter;
		for (const int32 Body : Entry.Bodies)
		{
			Jolt->SetBodyFilter(Body, Filter);
		}
	}

	// Exact compare: any change, however small, moves the bodies, so Jolt never answers for a place the component has left
	const FVector Location = Transform.GetLocation();
	const FQuat Rotation = Transform.GetRotation();
	const bool bMoved = Location.X != Entry.LastLocation.X || Location.Y != Entry.LastLocation.Y || Location.Z != Entry.LastLocation.Z
		|| Rotation.X != Entry.LastRotation.X || Rotation.Y != Entry.LastRotation.Y || Rotation.Z != Entry.LastRotation.Z
		|| Rotation.W != Entry.LastRotation.W;
	if (bMoved)
	{
		const FTransform Unscaled(Rotation, Location);
		for (int32 Index = 0; Index < Entry.Bodies.Num(); ++Index)
		{
			const FTransform BodyTransform = Entry.Relative[Index] * Unscaled;
			Jolt->MoveKinematicBody(Entry.Bodies[Index], BodyTransform.GetLocation(), BodyTransform.GetRotation());
		}
		Entry.LastLocation = Location;
		Entry.LastRotation = Rotation;
	}
	return false;
}

bool FGSTN_SimPhysicsWorldScene::ScanForKinematic(const TArray<AActor*>& Actors) const
{
	using namespace GSTNSimPhysicsWorldScene;
	TArray<FCandidate> Found;
	for (AActor* Actor : Actors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}
		TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			if (IsValid(Primitive) && !KinematicByComponent.Contains(TObjectKey<UPrimitiveComponent>(Primitive)) && IsKinematicCandidate(*Primitive))
			{
				Found.Add(MakeCandidate(*Actor, *Primitive));
			}
		}
	}
	SortCandidates(Found);
	bool bAdded = false;
	for (const FCandidate& Candidate : Found)
	{
		bAdded |= AddKinematic(*Candidate.Component);
	}
	return bAdded;
}

bool FGSTN_SimPhysicsWorldScene::RefreshKinematicImpl() const
{
	bool bChanged = false;
	if (UWorld* World = SceneWorld.Get())
	{
		TArray<AActor*> Actors;
		if (bFullScanPending)
		{
			bFullScanPending = false;
			SpawnedActors->Reset();
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				Actors.Add(*It);
			}
		}
		else if (SpawnedActors->Num() > 0)
		{
			for (const TWeakObjectPtr<AActor>& Actor : *SpawnedActors)
			{
				if (AActor* Spawned = Actor.Get())
				{
					Actors.Add(Spawned);
				}
			}
			SpawnedActors->Reset();
		}
		if (Actors.Num() > 0)
		{
			bChanged |= ScanForKinematic(Actors);
		}
	}
	for (FKinematicEntry& Entry : Kinematic)
	{
		bChanged |= SyncKinematic(Entry);
	}
	return bChanged;
}

void FGSTN_SimPhysicsWorldScene::RefreshKinematic() const
{
	RefreshKinematicImpl();
}

void FGSTN_SimPhysicsWorldScene::OnBeginFrame()
{
	const bool bChanged = RefreshKinematicImpl();

	// Entries of destroyed components go (their body indices stay unused); the order of the others does not change
	if (Kinematic.ContainsByPredicate([](const FKinematicEntry& Entry) { return !Entry.bAlive; }))
	{
		Kinematic.RemoveAll([](const FKinematicEntry& Entry) { return !Entry.bAlive; });
		KinematicByComponent.Reset();
		for (int32 Index = 0; Index < Kinematic.Num(); ++Index)
		{
			KinematicByComponent.Add(Kinematic[Index].Key, Index);
		}
	}
	// Bodies came or went: rebuild the broadphase tree once, here rather than per query
	if (bChanged)
	{
		Jolt->Finish();
	}
}

void FGSTN_SimPhysicsWorldScene::SyncMovedComponent(USceneComponent& Component) const
{
	UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(&Component);
	if (!Primitive)
	{
		return;
	}
	if (const int32* Index = KinematicByComponent.Find(TObjectKey<UPrimitiveComponent>(Primitive)))
	{
		SyncKinematic(Kinematic[*Index]);
	}
	else if (IsKinematicCandidate(*Primitive))
	{
		AddKinematic(*Primitive);
	}
}

uint32 FGSTN_SimPhysicsWorldScene::GetKinematicHash() const
{
	RefreshKinematic();
	return Jolt->GetKinematicHash();
}

int32 FGSTN_SimPhysicsWorldScene::GetNumKinematicComponents() const
{
	int32 Count = 0;
	for (const FKinematicEntry& Entry : Kinematic)
	{
		Count += Entry.bAlive && Entry.Bodies.Num() > 0 ? 1 : 0;
	}
	return Count;
}

bool FGSTN_SimPhysicsWorldScene::HasKinematicBodies(const UPrimitiveComponent* Component) const
{
	const int32* Index = Component ? KinematicByComponent.Find(TObjectKey<UPrimitiveComponent>(Component)) : nullptr;
	return Index && Kinematic[*Index].bAlive && Kinematic[*Index].Bodies.Num() > 0;
}
