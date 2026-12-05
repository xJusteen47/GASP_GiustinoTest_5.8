// Rollback plan F8: input-only replay (record a match as inputs, replay it, compare a state hash per frame).

#pragma once

#include "CoreMinimal.h"
#include "NetworkPredictionFrameHook.h"
#include "Replay/GSTN_ReplayFile.h"
#include "UObject/ObjectKey.h"
#include "UObject/WeakObjectPtr.h"

class UWorld;

/**
 * Records every authority tick of one world (inputs and a state hash per instance and frame) and plays a recording back into another
 * run of the same setup. It is the Network Prediction fork's frame hook (INetworkPredictionFrameHook), installed only while recording or
 * playing, so the simulation code is the one a match runs: a replay feeds the recorded inputs to the same models and compares the hash
 * of what they produce. Equal hashes on another machine mean the simulation is deterministic across machines, which is what an
 * inputs-only network mode needs (bandwidth plan).
 *
 * Bound to the first non-client world that ticks an authority instance after the command (the server in a PIE harness run, the host in
 * a listen match). Frames are counted from that world's first tick seen; run the command before the match starts (ExecCmds) so both
 * runs start from frame 1.
 *
 * Recording is bit exact: the recorder reads every input back from the bits it wrote, so the host's own pawn consumes the same quantized
 * input a remote client's does, and a replay can reproduce it.
 *
 * Writes to the authority state made outside the simulation are caught (the state a tick starts from differs from what the previous
 * tick produced) and recorded as a state snapshot (type 3) that the playback loads before the same tick. The playback run itself must
 * make no such writes (no scenario actions, only the players): it counts them as live writes.
 *
 * A change queued on the authority outside the tick and applied by a later tick (Mover's instant movement effects: the harness resets
 * pawns this way) reaches neither: Mover tells the hook (NotifyExternalWrite) and the next ticks of the actor's streams keep their end
 * state (type 5), which the playback loads after the same ticks.
 *
 * Clients join a few frames apart from run to run. With a player count (gstn.Replay.Record <name> <players>) the server's fixed clock
 * does not start until that many players have a pawn, in the recording and in the playback alike, so every pawn starts at frame 1.
 * With gstn.Replay.WaitForGo 1 it also waits for gstn.Replay.Go: a driver sets the match up first (kits, loadouts: server writes that
 * no state carries) the same way in both runs, while no frame is recorded, so the setup is the same start for both and not an
 * unreplayable write (golden replays, #111).
 *
 * A change outside the tick that no state carries (an ability granted or removed by server code) cannot be replayed: it is recorded as a
 * marker (type 6) and the playback result names the first one, so a divergence after it is not taken for non-determinism.
 *
 * Streams are matched by a stable key (model, owner class, driver class and name, order of first appearance), not by object name. The
 * playback holds the server's fixed clock before a frame where recorded streams started until their components exist (a client joins a
 * few frames later from run to run), so they start at their recorded frame: simulation times stored in the states stay equal. A stream
 * that still starts elsewhere (hold timed out) is replayed from its own first frame and counted in offsetStreams.
 */
class GSTNWORLDSIM_API FGSTN_Replay : public INetworkPredictionFrameHook
{
public:
	static FGSTN_Replay& Get();

	/** Players > 0: the server's clock does not start until that many players have a pawn, so every pawn starts at the same frame */
	bool StartRecording(const FString& Name, int32 Players = 0);
	bool StartPlayback(const FString& Name, FString& OutError);

	/** Saves a recording, or ends a playback and logs its result. Also called when the bound world is cleaned up */
	void Stop();

	/** With gstn.Replay.WaitForGo 1: lets the held clock start (the setup before frame 1 is done) */
	void Go();

	bool IsRecording(const UWorld* World) const;
	bool IsPlaying(const UWorld* World) const;

	/**
	 * A per-frame value of the world, not of an instance (type 4: the SimQuery frame hash). Recording: stored on the world stream.
	 * Playback: compared with the recorded value, a difference counts as a divergence of the world stream. Frame is the absolute frame.
	 */
	void SubmitWorldValue(const UWorld* World, int32 Frame, EGSTN_ReplayRecord Type, uint32 Value);

	FString DescribeStatus() const;

	/** Key of an instance's stream; Occurrences counts the keys already given, so equal drivers get #0, #1... in order of appearance */
	static FString MakeStreamKey(const TCHAR* ModelName, const UObject* Driver, TMap<FString, int32>& Occurrences);

