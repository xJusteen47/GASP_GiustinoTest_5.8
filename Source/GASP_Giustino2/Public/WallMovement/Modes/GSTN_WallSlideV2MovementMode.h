// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "WallMovement/GSTN_WallControlTypes.h"
#include "WallMovement/Modes/GSTN_WallTraverseModeBase.h"
#include "GSTN_WallSlideV2MovementMode.generated.h"

/**
 * Wall slide v2 (wall-slide-v2.md 6): keeps the momentum it is grabbed with, has little control of its own (Mario style) and a great
 * capacity to brake. Built on UGSTN_WallTraverseModeBase, so the capsule never rotates and the character moves on a proxy plane;
 * this class only supplies the control model: ComputeWallVelocity is UGSTN_WallControlUtils::StepSlideVelocity, fed with the stick
 * on the plane (H, V) and the brake decision (FGSTN_WallBrakeInput).
 *
 * Inclined walls and overhangs: the accepted surfaces are 45 to 120 degrees between their normal and gravity-up (MinSurfaceAngle / MaxSurfaceAngle,
 * the same range as the entry transition). The capsule stays upright whatever the wall, "down the wall" is gravity projected on the proxy plane,
 * so an inclined wall pulls and slides in proportion to sin(angle from the horizontal) (Control.SlopeTerminalScaling), the adhesion keeps the
 * capsule at WallGap by its lower or upper hemisphere, and corners and bumps are measured against the wall's own normal.
 *
 * Runs next to the legacy UGSTN_WallSlideMovementMode, which is untouched: register this one as "WallSlidingV2" on the Mover
 * component and pick which one the Falling entry transition targets (Tools/GAS/setup_wall_slide_modes.py --use v2|legacy).
 */
UCLASS(Blueprintable, BlueprintType)
class GASP_GIUSTINO2_API UGSTN_WallSlideV2MovementMode : public UGSTN_WallTraverseModeBase
{
	GENERATED_BODY()

	friend struct FGSTN_WallTraverseTestAccess;

public:
	UGSTN_WallSlideV2MovementMode(const FObjectInitializer& ObjectInitializer);

	/**
	 * Momentum in, horizontal drag and control, gravity toward a terminal speed, braking. See FGSTN_WallSlideControlSettings.
	 * Only for a pawn without a locomotion profile: a kit's pawn uses its profile's Wall > Wall Slide (BP_Locomotion_*, owner 2026-12-01)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Control")
	FGSTN_WallSlideControlSettings Control;

	/** Which input brakes the vertical slide: stick against the motion / stick up / a held Mover tag (dedicated button). Same rule as Control: the profile's Wall Brake wins */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Control")
	FGSTN_WallBrakeInput Brake;

	/** The slide control this tick: the pawn's locomotion profile (UGSTN_LocomotionProfile::WallSlide) when it has one with Wall From Profile on, else Control */
	FGSTN_WallSlideControlSettings GetControlSettings() const;

	/** The brake input this tick: the profile's WallBrake, else Brake */
	FGSTN_WallBrakeInput GetBrakeInput() const;

	/** Arrival velocity turned onto the plane keeping its length times Control.EntrySpeedKeep, clamped to Control.MaxEntrySpeed */
	virtual FVector ComputeEntryVelocity(const FVector& InVelocity, const FVector& WallNormal) const override;

protected:
	/**
	 * The camera-relative mapping of the controlled mode, minus the trap that froze the slide: a stick that mostly pushes into the wall
	 * has no vertical part (facing the wall, "forward" is into it, not up it, and it would read as the brake). The into-wall component is
	 * otherwise ignored; Control.HoldTowardWallTerminalScale can turn it into a slower slide
	 */
	virtual FVector MapMoveIntentToWall(const FCharacterDefaultInputs& Inputs, const FVector& MoveIntent, const FGSTN_WallMovementPlane& Plane) const override;

	/** The corner caps are fractions of Control.TerminalDownSpeed */
	virtual float GetEdgeReferenceSpeed() const override;

	/**
	 * StepSlideVelocity on the plane (H = horizontal along the wall, V = along the gravity tangent, up positive). Gravity along the
	 * wall comes from the Mover component when there is one, so slanted walls slide slower and any gravity direction works
	 */
	virtual FVector ComputeWallVelocity(const FMoverTickStartData& StartState, const FGSTN_WallMovementPlane& Plane, const FVector& WallIntent, float DeltaSeconds) const override;

	/** The profile's WallJump (speeds, squat, coyote) when the pawn has a profile with Wall From Profile on, else the base's (no squat, no coyote) */
	virtual FGSTN_WallJumpTuning GetWallJumpTuning() const override;
};
