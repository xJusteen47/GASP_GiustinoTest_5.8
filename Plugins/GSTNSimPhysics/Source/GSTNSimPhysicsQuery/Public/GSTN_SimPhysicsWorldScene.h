// A game world's static collision in Jolt, answering the simulation's queries in UWorld's terms (Jolt plan J1/J2).

#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "GSTN_JoltScene.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class UPrimitiveComponent;
class USceneComponent;
class UWorld;

/**
 * The level copy of one game world (J1) and the queries on it (J2).
 *
 * Build: every UPrimitiveComponent of the world that is registered, has query collision, is not Movable and does not simulate physics,
 * sorted by actor path (PIE prefix removed) and then component name, never by iteration order; for an instanced static mesh, each instance
 * in index order. Each simple collision element of its body setup becomes one Jolt body with the component's object type and responses;
 * a landscape collision component becomes one height field (BuildLandscapeShape). The same cooked assets on every machine and Jolt's deterministic shape building should give the same bytes; GetHash proves it (the log
 * line "GSTNSimPhysics: scene <map> hash <x> bodies <n> skipped <k>", compared between machines like J0's GSTNJOLT lines). If the hashes
 * ever differ, the plan's editor bake (Jolt's binary serialisation saved next to the map) is the fallback.
 *
 * Not copied (counted in "skipped" and listed once in a warning): components whose collision is complex as simple (triangle meshes: no
 * runtime source of the cooked triangles that is the same in PIE, cooked clients and a dedicated server, see the README), tapered capsules,
 * level sets, shapes Jolt rejects. Movable components (pawn capsules,
 * platforms, doors) are not in the scene until J3: with backend 1 nothing sees them, backend 2 shows where that matters.
 *
 * Queries mirror UWorld's and return what Chaos would for the same static scene: FHitResult with Component, HitObjectHandle, Item (the
 * instance of an instanced mesh, else INDEX_NONE) and PhysMaterial (the body's simple material, only when bReturnPhysicalMaterial, as UE;
 * a landscape reports its component's simple material, not the layer's). FaceIndex stays INDEX_NONE and BoneName none.
 */
class GSTNSIMPHYSICSQUERY_API FGSTN_SimPhysicsWorldScene
{
public:
	FGSTN_SimPhysicsWorldScene() = default;
	~FGSTN_SimPhysicsWorldScene();
	FGSTN_SimPhysicsWorldScene(const FGSTN_SimPhysicsWorldScene&) = delete;
	FGSTN_SimPhysicsWorldScene& operator=(const FGSTN_SimPhysicsWorldScene&) = delete;

	/** Copies World's static collision. Never null; an empty world gives an empty scene */
	static TUniquePtr<FGSTN_SimPhysicsWorldScene> Build(const UWorld& World);

	uint32 GetHash() const { return Hash; }
	int32 GetNumBodies() const;
	/** Components left out (complex as simple, shapes Jolt rejected), as "actor path.component" */
	const TArray<FString>& GetSkipped() const { return Skipped; }
	const FGSTN_JoltScene& GetJolt() const { return *Jolt; }
	/** The component a body came from (null once it is destroyed) */
	UPrimitiveComponent* GetBodyComponent(int32 Body) const;

	/**
	 * Height field of a landscape collision component (ULandscapeHeightfieldCollisionComponent, known by class name: no Landscape module
	 * dependency). The collision grid (CollisionSizeQuads, CollisionScale, read by reflection) is sampled with one vertical
	 * LineTraceComponent per vertex against the component's own Chaos body, so the heights are exactly what Chaos queries see, in PIE, in
	 * a cooked client and on a dedicated server alike (CollisionHeightData is editor-only, the Chaos height field type is internal). Each
	 * height is rounded to the landscape's own step (1/128 of a local unit), which makes the samples integers in disguise and absorbs any
	 * last-bit noise of the trace. A vertex whose ray misses (every cell around it is a hole) has no collision. Returns false when the
	 * component is not a landscape collision component or its grid cannot be read
	 */
	static bool BuildLandscapeShape(UPrimitiveComponent& Component, FGSTN_JoltShapeDesc& OutShape);
	static bool IsLandscapeCollision(const UPrimitiveComponent& Component);

