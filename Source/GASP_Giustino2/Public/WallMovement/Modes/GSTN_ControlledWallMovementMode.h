// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "WallMovement/Modes/GSTN_WallMovementModeBase.h"
#include "GSTN_ControlledWallMovementMode.generated.h"

/**
 * Player-controlled wall movement: adds to the essential wall movement
 *  - the stick mapping on the wall (InputMapping): the stick keeps its meaning around corners, see EGSTN_WallInputMapping
 *  - leaving the wall on purpose: wall jump, detach button, stick held away from the wall
 * Abstract: the vertical axis is still supplied by the subclasses.
 */
UCLASS(Abstract, Blueprintable, BlueprintType)
class GASP_GIUSTINO2_API UGSTN_ControlledWallMovementMode : public UGSTN_WallMovementModeBase
{
	GENERATED_BODY()

public:
	UGSTN_ControlledWallMovementMode(const FObjectInitializer& ObjectInitializer);

	/**
	 * Also reports Mover.Wall.JumpWindow while the wall jump is on (GetWallJumpTuning): a jump press on the wall is the wall's, so the combat
	 * jump gate does not start an air jump with it too (UGSTN_CombatSettings::AirJumpBlockingMoverTags; before 2026-12-01 one press did both)
	 */
	virtual bool HasGameplayTag(FGameplayTag TagToFind, bool bExactMatch) const override;

	/** How the stick is turned into a direction on the wall. See EGSTN_WallInputMapping */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Movement")
	EGSTN_WallInputMapping InputMapping = EGSTN_WallInputMapping::SurfaceRelative;

	/** Ways to let go of the wall on purpose */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Entry and Exit")
	FGSTN_WallDetach Detach;

	/**
	 * The wall jump. Its JumpModeName always applies; the numbers only where GetWallJumpTuning reads them from here (the slide v2 mode takes
	 * them from the pawn's locomotion profile when it has one). From here there is no squat and no coyote window, as before
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Entry and Exit")
	FGSTN_WallJump WallJump;

protected:
	/** The stick (recovered from the camera-relative world input) drives the wall frame chosen by InputMapping */
	virtual FVector MapMoveIntentToWall(const FCharacterDefaultInputs& Inputs, const FVector& MoveIntent, const FGSTN_WallMovementPlane& Plane) const override;

	/** Wall jump, then detach by button, then detach by pulling away: the first that triggers wins */
	virtual void CheckForWallExit(const FSimulationTickParams& Params, FGSTN_WallTickState& InOutState) const override;

	/**
	 * Jump pressed: launch away from the wall into WallJump.JumpModeName, or start the squat (GetWallJumpTuning().SquatFrames) and launch when
	 * it runs out. True when the tick leaves the wall or a squat is running (no other exit is checked meanwhile)
	 */
	bool TryWallJump(const FMoverTickStartData& StartState, float DeltaSeconds, FGSTN_WallTickState& InOutState) const;

	/** The launch itself: the wall jump velocity, then leave into WallJump.JumpModeName */
	void LaunchWallJump(const FGSTN_WallJumpTuning& Tuning, float DeltaSeconds, FGSTN_WallTickState& InOutState) const;

	/**
	 * The wall jump numbers, squat and coyote time of this tick. Base: WallJump's numbers, no squat, no coyote window. Read in the simulation:
	 * an override must give the same answer on every machine and in every re-simulation of a frame
	 */
	virtual FGSTN_WallJumpTuning GetWallJumpTuning() const;

	/** Leaving into the air without a wall jump opens the coyote window (FGSTN_LayeredMove_WallJumpWindow); a squat cut short jumps at once */
	virtual void OnLeaveWall(const FSimulationTickParams& Params, const FGSTN_WallTickState& State, FMoverTickEndData& OutputState) const override;

	/** Detach button held: let go into Detach.DetachModeName */
	bool TryDetachByButton(const FMoverTickStartData& StartState, float DeltaSeconds, FGSTN_WallTickState& InOutState) const;

	/** Times the stick held away from the wall, and lets go once it reaches Detach.PullAwayDelay */
	bool TryDetachByPullingAway(const FCharacterDefaultInputs& Inputs, float DeltaSeconds, FGSTN_WallTickState& InOutState) const;

	/** Whether the detach button is held (FGSTN_WallInputs, or the CharacterMover crouch intent as a fallback) */
	bool IsDetachButtonPressed(const FMoverTickStartData& StartState) const;
};
