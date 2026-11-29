// Platform runtime: components, colliders, the pose point (Mover, no GAS, no direct Network Prediction code).

#include "GSTN_ScriptedPlatformComponent.h"

#include "Backends/MoverNetworkPredictionLiaison.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GSTN_PlatformSubsystem.h"
#include "Net/UnrealNetwork.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_ScriptedPlatformComponent)

UGSTN_ScriptedPlatformComponent::UGSTN_ScriptedPlatformComponent()
{
	SetIsReplicatedByDefault(true);
}

void UGSTN_ScriptedPlatformComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UGSTN_ScriptedPlatformComponent, PathOrigin, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(UGSTN_ScriptedPlatformComponent, bHasPathOrigin, COND_InitialOnly);
}

void UGSTN_ScriptedPlatformComponent::BeginPlay()
{
	Super::BeginPlay();
	const AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority() && !bHasPathOrigin)
	{
		SetPathOrigin(FTransform(Owner->GetActorQuat(), Owner->GetActorLocation()));
	}
}

void UGSTN_ScriptedPlatformComponent::SetPathOrigin(const FTransform& Origin)
{
	PathOrigin = FTransform(Origin.GetRotation(), Origin.GetLocation());
	bHasPathOrigin = true;
}

FTransform UGSTN_ScriptedPlatformComponent::ComputeOwnerPose_Implementation(const FGSTN_PlatformPoseContext& Context) const
{
	if (!bHasPathOrigin)
	{
		return Super::ComputeOwnerPose_Implementation(Context);
	}
	return Path.Evaluate(PathOrigin, Context.GetTimeSeconds());
}

void UGSTN_ScriptedPlatformComponent::OnPoseApplied(const FGSTN_PlatformPoseContext& Context, const FTransform& OwnerPose)
{
	Super::OnPoseApplied(Context, OwnerPose);
	if (Context.Frame != INDEX_NONE && Context.Frame >= LatestSimContext.Frame)
	{
		LatestSimContext = Context;
	}
	AActor* Owner = GetOwner();
	if (bMoveOwner && bHasPathOrigin && Owner)
	{
		Owner->SetActorLocationAndRotation(OwnerPose.GetLocation(), OwnerPose.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void UGSTN_ScriptedPlatformComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Owner = GetOwner();
	const UWorld* World = GetWorld();
	const UGSTN_PlatformSubsystem* Subsystem = World ? World->GetSubsystem<UGSTN_PlatformSubsystem>() : nullptr;
	// Without a recent simulation the base already poses from the game tick every frame (presentation fallback)
	if (!bMoveOwner || !bHasPathOrigin || !Owner || !Subsystem || !Subsystem->HasRecentSimulationPose() || LatestSimContext.Frame == INDEX_NONE)
	{
		return;
	}
	// LatestSimContext.TimeMs is the end of the frame before the latest tick; the smoothed characters are drawn between that and the end of the
	// latest tick, by the same alpha
	const double Alpha = UMoverNetworkPredictionLiaisonComponent::GetFixedTickPresentationAlpha(World);
	const FTransform Presented = Path.Evaluate(PathOrigin, (LatestSimContext.TimeMs + Alpha * LatestSimContext.StepMs) * 0.001);
	Owner->SetActorLocationAndRotation(Presented.GetLocation(), Presented.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
}
