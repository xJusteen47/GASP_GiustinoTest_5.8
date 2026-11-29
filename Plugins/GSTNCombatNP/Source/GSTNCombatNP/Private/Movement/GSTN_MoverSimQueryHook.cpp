// Routes Mover's own simulation queries through the project's single query facade.

#include "Movement/GSTN_MoverSimQueryHook.h"

#include "Sim/GSTN_SimQuery.h"

bool FGSTN_MoverSimQueryHook::LineTraceSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End,
	ECollisionChannel Channel, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
{
	return FGSTN_SimQuery::LineTraceSingleByChannel(&World, OutHit, Start, End, Channel, Params, Response);
}

bool FGSTN_MoverSimQueryHook::LineTraceMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End,
	ECollisionChannel Channel, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
{
	return FGSTN_SimQuery::LineTraceMultiByChannel(&World, OutHits, Start, End, Channel, Params, Response);
}

bool FGSTN_MoverSimQueryHook::SweepSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
	ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
{
	return FGSTN_SimQuery::SweepSingleByChannel(&World, OutHit, Start, End, Rot, Channel, Shape, Params, Response);
}

bool FGSTN_MoverSimQueryHook::SweepMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot,
	ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
{
	return FGSTN_SimQuery::SweepMultiByChannel(&World, OutHits, Start, End, Rot, Channel, Shape, Params, Response);
}

bool FGSTN_MoverSimQueryHook::OverlapBlockingTestByChannel(const UWorld& World, const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
	const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
{
	return FGSTN_SimQuery::OverlapBlockingTestByChannel(&World, Pos, Rot, Channel, Shape, Params, Response);
}

bool FGSTN_MoverSimQueryHook::OverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
	ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
{
	return FGSTN_SimQuery::OverlapMultiByChannel(&World, OutOverlaps, Pos, Rot, Channel, Shape, Params, Response);
}

bool FGSTN_MoverSimQueryHook::ComponentOverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component,
	const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params)
{
	return FGSTN_SimQuery::ComponentOverlapMultiByChannel(&World, OutOverlaps, Component, Pos, Rot, Channel, Params);
}

bool FGSTN_MoverSimQueryHook::MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
	EMoveComponentFlags MoveFlags, ETeleportType Teleport)
{
	return FGSTN_SimQuery::MoveComponent(Component, Delta, NewRotation, bSweep, OutHit, MoveFlags, Teleport);
}
