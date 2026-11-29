// Combat simulation (GAS-NPP fork).

#include "Movement/GSTN_LandingSyncState.h"

#include "MoverComponent.h"
#include "MoverDataModelTypes.h"
#include "MoverSimulationTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_LandingSyncState)

namespace GSTNLanding
{
	static const FName FallingModeName(TEXT("Falling"));	// DefaultModeNames::Falling, the name BP_MovementMode_Walking compared against
}

bool FGSTN_LandingSyncState::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	Super::NetSerialize(Ar, Map, bOutSuccess);
	Ar.SerializeIntPacked(reinterpret_cast<uint32&>(LandedAtMs));
	uint8 bFalling = bWasFalling ? 1 : 0;
	Ar.SerializeBits(&bFalling, 1);
	bWasFalling = bFalling != 0;
	bOutSuccess = true;
	return true;
}

void FGSTN_LandingSyncState::ToString(FAnsiStringBuilderBase& Out) const
{
	Super::ToString(Out);
	Out.Appendf("Landing: at %d ms  falling %d\n", LandedAtMs, bWasFalling ? 1 : 0);
}

bool FGSTN_LandingSyncState::ShouldReconcile(const FMoverDataStructBase& AuthorityState) const
{
	const FGSTN_LandingSyncState& Authority = static_cast<const FGSTN_LandingSyncState&>(AuthorityState);
	return bWasFalling != Authority.bWasFalling || LandedAtMs != Authority.LandedAtMs;
}

void FGSTN_LandingSyncState::Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct)
{
	*this = static_cast<const FGSTN_LandingSyncState&>(Pct < 1.f ? From : To);
}

void FGSTN_LandingSyncState::RegisterPersistentState(UMoverComponent& MoverComp)
{
	UScriptStruct* Type = FGSTN_LandingSyncState::StaticStruct();
	if (!MoverComp.PersistentSyncStateDataTypes.ContainsByPredicate([Type](const FMoverDataPersistence& Entry) { return Entry.RequiredType == Type; }))
	{
		MoverComp.PersistentSyncStateDataTypes.Add(FMoverDataPersistence(Type, true));
	}
}

void FGSTN_LandingSyncState::StepFromMovement(const FMoverTimeStep& TimeStep, FMoverSyncState& SyncState)
{
	FGSTN_LandingSyncState* Entry = SyncState.SyncStateCollection.FindMutableDataByType<FGSTN_LandingSyncState>();
	if (!Entry)
	{
		return;
	}
	const bool bFalling = SyncState.MovementMode == GSTNLanding::FallingModeName;
	if (Entry->bWasFalling && !bFalling)
	{
		Entry->LandedAtMs = FMath::RoundToInt32(TimeStep.BaseSimTimeMs);
	}
	Entry->bWasFalling = bFalling;
}

bool UGSTN_LandingUtils::IsJustLanded(const FMoverTickStartData& StartState, const FMoverTimeStep& TimeStep, float WindowSeconds)
{
	const FGSTN_LandingSyncState* Entry = StartState.SyncState.SyncStateCollection.FindDataByType<FGSTN_LandingSyncState>();
	return Entry && Entry->LandedAtMs >= 0 && TimeStep.BaseSimTimeMs - static_cast<double>(Entry->LandedAtMs) < WindowSeconds * 1000.0;
}
