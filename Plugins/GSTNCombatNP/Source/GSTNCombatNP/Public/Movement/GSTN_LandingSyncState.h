// Combat simulation (GAS-NPP fork).

#pragma once

#include "CoreMinimal.h"
#include "MoverTypes.h"
#include "MoverSimulationTypes.h"
#include "GSTN_LandingSyncState.generated.h"

class UMoverComponent;

/**
 * How long the character has been on the ground, in simulation time, carried in Mover's sync state.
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

	/** Simulation time spent on the ground since the last landing, in ms, capped at MaxTrackedMs (only the start of a ground stay matters) */
	UPROPERTY(BlueprintReadOnly, Category = "Landing")
	float GroundMs = 0.f;

	static constexpr float MaxTrackedMs = 10000.f;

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
 *     of the frame (the rollback-following tracker): on the ground for less than UGSTN_CombatSettings::LandingStickyWindowMs. Assigned,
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

	/** True when State says the character landed less than WindowMs ago */
	static bool IsJustLanded(const FGSTN_LandingSyncState* State, float WindowMs);

	static void PreMovement(UMoverComponent& MoverComp, const FMoverSyncState& FrameStart);
	static void PostMovement(const UMoverComponent& MoverComp, const FMoverTimeStep& TimeStep, FMoverSyncState& OutputSyncState);
};
