// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
// The slide control and brake structs moved to GSTNCombatCore (owner 2026-12-01: wall slide tuning lives in the locomotion profile);
// this include keeps every project include of this header working. CoreRedirects in Config/DefaultEngine.ini map the old struct paths
#include "Movement/GSTN_WallSlideTuningTypes.h"
#include "GSTN_WallControlTypes.generated.h"

/**
 * Control model of the wall climb: full 2D control on the plane, no gravity slide (wall-slide-v2.md 6.3). The stick sets a target velocity on the plane
 * (UGSTN_WallControlUtils::StepClimbVelocity): released, the target is zero and the strong brake stops the character, so the climb holds still on the wall.
 */
USTRUCT(BlueprintType)
struct GASP_GIUSTINO2_API FGSTN_WallClimbControlSettings
{
	GENERATED_BODY()

	/** Speed at full stick (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Control|Climb", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float ClimbSpeed = 250.f;

	/** Acceleration toward the stick target (cm/s^2) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Control|Climb", meta = (ClampMin = "0", ForceUnits = "cm/s^2"))
	float ClimbAccel = 1500.f;

	/** Deceleration when releasing the stick or asking for less speed than the current (cm/s^2) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Control|Climb", meta = (ClampMin = "0", ForceUnits = "cm/s^2"))
	float ClimbBrake = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Control|Climb", meta = (ClampMin = "0", ClampMax = "1"))
	float InputDeadzone = 0.1f;

	/**
	 * Fraction of the incoming speed kept when grabbing the wall (1 = the whole run and fall). The brake (ClimbBrake) then takes it down to what the
	 * stick asks for, so a fast arrival is a short skid, never an instant stop
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Control|Climb|Entry", meta = (ClampMin = "0", ClampMax = "1"))
	float EntrySpeedKeep = 1.f;

	/** Upper bound of the speed after entry (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall|Control|Climb|Entry", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float MaxEntrySpeed = 1500.f;
};
