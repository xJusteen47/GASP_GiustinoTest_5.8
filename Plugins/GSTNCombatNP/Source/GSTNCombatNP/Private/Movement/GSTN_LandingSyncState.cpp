// Combat simulation (GAS-NPP fork).

#include "Movement/GSTN_LandingSyncState.h"

#include "Input/GSTN_CombatSettings.h"
#include "MovementMode.h"
#include "MoverComponent.h"
#include "UObject/UnrealType.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_LandingSyncState)

namespace
{
	/** The GASP walking mode Blueprint's variable (BP_MovementMode_Walking); any mode with a bool of this name gets it */
	const FName JustLandedName(TEXT("JustLanded"));
}

bool FGSTN_LandingSyncState::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	Super::NetSerialize(Ar, Map, bOutSuccess);
	uint8 bGround = bOnGround ? 1 : 0;
	Ar.SerializeBits(&bGround, 1);
	bOnGround = bGround != 0;
	// Exact: the window compares it against a threshold, so a client resimulating from a corrected state must hold the server's bits
	Ar << GroundMs;
	bOutSuccess = true;
	return true;
}

void FGSTN_LandingSyncState::ToString(FAnsiStringBuilderBase& Out) const
{
	Super::ToString(Out);
	Out.Appendf("Landing: onGround %d  groundMs %.1f\n", bOnGround ? 1 : 0, GroundMs);
}

bool FGSTN_LandingSyncState::ShouldReconcile(const FMoverDataStructBase& AuthorityState) const
{
	const FGSTN_LandingSyncState& Authority = static_cast<const FGSTN_LandingSyncState&>(AuthorityState);
	return bOnGround != Authority.bOnGround || !FMath::IsNearlyEqual(GroundMs, Authority.GroundMs, 0.01f);
}

void FGSTN_LandingSyncState::Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct)
{
	// Discrete state: a simulated proxy shows the newer frame's
	const FGSTN_LandingSyncState& Newer = static_cast<const FGSTN_LandingSyncState&>(To);
	bOnGround = Newer.bOnGround;
	GroundMs = Newer.GroundMs;
}

void FGSTN_LandingMover::RegisterPersistentState(UMoverComponent& MoverComp)
{
	UScriptStruct* Type = FGSTN_LandingSyncState::StaticStruct();
	if (!MoverComp.PersistentSyncStateDataTypes.ContainsByPredicate([Type](const FMoverDataPersistence& Entry) { return Entry.RequiredType == Type; }))
	{
		MoverComp.PersistentSyncStateDataTypes.Add(FMoverDataPersistence(Type, true));
	}
}

const FGSTN_LandingSyncState* FGSTN_LandingMover::Find(const FMoverSyncState& SyncState)
{
	return SyncState.SyncStateCollection.FindDataByType<FGSTN_LandingSyncState>();
}

bool FGSTN_LandingMover::IsJustLanded(const FGSTN_LandingSyncState* State, float WindowMs)
{
	return State && State->bOnGround && WindowMs > 0.f && State->GroundMs < WindowMs;
}

void FGSTN_LandingMover::PreMovement(UMoverComponent& MoverComp, const FMoverSyncState& FrameStart)
{
	const bool bJustLanded = IsJustLanded(Find(FrameStart), UGSTN_CombatSettings::Get().LandingStickyWindowMs);
	for (const TPair<FName, TObjectPtr<UBaseMovementMode>>& Entry : MoverComp.MovementModes)
	{
		UObject* Mode = Entry.Value;
		const FBoolProperty* Property = Mode ? CastField<FBoolProperty>(Mode->GetClass()->FindPropertyByName(JustLandedName)) : nullptr;
		if (Property)
		{
			Property->SetPropertyValue_InContainer(Mode, bJustLanded);
		}
	}
}

void FGSTN_LandingMover::PostMovement(const UMoverComponent& MoverComp, const FMoverTimeStep& TimeStep, FMoverSyncState& OutputSyncState)
{
	const UBaseMovementMode* Mode = MoverComp.FindMovementModeByName(OutputSyncState.MovementMode);
	const bool bOnGround = Mode && Mode->HasGameplayTag(Mover_IsOnGround, false);
	FGSTN_LandingSyncState& State = OutputSyncState.SyncStateCollection.FindOrAddMutableDataByType<FGSTN_LandingSyncState>();
	// A landing restarts the count with this substep; staying on the ground adds it; the air keeps nothing
	State.GroundMs = bOnGround ? FMath::Min((State.bOnGround ? State.GroundMs : 0.f) + TimeStep.StepMs, FGSTN_LandingSyncState::MaxTrackedMs) : 0.f;
	State.bOnGround = bOnGround;
}
