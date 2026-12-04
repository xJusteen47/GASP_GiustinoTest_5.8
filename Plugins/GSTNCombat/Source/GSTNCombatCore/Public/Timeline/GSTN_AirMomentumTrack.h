// Pure combat logic (no GAS, no Network Prediction).

#pragma once

#include "CoreMinimal.h"
#include "Movement/GSTN_AirMomentumTypes.h"
#include "Timeline/GSTN_TimelineTypes.h"
#include "GSTN_AirMomentumTrack.generated.h"

/** When an Air Momentum track applies, against the move's Charge Hold (FGSTN_TimelineTrack_ChargeHold) */
UENUM(BlueprintType)
enum class EGSTN_AirMomentumChargeFilter : uint8
{
	/** Whenever the window is open, charge or not */
	Always,
	/** Only while the move stands on its Charge Hold frame with the button held (the charge): a tap through the window gets nothing */
	WhileCharging,
	/** Only when the move is not charging: the attack itself, or the window of a tap */
	NotCharging
};

/**
 * Air Momentum (owner 2026-12-04: "during aerial attacks, and during the charge and on its release, change the air control, the acceleration, the
 * momentum carry and the gravity, so the player can position better"). While the window [StartFrame, EndFrame) is open and the character is
 * airborne, the kit's air values (the locomotion profile's air momentum model, FGSTN_AirMomentumTuning, and the jump gravity) are scaled by the
 * fields below. Per move and per phase: the track lives on the timeline, so a move asset's variant and each of its phases carry their own.
 *
 * Charge and release separately: the When filter tells the charge (the move standing on its Charge Hold frame, button held) from the rest. A
 * window on the hold frame with When = WhileCharging is the charge only; a window that starts on the frame after the hold frame is the release
 * (its EntryMomentumScale is the momentum kept on release). Overlapping live windows multiply.
 *
 * What needs what: AirControlScale and the gravity work with every kit that has run stages (the gravity also needs the kit's jump stats, the
 * phases of FGSTN_JumpLogic); the accelerations, the inertia, the top speed and the entry momentum need the air momentum model (the profile's
 * Inertia Style not Mover (Legacy)). A layered move that overrides the velocity (a movement track, a launch) owns its frames as before.
 *
 * Simulation data only: what is live is a pure function of the timeline frame the combat tick evaluated and its charge counter (synced state);
 * the entry is remembered in the run state (FGSTN_RunStageState::AirEntryMask), so a rollback replays the same momentum. A track of no known kind:
 * the player ignores it, the Mover adapter reads it by struct.
 */
USTRUCT(BlueprintType, meta = (DisplayName = "Air Momentum"))
struct GSTNCOMBATCORE_API FGSTN_TimelineTrack_AirMomentum : public FGSTN_TimelineTrack
{
	GENERATED_BODY()

	/** Charge, release/attack, or both */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum")
	EGSTN_AirMomentumChargeFilter When = EGSTN_AirMomentumChargeFilter::Always;

	/** Multiplies the frame's air control (stat x stage scale, or the movement track's AirControlOverride); the result is clamped to 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Control", meta = (ClampMin = "0", ClampMax = "4"))
	float AirControlScale = 1.f;

	/** Multiplies the player channel's acceleration toward the stick, forward and sideways (AirAcceleration, AirAccelerationSide). Above 1 = snappier steering */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Control", meta = (ClampMin = "0", ClampMax = "4"))
	float AccelerationScale = 1.f;

