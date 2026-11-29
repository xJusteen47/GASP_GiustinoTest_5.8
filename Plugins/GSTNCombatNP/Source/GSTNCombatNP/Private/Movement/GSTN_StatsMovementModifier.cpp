// Combat simulation (GAS-NPP fork).

#include "Movement/GSTN_StatsMovementModifier.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Attributes/GSTN_CombatAttributeSet.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "GSTN_CombatTags.h"
#include "Input/GSTN_CombatSettings.h"
#include "MoverComponent.h"
#include "Movement/GSTN_LandingSyncState.h"
#include "Movement/GSTN_RunStageSyncState.h"
#include "MoverSimulationTypes.h"
#include "Mover/GSTN_MoverSimStateTracker.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "Stats/GSTN_StatsScaling.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// Diagnostics (thread 26hd7a, 2026-11-29): one log line per simulated substep of every combat pawn, before and after the movement, on every
	// machine, so the server's and a client's copy of the same frame can be compared line by line after a rollback (the di and spike_stats
	// reconciles). Read only: it writes nothing. 0 off, 1 on
	TAutoConsoleVariable<int32> CVarMoverFrameLog(TEXT("gstn.Debug.MoverFrameLog"), 0,
		TEXT("1: log the stats factor, the lock tags and the end-of-substep Mover sync state (default sync state, spring, run stage) of every combat pawn, per substep, with role, frame and resimulation flag. Diagnostics only."));

	FString FrameLogPrefix(const UMoverComponent& MoverComp, const FMoverTimeStep& TimeStep)
	{
		const AActor* Owner = MoverComp.GetOwner();
		return FString::Printf(TEXT("GSTN_MFL %s role=%d frame=%d t=%.1f resim=%d"), *GetNameSafe(Owner), Owner ? static_cast<int32>(Owner->GetLocalRole()) : -1,
			TimeStep.ServerFrame, TimeStep.BaseSimTimeMs, TimeStep.bIsResimulating ? 1 : 0);
	}

	/** The value nothing in the simulation writes: the archetype (the Blueprint's template), else the class default */
	const UObject& GetBase(const UObject& Object)
	{
		const UObject* Archetype = Object.GetArchetype();
		return Archetype ? *Archetype : *Object.GetClass()->GetDefaultObject();
	}

	int32 ApplyToObject(UObject& Object, TConstArrayView<FName> Names, float Factor)
	{
		return FGSTN_StatsScaling::ApplyScaledFloats(Object, GetBase(Object), Names, Factor);
	}
}

FGSTN_StatsMovementModifier::FGSTN_StatsMovementModifier()
{
	// Never ends
	DurationMs = -1.f;
}

bool FGSTN_StatsMovementModifier::ResolveSpeedFactor(const UAbilitySystemComponent& ASC, float& OutFactor)
{
	bool bFound = false;
	const float WalkSpeed = ASC.GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetWalkSpeedAttribute(), bFound);
	if (!bFound)
	{
		return false;
	}
	OutFactor = (ASC.HasMatchingGameplayTag(GSTNCombatTags::Lock_Movement) || ASC.HasMatchingGameplayTag(GSTNCombatTags::Lock_Reaction))
		? 0.f
		: FGSTN_StatsScaling::ComputeFactor(WalkSpeed, UGSTN_CombatSettings::Get().StatsReferenceWalkSpeed);
	return true;
}

int32 FGSTN_StatsMovementModifier::ApplySpeedFactor(UMoverComponent& MoverComp, float Factor)
{
	static const FName MaxSpeedName(TEXT("MaxSpeed"));
	static const FName MaxSpeedOverrideName(TEXT("MaxSpeedOverride"));

	const TArray<FName>& GaitNames = UGSTN_CombatSettings::Get().StatsSpeedProperties;
	int32 Written = 0;

	if (UObject* Shared = Cast<UObject>(MoverComp.FindSharedSettings_Mutable<UCommonLegacyMovementSettings>()))
	{
		Written += ApplyToObject(*Shared, MakeArrayView(&MaxSpeedName, 1), Factor);
	}

	for (const TPair<FName, TObjectPtr<UBaseMovementMode>>& Entry : MoverComp.MovementModes)
	{
		UObject* Mode = Entry.Value;
		if (!Mode)
		{
			continue;
		}

		// MaxSpeedOverride < 0 means "use the shared settings": scaling it would turn that into a speed
		double AuthoredOverride = -1.0;
		if (FGSTN_StatsScaling::ReadFloat(GetBase(*Mode), MaxSpeedOverrideName, AuthoredOverride) && AuthoredOverride >= 0.0)
		{
			Written += ApplyToObject(*Mode, MakeArrayView(&MaxSpeedOverrideName, 1), Factor);
		}
		Written += ApplyToObject(*Mode, GaitNames, Factor);
	}
	return Written;
}