	// INetworkPredictionFrameHook
	virtual void PreTick(const TCHAR* ModelName, UObject* Driver, int32 Frame, TFunctionRef<void(FArchive&)> SerializeInput,
		TFunctionRef<void(FArchive&)> SerializeStartState) override;
	virtual void PostTick(const TCHAR* ModelName, UObject* Driver, int32 Frame, TFunctionRef<void(FArchive&)> SerializeState) override;
	virtual bool HoldFixedTick(UWorld* World, int32 NextFrame) override;
	virtual void OnExternalWrite(UObject* Context, ENetworkPredictionExternalWrite Kind) override;

private:
	enum class EMode : uint8 { None, Record, Play };

	struct FLiveStream
	{
		int32 Index = INDEX_NONE;	// recording: index in File.Streams; playback: index of the matched recorded stream, or INDEX_NONE
		int32 FrameOffset = 0;		// playback: relative replay frame minus relative recorded frame
		uint32 LastStateHash = 0;	// hash of the state the stream's previous tick produced
		bool bHasLastState = false;
		int32 EndStateTicks = 0;	// recording: ticks left whose end state is kept (after a change queued outside the simulation)
	};

	/** Binds the world on the first call and returns the live stream of Driver, or null when the driver is not of the bound world */
	FLiveStream* ResolveStream(const TCHAR* ModelName, UObject* Driver, int32 Frame);
	const FGSTN_ReplayRecordData* FindRecord(int32 RelFrame, EGSTN_ReplayRecord Type, uint16 Stream) const;
	void BuildPlaybackIndex();
	void ReportMismatch(int32 RelFrame, uint16 Stream, const TCHAR* What, uint32 Expected, uint32 Got);
	void LogPlaybackResult();
	void OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);
	void Reset();

	EMode Mode = EMode::None;
	FString FilePath;
	FGSTN_ReplayFile File;
	TWeakObjectPtr<UWorld> BoundWorld;
	int32 StartFrame = INDEX_NONE;
	TMap<TObjectKey<UObject>, FLiveStream> LiveStreams;
	TMap<FString, int32> KeyOccurrences;
	FDelegateHandle CleanupHandle;

	// Playback
	TMap<uint64, const FGSTN_ReplayRecordData*> RecordIndex;
	TMap<FString, int32> RecordedStreamByKey;
	TSet<int32> MatchedRecordedStreams;
	int32 LastRecordedFrame = 0;
	TMap<int32, TArray<int32>> StreamsStartingAt;	// relative frame -> recorded streams whose first tick is that frame
	int32 HeldFrame = INDEX_NONE;
	double HoldStartSeconds = 0.0;
	int32 HeldFrames = 0;
	int32 WaitPlayers = 0;		// players the clock waits for before the first tick (recording: the argument; playback: the file's)
	bool bPlayersReady = false;
	double PlayersWaitStartSeconds = 0.0;
	bool bGo = false;				// gstn.Replay.Go received (only waited for with gstn.Replay.WaitForGo 1)
	double GoWaitStartSeconds = 0.0;	// when every player was present and the clock started waiting for the go
	int64 InputsApplied = 0;
	int64 InputsMissing = 0;
	int64 InputReadErrors = 0;
	int64 HashesCompared = 0;
	int64 EventsRecorded = 0;
	int64 EventsApplied = 0;
	int64 LiveWrites = 0;
	int64 EndStatesRecorded = 0;
	int64 EndStatesApplied = 0;
	int64 ExternalWritesRecorded = 0;
	int64 ExcusedWorldValues = 0;
	int64 UnreplayableRecorded = 0;
	int32 MatchedLiveWrites = 0;	// playback: outside writes matched by recorded end states near their frame (setup the game makes on both runs)
	int32 FirstUnreplayableFrame = INDEX_NONE;	// playback: first recorded frame with an outside change the replay cannot reproduce
	TSet<int32> ExcusedWorldFrames;	// playback: recorded frames whose world values differ by construction (end state loaded, early join)
	int64 HashMismatches = 0;
	int32 UnmatchedReplayStreams = 0;
	int32 OffsetStreams = 0;
	int32 EarlyStreams = 0;
	int32 FirstMismatchFrame = INDEX_NONE;
	FString FirstMismatchStream;
	TMap<int32, int64> MismatchesPerStream;
};