	// UWorld's queries, on this scene

	bool LineTraceTestByChannel(const FVector& Start, const FVector& End, ECollisionChannel Channel, const FCollisionQueryParams& Params,
		const FCollisionResponseParams& Response) const;
	bool LineTraceSingleByChannel(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const;
	bool LineTraceMultiByChannel(TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const;
	bool LineTraceSingleByObjectType(FHitResult& OutHit, const FVector& Start, const FVector& End, const FCollisionObjectQueryParams& ObjectParams,
		const FCollisionQueryParams& Params) const;

	bool SweepTestByChannel(const FVector& Start, const FVector& End, const FQuat& Rot, ECollisionChannel Channel, const FCollisionShape& Shape,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const;
	bool SweepTestByObjectType(const FVector& Start, const FVector& End, const FQuat& Rot, const FCollisionObjectQueryParams& ObjectParams,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params) const;
	bool SweepSingleByChannel(FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const;
	bool SweepMultiByChannel(TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const;
	bool SweepSingleByObjectType(FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) const;

	bool OverlapBlockingTestByChannel(const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FCollisionShape& Shape,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const;
	bool OverlapMultiByChannel(TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) const;
	/** Every matching body is a plain overlap (bBlockingHit false, as UE's object-type overlaps); returns whether any was found */
	bool OverlapMultiByObjectType(TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot, const FCollisionObjectQueryParams& ObjectParams,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params) const;
	/**
	 * Component's collision shape (GetCollisionShape: exact for capsules, spheres and boxes, the bounds box for anything else) at Pos, Rot,
	 * with the component's own responses on Channel; the component itself is ignored, as UPrimitiveComponent::ComponentOverlapMulti does
	 */
	bool ComponentOverlapMultiByChannel(TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component, const FVector& Pos,
		const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params) const;

	/**
	 * Where UPrimitiveComponent::MoveComponent would put Component, without moving it: a sweep of its collision shape (current rotation,
	 * its object type and responses, ignoring its owner, itself and its MoveIgnore lists, touches ignored) from its location by Delta, every
	 * hit pulled back (PullBackTime), the blocking hit chosen as the engine does (FindMoveBlockingHit plus MOVECOMP_IgnoreBases and
	 * ShouldComponentIgnoreHitResult), and a move shorter than 4 * UE_KINDA_SMALL_NUMBER kept at the start. Returns false when there is
	 * nothing to do (no move and no rotation): the engine's early return
	 */
	bool ComputeMove(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, EMoveComponentFlags MoveFlags,
		FHitResult& OutHit, FVector& OutLocation) const;

	/**
	 * MoveComponent on this scene: ComputeMove, then SetWorldLocationAndRotation with no sweep and the caller's teleport type. Overlap
	 * events (begin/end overlap, UpdateOverlaps) are not updated: the simulation never reads them, and the Jolt scene has no moving bodies
	 * to overlap yet. Returns whether the component moved or turned, like the engine
	 */
	bool MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
		EMoveComponentFlags MoveFlags, ETeleportType Teleport) const;

private:
	struct FBodyRef
	{
		TWeakObjectPtr<UPrimitiveComponent> Component;
		TWeakObjectPtr<AActor> Actor;
		int32 Item = INDEX_NONE;
	};

	bool Trace(const FVector& Start, const FVector& End, const FQuat& Rot, const FCollisionShape& Shape, const FGSTN_JoltQueryFilter& Filter,
		const FCollisionQueryParams& Params, EGSTN_JoltQueryMode Mode, TArray<FHitResult>& OutHits) const;
	bool Overlap(const FVector& Pos, const FQuat& Rot, const FCollisionShape& Shape, const FGSTN_JoltQueryFilter& Filter, EGSTN_JoltQueryMode Mode,
		TArray<FOverlapResult>& OutOverlaps) const;
	void FillHit(FHitResult& Hit, int32 Body, const FCollisionQueryParams& Params) const;

	TUniquePtr<FGSTN_JoltScene> Jolt;
	TArray<FBodyRef> BodyRefs;
	TArray<FString> Skipped;
	uint32 Hash = 0;
};
