// StateTree tasks and conditions driving UGSTN_AIInputSource on the authority (never inside rollback simulation).

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StateTreeConditionBase.h"
#include "StateTreeTaskBase.h"
#include "GSTN_EnemyStateTree.generated.h"

class AActor;

UENUM(BlueprintType)
enum class EGSTN_EnemyStrafeMode : uint8
{
	OrbitLeft,
	OrbitRight,
	Retreat,
};

// ---------------------------------------------------------------------------------------------------------------------------------------------
// Tasks

USTRUCT()
struct GSTNENEMY_API FGSTN_STTask_ApproachTargetData
{
	GENERATED_BODY()

	/** Optional explicit target; when null, picks nearest player within SightRangeCm */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float StopDistanceCm = 220.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ApproachStick = 1.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "deg/s"))
	float MaxTurnRateDegPerSec = 0.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float SightRangeCm = 4000.f;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bSucceedOnReach = true;
};

/** Walks toward TargetActor (or nearest player) via UGSTN_AIInputSource until within StopDistanceCm */
USTRUCT(meta = (DisplayName = "GSTN Approach Target", Category = "GSTN|Enemy"))
struct GSTNENEMY_API FGSTN_STTask_ApproachTarget : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FGSTN_STTask_ApproachTargetData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct GSTNENEMY_API FGSTN_STTask_FaceTargetData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ClampMax = "180.0", ForceUnits = "deg"))
	float ToleranceDeg = 12.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TurnStick = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "deg/s"))
	float MaxTurnRateDegPerSec = 0.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float SightRangeCm = 4000.f;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bSucceedOnFacing = true;
};

/** Turns in place toward TargetActor (or nearest player) using TurnStick */
USTRUCT(meta = (DisplayName = "GSTN Face Target", Category = "GSTN|Enemy"))
struct GSTNENEMY_API FGSTN_STTask_FaceTarget : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FGSTN_STTask_FaceTargetData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct GSTNENEMY_API FGSTN_STTask_OrbitOrRetreatData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	EGSTN_EnemyStrafeMode Mode = EGSTN_EnemyStrafeMode::OrbitLeft;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StickScale = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "s"))
	float DurationSec = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float SightRangeCm = 4000.f;

	UPROPERTY(Transient)
	float ElapsedSec = 0.f;
};

/** Circles left/right around TargetActor or backs away for DurationSec */
USTRUCT(meta = (DisplayName = "GSTN Orbit Or Retreat", Category = "GSTN|Enemy"))
struct GSTNENEMY_API FGSTN_STTask_OrbitOrRetreat : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FGSTN_STTask_OrbitOrRetreatData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct GSTNENEMY_API FGSTN_STTask_RequestCommandData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Categories = "Command"))
	FGameplayTag Command;

	/** Tags blocking command request while present (e.g. hitstun, already in timeline) */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	FGameplayTagContainer BusyTags;

	/** Wait until BusyTags clear instead of failing immediately */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bWaitUntilNotBusy = true;

	/** Zero movement stick when sending the command so walk intent does not fight move startup aim */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bClearStick = true;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "s"))
	float TimeoutSec = 1.5f;

	UPROPERTY(Transient)
	float ElapsedSec = 0.f;
};

/** Sends Command to the fighter's UGSTN_AIInputSource (optionally waiting for BusyTags to clear) */
USTRUCT(meta = (DisplayName = "GSTN Request Command", Category = "GSTN|Enemy"))
struct GSTNENEMY_API FGSTN_STTask_RequestCommand : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FGSTN_STTask_RequestCommandData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------
// Conditions

USTRUCT()
struct GSTNENEMY_API FGSTN_STCond_TargetInRangeData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MinRangeCm = 0.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MaxRangeCm = 250.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float SightRangeCm = 4000.f;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};

/** True when planar distance to TargetActor (or nearest player) is inside [MinRangeCm, MaxRangeCm] */
USTRUCT(meta = (DisplayName = "GSTN Target In Range", Category = "GSTN|Enemy"))
struct GSTNENEMY_API FGSTN_STCond_TargetInRange : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FGSTN_STCond_TargetInRangeData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

USTRUCT()
struct GSTNENEMY_API FGSTN_STCond_TargetInAngleData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ClampMax = "180.0", ForceUnits = "deg"))
	float MaxAngleDeg = 35.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float SightRangeCm = 4000.f;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};

/** True when TargetActor (or nearest player) is within MaxAngleDeg of the owner's forward */
USTRUCT(meta = (DisplayName = "GSTN Target In Angle", Category = "GSTN|Enemy"))
struct GSTNENEMY_API FGSTN_STCond_TargetInAngle : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FGSTN_STCond_TargetInAngleData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

USTRUCT()
struct GSTNENEMY_API FGSTN_STCond_OwnerHasTagsData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	FGameplayTagContainer RequiredTags;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	FGameplayTagContainer BlockedTags;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};

/** True when owner's AbilitySystem has all RequiredTags and none of BlockedTags (e.g. ArmLost or phase tags) */
USTRUCT(meta = (DisplayName = "GSTN Owner Has Tags", Category = "GSTN|Enemy"))
struct GSTNENEMY_API FGSTN_STCond_OwnerHasTags : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FGSTN_STCond_OwnerHasTagsData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

USTRUCT()
struct GSTNENEMY_API FGSTN_STCond_IsActionableData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	FGameplayTagContainer BusyTags;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};

/** True when owner has none of BusyTags */
USTRUCT(meta = (DisplayName = "GSTN Is Actionable", Category = "GSTN|Enemy"))
struct GSTNENEMY_API FGSTN_STCond_IsActionable : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FGSTN_STCond_IsActionableData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};
