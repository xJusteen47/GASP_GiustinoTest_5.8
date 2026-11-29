// Combat abilities (GAS-NPP fork).

#include "Abilities/GSTN_GA_PlatformJump.h"

#include "AbilitySystemComponent.h"
#include "Attributes/GSTN_CombatAttributeSet.h"
#include "DefaultMovementSet/InstantMovementEffects/BasicInstantMovementEffects.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "Input/GSTN_CombatSettings.h"
#include "Jump/GSTN_JumpDesigner.h"
#include "Jump/GSTN_JumpTypes.h"
#include "Kits/GSTN_LocomotionProfile.h"
#include "MoverComponent.h"
#include "Mover/GSTN_MoverSimStateTracker.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "Simulation/GSTN_CombatTableSet.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNPlatformJump, Log, All);

FEffectMoveContainer UGSTN_PlatformJumpMoveCreator::MakeMove_Implementation(UMoverComponent* TargetMoverComponent, UAbilitySystemComponent* TargetAbilitySystemComponent,
	const int32& EffectHandle, const FGameplayEffectSpecHandle& EffectSpec) const
{
	FJumpImpulseEffect JumpMove;
	JumpMove.UpwardsSpeed = 0.f;

	// The ability system ticked before Mover in this frame: its attributes are the ones of the frame being simulated
	bool bFound = false;
	if (TargetAbilitySystemComponent)
	{
		JumpMove.UpwardsSpeed = TargetAbilitySystemComponent->GetGameplayAttributeValue(bAirJump ? UGSTN_CombatAttributeSet::GetAirJumpVelocityAttribute() : UGSTN_CombatAttributeSet::GetJumpVelocityAttribute(), bFound);
	}
	if (!bFound && TargetMoverComponent)
	{
		if (const UCommonLegacyMovementSettings* CommonSettings = TargetMoverComponent->FindSharedSettings<UCommonLegacyMovementSettings>())
		{
			JumpMove.UpwardsSpeed = CommonSettings->JumpUpwardsSpeed;
		}
	}

	// Jump designer (owner 2026-11-18): the ground jump's speed derived from the profile's height and apex time replaces the JumpVelocity stat.
	// The share of the active effects (a weapon, a pickup) stays on top of it (owner 2026-11-28, A; FGSTN_JumpDesigner::StatFactor)
	if (!bAirJump && TargetMoverComponent)
	{
		const FGSTN_LocomotionSimTuning* Locomotion = FGSTN_LocomotionAttach::Find(TargetMoverComponent->GetOwner());
		if (Locomotion && Locomotion->JumpDesigner.bEnabled && Locomotion->JumpDesigner.bDerivedValid)
		{
			const float Reference = UGSTN_CombatSettings::Get().StatsReferenceJumpVelocity;
			const double Factor = !bFound || !TargetAbilitySystemComponent ? 1.0
				: Reference > 0.f ? FGSTN_JumpDesigner::StatFactor(JumpMove.UpwardsSpeed, Reference)
				: FGSTN_JumpDesigner::StatFactor(JumpMove.UpwardsSpeed, TargetAbilitySystemComponent->GetNumericAttributeBase(UGSTN_CombatAttributeSet::GetJumpVelocityAttribute()));
			JumpMove.UpwardsSpeed = static_cast<float>(Locomotion->JumpDesigner.DerivedJumpVelocity * Factor);
		}
	}

	// Running jump (owner 2026-11-18, kit data, off by default): the horizontal speed comes from the tracked Mover sync state (the end of the
	// previous frame, identical on every machine and in every re-simulation), never from the component's live queries
	if (!bAirJump && TargetMoverComponent)
	{
		const AActor* Owner = TargetMoverComponent->GetOwner();
		const UGSTN_CombatSimComponent* Combat = Owner ? Owner->FindComponentByClass<UGSTN_CombatSimComponent>() : nullptr;
		const UGSTN_CombatTableSet* TableSet = Combat ? Combat->GetActiveTableSet() : nullptr;
		const UGSTN_GA_PlatformJump* JumpData = TableSet ? TableSet->TableJumpData : nullptr;
		if (JumpData && JumpData->RunBoost.bEnabled)
		{
			if (const UGSTN_MoverSimStateTracker* Tracker = UGSTN_MoverSimStateTracker::FindOrAdd(TargetMoverComponent))
			{
				const FVector Up = Tracker->GetUpDirection();
				const FVector Velocity = Tracker->GetVelocity();
				const double Horizontal = (Velocity - Up * Velocity.Dot(Up)).Size();
				JumpMove.UpwardsSpeed *= JumpData->RunBoost.VelocityScale(Horizontal);
			}
		}
	}
	return FEffectMoveContainer(&JumpMove);
}

