// Combat simulation (GAS-NPP fork): Mover's falling mode whose start-of-fall floor snap runs only on the frame the pawn leaves the ground,
// with the air forgiveness of the platformer (corner and ledge correction).

#pragma once

#include "CoreMinimal.h"
#include "DefaultMovementSet/Modes/FallingMode.h"
#include "GSTN_FallingMode.generated.h"

struct FGSTN_CombatTimelineData;

/** When Mover's start-of-fall floor snap may run (UGSTN_FallingMode) */
UENUM(BlueprintType)
enum class EGSTN_FallStartSnap : uint8
{
	/** Mover's own rule: every frame that starts with an exactly zero vertical speed */
	Stock,
	/** Not while the running move has an attack hitbox active (owner 2026-11-25 first choice, PR 57) */
	NotWhileHitboxActive,
	/**
	 * Only on the first airborne frame, i.e. when the previous frame ended on the ground (walking off a step, what the snap exists for). Any
	 * later frame never snaps, whatever left the speed at zero: a hitstop with or without a hitbox (armor, the victim), the SDI freeze, a grab
	 * release, an air stall, a wind that balances gravity (owner 2026-11-26)
	 */
	FirstAirFrameOnly
};

/**
 * Air forgiveness of UGSTN_FallingMode (owner 2026-11-29, platformer forgiveness list, choice B). Both look at the move Mover is about to make
 * this frame (the proposed velocity times the step) with one sweep of the real capsule, and when it would hit, move the capsule a few
 * centimetres BEFORE the parent's move so that the hit does not happen:
 *  - corner correction: rising, the head clips the edge of a ceiling (the hit normal points down and has a sideways part): the capsule is
 *    nudged sideways, away from the edge, by the smallest step that frees this frame's rise, at most CornerMaxNudge;
 *  - ledge correction: the capsule runs into the face of a ledge whose walkable top is at most LedgeMaxPop above the capsule's bottom: it is
 *    lifted just above that top, and the parent's move carries it onto the ledge (and lands it there when it is falling).
 * The nudge is a swept move outside the parent's movement record, so the velocity Mover keeps is the proposed one: a corrected jump keeps its
 * rising speed. Never against pawns, never during a knocked flight (a wall or ceiling bounce must still hit). Deterministic: the start
 * location, the proposed move and the collision scene decide, every query goes through FGSTN_SimQuery, the candidates are tried in a fixed
 * order, and nothing is kept between frames
 */
USTRUCT(BlueprintType)
struct GSTNCOMBATNP_API FGSTN_AirNudgeSettings
{
	GENERATED_BODY()

	/** Corner correction: a rising head that clips a ceiling edge slides past it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mover|Forgiveness")
	bool bCornerCorrection = true;

	/** Farthest sideways nudge, cm. Larger edges are bonked as before */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mover|Forgiveness", meta = (EditCondition = "bCornerCorrection", ClampMin = "0", ClampMax = "100", ForceUnits = "cm"))
	float CornerMaxNudge = 14.f;

	/** Least speed along up for the corner correction, cm/s (a jump near its apex barely touching a ceiling is left alone) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mover|Forgiveness", meta = (EditCondition = "bCornerCorrection", ClampMin = "0", ForceUnits = "cm/s"))
	float CornerMinUpSpeed = 50.f;

	/** Ledge correction: feet that barely miss a ledge are popped up onto it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mover|Forgiveness")
	bool bLedgeCorrection = true;

	/** Highest ledge top above the capsule's bottom that is popped onto, cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mover|Forgiveness", meta = (EditCondition = "bLedgeCorrection", ClampMin = "0", ClampMax = "100", ForceUnits = "cm"))
	float LedgeMaxPop = 25.f;

	/** How far past the hit face the ledge top is looked for, cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mover|Forgiveness", meta = (EditCondition = "bLedgeCorrection", ClampMin = "0.5", ClampMax = "20", ForceUnits = "cm"))
	float LedgeInset = 3.f;

	/** Step of the corner search and minimum probe length, cm: smaller = tighter nudges, more sweeps on the frame of a bonk */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mover|Forgiveness", meta = (ClampMin = "0.5", ClampMax = "10", ForceUnits = "cm"))
	float NudgeStep = 2.f;

	/** Leave knocked flights alone (the combat jump state's bKnocked): a launched victim bounces on what it hits */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mover|Forgiveness")
	bool bSkipWhileKnocked = true;
};

