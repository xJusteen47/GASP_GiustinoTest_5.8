// Spin and drill, pure part (no GAS, no Network Prediction, no Mover).

#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "GSTN_SpinDrillTypes.generated.h"

/**
 * Tuning groups of the spin and drill (spin-drill.md 6, with the owner answers of 13b). Every number the code needs between the
 * abilities lives here; frame data of a single ability (hitboxes, montage, cancel windows) stays in that ability's timeline.
 * UGSTN_SpinDrillTuning (GSTNSpinDrillGAS) groups these structs into one asset referenced by the kit.
 *
 * Simulation rule: the simulation reads these values copied into plain fields, never through a UObject at tick time. The only
 * object reference (the wobble curve) is presentation and is sampled once outside the simulation (UGSTN_DrillMath).
 */

/** Events that give the air spin back (spin-drill.md 6 "RefreshOn"). Several may happen on one frame. */
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EGSTN_AirSpinRefresh : uint8
{
	None = 0 UMETA(Hidden),

	/** Touching walkable ground */
	Land = 1 << 0,

	/** Starting a wall slide or wall contact */
	Wall = 1 << 1,

	/** Being launched by a trampoline surface */
	Trampoline = 1 << 2,

	/** The drill's own launch out of a target (when the launch tuning allows it) or another launch */
	Launch = 1 << 3,

	/** Being hit */
	Hit = 1 << 4,
};
ENUM_CLASS_FLAGS(EGSTN_AirSpinRefresh);

/** Direction of the dive (spin-drill.md 6, 14 SD.6: gravity only in v1) */
UENUM(BlueprintType)
enum class EGSTN_DrillDiveDirection : uint8
{
	/** Along the entity's own gravity, whatever its direction */
	Gravity,

	/** Along the character's facing (later) */
	Facing,

	/** Along the stick (later) */
	Stick,
};

/** Direction of the drill launch out of a target */
UENUM(BlueprintType)
enum class EGSTN_DrillLaunchDirection : uint8
{
	/** Away from the target, along the surface normal at the latch point */
	SurfaceNormal,

	/** Against the entity's gravity */
	GravityUp,
};

