// GSTN fork: see NetworkPredictionFrameHook.h
#include "NetworkPredictionFrameHook.h"

#include "Engine/World.h"
#include "NetworkPredictionWorldManager.h"

namespace UE::NetworkPrediction
{
	INetworkPredictionFrameHook* GFrameHook = nullptr;

	void SetFrameHook(INetworkPredictionFrameHook* Hook)
	{
		check(IsInGameThread());
		GFrameHook = Hook;
	}

	void NotifyExternalWrite(const UWorld* World, UObject* Context, ENetworkPredictionExternalWrite Kind)
	{
		if (!GFrameHook || !World || !Context)
		{
			return;
		}
		const UNetworkPredictionWorldManager* Manager = World->GetSubsystem<UNetworkPredictionWorldManager>();
		if (Manager && !Manager->IsInSimulationTick())
		{
			GFrameHook->OnExternalWrite(Context, Kind);
		}
	}
}