UGSTN_GE_PlatformJump::UGSTN_GE_PlatformJump()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	UApplyMoveGameplayEffectComponent* ApplyMove = CreateDefaultSubobject<UApplyMoveGameplayEffectComponent>(TEXT("ApplyMove"));
	ApplyMove->MoveProcessor = CreateDefaultSubobject<UGSTN_PlatformJumpMoveCreator>(TEXT("JumpMoveCreator"));
	GEComponents.Add(ApplyMove);
}

UGSTN_GE_PlatformAirJump::UGSTN_GE_PlatformAirJump()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	UApplyMoveGameplayEffectComponent* ApplyMove = CreateDefaultSubobject<UApplyMoveGameplayEffectComponent>(TEXT("ApplyMove"));
	UGSTN_PlatformJumpMoveCreator* Creator = CreateDefaultSubobject<UGSTN_PlatformJumpMoveCreator>(TEXT("AirJumpMoveCreator"));
	Creator->bAirJump = true;
	ApplyMove->MoveProcessor = Creator;
	GEComponents.Add(ApplyMove);
}

UGSTN_GA_PlatformJump::UGSTN_GA_PlatformJump(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	JumpEffect = UGSTN_GE_PlatformJump::StaticClass();
	AirJumpEffect = UGSTN_GE_PlatformAirJump::StaticClass();
}

void UGSTN_GA_PlatformJump::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The base captures the activation context before anything reads it
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// What the combat tick decided for this frame, from the state of the frame being simulated (the same on every machine)
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	FGSTN_JumpState Jump;
	const bool bHaveState = Combat && Combat->ReadJumpState(Jump);
	const bool bDecided = bHaveState && (Role == EGSTN_PlatformJumpRole::FastFall
		? Jump.bFastFalling
		: (Jump.Phase == EGSTN_JumpPhase::Rising && Jump.StartFrame == Combat->GetSimulationFrame()) || Jump.SquatFramesLeft > 0);
	if (!bDecided)
	{
		UE_LOG(LogGSTNPlatformJump, Verbose, TEXT("%s: activated without a jump decided by the combat tick (state %d), nothing to do"), *GetName(), bHaveState);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	SquatPending.Value = 0;
	if (Role == EGSTN_PlatformJumpRole::Jump)
	{
		if (Jump.SquatFramesLeft > 0)
		{
			// The squat started: the impulse comes with the take-off, in OnSimulationTick
			SquatPending.Value = 1;
			return;
		}
		ApplyTakeoffEffect(Handle, ActorInfo, ActivationInfo, Jump.bTakeoffWasAir);
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

UGSTN_GA_PlatformFastFall::UGSTN_GA_PlatformFastFall(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Role = EGSTN_PlatformJumpRole::FastFall;
}

void UGSTN_GA_PlatformJump::ApplyTakeoffEffect(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bAirJump)
{
	const TSubclassOf<UGameplayEffect>& Effect = bAirJump ? AirJumpEffect : JumpEffect;
	if (Effect)
	{
		ApplyGameplayEffectToOwner(Handle, ActorInfo, ActivationInfo, Effect.GetDefaultObject(), GetAbilityLevel(Handle, ActorInfo));
	}
}

void UGSTN_GA_PlatformJump::OnSimulationTick(const FAbilitySystemTimeStep& TimeStep)
{
	Super::OnSimulationTick(TimeStep);

	if (!IsActive() || SquatPending.Value == 0)
	{
		return;
	}

	// The combat tick owns the squat: it takes off on the frame it runs out, or drops the squat (knocked off the ground)
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	FGSTN_JumpState Jump;
	if (!Combat || !Combat->ReadJumpState(Jump))
	{
		SquatPending.Value = 0;
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
		return;
	}
	if (Jump.Phase == EGSTN_JumpPhase::Rising && Jump.StartFrame == Combat->GetSimulationFrame())
	{
		SquatPending.Value = 0;
		ApplyTakeoffEffect(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), Jump.bTakeoffWasAir);
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
	else if (Jump.SquatFramesLeft == 0)
	{
		SquatPending.Value = 0;
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
	}
}
