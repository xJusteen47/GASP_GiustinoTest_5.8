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
class UWorld;

/** What a change made on the authority outside the simulation tick is, for the frame hook (NotifyExternalWrite) */
enum class ENetworkPredictionExternalWrite : uint8
{
	/** Queued for a later tick (a Mover instant effect): the state that tick produces carries it */
	QueuedChange,
	/** A change no sync or aux state carries (an ability granted or removed): a replay cannot reproduce it from states */
	NotInState,
};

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

	/**
	 * After the tick of Frame. SerializeState writes the sync then the aux state the tick produced into a saving archive, or replaces it
	 * from a loading archive (a replay applying the result of a write it cannot reproduce)
	 */
	virtual void PostTick(const TCHAR* ModelName, UObject* Driver, int32 Frame, TFunctionRef<void(FArchive&)> SerializeState) = 0;

	/**
	 * Asked before every fixed tick of World: true holds its simulation clock at the current frame for this engine frame (no tick, and the
	 * elapsed time is dropped, not caught up). A replay holds the server until the instances the recording started at NextFrame exist
	 * (clients join a few frames later from run to run), so every instance starts at its recorded frame.
	 */
	virtual bool HoldFixedTick(UWorld* World, int32 NextFrame) { return false; }

	/**
	 * Game code queued a change on the authority outside the simulation tick that a later tick applies (Mover's queued instant movement
	 * effects: a teleport, a launch). Neither the input nor the state the tick starts from carries it, so a recorder keeps the state the
	 * next ticks of Context's actor produce. Context is a component or actor of that actor.
	 */
	virtual void OnExternalWrite(UObject* Context, ENetworkPredictionExternalWrite Kind) {}
};

namespace UE::NetworkPrediction
{
	/** The hook, or null. Set it from the game thread, outside a tick; the caller owns the object and clears it before destroying it */
	extern NETWORKPREDICTION_API INetworkPredictionFrameHook* GFrameHook;
	NETWORKPREDICTION_API void SetFrameHook(INetworkPredictionFrameHook* Hook);

	/** Forwards to the hook's OnExternalWrite when a hook is set and World is not inside its Network Prediction tick. Cheap when unset */
	NETWORKPREDICTION_API void NotifyExternalWrite(const UWorld* World, UObject* Context,
		ENetworkPredictionExternalWrite Kind = ENetworkPredictionExternalWrite::QueuedChange);
}
