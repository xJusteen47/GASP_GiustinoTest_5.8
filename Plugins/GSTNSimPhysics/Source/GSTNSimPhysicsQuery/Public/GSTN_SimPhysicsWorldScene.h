// A game world's static collision in Jolt, answering the simulation's queries in UWorld's terms (Jolt plan J1/J2).

#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "GSTN_JoltScene.h"
#include "UObject/ObjectKey.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class UBodySetup;
class UPrimitiveComponent;
class USceneComponent;
class UWorld;

/**
 * The level copy of one game world (J1), its moving query bodies (J3) and the queries on it (J2).
 *
 * Build: every UPrimitiveComponent of the world that is registered, has query collision, is not Movable and does not simulate physics,
 * sorted by actor path (PIE prefix removed) and then component name, never by iteration order; for an instanced static mesh, each instance
 * in index order. Each simple collision element of its body setup becomes one static Jolt body with the component's object type and
 * responses; a landscape collision component becomes one height field (BuildLandscapeShape). The same cooked assets on every machine and
 * Jolt's deterministic shape building should give the same bytes; GetHash proves it (the log line "GSTNSimPhysics: scene <map> hash <x>
 * bodies <n> skipped <k> kinematic <m>", compared between machines like J0's GSTNJOLT lines; the hash covers static bodies only). If the
 * hashes ever differ, the plan's editor bake (Jolt's binary serialisation saved next to the map) is the fallback.
 *
 * Not copied (counted in "skipped" and listed once in a warning): components whose collision is complex as simple (triangle meshes: no
 * runtime source of the cooked triangles that is the same in PIE, cooked clients and a dedicated server, see the README), tapered capsules,
 * level sets, shapes Jolt rejects.
 *
 * Kinematic bodies (J3): every Movable component that is registered, has query collision, does not simulate physics and is not a skinned
 * mesh (pawn and minion capsules, platform colliders, a door) gets Jolt bodies from its simple collision that follow the component:
 *  - Found: at Build, at the first refresh after it (components made in BeginPlay, which runs after the world's begin play), for every
 *    actor spawned since (OnActorSpawned, looked at on the next refresh, when its components exist), and when a component not yet known is
 *    moved through MoveComponent. New ones of one refresh are added in actor path, component name order.
 *  - Order rule: body indices are handed out in the order components are found and never reused (a destroyed pawn leaves a hole), so two
 *    machines number them the same only if they find the same components in the same order: true for the level's own movers, true for
 *    spawned actors only if they spawn in the same order on every machine (a J4 check; the indices only order touches at equal times and
 *    overlap lists).
 *  - Follow: before every query each known component's transform is compared with the one its bodies were placed for (exact compare, a
 *    few nanoseconds a body) and the bodies are moved when it differs; right after MoveComponent the moved component's bodies are moved at
 *    once, so the next pawn of the same frame sees it where Chaos would. That covers teleports outside MoveComponent too (NP rollback
 *    restore, spawn, the platform pose point, which runs inside the frame after OnBeginFrame). A changed shape (scale, a capsule that
 *    changed size), object type or responses are picked up the same way.
 *  - Gone: a destroyed, unregistered or no longer qualifying component loses its bodies on the next refresh.
 * OnBeginFrame (FGSTN_SimQuery::OnBeginFrame) does the same refresh once per simulated frame and rebuilds the broadphase when bodies came
 * or went.
 *
 * Queries mirror UWorld's and return what Chaos would for the same scene: FHitResult with Component, HitObjectHandle, Item (the instance of
 * an instanced mesh, else INDEX_NONE) and PhysMaterial (the body's simple material, only when bReturnPhysicalMaterial, as UE; a landscape
 * reports its component's simple material, not the layer's). FaceIndex stays INDEX_NONE and BoneName none.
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

	/** The hash of the static bodies (level and landscape), fixed at Build */
	uint32 GetHash() const { return Hash; }
	/** Every body index handed out (static, kinematic, removed kinematic) */
	int32 GetNumBodies() const;
	int32 GetNumStaticBodies() const { return NumStaticBodies; }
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
	 * MoveComponent on this scene: ComputeMove, then SetWorldLocationAndRotation with no sweep and the caller's teleport type, then the
	 * component's kinematic bodies follow it at once (added if it was not known yet). Overlap events (begin/end overlap, UpdateOverlaps)
	 * are not updated: the simulation never reads them. Returns whether the component moved or turned, like the engine
	 */
	bool MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
		EMoveComponentFlags MoveFlags, ETeleportType Teleport) const;

	// Kinematic bodies (J3)

	/** Once per simulated frame (FGSTN_SimQuery::OnBeginFrame): the refresh every query does, then a broadphase rebuild if bodies came or went */
	void OnBeginFrame();
	/** Finds new kinematic components, drops the gone ones, moves bodies whose component moved. Every query calls it first */
	void RefreshKinematic() const;
	/** The per-frame dynamic hash: live kinematic bodies in index order with their current place (after a refresh). See GetKinematicHash */
	uint32 GetKinematicHash() const;
	int32 GetNumKinematicComponents() const;
	/** Whether Component has live kinematic bodies */
	bool HasKinematicBodies(const UPrimitiveComponent* Component) const;
	/** Which components become kinematic bodies: Movable, registered, query collision, not simulating, not a skinned mesh or landscape */
	static bool IsKinematicCandidate(UPrimitiveComponent& Component);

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

	/** One kinematic component: its bodies (element order) and what they were last built and placed for */
	struct FKinematicEntry
	{
		TWeakObjectPtr<UPrimitiveComponent> Component;
		TObjectKey<UPrimitiveComponent> Key;
		TArray<int32> Bodies;
		/** Each body's pose relative to the component's unscaled transform (the shape's frame; scale is baked into the shape) */
		TArray<FTransform> Relative;
		FVector LastLocation = FVector::ZeroVector;
		FQuat LastRotation = FQuat::Identity;
		/** What the shapes were built from: a change rebuilds them */
		FVector LastScale = FVector::OneVector;
		FVector LastShapeExtent = FVector::ZeroVector;
		const UBodySetup* LastBodySetup = nullptr;
		FGSTN_JoltBodyFilter Filter;
		/** False once the component is gone (the entry is dropped at the next OnBeginFrame) */
		bool bAlive = true;
		/** The component stopped qualifying (collision off, no longer Movable): no bodies until it qualifies again */
		bool bDisabled = false;
	};

	/** Adds the kinematic candidates of Actors not known yet, in actor path then component name order. True if bodies were added */
	bool ScanForKinematic(const TArray<AActor*>& Actors) const;
	bool AddKinematic(UPrimitiveComponent& Component) const;
	/** Brings one entry up to date; true if its bodies came or went */
	bool SyncKinematic(FKinematicEntry& Entry) const;
	void RemoveKinematic(FKinematicEntry& Entry) const;
	/** Refresh, returning whether bodies came or went */
	bool RefreshKinematicImpl() const;
	/** After MoveComponent: the moved component's bodies follow at once (added if it was not known) */
	void SyncMovedComponent(USceneComponent& Component) const;
	/** Adds bodies for Component's current shapes to Entry (which has none); true if any was added */
	bool AddEntryBodies(FKinematicEntry& Entry, UPrimitiveComponent& Component) const;

	TUniquePtr<FGSTN_JoltScene> Jolt;
	/** Body index -> component. Mutable with the kinematic state below: the queries are const, and keeping the bodies where the world's
	 *  components are is part of answering them (a cache of the world, never state of its own) */
	mutable TArray<FBodyRef> BodyRefs;
	TArray<FString> Skipped;
	uint32 Hash = 0;
	int32 NumStaticBodies = 0;

	/** The world this scene copies (not named World: Build's parameter has that name) */
	TWeakObjectPtr<UWorld> SceneWorld;
	FDelegateHandle ActorSpawnedHandle;
	mutable TArray<FKinematicEntry> Kinematic;
	mutable TMap<TObjectKey<UPrimitiveComponent>, int32> KinematicByComponent;
	/** Actors spawned since the last refresh. Shared with the spawn handler's lambda, so a handler left bound to a world that outlives
	 *  this scene never writes into freed memory */
	TSharedRef<TArray<TWeakObjectPtr<AActor>>> SpawnedActors = MakeShared<TArray<TWeakObjectPtr<AActor>>>();
	/** The first refresh after Build looks at every actor again (components created in BeginPlay) */
	mutable bool bFullScanPending = true;
};
