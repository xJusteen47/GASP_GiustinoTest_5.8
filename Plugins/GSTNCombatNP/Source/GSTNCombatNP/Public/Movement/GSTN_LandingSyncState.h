// Combat simulation (GAS-NPP fork): when the pawn last landed, in Mover's sync state (F8 replay, rollback determinism).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MoverTypes.h"
#include "GSTN_LandingSyncState.generated.h"

class UMoverComponent;
struct FMoverSyncState;
struct FMoverTickStartData;
struct FMoverTimeStep;

/**
 * The simulation time of the pawn's last landing (a change from the Falling mode to another mode), as an entry of Mover's sync state:
 * a rollback restores it, a re-simulation steps it again, and it depends on simulation frames only.
 *
 * Why: BP_MovementMode_Walking marked "just landed" in K2_OnActivated and cleared it with a 0.2 s RetriggerableDelay. A latent action
 * runs on world time, once per engine frame, so how many ticks used the landing deceleration depended on how fixed ticks grouped into
 * engine frames, and a rollback never restored it (F8 replay rounds 11-13, 2026-11-29). The mode reads UGSTN_LandingUtils::IsJustLanded
 * from its GenerateWalkMove start state instead.
 *
 * Stepped by FGSTN_StatsMovementModifier::OnPostMovement (the permanent modifier of every combat pawn), after each substep's mode change.
 * Persistent (registered with the run stages), so the modes that never write it carry it.
 */
USTRUCT(BlueprintType)
struct GSTNCOMBATNP_API FGSTN_LandingSyncState : public FMoverDataStructBase
{
	GENERATED_BODY()

	/** Simulation time of the last landing, rounded to whole ms (exact on every machine after serialization); negative = never landed */
	UPROPERTY(BlueprintReadOnly, Category = "Landing")
	int32 LandedAtMs = -1;

	/** The mode at the end of the last substep was Falling (what the next mode change is compared against) */
	UPROPERTY(BlueprintReadOnly, Category = "Landing")
	bool bWasFalling = false;

	virtual FMoverDataStructBase* Clone() const override { return new FGSTN_LandingSyncState(*this); }
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;
	virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }
	virtual void ToString(FAnsiStringBuilderBase& Out) const override;
	virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState) const override;
	virtual void Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct) override;

	/** Makes the entry persistent on MoverComp (idempotent; outside the simulation, with the run stages) */
	static void RegisterPersistentState(UMoverComponent& MoverComp);

	/** Steps the entry of SyncState (the substep's mutable output) after the substep's mode change */
	static void StepFromMovement(const FMoverTimeStep& TimeStep, FMoverSyncState& SyncState);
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

UCLASS()
class GSTNCOMBATNP_API UGSTN_LandingUtils : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * True while less than WindowSeconds of simulation time have passed since the last landing recorded in StartState. For movement modes
	 * (GenerateMove): it reads the tick's own start state and time step, never world time, so every machine and every re-simulation agree.
	 * False when the state has no landing entry (a pawn without the combat modifier).
	 */
	UFUNCTION(BlueprintPure, Category = "GSTN|Movement", meta = (WindowSeconds = "0.2"))
	static bool IsJustLanded(const FMoverTickStartData& StartState, const FMoverTimeStep& TimeStep, float WindowSeconds = 0.2f);
};
