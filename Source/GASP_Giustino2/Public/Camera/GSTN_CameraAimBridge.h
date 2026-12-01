// The ADS bridge (owner 2026-12-01: the camera stays steady over one shoulder in ADS instead of doing strange things; the right shoulder by default). Joins the
// two aim systems that never talked: the precision reticle of GSTNCombatNP (the right stick click, and a held throw that holds the reticle on)
// and the over-the-shoulder mode of GSTNCamera (Camera.Request.Aim). Before it, nothing told the camera an aim was on: the reticle drew over the
// platforming Free camera (dead zone, look ahead, fall pitch) and a held throw's AimViewRequestTags were read by no one.
//
// Local and presentation only, like both ends: the camera tags are read by the local camera, and the aim it hands the player input source is
// the converged aim of the shoulder view (the point under the crosshair, seen from the character), which then travels in the predicted command
// like the stick does (IGSTN_CommandAimProvider). The simulation never reads this component.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GSTN_CameraRuntimeTypes.h"
#include "Sources/GSTN_InputSource.h"
#include "GSTN_CameraAimBridge.generated.h"

class UGSTN_CameraComponent;
class UGSTN_PrecisionAimComponent;

UCLASS(ClassGroup = (GSTN), meta = (BlueprintSpawnableComponent, DisplayName = "GSTN Camera Aim Bridge (ADS)"))
class GASP_GIUSTINO2_API UGSTN_CameraAimBridgeComponent : public UActorComponent, public IGSTN_CameraTagSource, public IGSTN_CommandAimProvider
{
	GENERATED_BODY()

public:
	UGSTN_CameraAimBridgeComponent();

	/** The reticle toggle (the right stick click) is the ADS: the camera goes over the shoulder while it is on. Off = only a held throw does */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Aim")
	bool bShoulderViewWithReticle = true;

	/**
	 * While the reticle shows, the command carries the converged aim of the shoulder view (or the control rotation outside it), even when the
	 * input config does not send the camera aim: what the reticle marks is where an aimed throw or shot goes
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Aim")
	bool bSendAimWhileReticleShown = true;

	/** Height above the actor location the converged aim starts from (the hands of a thrower, roughly) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Aim", meta = (ForceUnits = "cm"))
	float AimOriginUpCm = 40.f;

	/**
	 * The camera tags of an aim (pure, for the tests and the pawn rig): Camera.Request.Aim while the player's reticle is on (and the setting
	 * asks for it), plus the view tags a move asks for while it holds the reticle on (a held throw over the shoulder)
	 */
	static void BuildAimCameraTags(bool bReticleToggledOn, bool bShoulderWithReticle, const FGameplayTagContainer& MoveViewTags, FGameplayTagContainer& OutTags);

	/** The same, read from an actor's precision aim component (nothing when it has none) */
	static void GatherAimCameraTags(const AActor* Owner, bool bShoulderWithReticle, FGameplayTagContainer& OutTags);

	/** Adds one to Owner when it has none (transient, local): the playtest camera and the pawn rig call it next to the GSTN camera */
	static UGSTN_CameraAimBridgeComponent* EnsureOn(AActor& Owner);

	/** The aim from Origin through the crosshair point (pure, for the tests); Fallback when the two are too close to give a direction */
	static FRotator ConvergedAim(const FVector& Origin, const FVector& CrosshairPoint, const FRotator& Fallback);

	// IGSTN_CameraTagSource
	virtual void GetCameraTags_Implementation(FGameplayTagContainer& OutTags) const override;
	// IGSTN_CommandAimProvider
	virtual bool GetCommandAim(FRotator& OutAim) const override;

private:
	const UGSTN_PrecisionAimComponent* FindPrecisionAim() const;
	const UGSTN_CameraComponent* FindCamera() const;

	mutable TWeakObjectPtr<const UGSTN_PrecisionAimComponent> CachedPrecisionAim;
	mutable TWeakObjectPtr<const UGSTN_CameraComponent> CachedCamera;
};
