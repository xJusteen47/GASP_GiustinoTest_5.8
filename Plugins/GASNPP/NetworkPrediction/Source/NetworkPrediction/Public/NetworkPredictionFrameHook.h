// GSTN fork (rollback plan F8, input-only replay): one global hook called around every authority tick of the fixed tick service.
// It lets a project-side recorder write each instance's input and the state it produced, and lets a player overwrite the input of the
// same instance with a recorded one, without knowing the model types: the hook receives serialize callbacks that use the model's own
// NetSerialize (FNetworkPredictionDriver<ModelDef>::NetSerialize, no package map, no delta base).
//
// Called only for ROLE_Authority instances and never in a re-simulation, so a recording is the confirmed history of the authority and
// a replay drives the same simulation code a match ran. Inert when no hook is set (one pointer read per instance tick).
#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

class UObject;

class INetworkPredictionFrameHook
{
public:
	virtual ~INetworkPredictionFrameHook() = default;

	/**
	 * Before the tick of Frame (the output frame), with the input the tick is about to consume. SerializeInput saves the input into a
	 * saving archive, or loads it from a loading archive (the replay overwrites it). SerializeStartState does the same with the sync then
	 * aux state the tick starts from: it differs from what the previous tick produced when something wrote the authority state outside
	 * the simulation (a teleport, a server-only effect, a test harness), and a replay must apply the same write. Driver is the model's
	 * driver when it is a UObject, else null.
	 */
	virtual void PreTick(const TCHAR* ModelName, UObject* Driver, int32 Frame, TFunctionRef<void(FArchive&)> SerializeInput,
		TFunctionRef<void(FArchive&)> SerializeStartState) = 0;

	/** After the tick of Frame. SerializeState writes the sync then the aux state the tick produced (saving archives only) */
	virtual void PostTick(const TCHAR* ModelName, UObject* Driver, int32 Frame, TFunctionRef<void(FArchive&)> SerializeState) = 0;

	/**
	 * Asked before every fixed tick of World: true holds its simulation clock at the current frame for this engine frame (no tick, and the
	 * elapsed time is dropped, not caught up). A replay holds the server until the instances the recording started at NextFrame exist
	 * (clients join a few frames later from run to run), so every instance starts at its recorded frame.
	 */
	virtual bool HoldFixedTick(UWorld* World, int32 NextFrame) { return false; }
};

namespace UE::NetworkPrediction
{
	/** The hook, or null. Set it from the game thread, outside a tick; the caller owns the object and clears it before destroying it */
	extern NETWORKPREDICTION_API INetworkPredictionFrameHook* GFrameHook;
	NETWORKPREDICTION_API void SetFrameHook(INetworkPredictionFrameHook* Hook);
}
