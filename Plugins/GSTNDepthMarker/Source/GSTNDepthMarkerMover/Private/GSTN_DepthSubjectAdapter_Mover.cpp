#include "GSTN_DepthSubjectAdapter_Mover.h"

#include "Components/CapsuleComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "GameFramework/Actor.h"
#include "MoverComponent.h"

namespace GSTNDepthMarkerMoverPrivate
{
	static const UMoverComponent* FindMover(const AActor* Actor)
	{
		return Actor ? Actor->FindComponentByClass<UMoverComponent>() : nullptr;
	}
}

bool UGSTN_DepthSubjectAdapter_Mover::CanHandle(const AActor* Actor) const
{
	const UMoverComponent* Mover = GSTNDepthMarkerMoverPrivate::FindMover(Actor);
	return Mover && Mover->GetUpdatedComponent();
}

FTransform UGSTN_DepthSubjectAdapter_Mover::PresentedRootFromVisual(const FTransform& VisualWorld, const FTransform& BaseVisualRelative)
{
	return BaseVisualRelative.Inverse() * VisualWorld;
}

FTransform UGSTN_DepthSubjectAdapter_Mover::GetPresentedRoot(const UMoverComponent& Mover) const
{
	const USceneComponent* Root = Mover.GetUpdatedComponent();
	const FTransform Simulated = Root ? Root->GetComponentTransform() : FTransform::Identity;
	const USceneComponent* Visual = Mover.GetPrimaryVisualComponent();
	if (!bFollowPresentedMesh || !Root || !Visual || Visual == Root || Mover.SmoothingMode != EMoverSmoothingMode::VisualComponentOffset)
	{
		return Simulated;
	}
	// The smoothed root Mover kept when it placed the visual (2026-11-24): read back from the visual it also carried every cosmetic offset
	// added to the mesh after the smoothing (hitstop shake, reaction drop, the body capsule's mesh correction), so the marker shook with the
	// hitstop and, in the dropkick, sat under the drawn body instead of under the movement capsule
	if (Mover.HasSmoothedPresentation())
	{
		FTransform Smoothed = Mover.GetPresentedTransform();
		Smoothed.SetScale3D(Simulated.GetScale3D());
		FPresentedCache& Cache = PresentedCache.FindOrAdd(&Mover);
		Cache.Offset = Smoothed.GetLocation() - Simulated.GetLocation();
		Cache.Frame = GFrameCounter;
		return Smoothed;
	}
	// No smoothed state this frame (UX-3, 2026-12-04): a state change, rollback or hitstop frame used to drop the marker to the simulated root
	// or to the mesh with its cosmetic offsets for a frame. Keep the last smoothing offset on the moving simulated root, then fade it out.
	if (const FPresentedCache* Cache = PresentedCache.Find(&Mover))
	{
		const uint64 Since = GFrameCounter >= Cache->Frame ? GFrameCounter - Cache->Frame : 0;
		if (Since <= uint64(PresentedHoldFrames + PresentedBlendFrames))
		{
			FTransform Held = Simulated;
			Held.AddToTranslation(HeldPresentedOffset(Cache->Offset, Since, PresentedHoldFrames, PresentedBlendFrames));
			return Held;
		}
		PresentedCache.Remove(&Mover);
	}
	FTransform Presented = PresentedRootFromVisual(Visual->GetComponentTransform(), Mover.GetBaseVisualComponentTransform());
	Presented.SetScale3D(Simulated.GetScale3D());
	return Presented;
}

FVector UGSTN_DepthSubjectAdapter_Mover::HeldPresentedOffset(const FVector& LastOffset, uint64 FramesSinceSmoothed, int32 HoldFrames, int32 BlendFrames)
{
	const uint64 Hold = uint64(FMath::Max(HoldFrames, 0));
	if (FramesSinceSmoothed <= Hold)
	{
		return LastOffset;
	}
	if (BlendFrames <= 0)
	{
		return FVector::ZeroVector;
	}
	const double Alpha = FMath::Clamp(double(FramesSinceSmoothed - Hold) / double(BlendFrames), 0.0, 1.0);
	return LastOffset * (1.0 - Alpha);
}

bool UGSTN_DepthSubjectAdapter_Mover::ReadState(const AActor* Actor, FGSTN_DepthSubjectState& OutState) const
{
	const UMoverComponent* Mover = GSTNDepthMarkerMoverPrivate::FindMover(Actor);
	const USceneComponent* Root = Mover ? Mover->GetUpdatedComponent() : nullptr;
	if (!Root)
	{
		return false;
	}

	// The pawn's own up (local gravity), never world Z
	FVector Up = Mover->GetUpDirection();
	if (!Up.Normalize())
	{
		Up = FVector::UpVector;
	}

	float HalfHeight = 0.f;
	float Radius = 0.f;
	if (const UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(Root))
	{
		HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		Radius = Capsule->GetScaledCapsuleRadius();
	}

	const FTransform Presented = GetPresentedRoot(*Mover);

	OutState = FGSTN_DepthSubjectState();
	OutState.Up = Up;
	OutState.Feet = Presented.GetLocation() - Up * HalfHeight;
	if (HalfHeight > 0.f)
	{
		OutState.TopOffset = HalfHeight * 2.f;
	}
	if (Radius > 0.f)
	{
		OutState.FootRadius = Radius;
	}
	OutState.Velocity = Mover->GetVelocity();

	if (const UCharacterMoverComponent* Character = Cast<UCharacterMoverComponent>(Mover))
	{
		OutState.bAirborne = Character->IsAirborne();
		OutState.bGrounded = Character->IsOnGround();
	}
	else
	{
		OutState.bAirborne = FMath::Abs(FVector::DotProduct(OutState.Velocity, Up)) > AirborneSpeed;
		OutState.bGrounded = !OutState.bAirborne;
	}
	if (OutState.bGrounded)
	{
		UPrimitiveComponent* Base = Mover->GetMovementBase();
		OutState.BaseComponent = Base;
		OutState.bBaseMoves = Base && Base->Mobility == EComponentMobility::Movable;
	}
	return true;
}
