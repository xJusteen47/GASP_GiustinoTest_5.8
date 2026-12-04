// Mover adapter of the depth marker. Presentation only: reads, never writes, the pawn.

#pragma once

#include "CoreMinimal.h"
#include "GSTN_DepthSubject.h"
#include "GSTN_DepthSubjectAdapter_Mover.generated.h"

class UMoverComponent;

/**
 * A pawn moved by a UMoverComponent (SandboxCharacter_Mover and its children). Wins over the Actor adapter.
 *
 * Mover simulates the root at the fixed tick (60 Hz) and, with smoothing mode VisualComponentOffset, writes the PRIMARY VISUAL component
 * every frame at BaseVisualComponentTransform * smoothed root (UMoverComponent::FinalizeSmoothingFrame, Network Prediction's
 * OnWorldPreActorTick). The adapter reads the smoothed root back from that component (visual world * base^-1), so the marker sits under
 * the character the player sees, not under the simulated root that runs up to a tick apart from it.
 * Unlike the generic GetPresentedOffset it uses Mover's own visual component and base (no "first mesh" guess, no archetype rest place:
 * the per-move capsule changes the base at run time).
 */
UCLASS()
class GSTNDEPTHMARKERMOVER_API UGSTN_DepthSubjectAdapter_Mover : public UGSTN_DepthSubjectAdapter
{
	GENERATED_BODY()

public:
	UGSTN_DepthSubjectAdapter_Mover() { Priority = 200; }

	/** Speed along Up above which a pawn whose mover is not a character mover counts as airborne */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DepthMarker", meta = (ClampMin = "0.0", ForceUnits = "cm/s"))
	float AirborneSpeed = 5.f;

	/**
	 * Frames without a smoothed state written by Mover (state change, rollback, hitstop) for which the marker keeps the last smoothing offset
	 * on top of the simulated root, instead of snapping to the simulated root or reading the cosmetically offset mesh back (UX-3)
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DepthMarker", meta = (ClampMin = "0"))
	int32 PresentedHoldFrames = 12;

	/** Frames over which the kept offset then fades to the simulated root (0 = snap after the hold) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DepthMarker", meta = (ClampMin = "0"))
	int32 PresentedBlendFrames = 12;

	virtual bool CanHandle(const AActor* Actor) const override;
	virtual bool ReadState(const AActor* Actor, FGSTN_DepthSubjectState& OutState) const override;

	/**
	 * The root transform the player sees: Mover's own smoothed root (UMoverComponent::GetPresentedTransform, free of the cosmetic offsets other
	 * code adds to the mesh after the smoothing); without one written this frame, the visual's world transform with Mover's base visual
	 * transform taken off. Falls back to the simulated root when there is no separate visual, smoothing is not VisualComponentOffset or
	 * bFollowPresentedMesh is off.
	 */
	FTransform GetPresentedRoot(const UMoverComponent& Mover) const;

	/** Pure part, for tests: Visual = Base * Root, so Root = Base^-1 * Visual */
	static FTransform PresentedRootFromVisual(const FTransform& VisualWorld, const FTransform& BaseVisualRelative);

	/** Pure part, for tests: the smoothing offset kept FramesSinceSmoothed frames after the last smoothed state (full, then fading to zero) */
	static FVector HeldPresentedOffset(const FVector& LastOffset, uint64 FramesSinceSmoothed, int32 HoldFrames, int32 BlendFrames);

private:
	/** Last smoothed state per Mover (presentation only; the adapter is a shared default object, so the cache is keyed by component) */
	struct FPresentedCache
	{
		FVector Offset = FVector::ZeroVector;	// smoothed root location - simulated root location
		uint64 Frame = 0;
	};
	mutable TMap<TWeakObjectPtr<const UMoverComponent>, FPresentedCache> PresentedCache;
};