/** Air spin: the small hop and the low gravity while spinning in the air */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLCORE_API FGSTN_AirSpinTuning
{
	GENERATED_BODY()

	/** Speed of the hop added when the air spin starts (momentum kept) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|AirSpin", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float HopSpeed = 450.f;

	/**
	 * True (Sunshine): a falling character first stops falling, then rises at HopSpeed, so the spin always lifts. False: the hop is added
	 * to the speed along gravity-up, so a fast fall only slows down. The speed across gravity is kept either way
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|AirSpin")
	bool bHopCancelsFall = true;

	/** Gravity multiplier during the air spin */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|AirSpin", meta = (ClampMin = "0", ClampMax = "2"))
	float SpinGravityScale = 0.25f;

	/** Fall speed cap multiplier during the air spin */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|AirSpin", meta = (ClampMin = "0", ClampMax = "2"))
	float SpinMaxFallSpeedScale = 0.4f;

	/** Frames the low gravity outlives the spin timeline; 0 = only during the spin (14 SD.3) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|AirSpin", meta = (ClampMin = "0"))
	int32 LowGravityExtraFrames = 0;

	/**
	 * Owner 2026-11-30: a spin in the air (the air spin, and the spin jump) keeps spinning, with its low gravity, until the character lands or
	 * another move starts, instead of ending with its timeline (air spin) or its float window (spin jump, SpinJumpFrames). Off = the old
	 * lengths. The spin's hitbox still belongs to its timeline only
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|AirSpin")
	bool bAirSpinLastsUntilLanding = true;

	/** Air spins allowed per airtime */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|AirSpin", meta = (ClampMin = "0", ClampMax = "3"))
	int32 UsesPerAirtime = 1;

	/** Events that give the air spins back (EGSTN_AirSpinRefresh flags) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|AirSpin", meta = (Bitmask, BitmaskEnum = "/Script/GSTNSpinDrillCore.EGSTN_AirSpinRefresh"))
	int32 RefreshOn = static_cast<int32>(EGSTN_AirSpinRefresh::Land | EGSTN_AirSpinRefresh::Wall | EGSTN_AirSpinRefresh::Trampoline | EGSTN_AirSpinRefresh::Launch);

	/**
	 * Spin jump (3D World / Galaxy, owner 2026-11-28): a ground jump taken while a ground spin runs keeps the spin going in the air and gives
	 * it the air spin's low gravity (SpinGravityScale, SpinMaxFallSpeedScale) once the jump stops rising, so the descent floats. Ends on the
	 * landing, when SpinJumpFrames of float have passed since the apex, or when another move starts
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|SpinJump")
	bool bSpinJump = true;

	/** Frames of float from the jump's apex (from the take-off when bSpinJumpFloatsWhileRising); the rise itself does not count. Unused while bAirSpinLastsUntilLanding is on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|SpinJump", meta = (EditCondition = "bSpinJump", ClampMin = "1", ClampMax = "600"))
	int32 SpinJumpFrames = 75;

	/** The low gravity also applies while the spin jump rises (a much higher jump); off = the jump keeps its own height and only the descent floats */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|SpinJump", meta = (EditCondition = "bSpinJump"))
	bool bSpinJumpFloatsWhileRising = false;

	/**
	 * Owner 2026-12-01 (playtest: the jump came just after the ground spin): a ground jump that starts within this many frames after a ground
	 * spin ran to its end still becomes a spin jump, in the same sense. 0 = only a jump during the spin
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|SpinJump", meta = (EditCondition = "bSpinJump", ClampMin = "0", ClampMax = "60"))
	int32 SpinJumpGraceFrames = 12;

	/** The spin jump counts as the air spin of the airtime (no air spin hop after it until the air spins come back) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|SpinJump", meta = (EditCondition = "bSpinJump"))
	bool bSpinJumpSpendsAirSpin = false;
};

/**
 * Ground spin (owner 2026-12-01: "aumentare il tempo in cui a terra si è nello stato di spin dopo aver fatto un giro"). The ground spin's timeline
 * keeps its frame data (ring, cancel windows); after it runs out on its own the spin state is held for HoldFrames more: Combat.State.Spinning stays
 * on, the body keeps its procedural spin, and the drill, the spin jump and the opposite-spin cancel still come out of it. Another rotation in the
 * same sense starts a new spin, so the spin lasts as long as the stick keeps turning
 */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLCORE_API FGSTN_GroundSpinTuning
{
	GENERATED_BODY()

	/** Frames the spin state outlives the ground spin's timeline (30 frames). The hitbox does not: it belongs to the timeline. 0 = the old length */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|GroundSpin", meta = (ClampMin = "0", ClampMax = "600", ForceUnits = "Frames"))
	int32 HoldFrames = 24;
};

/**
 * How the stick starts a spin (owner 2026-12-01: "quanti giri o gradi di stick nell'editor"). Written over the GSTNInput Spin condition of every
 * Command.Movement.Spin.* binding of the kit when its loadout is compiled (the same table on every machine), so changing it needs no kit edit.
 * The keyboard roll (A-S-D / D-S-A) is not a rotation and keeps its three keys. The grab spin has its own pair in the GSTN Link settings
 */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLCORE_API FGSTN_SpinInputTuning
{
	GENERATED_BODY()

	/** Degrees the stick must turn to start a spin: 360 = one full turn, 720 = two, 270 = three quarters */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Input", meta = (ClampMin = "45", ClampMax = "720", ForceUnits = "deg"))
	float StickDegrees = 360.f;

	/** Frames allowed for the whole rotation (60 per second): a slower turn does not count */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Input", meta = (ClampMin = "1", ClampMax = "240", ForceUnits = "Frames"))
	int32 StickMaxFrames = 30;
};

/** Opposite-spin cancel (spin-drill.md 7.3) */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLCORE_API FGSTN_SpinCancelTuning
{
	GENERATED_BODY()

	/** First frame of the spin from which the opposite rotation cancels it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Cancel", meta = (ClampMin = "0"))
	int32 CancelFromFrame = 6;

	/** Recovery frames of the cancel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Cancel", meta = (ClampMin = "0"))
	int32 CancelRecoveryFrames = 8;
};

/** Dive: the plunge before a latch (spin-drill.md 7.4, 13b: lateral steering) */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLCORE_API FGSTN_DiveTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Dive")
	EGSTN_DrillDiveDirection DiveDirection = EGSTN_DrillDiveDirection::Gravity;

	/** Speed along the dive direction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Dive", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float PlungeSpeed = 1800.f;

	/** Lateral steering, on the plane normal to the dive direction, as a fraction of PlungeSpeed at full stick (13b: 15 %) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Dive", meta = (ClampMin = "0", ClampMax = "1"))
	float SteerFraction = 0.15f;

	/** Frames of dive before the tip may latch (no latch on the frame the dive starts) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Dive", meta = (ClampMin = "0"))
	int32 MinDiveFramesBeforeLatch = 2;

	/** Landing lag when the dive reaches plain ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Dive", meta = (ClampMin = "0"))
	int32 GroundLagFrames = 18;

	/** Speed of the bounce off a hittable but not drillable target, against the dive direction (spin-drill.md 7.6) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Dive", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float BounceSpeed = 700.f;
};

/** Bore: latched on a target (spin-drill.md 7.4 with 13b: no MinBoreFramesForLaunch, early release = hop out, jump boost) */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLCORE_API FGSTN_BoreTuning
{
	GENERATED_BODY()

	/** Frames of the seat, no damage, wobble plays; scaled by the target's SeatFramesScale */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Bore", meta = (ClampMin = "0"))
	int32 SeatFrames = 12;

	/** Frames between two hits on the latched target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Bore", meta = (ClampMin = "1"))
	int32 RehitIntervalFrames = 6;

	/** Longest bore, counted from the latch; the target may override it (FGSTN_DrillTargetResponse::MaxBoreFramesOverride) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Bore", meta = (ClampMin = "1"))
	int32 MaxBoreFrames = 90;

	/** Speed of the small hop out on an early release, or at the maximum time without a jump input (13b) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Bore", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float DetachPopSpeed = 400.f;

	/** Frames before the exit frame in which a jump press or hold turns the exit into the high jump (13b) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Bore", meta = (ClampMin = "0"))
	int32 JumpBoostWindowFrames = 8;

	/** How deep the tip sits in the target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Bore", meta = (ClampMin = "0", ForceUnits = "cm"))
	float LatchDepthCm = 10.f;

	/** Keep plunging when the target breaks instead of the final jump (14 SD.7) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Bore")
	bool bContinueThroughDestroyed = false;
};

/** Launch: the high jump out of a target */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLCORE_API FGSTN_DrillLaunchTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Launch", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float LaunchSpeed = 1400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Launch")
	EGSTN_DrillLaunchDirection LaunchDirection = EGSTN_DrillLaunchDirection::SurfaceNormal;

	/** The launch gives the air spins back (it raises EGSTN_AirSpinRefresh::Launch) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Launch")
	bool bRefreshAirSpin = true;
};

/** Wobble of the drill while it seats (presentation, spin-drill.md 9) */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLCORE_API FGSTN_DrillWobbleTuning
{
	GENERATED_BODY()

	/** Amplitude over the seat, both axes normalised to 0..1; sampled once into an array (UGSTN_DrillMath::SampleWobbleCurve). None = linear decay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Wobble")
	TSoftObjectPtr<UCurveFloat> WobbleCurve;

	/** Tilt of the drill at full amplitude */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Wobble", meta = (ClampMin = "0", ClampMax = "45", ForceUnits = "deg"))
	float MaxWobbleDegrees = 12.f;

	/** Turns per second of the tilt around the drill axis */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Wobble", meta = (ClampMin = "0", ForceUnits = "Hz"))
	float PrecessionHz = 3.f;

	/** Visual spin of the mesh, turns per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SpinDrill|Wobble", meta = (ClampMin = "0", ForceUnits = "Hz"))
	float VisualSpinRps = 6.f;
};
