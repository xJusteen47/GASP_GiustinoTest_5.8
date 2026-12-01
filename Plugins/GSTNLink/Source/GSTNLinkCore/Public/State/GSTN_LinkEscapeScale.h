// Links, pure core: how fast a grabbed entity's escape timer runs, from its grabber's tags.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

/**
 * The escape timer's speed while the grabber carries a tag (owner 2026-12-01, option A "the timer stops while you aim"): other plugins register
 * "grabber tag -> time scale" pairs under their own source name (GSTNHeld: Combat.Held.AimingEnemy -> its tuning's value, 0 = stopped), so
 * GSTNLink names no tag of theirs. The grabber's snapshot extension carries the scale of the end of the previous frame quantised to a byte
 * (QuantizedFor); the grabbed side's link tick pushes its Body EndFrame later by the frames the scale takes away (DelayFrames), a whole frame
 * at a time and from the frame number alone, so a resimulated frame delays exactly as the first simulation did. Scale 1 (255) = untouched.
 *
 * Registration is startup content (identical on every machine), never state.
 */
struct GSTNLINKCORE_API FGSTN_LinkEscapeScale
{
	/** The quantised "no change" scale */
	static constexpr uint8 NormalQ = 255;

	/** Registers (or replaces) Source's scale for grabbers carrying Tag; Scale is clamped to 0..1 */
	static void Set(FName Source, const FGameplayTag& Tag, float Scale);

	/** Forgets every pair Source registered */
	static void Clear(FName Source);

	/** The slowest scale among the registered tags that Tags holds, quantised (0 = stopped, 255 = normal); 255 when none */
	static uint8 QuantizedFor(const FGameplayTagContainer& Tags);

	/** A scale (0..1) as the byte the snapshot carries */
	static uint8 Quantize(float Scale);

	/**
	 * Frames to add to the escape frame on Frame for a quantised scale: 1 every frame at 0, never at 255, and in between the frames where the
	 * running total floor(Frame * (255 - ScaleQ) / 255) steps up (a deterministic spread, no remainder state)
	 */
	static int32 DelayFrames(uint8 ScaleQ, int32 Frame);
};