/**
 * Mover's falling mode, extended (owner 2026-11-25, dropkick "goes into the tech bounce too early, even when it seems it should not"; owner
 * chose extending the class over editing the Mover fork). GASP's BP_MovementMode_Falling is reparented onto it
 * (Tools/GAS/setup_gstn_falling_mode.py), so its GenerateMove override (the turn) stays as it is.
 *
 * Why: UFallingMode::SimulationTick has a "just starting to fall" case: when the vertical speed at the start of the frame is EXACTLY zero and
 * the move goes down, it looks for a walkable floor up to FloorSweepDistance (40 cm) under the capsule and, if it finds one, puts the pawn on it
 * and lands it on that frame, with no real contact. It exists for walking off a small step. In combat the vertical speed is exactly zero after
 * every hitstop (FGSTN_LayeredMove_Freeze overrides it to zero) and at a held apex: an aerial that hits near the ground landed on the first
 * frame after its hitstop, up to 40 cm above the floor, and the dropkick's KnockdownOnLanding window downed its user at once.
 *
 * What (FallStartSnap, default FirstAirFrameOnly since owner 2026-11-26: "with super armor and hitstop, or wind from below, we would still
 * snap"): when the snap must be blocked on the frame, a start speed of exactly zero along up is handed to the parent as StartNudgeSpeed downward
 * instead, so that case does not run and the pawn lands only on a real contact (the swept move's hit). FirstAirFrameOnly blocks it on every
 * frame but the first airborne one (previous frame ended with Mover.IsOnGround, read as the body capsule modifier reads it); NotWhileHitboxActive
 * only while the running move has an attack hitbox (UGSTN_CombatSimComponent::ReadEvaluatedTimeline). Only the copy of the start state the
 * parent reads changes: nothing is written to the sync state, the location is untouched (the parent's move uses the proposed velocity, not the
 * start one). Deterministic: the gates are simulation data every machine reads the same way
 */
UCLASS(Blueprintable, BlueprintType)
class GSTNCOMBATNP_API UGSTN_FallingMode : public UFallingMode
{
	GENERATED_BODY()

public:
	/** When Mover's start-of-fall floor snap may run */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mover|Combat")
	EGSTN_FallStartSnap FallStartSnap = EGSTN_FallStartSnap::FirstAirFrameOnly;

	/**
	 * Downward start speed handed to the parent in place of an exact zero (only to get past its IsNearlyZero test, 1e-4): tiny, it moves
	 * nothing (the parent integrates the proposed velocity)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mover|Combat", meta = (ClampMin = "0.001", ForceUnits = "cm/s", EditCondition = "FallStartSnap != EGSTN_FallStartSnap::Stock"))
	float StartNudgeSpeed = 0.01f;

	/** Corner and ledge correction (FGSTN_AirNudgeSettings), run before the parent's move on every airborne frame */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mover|Forgiveness", meta = (ShowOnlyInnerProperties))
	FGSTN_AirNudgeSettings AirNudges;

	virtual void SimulationTick_Implementation(const FSimulationTickParams& Params, FMoverTickEndData& OutputState) override;

	/**
	 * The smallest distance Step, 2 Step, ... up to MaxDistance (the last one clamped to it) for which IsClear holds, or -1 when none does.
	 * Fixed order, so every machine picks the same one. Pure, for the tests
	 */
	static float FindNudgeDistance(float MaxDistance, float Step, TFunctionRef<bool(float)> IsClear);

	/** A hit the head makes on a ceiling: its normal points down (along -Up) by more than MinDownDot. Pure, for the tests */
	static bool IsCeilingHit(const FVector& Normal, const FVector& Up, float MinDownDot = 0.05f);

	/**
	 * The direction to nudge a head off a ceiling edge: the hit normal's part across Up, normalised (away from the edge). Zero when that part
	 * is too small to tell a side (the axis is under a flat ceiling: a real bonk). Pure, for the tests
	 */
	static FVector CornerNudgeDirection(const FVector& Normal, const FVector& Up);

	/** A face the capsule runs into, not a floor or a ceiling: |Normal . Up| below MaxAbsUpDot. Pure, for the tests */
	static bool IsLedgeFace(const FVector& Normal, const FVector& Up, float MaxAbsUpDot = 0.7f);

	/**
	 * How far to lift the capsule so its bottom (CapsuleBottom) clears a ledge top found at TopPoint: the height of the top above the bottom
	 * plus Skin, or -1 when the top is not above the bottom or more than MaxPop above it. Pure, for the tests
	 */
	static float LedgeLift(const FVector& CapsuleBottom, const FVector& TopPoint, const FVector& Up, float MaxPop, float Skin = 1.f);

protected:
	/** Runs the corner and ledge correction for this frame; moves the updated component only when one applies */
	void ApplyAirNudges(const FSimulationTickParams& Params) const;

	/**
	 * Whether the snap must be blocked on this frame. bPreviousFrameGrounded: the last finished frame ended on the ground (Mover.IsOnGround, as
	 * the body capsule modifier reads it); bHitboxActive: the running move has an attack hitbox on the frame. Pure, for the tests
	 */
	static bool ShouldBlockSnap(EGSTN_FallStartSnap Policy, bool bPreviousFrameGrounded, bool bHitboxActive);

	/** Whether Data has an attack hitbox track (not a hurtbox track) holding Frame. False for null Data or INDEX_NONE. Pure, for the tests */
	static bool IsAttackHitboxActive(const FGSTN_CombatTimelineData* Data, int32 Frame);

	/**
	 * The start velocity the parent should read: Velocity with its component along Up replaced by -NudgeSpeed when that component is nearly zero
	 * (the parent's own test), else Velocity unchanged. Pure, for the tests
	 */
	static FVector NudgeStartVelocity(const FVector& Velocity, const FVector& Up, float NudgeSpeed);
};