	/** Multiplies the brake with the stick against the drift (AirBrake) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Control", meta = (ClampMin = "0", ClampMax = "4"))
	float BrakeScale = 1.f;

	/** Multiplies the air top speed the stick can reach (the player channel's cap: the takeoff cap or the walking speed) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Control", meta = (ClampMin = "0", ClampMax = "4"))
	float TopSpeedScale = 1.f;

	/**
	 * Inertia: multiplies the deceleration of the drift with the stick neutral (the style's neutral deceleration) and of a drift over the cap.
	 * Below 1 = the drift carries (Mario), 0 = it never fades; above 1 = it stops sooner (Astro)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Momentum", meta = (ClampMin = "0", ClampMax = "8"))
	float NeutralDecelerationScale = 1.f;

	/**
	 * Momentum carry on entry: the horizontal drift (the player channel; a knockback's push is never touched) is multiplied by this once, on the first
	 * air frame inside the window. 0 = stop in place (a charge that freezes the drift), 1 = keep it all, above 1 = a push along it
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Momentum", meta = (ClampMin = "0", ClampMax = "3"))
	float EntryMomentumScale = 1.f;

	/**
	 * Vertical momentum on entry, on the same frame as EntryMomentumScale: the speed along up (a rise or a fall) is multiplied by this once.
	 * 0 = the character stops rising or falling (with a low GravityScale: a hover while charging), 1 = untouched
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Momentum", meta = (ClampMin = "0", ClampMax = "3"))
	float EntryVerticalMomentumScale = 1.f;

	/**
	 * Multiplies the jump gravity of the frame (on top of the jump phase's own scale, FGSTN_JumpLogic). Below 1 = a floatier charge, more time to
	 * place the attack; 0 = no gravity at all while the window is open
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Gravity", meta = (ClampMin = "0", ClampMax = "4"))
	float GravityScale = 1.f;

	/**
	 * Multiplies the terminal fall speed (the jump's MaxFallSpeed, or the fast fall's; nothing when the kit has none). Below 1 = the fall stops
	 * gaining speed sooner while the window is open (a fall already faster is not slowed: pair it with EntryMomentumScale or the gravity)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air Momentum|Gravity", meta = (ClampMin = "0", ClampMax = "4"))
	float MaxFallSpeedScale = 1.f;
};

/** The combined scales of the Air Momentum tracks live on one frame (all 1 = no track, or neutral tracks) */
struct GSTNCOMBATCORE_API FGSTN_AirMoveModifier
{
	float AirControl = 1.f;
	float Acceleration = 1.f;
	float Brake = 1.f;
	float TopSpeed = 1.f;
	float NeutralDeceleration = 1.f;
	float Gravity = 1.f;
	float MaxFallSpeed = 1.f;

	/** Tracks live on the frame, bit i = Data.Tracks[i] (tracks past index 31 have no bit: their entry momentum never applies) */
	uint32 LiveMask = 0;

	bool IsNeutral() const;
};

/** The rules of the Air Momentum track, pure functions for the Mover adapter and the tests */
struct GSTNCOMBATCORE_API FGSTN_AirMomentumTrackLogic
{
	/** The bit a track index has in the masks, 0 past index 31 */
	static uint32 TrackBit(int32 TrackIndex);

	/**
	 * The move is charging on timeline frame Frame: it has a Charge Hold, has stood on it at least one tick (ChargeFrames, the synced counter) and has
	 * not gone past the hold frame. The presentation's rule (FGSTN_CombatStateView::bCharging), so the glow and the momentum agree
	 */
	static bool IsCharging(const FGSTN_CombatTimelineData& Data, int32 Frame, int32 ChargeFrames);

	/** Whether Track applies on Frame given the charge */
	static bool IsLive(const FGSTN_TimelineTrack_AirMomentum& Track, int32 Frame, bool bCharging);

	/** The product of the live tracks' scales on Frame (Frame INDEX_NONE = none) */
	static FGSTN_AirMoveModifier Resolve(const FGSTN_CombatTimelineData& Data, int32 Frame, int32 ChargeFrames);

	/** The product of the EntryMomentumScale (OutVertical: EntryVerticalMomentumScale) of the tracks in Mask (1 for an empty mask) */
	static float GetEntryScale(const FGSTN_CombatTimelineData& Data, uint32 Mask, float* OutVertical = nullptr);

	/** Tuning with the modifier's accelerations, brake and neutral deceleration applied (the external channel is never changed) */
	static FGSTN_AirMomentumTuning ApplyToTuning(const FGSTN_AirMomentumTuning& Tuning, const FGSTN_AirMoveModifier& Modifier);

	/**
	 * The horizontal velocity after the entry scale: the player channel (Velocity - External) times Scale, the external push untouched.
	 * Vectors on the movement plane
	 */
	static FVector ApplyEntryScale(const FVector& Velocity, const FVector& External, float Scale);

	/** Appends one message per problem: a charge filter without a Charge Hold, a track past index 31 with an entry scale (the empty window is the generic check) */
	static void Validate(const FGSTN_CombatTimelineData& Data, const FString& Label, TArray<FString>& OutErrors);
};
