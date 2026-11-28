// Copyright Epic Games, Inc. All Rights Reserved.
// GAS-NPP fork: project patch (GASP_Giustino2, plan project files fisica/jolt-piano-2026-11-28.md phase A2): not part of Epic's Mover.

#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SceneComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"

class UPrimitiveComponent;
class UWorld;

namespace UE::Mover
{
	/**
	 * Lets the game decide who answers the collision queries Mover makes inside the simulation (move sweeps, floor checks, encroachment
	 * and penetration overlaps). Mover is an engine plugin and cannot depend on game modules, so a game module that can see both installs
	 * a hook on startup (GASP_Giustino2: GSTNCombatNP routes it to FGSTN_SimQuery, which hashes every answer for the cross-machine
	 * determinism test and can hand the queries to a deterministic backend such as Jolt).
	 *
	 * Every default implementation is the call Mover made before the hook existed, so with no hook installed, or with a hook that only
	 * forwards, Mover behaves exactly as Epic's. Calls happen on the game thread from the fixed simulation tick and are repeated when a
	 * frame is simulated again (rollback).
	 */
	class MOVER_API IMoverSceneQueryHook
	{
	public:
		virtual ~IMoverSceneQueryHook() = default;

		virtual bool LineTraceSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel,
			const FCollisionQueryParams& Params, const FCollisionResponseParams& Response);
		virtual bool LineTraceMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, ECollisionChannel Channel,
			const FCollisionQueryParams& Params, const FCollisionResponseParams& Response);
		virtual bool SweepSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
			ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response);
		virtual bool SweepMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot,
			ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response);
		virtual bool OverlapBlockingTestByChannel(const UWorld& World, const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
			const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response);
		virtual bool OverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
			ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response);
		virtual bool ComponentOverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component,
			const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params);

		/**
		 * The sweep-and-place of the moved component (UMovementUtils::TryMoveUpdatedComponent_Internal). The default is the component's own
		 * MoveComponent, which sweeps the Chaos scene; a deterministic backend replaces it with its own sweep followed by a teleport
		 */
		virtual bool MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
			EMoveComponentFlags MoveFlags, ETeleportType Teleport);
	};

	/** Install the hook (nullptr removes it). The caller keeps it alive until it removes it */
	MOVER_API void SetSceneQueryHook(IMoverSceneQueryHook* Hook);

	/** The installed hook, or the forwarding default (never null) */
	MOVER_API IMoverSceneQueryHook& GetSceneQueryHook();
}
