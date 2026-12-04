// Routes Mover's own simulation queries through the project's single query facade.

#pragma once

#include "MoveLibrary/MoverSceneQueryHook.h"

/**
 * Mover's sweeps, floor checks and encroachment overlaps (UMovementUtils, UFloorQueryUtils, UAsyncMovementUtils and the move of the
 * updated component) go through FGSTN_SimQuery like every other simulation query (plan fisica/jolt-piano-2026-11-28.md, phase A2), so:
 *  - they fold into the per-frame determinism hash (gstn.SimQuery.Hash), and
 *  - a deterministic backend (Jolt, phase J2) answers them too, with no change inside Mover's modes or ours.
 * With the Chaos backend every call is the one Mover made before, unchanged. Installed by GSTNCombatNP on startup, the module that sees
 * both Mover and GSTNCore (Mover is an engine plugin and cannot list a project plugin).
 */
class FGSTN_MoverSimQueryHook final : public UE::Mover::IMoverSceneQueryHook
{
public:
	virtual bool LineTraceSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override;
	virtual bool LineTraceMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, ECollisionChannel Channel,
		const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override;
	virtual bool SweepSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override;
	virtual bool SweepMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override;
	virtual bool OverlapBlockingTestByChannel(const UWorld& World, const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override;
	virtual bool OverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override;
	virtual bool ComponentOverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component,
		const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params) override;
	virtual bool MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
		EMoveComponentFlags MoveFlags, ETeleportType Teleport) override;
};
