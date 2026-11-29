// Combat simulation (GAS-NPP fork).

#pragma once

#include "CoreMinimal.h"
#include "MoverTypes.h"
#include "MoverSimulationTypes.h"
#include "GSTN_LandingSyncState.generated.h"

class UMoverComponent;

/**
 * Whether the character is on the ground and the frame it landed on, carried in Mover's sync state.
 *
 * Why it exists: the GASP walking mode Blueprint (BP_MovementMode_Walking) raises its Deceleration to make landings sticky while its
 * variable JustLanded is true, and it sets that variable from OnActivated with a RetriggerableDelay. A delay runs on world time, outside
 * the simulation, and a mode activation inside a re-simulation is not replayed the same way, so the server and the owning client used
 * different decelerations on the same landing substep (di, laptop round 13: 20000 against 1500 cm/s², one Mover reconcile per hit).
 * FGSTN_LandingMover assigns JustLanded from this state on every substep instead, so the Blueprint's own reading of it becomes a pure
 * function of the restored state.
 */
USTRUCT(BlueprintType)
struct GSTNCOMBATNP_API FGSTN_LandingSyncState : public FMoverDataStructBase
{
	GENERATED_BODY()

	/** True when the last simulated substep ended in a ground mode (a mode with the Mover_IsOnGround tag) */
	UPROPERTY(BlueprintReadOnly, Category = "Landing")
	bool bOnGround = false;

	/**
	 * The simulation frame (server numbering, the same on every machine) of the substep that ended the last air stay; INDEX_NONE before the
	 * first landing. A frame number, not accumulated milliseconds: substep lengths summed on two machines drift by a fraction of a ms (laptop
	 * round 14: 30.0 against 29.9 ms, one reconcile), and the frame is the clock of the simulation (owner 2026-11-28)
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Landing")
	int32 LandedFrame = INDEX_NONE;

	virtual FMoverDataStructBase* Clone() const override { return new FGSTN_LandingSyncState(*this); }
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;
	virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }
	virtual void ToString(FAnsiStringBuilderBase& Out) const override;
	virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState) const override;
	virtual void Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct) override;
};

template<>
struct TStructOpsTypeTraits<FGSTN_LandingSyncState> : public TStructOpsTypeTraitsBase2<FGSTN_LandingSyncState>
{
	enum
	{
		WithNetSerializer = true,
		WithCopy = true
	};
};

/**
 * The landing state inside Mover's tick, called by FGSTN_StatsMovementModifier (the permanent modifier of every combat pawn):
 *   - PreMovement: assigns the bool property named JustLanded, on every mode of the component that has one, from the state of the start
 *     of the frame (the rollback-following tracker): on the ground and landed at most UGSTN_CombatSettings::LandingStickyFrames frames ago. Assigned,
 *     never adjusted, like the stats, so a re-simulated frame reads the same value the server did;
 *   - PostMovement: steps the state from the substep's output mode.
 * The first frame on the ground reads the state of the end of the previous frame (still in the air), so the sticky window starts on the
 * frame after the touchdown, the same on every machine.
 */
struct GSTNCOMBATNP_API FGSTN_LandingMover
{
	/** Makes FGSTN_LandingSyncState persistent on MoverComp (idempotent; outside the simulation, when the modifier is queued) */
	static void RegisterPersistentState(UMoverComponent& MoverComp);

	/** The landing state of SyncState, or null when it has none yet */
	static const FGSTN_LandingSyncState* Find(const FMoverSyncState& SyncState);

	/** True when State says the character is on the ground and landed at most WindowFrames frames before Frame */
	static bool IsJustLanded(const FGSTN_LandingSyncState* State, int32 Frame, int32 WindowFrames);

	static void PreMovement(UMoverComponent& MoverComp, const FMoverTimeStep& TimeStep, const FMoverSyncState& FrameStart);
	static void PostMovement(const UMoverComponent& MoverComp, const FMoverTimeStep& TimeStep, FMoverSyncState& OutputSyncState);
};
