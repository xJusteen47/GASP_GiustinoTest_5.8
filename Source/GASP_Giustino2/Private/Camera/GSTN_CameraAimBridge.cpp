#include "Camera/GSTN_CameraAimBridge.h"

#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GSTN_CameraComponent.h"
#include "GSTN_CameraTags.h"
#include "Presentation/GSTN_PrecisionAimComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_CameraAimBridge)

UGSTN_CameraAimBridgeComponent::UGSTN_CameraAimBridgeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
}

void UGSTN_CameraAimBridgeComponent::BuildAimCameraTags(bool bReticleToggledOn, bool bShoulderWithReticle, const FGameplayTagContainer& MoveViewTags, FGameplayTagContainer& OutTags)
{
	if (bReticleToggledOn && bShoulderWithReticle)
	{
		OutTags.AddTag(GSTNCameraTags::Request_Aim);
	}
	OutTags.AppendTags(MoveViewTags);
}

void UGSTN_CameraAimBridgeComponent::GatherAimCameraTags(const AActor* Owner, bool bShoulderWithReticle, FGameplayTagContainer& OutTags)
{
	const UGSTN_PrecisionAimComponent* Aim = Owner ? Owner->FindComponentByClass<UGSTN_PrecisionAimComponent>() : nullptr;
	if (Aim)
	{
		BuildAimCameraTags(Aim->IsReticleToggledOn(), bShoulderWithReticle, Aim->GetViewRequestTags(), OutTags);
	}
}

UGSTN_CameraAimBridgeComponent* UGSTN_CameraAimBridgeComponent::EnsureOn(AActor& Owner)
{
	UGSTN_CameraAimBridgeComponent* Bridge = Owner.FindComponentByClass<UGSTN_CameraAimBridgeComponent>();
	if (!Bridge)
	{
		Bridge = NewObject<UGSTN_CameraAimBridgeComponent>(&Owner, TEXT("GSTN_CameraAimBridge"), RF_Transient);
		Bridge->RegisterComponent();
	}
	return Bridge;
}

FRotator UGSTN_CameraAimBridgeComponent::ConvergedAim(const FVector& Origin, const FVector& CrosshairPoint, const FRotator& Fallback)
{
	const FVector Direction = CrosshairPoint - Origin;
	// Closer than a few centimetres (the crosshair on the character itself): no usable direction
	return Direction.SizeSquared() > 100.0 ? Direction.Rotation() : Fallback;
}

const UGSTN_PrecisionAimComponent* UGSTN_CameraAimBridgeComponent::FindPrecisionAim() const
{
	if (!CachedPrecisionAim.IsValid() && GetOwner())
	{
		CachedPrecisionAim = GetOwner()->FindComponentByClass<UGSTN_PrecisionAimComponent>();
	}
	return CachedPrecisionAim.Get();
}

const UGSTN_CameraComponent* UGSTN_CameraAimBridgeComponent::FindCamera() const
{
	if (!CachedCamera.IsValid() && GetOwner())
	{
		CachedCamera = GetOwner()->FindComponentByClass<UGSTN_CameraComponent>();
	}
	return CachedCamera.Get();
}

void UGSTN_CameraAimBridgeComponent::GetCameraTags_Implementation(FGameplayTagContainer& OutTags) const
{
	if (const UGSTN_PrecisionAimComponent* Aim = FindPrecisionAim())
	{
		BuildAimCameraTags(Aim->IsReticleToggledOn(), bShoulderViewWithReticle, Aim->GetViewRequestTags(), OutTags);
	}
}

bool UGSTN_CameraAimBridgeComponent::GetCommandAim(FRotator& OutAim) const
{
	const UGSTN_PrecisionAimComponent* Aim = bSendAimWhileReticleShown ? FindPrecisionAim() : nullptr;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (!Aim || !Aim->IsReticleShown() || !Controller)
	{
		return false;
	}
	const FRotator ControlRotation = Controller->GetControlRotation();
	OutAim = ControlRotation;
	// Over the shoulder the view looks past the character, so the view's own forward would miss the crosshair by the shoulder offset: aim
	// from the character at the point the camera has under its crosshair (the camera's converged trace of the last rendered frame)
	const UGSTN_CameraComponent* Camera = FindCamera();
	if (Camera && Camera->IsActive())
	{
		const FGSTN_CrosshairView Crosshair = Camera->GetCrosshair();
		if (Crosshair.DistanceCm > 0.f)
		{
			const FVector Origin = Pawn->GetActorLocation() + Pawn->GetActorUpVector() * AimOriginUpCm;
			OutAim = ConvergedAim(Origin, Crosshair.HitPoint, ControlRotation);
		}
	}
	return true;
}
