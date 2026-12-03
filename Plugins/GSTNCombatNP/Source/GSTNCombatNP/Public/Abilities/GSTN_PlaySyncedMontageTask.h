// Combat abilities (GAS-NPP fork).

#pragma once

#include "CoreMinimal.h"
#include "DataTypes/BaseTaskData.h"
#include "Tasks/BasePredictionTask.h"
#include "GSTN_PlaySyncedMontageTask.generated.h"

class UAnimMontage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGSTN_SyncedMontageDelegate);

/** Synced state of Play Synced Montage And Wait: rolled back with the task so rollback restores completion/interruption checks */
USTRUCT()
struct GSTNCOMBATNP_API FGSTN_PlaySyncedMontageTaskData : public FAbilityTaskDataBase
{
	GENERATED_BODY()

	virtual ~FGSTN_PlaySyncedMontageTaskData() override {}

	UPROPERTY(Transient)
	int32 StartFrame = INDEX_NONE;

	UPROPERTY(Transient)
	float EndTime = 0.f;

	UPROPERTY(Transient)
	float StepAdvance = 0.f;

	UPROPERTY(Transient)
	float LastTime = 0.f;

	UPROPERTY(Transient)
	uint8 Flags = 0;

	static constexpr uint8 FlagPlaying = 1u << 0;
	static constexpr uint8 FlagStopOnAbilityEnd = 1u << 1;

	virtual bool NetSerialize(const FNetSerializeParams& Params) override;
	virtual UScriptStruct* GetScriptStruct() const override;
	virtual void ToString(FAnsiStringBuilderBase& Out) const override;
	virtual bool ShouldReconcile(const FAbilityTaskDataBase& AuthorityState) const override;
	virtual void Interpolate(const FAbilityTaskDataBase& From, const FAbilityTaskDataBase& To, float Pct) override;
};

/**
 * Play Synced Montage And Wait: lightweight rollback-safe montage node for custom combat ability graphs (non-hitbox phases,
 * transitions, taunts, poses) combined with Open Move Tag Window, Wait Command, and Wait Combat Frames without requiring a
 * full UGSTN_CombatTimeline asset.
 */
UCLASS(BlueprintType, meta = (DisplayName = "Play Synced Montage And Wait"))
class GSTNCOMBATNP_API UGSTN_PlaySyncedMontageTask : public UBasePredictionTask
{
	GENERATED_UCLASS_BODY()

public:
	/** The montage (or requested section) played to its end */
	UPROPERTY(BlueprintAssignable)
	FGSTN_SyncedMontageDelegate OnCompleted;

	/** Another montage or move replaced or stopped this montage before it finished */
	UPROPERTY(BlueprintAssignable)
	FGSTN_SyncedMontageDelegate OnInterrupted;

	/** The owning ability ended before the montage finished, or the montage could not start */
	UPROPERTY(BlueprintAssignable)
	FGSTN_SyncedMontageDelegate OnCancelled;

	/** Plays Montage on the synced montage slot inside the ability simulation tick */
	UFUNCTION(BlueprintCallable, Category = "Ability|Tasks|Combat", meta = (BlueprintInternalUseOnly = "TRUE", AdvancedDisplay = "StartSection,PlayRate,bStopWhenAbilityEnds"))
	void ExecuteTask(UAnimMontage* Montage, FName StartSection = NAME_None, float PlayRate = 1.f, bool bStopWhenAbilityEnds = true);

	virtual void OnSimulationTick(const FAbilitySystemTimeStep& TimeStep) override;
	virtual void OnOwningAbilityEnded(const bool& bWasCanceled) override;
	virtual void WriteToSyncedData(TSharedPtr<FAbilityTaskDataBase> DataToWrite) override;
	virtual void ReadFromSyncedData(TSharedPtr<const FAbilityTaskDataBase> DataToRead) override;

protected:
	virtual FText GetNodeTitle() const override;
	virtual FLinearColor GetNodeTitleColor() const override;

private:
	FGSTN_PlaySyncedMontageTaskData State;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> TrackedMontage;
};
