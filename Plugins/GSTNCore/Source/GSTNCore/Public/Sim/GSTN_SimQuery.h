// Single entry point of the collision queries the rollback simulation makes.

#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"

class UPrimitiveComponent;
class USceneComponent;
class UWorld;

/** FGSTN_SimQuery::OnBeginFrame: the world and the simulation frame about to be simulated (again, after a rollback) */
DECLARE_MULTICAST_DELEGATE_TwoParams(FGSTN_SimFrameBeginDelegate, const UWorld* /*World*/, int32 /*Frame*/);

/**
 * Who answers the simulation's queries. The default (no backend set) is the world's Chaos scene. A deterministic backend (the
 * GSTNSimPhysics plugin with Jolt, plan project files fisica/jolt-piano-2026-11-28.md) registers itself with FGSTN_SimQuery::SetBackend
 * and answers every query of every game world; it must return exactly what UWorld would for the same scene (same FHitResult fields, same
 * order of multi results, sorted by time then by a stable key), so call sites never know which backend ran.
 * Methods are called on the game thread from the fixed simulation tick, and may be called again for a re-simulated frame.
 */
class GSTNCORE_API IGSTN_SimQueryBackend
{
public:
	virtual ~IGSTN_SimQueryBackend() = default;

	/** Short name for logs and the determinism dump ("Chaos", "Jolt") */
	virtual const TCHAR* GetName() const = 0;

	virtual bool LineTraceTestByChannel(const UWorld& World, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) = 0;
	virtual bool LineTraceSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) = 0;
	virtual bool LineTraceMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) = 0;
	virtual bool LineTraceSingleByObjectType(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionQueryParams& Params) = 0;

	virtual bool SweepTestByChannel(const UWorld& World, const FVector& Start, const FVector& End, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) = 0;
	virtual bool SweepTestByObjectType(const UWorld& World, const FVector& Start, const FVector& End, const FQuat& Rot,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) = 0;
	virtual bool SweepSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) = 0;
	virtual bool SweepMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) = 0;
	virtual bool SweepSingleByObjectType(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) = 0;

	virtual bool OverlapBlockingTestByChannel(const UWorld& World, const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) = 0;
	virtual bool OverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) = 0;
	virtual bool OverlapMultiByObjectType(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) = 0;
	virtual bool ComponentOverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component,
		const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params) = 0;

	/**
	 * Sweep Component by Delta and place it where the sweep stops (USceneComponent::MoveComponent semantics: OutHit, pull-back, overlap
	 * updates). Chaos calls the component's own MoveComponent; a deterministic backend sweeps its own scene and then teleports
	 */
	virtual bool MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
		EMoveComponentFlags MoveFlags, ETeleportType Teleport) = 0;
};

/**
 * Every collision query a simulation tick makes (Mover modes and layered moves, combat attacker sweeps, the world sim, minion movement
 * in the rollback, link watchdog...) goes through here instead of calling UWorld directly. Two reasons (physics research 1A, owner
 * 2026-11-25, project files fisica/jolt-box3d-valutazione-2026-11-25.md):
 *  1. One place to swap the backend. Today every call forwards to the Chaos scene, unchanged. If the determinism test shows that Chaos
 *     queries give different answers on different machines, a deterministic backend (Jolt with cross-platform determinism) answers here
 *     and no call site changes.
 *  2. One place to see divergence. With gstn.SimQuery.Hash 1 every query folds its inputs and its answer, bit for bit, into a hash of
 *     the current simulation frame of its world. Two machines that simulated the same frame from the same state must have the same hash;
 *     the first frame where they differ, and the query count, say where to look. The frame is set by whoever ticks first in the frame
 *     (the world sim model, sorted before every pawn model): BeginFrame. A frame simulated again (rollback) starts its hash again.
 *
 * Signatures mirror UWorld's, with the world first. Presentation, camera, animation, editor and debug code keep calling UWorld: their
 * queries never decide the game, and routing them here would only add noise to the hash.
 */
