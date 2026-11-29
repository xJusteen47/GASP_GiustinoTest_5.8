// A game world's static collision in Jolt, answering the simulation's queries in UWorld's terms (Jolt plan J1/J2).

#include "GSTN_SimPhysicsWorldScene.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GSTN_SimPhysicsLog.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"

namespace GSTNSimPhysicsWorldScene
{
	/** Landscape collision is a height field with no simple shapes; known by class name so this module does not depend on Landscape */
	bool IsLandscapeCollision(const UPrimitiveComponent& Component)
	{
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
}

FGSTN_SimPhysicsWorldScene::~FGSTN_SimPhysicsWorldScene() = default;

TUniquePtr<FGSTN_SimPhysicsWorldScene> FGSTN_SimPhysicsWorldScene::Build(const UWorld& World)
{
	using namespace GSTNSimPhysicsWorldScene;

	// 1. Candidates in a stable order: actor path (without the PIE prefix, so a PIE client and a cooked server agree), then component name
	TArray<FCandidate> Candidates;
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
			if (IsValid(Primitive) && IsCopied(*Primitive))
			{
				FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
				Candidate.ActorKey = UWorld::RemovePIEPrefix(Actor->GetPathName());
				Candidate.ComponentKey = Primitive->GetName();
				Candidate.Component = Primitive;
			}
		}
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		const int32 ByActor = A.ActorKey.Compare(B.ActorKey, ESearchCase::CaseSensitive);
		return ByActor != 0 ? ByActor < 0 : A.ComponentKey.Compare(B.ComponentKey, ESearchCase::CaseSensitive) < 0;
	});

	// 2. Shapes of each candidate, in candidate order, instance order, element order
	TUniquePtr<FGSTN_SimPhysicsWorldScene> Scene = MakeUnique<FGSTN_SimPhysicsWorldScene>();
	TArray<FPendingBody> Pending;
	TSet<int32> SkippedCandidates;
	for (int32 CandidateIndex = 0; CandidateIndex < Candidates.Num(); ++CandidateIndex)
	{
		UPrimitiveComponent& Primitive = *Candidates[CandidateIndex].Component;
		if (IsLandscapeCollision(Primitive))
		{
			SkippedCandidates.Add(CandidateIndex);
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

		FGSTN_JoltBodyFilter Filter;
		Filter.ObjectType = Primitive.GetCollisionObjectType();
		Filter.Responses = Primitive.GetCollisionResponseToChannels();
		Filter.ComponentId = Primitive.GetUniqueID();
		Filter.ActorId = Primitive.GetOwner() ? Primitive.GetOwner()->GetUniqueID() : 0;

		auto AddShapes = [&](const FTransform& Transform, int32 Item)
		{
			TArray<FGSTN_JoltShapeDesc> Shapes;
			int32 Unsupported = 0;
			FGSTN_JoltScene::AppendShapesFromAggGeom(BodySetup->AggGeom, Transform, Shapes, Unsupported);
			if (Unsupported > 0)
			{
				SkippedCandidates.Add(CandidateIndex);
			}
			for (FGSTN_JoltShapeDesc& Shape : Shapes)
			{
				FPendingBody& Body = Pending.AddDefaulted_GetRef();
				Body.Shape = MoveTemp(Shape);
				Body.Filter = Filter;
				Body.Candidate = CandidateIndex;
				Body.Item = Item;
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

	// 3. Jolt bodies; the body index is the index into BodyRefs
	Scene->Jolt = MakeUnique<FGSTN_JoltScene>(Pending.Num());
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
	Scene->Jolt->Finish();
	Scene->Hash = Scene->Jolt->GetSceneHash();

	TArray<int32> SkippedSorted = SkippedCandidates.Array();
	SkippedSorted.Sort();
	for (const int32 CandidateIndex : SkippedSorted)
	{
		Scene->Skipped.Add(Candidates[CandidateIndex].ActorKey + TEXT(".") + Candidates[CandidateIndex].ComponentKey);
	}

	const FString MapName = UWorld::RemovePIEPrefix(World.GetMapName());
	UE_LOG(LogGSTNSimPhysics, Display, TEXT("GSTNSimPhysics: scene %s hash %08x bodies %d skipped %d"), *MapName, Scene->Hash,
		Scene->GetNumBodies(), Scene->Skipped.Num());
	if (Scene->Skipped.Num() > 0)
	{
		// Once per scene: these colliders are invisible to Jolt queries (complex as simple, landscape, tapered capsules, rejected hulls)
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
	if (OutHit)
	{
		*OutHit = Hit;
	}
	return !Component.GetComponentLocation().Equals(OldLocation) || !Component.GetComponentQuat().Equals(OldRotation);
}
