// Wall movement: the wall jump's coyote window (owner 2026-12-01, FGSTN_WallJumpTuning::CoyoteFrames).

#pragma once

#include "CoreMinimal.h"
#include "LayeredMove.h"
#include "NativeGameplayTags.h"
#include "GSTN_LayeredMove_WallJumpWindow.generated.h"

namespace GSTNWallTags
{
	/**
	 * Reported by Mover while a jump press belongs to the wall: on a controlled wall mode with the wall jump on, and in the wall jump's coyote
	 * window (FGSTN_LayeredMove_WallJumpWindow). The combat jump gate reads it from the tracked Mover state (UGSTN_CombatSettings::
	 * AirJumpBlockingMoverTags), so the press is the wall jump and not also an air jump
	 */
	GASP_GIUSTINO2_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Mover_Wall_JumpWindow);
}

/**
 * The frames after letting go of a wall in which a jump press is still a wall jump off it (coyote time of the wall).
 *
 * Queued into the output sync state by the wall mode that is left (UGSTN_ControlledWallMovementMode::OnLeaveWall) when it leaves into the air
 * without a wall jump, so it starts on the next frame, in whatever mode follows (the falling mode). It carries the wall and the jump numbers
 * of that moment; it reads nothing outside the simulated state. Every frame it is active:
 *  - on the ground (Mover.IsOnGround) or past its duration it ends;
 *  - with a jump press in the frame's command (the combat model's logical Jump button or GASP's jump intent, the two carriers the wall
 *    mode reads), or on its first frame when bJumpPending (a wall jump squat cut short by losing the wall), it overrides the velocity with the
 *    wall jump's for that one frame and ends: no squat here, like a coyote ground jump;
 *  - otherwise it adds nothing (GenerateMove returns false) and only reports Mover.Wall.JumpWindow.
 *
 * Mixing: OverrideVelocity at priority 1, like the ledge guard; it stands aside on a hitstop frame (a freeze move is active).
 * Rollback: it lives in the sync state (queued, then active), every field is serialized.
 */
USTRUCT()
struct GASP_GIUSTINO2_API FGSTN_LayeredMove_WallJumpWindow : public FLayeredMoveBase
{
	GENERATED_BODY()

	FGSTN_LayeredMove_WallJumpWindow();
	virtual ~FGSTN_LayeredMove_WallJumpWindow() = default;

	/** Normal of the wall that was left (the jump goes away from it) */
	UPROPERTY()
	FVector WallNormal = FVector::ZeroVector;

	/** The wall jump numbers (FGSTN_WallJumpTuning) of the wall that was left */
	UPROPERTY()
	float AwaySpeed = 0.f;

	UPROPERTY()
	float UpSpeed = 0.f;

	UPROPERTY()
	float HorizontalMomentumScale = 0.f;

	/** Jump on the first frame without waiting for a press (the press was made on the wall, during the squat) */
	UPROPERTY()
	bool bJumpPending = false;

	/** Used or cancelled, waiting for the flush to remove it */
	UPROPERTY()
	bool bDone = false;

	virtual bool SupportsAsync() const override { return false; }
	virtual bool HasGameplayTag(FGameplayTag TagToFind, bool bExactMatch) const override;
	virtual bool GenerateMove(const FMoverTickStartData& StartState, const FMoverTimeStep& TimeStep, const UMoverComponent* MoverComp, UMoverBlackboard* SimBlackboard, FProposedMove& OutProposedMove) override;
	virtual FLayeredMoveBase* Clone() const override;
	virtual void NetSerialize(FArchive& Ar) override;
	virtual UScriptStruct* GetScriptStruct() const override;
	virtual FString ToSimpleString() const override;

private:
	void Finish(const FMoverTimeStep& TimeStep);
};

template<>
struct TStructOpsTypeTraits<FGSTN_LayeredMove_WallJumpWindow> : public TStructOpsTypeTraitsBase2<FGSTN_LayeredMove_WallJumpWindow>
{
	enum { WithCopy = true };
};