struct GSTNCORE_API FGSTN_SimQuery
{
	// Line traces
	static bool LineTraceTestByChannel(const UWorld* World, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam, const FCollisionResponseParams& Response = FCollisionResponseParams::DefaultResponseParam);
	static bool LineTraceSingleByChannel(const UWorld* World, FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam, const FCollisionResponseParams& Response = FCollisionResponseParams::DefaultResponseParam);
	static bool LineTraceMultiByChannel(const UWorld* World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam, const FCollisionResponseParams& Response = FCollisionResponseParams::DefaultResponseParam);
	static bool LineTraceSingleByObjectType(const UWorld* World, FHitResult& OutHit, const FVector& Start, const FVector& End,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam);

	// Shape sweeps
	static bool SweepTestByChannel(const UWorld* World, const FVector& Start, const FVector& End, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam,
		const FCollisionResponseParams& Response = FCollisionResponseParams::DefaultResponseParam);
	static bool SweepTestByObjectType(const UWorld* World, const FVector& Start, const FVector& End, const FQuat& Rot,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam);
	static bool SweepSingleByChannel(const UWorld* World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam,
		const FCollisionResponseParams& Response = FCollisionResponseParams::DefaultResponseParam);
	static bool SweepMultiByChannel(const UWorld* World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam,
		const FCollisionResponseParams& Response = FCollisionResponseParams::DefaultResponseParam);
	static bool SweepSingleByObjectType(const UWorld* World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam);

	// Overlaps
	static bool OverlapBlockingTestByChannel(const UWorld* World, const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam,
		const FCollisionResponseParams& Response = FCollisionResponseParams::DefaultResponseParam);
	static bool OverlapMultiByChannel(const UWorld* World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam,
		const FCollisionResponseParams& Response = FCollisionResponseParams::DefaultResponseParam);
	static bool OverlapMultiByObjectType(const UWorld* World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
		const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params = FCollisionQueryParams::DefaultQueryParam);

	// Component queries (Mover's encroachment test and the move of its updated component, through Mover's scene query hook)
	static bool ComponentOverlapMultiByChannel(const UWorld* World, TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component,
		const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params = FComponentQueryParams::DefaultComponentQueryParams);
	static bool MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
		EMoveComponentFlags MoveFlags = MOVECOMP_NoFlags, ETeleportType Teleport = ETeleportType::None);

	// Backend

	/**
	 * Route every query to Backend from now on; nullptr goes back to the Chaos scene. The backend must outlive its registration (a module
	 * sets it on startup and clears it on shutdown). Switching mid-match changes answers: only do it before a match starts, the same way on
	 * every machine
	 */
	static void SetBackend(IGSTN_SimQueryBackend* Backend);

	/** The backend answering now (never null: the Chaos one when none is set) */
	static IGSTN_SimQueryBackend& GetBackend();

	/**
	 * The world's Chaos scene as a backend, whatever is set. A backend that answers only some worlds (GSTNSimPhysicsQuery: Jolt where a
	 * world has a Jolt scene) forwards the others here, and its compare mode asks both
	 */
	static IGSTN_SimQueryBackend& GetChaosBackend();

	// Determinism hash (gstn.SimQuery.Hash). Outside the simulation's state: nothing simulated ever reads it

	/**
	 * Start the hash of Frame for World (a frame simulated again starts over). Called once per simulation frame, before any query; it also
	 * fires OnBeginFrame, whether the hash is on or not
	 */
	static void BeginFrame(const UWorld* World, int32 Frame);

	/**
	 * Fired by BeginFrame, at the start of every simulation frame of a world (simulated for the first time or again after a rollback),
	 * before any query of that frame. A backend with state that follows the world (GSTNSimPhysicsQuery: the Jolt bodies of pawns, minions
	 * and platforms) refreshes it here. Game thread; nothing simulated may depend on who listens
	 */
	static FGSTN_SimFrameBeginDelegate& OnBeginFrame();

	/** The hash and query count of Frame for World, if it is still in the ring (the last 256 frames) */
	static bool GetFrameHash(const UWorld* World, int32 Frame, uint32& OutHash, int32& OutQueries);

	/** Whether queries fold into the hash (gstn.SimQuery.Hash) */
	static bool IsHashEnabled();
};
