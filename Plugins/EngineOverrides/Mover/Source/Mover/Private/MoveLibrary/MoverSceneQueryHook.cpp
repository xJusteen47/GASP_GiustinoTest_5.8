// Copyright Epic Games, Inc. All Rights Reserved.
// GAS-NPP fork: project patch (GASP_Giustino2, plan project files fisica/jolt-piano-2026-11-28.md phase A2): not part of Epic's Mover.

#include "MoveLibrary/MoverSceneQueryHook.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"

namespace UE::Mover
{
	namespace Private
	{
		static IMoverSceneQueryHook DefaultHook;
		static IMoverSceneQueryHook* InstalledHook = nullptr;
	}

	void SetSceneQueryHook(IMoverSceneQueryHook* Hook)
	{
		Private::InstalledHook = Hook;
	}

	IMoverSceneQueryHook& GetSceneQueryHook()
	{
		return Private::InstalledHook ? *Private::InstalledHook : Private::DefaultHook;
	}

	bool IMoverSceneQueryHook::LineTraceSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End,
		ECollisionChannel Channel, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
	{
		return World.LineTraceSingleByChannel(OutHit, Start, End, Channel, Params, Response);
	}

	bool IMoverSceneQueryHook::LineTraceMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End,
		ECollisionChannel Channel, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
	{
		return World.LineTraceMultiByChannel(OutHits, Start, End, Channel, Params, Response);
	}

	bool IMoverSceneQueryHook::SweepSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
	{
		return World.SweepSingleByChannel(OutHit, Start, End, Rot, Channel, Shape, Params, Response);
	}

	bool IMoverSceneQueryHook::SweepMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
	{
		return World.SweepMultiByChannel(OutHits, Start, End, Rot, Channel, Shape, Params, Response);
	}

	bool IMoverSceneQueryHook::OverlapBlockingTestByChannel(const UWorld& World, const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
		const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
	{
		return World.OverlapBlockingTestByChannel(Pos, Rot, Channel, Shape, Params, Response);
	}

	bool IMoverSceneQueryHook::OverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
		ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
	{
		return World.OverlapMultiByChannel(OutOverlaps, Pos, Rot, Channel, Shape, Params, Response);
	}

	bool IMoverSceneQueryHook::ComponentOverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component,
		const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params)
	{
		return World.ComponentOverlapMultiByChannel(OutOverlaps, Component, Pos, Rot, Channel, Params);
	}

	bool IMoverSceneQueryHook::MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
		EMoveComponentFlags MoveFlags, ETeleportType Teleport)
	{
		return Component.MoveComponent(Delta, NewRotation, bSweep, OutHit, MoveFlags, Teleport);
	}
}