void FGSTN_StatsMovementModifier::OnPreMovement(UMoverComponent* MoverComp, const FMoverTimeStep& TimeStep)
{
	if (!MoverComp)
	{
		return;
	}
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(MoverComp->GetOwner());
	float Factor = 1.f;
	if (ASC && ResolveSpeedFactor(*ASC, Factor))
	{
		if (CVarMoverFrameLog.GetValueOnGameThread() != 0)
		{
			bool bFound = false;
			const float WalkSpeed = ASC->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetWalkSpeedAttribute(), bFound);
			UE_LOG(LogTemp, Display, TEXT("%s PRE factor=%.4f walk=%.1f lockMove=%d lockReaction=%d mode=%s"), *FrameLogPrefix(*MoverComp, TimeStep), Factor, WalkSpeed,
				ASC->HasMatchingGameplayTag(GSTNCombatTags::Lock_Movement) ? 1 : 0, ASC->HasMatchingGameplayTag(GSTNCombatTags::Lock_Reaction) ? 1 : 0,
				*MoverComp->GetMovementModeName().ToString());
		}
		ApplySpeedFactor(*MoverComp, Factor);
		// After the stats, so the stage values win on the properties both write
		FGSTN_RunStageMover::PreMovement(*MoverComp, Factor);
	}

	// The gravity phase of the jump state of this frame (the combat model ticked before Mover): hold, cut, fall, fast fall
	if (UGSTN_CombatSimComponent* Combat = MoverComp->GetOwner() ? MoverComp->GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>() : nullptr)
	{
		Combat->ApplyJumpGravity(*MoverComp, TimeStep.StepMs * 0.001);
		// The walking Blueprint's sticky landing, from the state of the start of the frame (the tracker follows rollbacks)
		if (const UGSTN_MoverSimStateTracker* Tracker = Combat->GetMoverTracker())
		{
			FGSTN_LandingMover::PreMovement(*MoverComp, TimeStep, Tracker->GetSyncState());
		}
	}
}

void FGSTN_StatsMovementModifier::OnPostMovement(UMoverComponent* MoverComp, const FMoverTimeStep& TimeStep, const FMoverSyncState& SyncState, const FMoverAuxStateContext& AuxState)
{
	if (!MoverComp)
	{
		return;
	}
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(MoverComp->GetOwner());
	float Factor = 1.f;
	if (ASC && ResolveSpeedFactor(*ASC, Factor))
	{
		// See the header: SyncState is the state machine's mutable output of this substep
		FGSTN_RunStageMover::PostMovement(*MoverComp, TimeStep, const_cast<FMoverSyncState&>(SyncState), Factor);
	}
	// Every combat pawn, with or without stats: the landing time the sticky landing reads (FGSTN_LandingMover)
	FGSTN_LandingMover::PostMovement(*MoverComp, TimeStep, const_cast<FMoverSyncState&>(SyncState));
	if (CVarMoverFrameLog.GetValueOnGameThread() != 0)
	{
		TAnsiStringBuilder<2048> Out;
		SyncState.SyncStateCollection.ToString(Out);
		FString Flat(Out.ToString());
		Flat.ReplaceInline(TEXT("\n"), TEXT(" | "));
		Flat.ReplaceInline(TEXT("\r"), TEXT(""));
		UE_LOG(LogTemp, Display, TEXT("%s POST mode=%s layered=%d %s"), *FrameLogPrefix(*MoverComp, TimeStep), *SyncState.MovementMode.ToString(), SyncState.LayeredMoves.GetActiveMoves().Num(), *Flat);
	}
}

FMovementModifierBase* FGSTN_StatsMovementModifier::Clone() const
{
	return new FGSTN_StatsMovementModifier(*this);
}

void FGSTN_StatsMovementModifier::NetSerialize(FArchive& Ar)
{
	Super::NetSerialize(Ar);
}

UScriptStruct* FGSTN_StatsMovementModifier::GetScriptStruct() const
{
	return FGSTN_StatsMovementModifier::StaticStruct();
}

FString FGSTN_StatsMovementModifier::ToSimpleString() const
{
	return TEXT("Stats Movement Modifier");
}
