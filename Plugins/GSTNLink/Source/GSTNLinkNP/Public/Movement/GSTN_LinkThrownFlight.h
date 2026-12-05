// Links, Network Prediction half: the flight of a thrown body (owner 2026-12-01, option A "the body follows the throw").

#pragma once

#include "CoreMinimal.h"
#include "EffectsComponents/ApplyMoveGameplayEffectComponent.h"
#include "GameplayEffect.h"
#include "LayeredMove.h"
#include "GSTN_LinkThrownFlight.generated.h"

class AActor;
class UAbilitySystemComponent;

/**
 * The gravity a thrown body flies with when its exit carries GSTNLinkExitFlags::ThrownFlight. A plugin that throws bodies registers it at
 * startup under its own source name (GSTNHeld: the enemy throw's shot gravity, 980 cm/s2), so GSTNLink names no plugin of theirs. Content,
 * identical on every machine; 0 = none registered (the flag then does nothing and the body falls with its own gravity, as before).
 */
struct GSTNLINKNP_API FGSTN_LinkThrownFlight
{
	static void SetGravity(FName Source, float AccelCmPerS2);
	static void Clear(FName Source);
	/** The registered gravity (the largest when several sources registered one); 0 = none */
	static float GetGravity();

	/**
	 * The extra velocity a frame adds so the body falls with Gravity (cm/s2, along -Up) instead of the mode's MoverGravity: (-Up * Gravity -
	 * MoverGravity) * Dt. Pure, for the tests
	 */
	static FVector GravityCorrection(const FVector& Up, float Gravity, const FVector& MoverGravity, double Dt);

	/** The set-by-caller names of the flight effect */
	static FName VelocityX();
	static FName VelocityY();
	static FName VelocityZ();
	static FName Gravity();

	/** Applies UGSTN_GE_LinkThrownFlight to AbilitySystem (the exit request, on the exit's frame); false when nothing applied */
	static bool Apply(UAbilitySystemComponent* AbilitySystem, const FVector& Velocity, float Gravity);

	/**
	 * Whether Body's Mover is in its falling mode now (the thrown flight, or a fall). Host bookkeeping of a thrower plugin (GSTNHeld ends the
	 * thrown body's hitbox when it lands); never read by the simulation. False without a Mover
	 */
	static bool IsFalling(const AActor* Body);
};

/**
 * The flight of a thrown body: the first frame sets the throw velocity and Falling (as the exit does); then, while Mover keeps it in Falling,
 * each frame adds the difference between the thrown-flight gravity and the mode's own, so the body follows the shot's arc; the first frame it is
 * no longer Falling (it landed on a floor) ends the move. A wall it meets is the falling mode's (slide), the arc goes on until the landing.
 * Stateless for Network Prediction: every frame derives from the move's fields, the step and the frame's mode; ElapsedFrames is written for
 * display only. MaxFrames caps a flight that never lands
 */
USTRUCT()
struct GSTNLINKNP_API FGSTN_LayeredMove_LinkThrownFlight : public FLayeredMoveBase
{
	GENERATED_BODY()

	FGSTN_LayeredMove_LinkThrownFlight();
	virtual ~FGSTN_LayeredMove_LinkThrownFlight() = default;

	/** World space launch velocity, cm/s (the throw's) */
	UPROPERTY()
	FVector Velocity = FVector::ZeroVector;

	/** The flight's gravity, cm/s2 along -Up */
	UPROPERTY()
	float Gravity = 980.f;

	UPROPERTY()
	int32 ElapsedFrames = 0;

	static constexpr int32 MaxFrames = 300;

	virtual bool SupportsAsync() const override { return false; }
	virtual bool GenerateMove(const FMoverTickStartData& StartState, const FMoverTimeStep& TimeStep, const UMoverComponent* MoverComp, UMoverBlackboard* SimBlackboard, FProposedMove& OutProposedMove) override;
	virtual FLayeredMoveBase* Clone() const override;
	virtual void NetSerialize(FArchive& Ar) override;
	virtual UScriptStruct* GetScriptStruct() const override;
	virtual FString ToSimpleString() const override;
};

template<>
struct TStructOpsTypeTraits<FGSTN_LayeredMove_LinkThrownFlight> : public TStructOpsTypeTraitsBase2<FGSTN_LayeredMove_LinkThrownFlight>
{
	enum { WithCopy = true };
};

UCLASS()
class GSTNLINKNP_API UGSTN_LinkThrownFlightMoveCreator : public UBaseMoveEffectCreator
{
	GENERATED_BODY()

public:
	virtual FEffectMoveContainer MakeMove_Implementation(UMoverComponent* TargetMoverComponent, UAbilitySystemComponent* TargetAbilitySystemComponent,
		const int32& EffectHandle, const FGameplayEffectSpecHandle& EffectSpec) const override;
};

/** Instant: queues the thrown flight on the target's Mover (CLAUDE.md rule 2: a Mover queued move) */
UCLASS()
class GSTNLINKNP_API UGSTN_GE_LinkThrownFlight : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGSTN_GE_LinkThrownFlight();
};
