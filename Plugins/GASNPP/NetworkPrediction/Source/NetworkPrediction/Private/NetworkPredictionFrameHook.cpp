// GSTN fork: see NetworkPredictionFrameHook.h
#include "NetworkPredictionFrameHook.h"

namespace UE::NetworkPrediction
{
	INetworkPredictionFrameHook* GFrameHook = nullptr;

	void SetFrameHook(INetworkPredictionFrameHook* Hook)
	{
		check(IsInGameThread());
		GFrameHook = Hook;
	}
}
