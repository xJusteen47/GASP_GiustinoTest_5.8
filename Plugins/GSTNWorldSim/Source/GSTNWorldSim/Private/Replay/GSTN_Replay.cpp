// Rollback plan F8: see GSTN_Replay.h

#include "Replay/GSTN_Replay.h"

#include "Components/ActorComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "UObject/UObjectIterator.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Logging/StructuredLog.h"
#include "NetworkPredictionWorldManager.h"
#include "Replay/GSTN_ReplayArchive.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNReplay, Log, All);

namespace GSTNReplay
{
	static int32 MaxMismatchLogs = 10;

	static int32 EndStateTicks = 4;
	static FAutoConsoleVariableRef CVarEndStateTicks(TEXT("gstn.Replay.EndStateTicks"), EndStateTicks,
		TEXT("Recording: after a change queued outside the simulation (a server teleport), how many ticks of the actor's streams keep their end state."));
	static int32 LiveWriteWindow = 60;
	static FAutoConsoleVariableRef CVarLiveWriteWindow(TEXT("gstn.Replay.LiveWriteWindow"), LiveWriteWindow,
		TEXT("Playback: an outside write the playback makes itself is matched (not counted in liveWrites) when the recording kept end states of the same actor within this many frames."));
	static FAutoConsoleVariableRef CVarMaxMismatchLogs(TEXT("gstn.Replay.MaxMismatchLogs"), MaxMismatchLogs,
		TEXT("Playback: how many hash mismatches are logged one by one (the result line counts all of them)."));

	static uint64 RecordKey(int32 RelFrame, EGSTN_ReplayRecord Type, uint16 Stream)
	{
		return (uint64(uint32(RelFrame)) << 32) | (uint64(Type) << 16) | uint64(Stream);
	}
}

FGSTN_Replay& FGSTN_Replay::Get()
{
	static FGSTN_Replay Instance;
	return Instance;
}

FString FGSTN_Replay::MakeStreamKey(const TCHAR* ModelName, const UObject* Driver, TMap<FString, int32>& Occurrences)
{
	FString Base = ModelName ? ModelName : TEXT("?");
	if (const UActorComponent* Component = Cast<UActorComponent>(Driver))
	{
		// Component names are their property or construction names: stable across runs, unlike actor names (BP_X_C_3)
		const AActor* Owner = Component->GetOwner();
		Base += FString::Printf(TEXT("|%s|%s|%s"), Owner ? *Owner->GetClass()->GetName() : TEXT("-"), *Component->GetClass()->GetName(),
			*Component->GetName());
	}
	else if (Driver)
	{
		Base += FString::Printf(TEXT("|%s"), *Driver->GetClass()->GetName());
	}
	int32& Count = Occurrences.FindOrAdd(Base);
	return FString::Printf(TEXT("%s#%d"), *Base, Count++);
}

bool FGSTN_Replay::StartRecording(const FString& Name, int32 Players)
{
	Stop();
	Reset();
	Mode = EMode::Record;
	WaitPlayers = FMath::Max(0, Players);
	File.PlayersAtStart = WaitPlayers;
	FilePath = FGSTN_ReplayFile::PathForName(Name);
	CleanupHandle = FWorldDelegates::OnWorldCleanup.AddRaw(this, &FGSTN_Replay::OnWorldCleanup);
	UE::NetworkPrediction::SetFrameHook(this);
	UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: recording to {Path} from the next authority tick", FilePath);
	return true;
}

bool FGSTN_Replay::StartPlayback(const FString& Name, FString& OutError)
{
	Stop();
	Reset();
	FilePath = FGSTN_ReplayFile::PathForName(Name);
	if (!File.LoadFromFile(FilePath, OutError))
	{
		Reset();
		return false;
	}
	Mode = EMode::Play;
	WaitPlayers = File.PlayersAtStart;
	BuildPlaybackIndex();
	CleanupHandle = FWorldDelegates::OnWorldCleanup.AddRaw(this, &FGSTN_Replay::OnWorldCleanup);
	UE::NetworkPrediction::SetFrameHook(this);
	UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: playing {Path} ({Streams} streams, {Frames} frames, map {Map}) from the next authority tick",
		FilePath, File.Streams.Num(), File.Frames.Num(), File.Map);
	return true;
}

void FGSTN_Replay::Stop()
{
	if (Mode == EMode::None)
	{
		return;
	}
	if (UE::NetworkPrediction::GFrameHook == this)
	{
		UE::NetworkPrediction::SetFrameHook(nullptr);
	}
	FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);

	if (Mode == EMode::Record)
	{
		const bool bSaved = File.SaveToFile(FilePath);
		UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: recording {Result} {Path}: {Streams} streams, {Frames} frames, {Inputs} inputs, {Hashes} state hashes, {Events} state snapshots ({Writes} outside writes, the rest first ticks), {Queued} queued outside changes ({EndStates} end states), {Unreplayable} unreplayable writes",
			bSaved ? TEXT("saved") : TEXT("NOT saved"), FilePath, File.Streams.Num(), File.Frames.Num(),
			File.CountRecords(EGSTN_ReplayRecord::Input), File.CountRecords(EGSTN_ReplayRecord::StateHash),
			File.CountRecords(EGSTN_ReplayRecord::Event), EventsRecorded, ExternalWritesRecorded, EndStatesRecorded, UnreplayableRecorded);
	}
	else
	{
		LogPlaybackResult();
	}
	Reset();
}

void FGSTN_Replay::Go()
{
	if (Mode == EMode::None)
	{
		UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: go without a recording or a playback");
		return;
	}
	bGo = true;
	UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: go{Bound}", BoundWorld.IsValid() ? TEXT(" (the clock had already started)") : TEXT(""));
}

void FGSTN_Replay::Reset()
{
	Mode = EMode::None;
	File = FGSTN_ReplayFile();
	BoundWorld.Reset();
	StartFrame = INDEX_NONE;
	LiveStreams.Reset();
	KeyOccurrences.Reset();
	CleanupHandle.Reset();
	RecordIndex.Reset();
	RecordedStreamByKey.Reset();
	StreamsStartingAt.Reset();
	HeldFrame = INDEX_NONE;
	HoldStartSeconds = 0.0;
	HeldFrames = 0;
	WaitPlayers = 0;
	bPlayersReady = false;
	PlayersWaitStartSeconds = 0.0;
	bGo = false;
	GoWaitStartSeconds = 0.0;
	MatchedRecordedStreams.Reset();
	LastRecordedFrame = 0;
	InputsApplied = InputsMissing = InputReadErrors = HashesCompared = HashMismatches = 0;
	EventsRecorded = EventsApplied = LiveWrites = MatchedLiveWrites = 0;
	EndStatesRecorded = EndStatesApplied = ExternalWritesRecorded = ExcusedWorldValues = UnreplayableRecorded = 0;
	FirstUnreplayableFrame = INDEX_NONE;
	ExcusedWorldFrames.Reset();
	UnmatchedReplayStreams = OffsetStreams = EarlyStreams = 0;
	FirstMismatchFrame = INDEX_NONE;
	FirstMismatchStream.Reset();
	MismatchesPerStream.Reset();
}

bool FGSTN_Replay::IsRecording(const UWorld* World) const
{
	return Mode == EMode::Record && World && BoundWorld.Get() == World;
}

bool FGSTN_Replay::IsPlaying(const UWorld* World) const
{
	return Mode == EMode::Play && World && BoundWorld.Get() == World;
}

void FGSTN_Replay::OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	if (World && BoundWorld.Get() == World)
	{
		Stop();
	}
}

void FGSTN_Replay::BuildPlaybackIndex()
{
	for (const FGSTN_ReplayFrame& Frame : File.Frames)
	{
		for (const FGSTN_ReplayRecordData& Record : Frame.Records)
		{
			RecordIndex.Add(GSTNReplay::RecordKey(Frame.Frame, static_cast<EGSTN_ReplayRecord>(Record.Type), Record.Stream), &Record);
		}
		LastRecordedFrame = FMath::Max(LastRecordedFrame, Frame.Frame);
	}
	for (int32 i = 0; i < File.Streams.Num(); ++i)
	{
		RecordedStreamByKey.Add(File.Streams[i].Key, i);
		StreamsStartingAt.FindOrAdd(File.Streams[i].FirstFrame).Add(i);
	}
	for (const FGSTN_ReplayFrame& Frame : File.Frames)
	{
		if (Frame.Records.ContainsByPredicate([](const FGSTN_ReplayRecordData& Record) { return Record.Type == static_cast<uint8>(EGSTN_ReplayRecord::Unreplayable); }))
		{
			FirstUnreplayableFrame = Frame.Frame;
			break;
		}
	}
}

const FGSTN_ReplayRecordData* FGSTN_Replay::FindRecord(int32 RelFrame, EGSTN_ReplayRecord Type, uint16 Stream) const
{
	const FGSTN_ReplayRecordData* const* Found = RecordIndex.Find(GSTNReplay::RecordKey(RelFrame, Type, Stream));
	return Found ? *Found : nullptr;
}

FGSTN_Replay::FLiveStream* FGSTN_Replay::ResolveStream(const TCHAR* ModelName, UObject* Driver, int32 Frame)
{
	if (!Driver)
	{
		return nullptr;	// a model whose driver is not a UObject has no stable key: not recorded (none in the project today)
	}
	UWorld* World = Driver->GetWorld();
	if (!World)
	{
		return nullptr;
	}
	if (!BoundWorld.IsValid())
	{
		if (World->GetNetMode() == NM_Client)
		{
			return nullptr;
		}
		BoundWorld = World;
		StartFrame = Frame;
		if (Mode == EMode::Record)
		{
			File.Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
			const UNetworkPredictionWorldManager* Manager = World->GetSubsystem<UNetworkPredictionWorldManager>();
			File.StepMS = Manager ? Manager->GetFixedTickState().FixedStepMS : 0;
			File.StartFrame = Frame;
		}
		else if (!File.Map.IsEmpty() && File.Map != UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()))
		{
			UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: recorded on {Recorded}, playing on {Current}", File.Map,
				UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()));
		}
		UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: bound to {World} at frame {Frame}", World->GetName(), Frame);
	}
	else if (BoundWorld.Get() != World)
	{
		return nullptr;
	}

	if (FLiveStream* Found = LiveStreams.Find(Driver))
	{
		return Found;
	}

	const FString Key = MakeStreamKey(ModelName, Driver, KeyOccurrences);
	const int32 RelFrame = Frame - StartFrame;
	FLiveStream& New = LiveStreams.Add(Driver);
	if (Mode == EMode::Record)
	{
		if (File.Streams.Num() >= GSTN_ReplayWorldStream)
		{
			LiveStreams.Remove(Driver);
			return nullptr;
		}
		FGSTN_ReplayStream& Stream = File.Streams.AddDefaulted_GetRef();
		Stream.Model = ModelName;
		Stream.Key = Key;
		Stream.FirstFrame = RelFrame;
		New.Index = File.Streams.Num() - 1;
	}
	else if (const int32* Recorded = RecordedStreamByKey.Find(Key))
	{
		New.Index = *Recorded;
		New.FrameOffset = RelFrame - File.Streams[*Recorded].FirstFrame;
		MatchedRecordedStreams.Add(*Recorded);
		if (New.FrameOffset < 0)
		{
			// Joined earlier than recorded (the hold only covers a late join): it keeps the recorded frame numbers, ticks on its live input
			// until its recorded first frame, and the start snapshot recorded there (type 3) puts it in the recorded state
			++EarlyStreams;
			UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: {Key} joined {Frames} frames before its recorded start: it starts from the recorded snapshot at frame {First}",
				Key, -New.FrameOffset, File.Streams[*Recorded].FirstFrame);
			New.FrameOffset = 0;
		}
		else if (New.FrameOffset != 0)
		{
			++OffsetStreams;
			UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: {Key} starts {Offset} frames off its recorded start: replayed from its own first frame, interactions with other streams may diverge",
				Key, New.FrameOffset);
		}
	}
	else
	{
		++UnmatchedReplayStreams;
		UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: {Key} is not in the recording: it keeps its live input", Key);
	}
	return &New;
}

void FGSTN_Replay::PreTick(const TCHAR* ModelName, UObject* Driver, int32 Frame, TFunctionRef<void(FArchive&)> SerializeInput,
	TFunctionRef<void(FArchive&)> SerializeStartState)
{
	FLiveStream* Stream = Mode != EMode::None ? ResolveStream(ModelName, Driver, Frame) : nullptr;
	if (!Stream || Stream->Index == INDEX_NONE)
	{
		return;
	}
	const int32 RelFrame = Frame - StartFrame;

	// The state this tick starts from: equal to what the previous tick produced unless something wrote it outside the simulation
	FGSTN_ReplayBitWriter StartWriter;
	SerializeStartState(StartWriter);
	const uint32 StartHash = GSTNReplay::Fnv1a(StartWriter.GetData(), static_cast<int32>(StartWriter.GetNumBytes()));
	const bool bOutsideWrite = Stream->bHasLastState && StartHash != Stream->LastStateHash;

	if (Mode == EMode::Record)
	{
		if (!Stream->bHasLastState || bOutsideWrite)
		{
			// Bit exact like the input: the tick starts from the state as read back from the recorded bits
			FGSTN_ReplayBitReader StartReader(StartWriter.GetData(), StartWriter.GetNumBits());
			SerializeStartState(StartReader);

			FGSTN_ReplayRecordData Event;
			Event.Stream = static_cast<uint16>(Stream->Index);
			Event.Type = static_cast<uint8>(EGSTN_ReplayRecord::Event);
			Event.NumBits = static_cast<uint32>(StartWriter.GetNumBits());
			Event.Bytes = StartWriter.CopyBytes();
			File.AddRecord(RelFrame, MoveTemp(Event));
			if (bOutsideWrite && ++EventsRecorded <= GSTNReplay::MaxMismatchLogs)
			{
				UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: outside write to {Key} before frame {Frame}: recorded as a state snapshot",
					File.Streams[Stream->Index].Key, RelFrame);
			}
		}

		FGSTN_ReplayBitWriter Writer;
		SerializeInput(Writer);
		if (Writer.IsError())
		{
			UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: input of {Key} frame {Frame} did not serialize", File.Streams[Stream->Index].Key, RelFrame);
			return;
		}

		// Bit exact: the tick consumes the input as read back from the recorded bits (what a remote client's input already is)
		FGSTN_ReplayBitReader Reader(Writer.GetData(), Writer.GetNumBits());
		SerializeInput(Reader);

		FGSTN_ReplayRecordData Record;
		Record.Stream = static_cast<uint16>(Stream->Index);
		Record.Type = static_cast<uint8>(EGSTN_ReplayRecord::Input);
		Record.NumBits = static_cast<uint32>(Writer.GetNumBits());
		Record.Bytes = Writer.CopyBytes();
		File.AddRecord(RelFrame, MoveTemp(Record));
		return;
	}

	const int32 RecordedFrame = RelFrame - Stream->FrameOffset;
	if (RecordedFrame > LastRecordedFrame)
	{
		if (RelFrame > LastRecordedFrame + FMath::Abs(Stream->FrameOffset) + 1)
		{
			UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: end of the recording at frame {Frame}", RelFrame);
			Stop();
		}
		return;
	}

	// A write the playback makes at the frame of a recorded one is the same write (spawn setup, granted effects): the snapshot replaces it
	const FGSTN_ReplayRecordData* Event = RecordedFrame >= 0 ? FindRecord(RecordedFrame, EGSTN_ReplayRecord::Event, static_cast<uint16>(Stream->Index)) : nullptr;
	if (bOutsideWrite && !Event && ++LiveWrites <= GSTNReplay::MaxMismatchLogs)
	{
		UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: the playback itself wrote {Key} outside the simulation before frame {Frame} (run the playback without scenario actions)",
			File.Streams[Stream->Index].Key, RelFrame);
	}
	if (Event)
	{
		FGSTN_ReplayBitReader EventReader(Event->Bytes.GetData(), Event->NumBits);
		SerializeStartState(EventReader);
		if (EventReader.IsError())
		{
			++InputReadErrors;
		}
		else
		{
			++EventsApplied;
		}
	}

	if (RecordedFrame < File.Streams[Stream->Index].FirstFrame)
	{
		// An early join before its recorded first tick: nothing recorded yet, and its queries make this frame's world values differ
		ExcusedWorldFrames.Add(RecordedFrame);
		return;
	}

	const FGSTN_ReplayRecordData* Record = RecordedFrame >= 0 ? FindRecord(RecordedFrame, EGSTN_ReplayRecord::Input, static_cast<uint16>(Stream->Index)) : nullptr;
	if (!Record)
	{
		++InputsMissing;
		return;
	}
	FGSTN_ReplayBitReader Reader(Record->Bytes.GetData(), Record->NumBits);
	SerializeInput(Reader);
	if (Reader.IsError())
	{
		++InputReadErrors;
		return;
	}
	++InputsApplied;
}

void FGSTN_Replay::PostTick(const TCHAR* ModelName, UObject* Driver, int32 Frame, TFunctionRef<void(FArchive&)> SerializeState)
{
	FLiveStream* Stream = Mode != EMode::None ? ResolveStream(ModelName, Driver, Frame) : nullptr;
	if (!Stream || Stream->Index == INDEX_NONE)
	{
		return;
	}
	const int32 RelFrame = Frame - StartFrame;
	const int32 RecordedFrame = RelFrame - Stream->FrameOffset;

	// Playback: a tick after a write the replay cannot reproduce (a queued teleport) ends on the recorded state
	if (Mode == EMode::Play)
	{
		if (const FGSTN_ReplayRecordData* EndState = RecordedFrame >= 0 ? FindRecord(RecordedFrame, EGSTN_ReplayRecord::EndState, static_cast<uint16>(Stream->Index)) : nullptr)
		{
			FGSTN_ReplayBitReader EndReader(EndState->Bytes.GetData(), EndState->NumBits);
			SerializeState(EndReader);
			if (EndReader.IsError())
			{
				++InputReadErrors;
			}
			else
			{
				++EndStatesApplied;
				ExcusedWorldFrames.Add(RecordedFrame);
			}
		}
	}

	FGSTN_ReplayBitWriter Writer;
	SerializeState(Writer);
	uint32 Hash = GSTNReplay::Fnv1a(Writer.GetData(), static_cast<int32>(Writer.GetNumBytes()));

	if (Mode == EMode::Record && Stream->EndStateTicks > 0)
	{
		--Stream->EndStateTicks;
		// Bit exact: the next tick starts from the state as read back from the recorded bits, as the playback's does
		FGSTN_ReplayBitReader EndReader(Writer.GetData(), Writer.GetNumBits());
		SerializeState(EndReader);

		FGSTN_ReplayRecordData EndState;
		EndState.Stream = static_cast<uint16>(Stream->Index);
		EndState.Type = static_cast<uint8>(EGSTN_ReplayRecord::EndState);
		EndState.NumBits = static_cast<uint32>(Writer.GetNumBits());
		EndState.Bytes = Writer.CopyBytes();
		File.AddRecord(RelFrame, MoveTemp(EndState));
		++EndStatesRecorded;

		// A state read back does not always write the same bits again (lossy fields): hash what the read-back state writes, which is
		// what the next tick starts from and what the playback hashes after loading the same record
		FGSTN_ReplayBitWriter Rewriter;
		SerializeState(Rewriter);
		Hash = GSTNReplay::Fnv1a(Rewriter.GetData(), static_cast<int32>(Rewriter.GetNumBytes()));
	}
	Stream->LastStateHash = Hash;
	Stream->bHasLastState = true;

	if (Mode == EMode::Record)
	{
		File.AddRecord(RelFrame, FGSTN_ReplayRecordData::MakeUInt32(static_cast<uint16>(Stream->Index), EGSTN_ReplayRecord::StateHash, Hash));
		return;
	}

	if (const FGSTN_ReplayRecordData* Record = RecordedFrame >= 0 ? FindRecord(RecordedFrame, EGSTN_ReplayRecord::StateHash, static_cast<uint16>(Stream->Index)) : nullptr)
	{
		++HashesCompared;
		const uint32 Expected = Record->AsUInt32();
		if (Expected != Hash)
		{
			ReportMismatch(RecordedFrame, static_cast<uint16>(Stream->Index), TEXT("state"), Expected, Hash);
		}
	}
}

void FGSTN_Replay::OnExternalWrite(UObject* Context, ENetworkPredictionExternalWrite Kind)
{
	const AActor* Actor = Cast<AActor>(Context);
	if (const UActorComponent* Component = Cast<UActorComponent>(Context))
	{
		Actor = Component->GetOwner();
	}
	if (Mode == EMode::None || !Actor || BoundWorld.Get() != Actor->GetWorld())
	{
		return;
	}

	if (Mode == EMode::Play)
	{
		// A setup write the game itself makes on both runs (a component queueing its Mover modifiers once its simulation exists) lands a
		// few frames apart from run to run. When the recording kept end states for one of the actor's streams near this frame, those
		// recorded states replace what the live write produces: the write is matched, not a scenario action, and the hashes still judge
		// any frame in between
		const UNetworkPredictionWorldManager* PlayManager = Actor->GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
		const int32 PlayRelFrame = (PlayManager ? PlayManager->GetFixedTickState().GetNextTimeStep().Frame : StartFrame) - StartFrame;
		for (const TPair<TObjectKey<UObject>, FLiveStream>& Pair : LiveStreams)
		{
			const UObject* Driver = Pair.Key.ResolveObjectPtr();
			const UActorComponent* DriverComponent = Cast<UActorComponent>(Driver);
			if (Pair.Value.Index == INDEX_NONE || !(Driver == Actor || (DriverComponent && DriverComponent->GetOwner() == Actor)))
			{
				continue;
			}
			const int32 RecordedFrame = PlayRelFrame - Pair.Value.FrameOffset;
			for (int32 Delta = -GSTNReplay::LiveWriteWindow; Delta <= GSTNReplay::LiveWriteWindow; ++Delta)
			{
				if (RecordedFrame + Delta >= 0 && FindRecord(RecordedFrame + Delta, EGSTN_ReplayRecord::EndState, static_cast<uint16>(Pair.Value.Index)))
				{
					++MatchedLiveWrites;
					UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: change queued on {Actor} outside the simulation at frame {Frame}, matched by recorded end states {Delta} frames away",
						Actor->GetClass()->GetName(), RecordedFrame, Delta);
					return;
				}
			}
		}
		if (++LiveWrites <= GSTNReplay::MaxMismatchLogs)
		{
			UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: the playback itself queued a change on {Actor} outside the simulation (run the playback without scenario actions)",
				Actor->GetClass()->GetName());
		}
		return;
	}

	if (Kind == ENetworkPredictionExternalWrite::NotInState)
	{
		// Marker on the frame the next tick computes (the change lands before it)
		const UNetworkPredictionWorldManager* Manager = Actor->GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
		const int32 NextFrame = Manager ? Manager->GetFixedTickState().GetNextTimeStep().Frame : StartFrame;
		File.AddRecord(NextFrame - StartFrame, FGSTN_ReplayRecordData::MakeUInt32(GSTN_ReplayWorldStream, EGSTN_ReplayRecord::Unreplayable, 1));
		if (++UnreplayableRecorded <= GSTNReplay::MaxMismatchLogs)
		{
			UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: {Context} on {Actor} changed outside the simulation before frame {Frame} and no state carries it: the playback will diverge from there",
				Context->GetClass()->GetName(), Actor->GetClass()->GetName(), NextFrame - StartFrame);
		}
		return;
	}

	// Every stream of the actor keeps what its next ticks produce: the effect lands on the next tick (a scheduled one a little later)
	int32 Marked = 0;
	for (TPair<TObjectKey<UObject>, FLiveStream>& Pair : LiveStreams)
	{
		const UObject* Driver = Pair.Key.ResolveObjectPtr();
		const UActorComponent* DriverComponent = Cast<UActorComponent>(Driver);
		if (Pair.Value.Index != INDEX_NONE && (Driver == Actor || (DriverComponent && DriverComponent->GetOwner() == Actor)))
		{
			Pair.Value.EndStateTicks = GSTNReplay::EndStateTicks;
			++Marked;
		}
	}
	if (++ExternalWritesRecorded <= GSTNReplay::MaxMismatchLogs)
	{
		UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: change queued on {Actor} outside the simulation: the next {Ticks} ticks of its {Streams} streams keep their end state",
			Actor->GetClass()->GetName(), GSTNReplay::EndStateTicks, Marked);
	}
}

namespace GSTNReplay
{
	static float MaxHoldSeconds = 30.f;
	static FAutoConsoleVariableRef CVarMaxHoldSeconds(TEXT("gstn.Replay.MaxHoldSeconds"), MaxHoldSeconds,
		TEXT("Playback: how long the server's clock may be held waiting for the instances a recorded frame started (a client join)."));
	static int32 WaitForGo = 0;
	static FAutoConsoleVariableRef CVarWaitForGo(TEXT("gstn.Replay.WaitForGo"), WaitForGo,
		TEXT("Recording and playback: 1 = after the players are present the server's clock also waits for gstn.Replay.Go (at most gstn.Replay.MaxHoldSeconds), so a driver can set the match up (kits, loadouts) before frame 1, the same way in both runs."));

	/** The part of a stream key after the model and before the occurrence: what a live component can be matched on before it ticks */
	static FString OwnerPart(const FString& Key)
	{
		int32 Bar = INDEX_NONE;
		int32 Hash = INDEX_NONE;
		Key.FindChar(TEXT('|'), Bar);
		Key.FindLastChar(TEXT('#'), Hash);
		return Bar != INDEX_NONE && Hash > Bar ? Key.Mid(Bar + 1, Hash - Bar - 1) : FString();
	}
}

bool FGSTN_Replay::HoldFixedTick(UWorld* World, int32 NextFrame)
{
	// Before the first tick, recording and playback alike: hold until every player has a pawn, so they all start at the same frame, and
	// with gstn.Replay.WaitForGo until the driver has set the match up (gstn.Replay.Go)
	const bool bWaitGo = GSTNReplay::WaitForGo != 0;
	if (Mode != EMode::None && (WaitPlayers > 0 || bWaitGo) && !bPlayersReady && World && World->GetNetMode() != NM_Client && !BoundWorld.IsValid())
	{
		const double Now = FPlatformTime::Seconds();
		if (GoWaitStartSeconds == 0.0)
		{
			int32 Players = 0;
			if (const AGameStateBase* GameState = World->GetGameState())
			{
				for (const APlayerState* PlayerState : GameState->PlayerArray)
				{
					Players += PlayerState && PlayerState->GetPawn() ? 1 : 0;
				}
			}
			if (PlayersWaitStartSeconds == 0.0)
			{
				PlayersWaitStartSeconds = Now;
			}
			if (Players < WaitPlayers && Now - PlayersWaitStartSeconds <= GSTNReplay::MaxHoldSeconds)
			{
				return true;
			}
			UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: {Players} of {Wanted} players present after {Seconds} s{Go}",
				Players, WaitPlayers, FString::Printf(TEXT("%.2f"), Now - PlayersWaitStartSeconds),
				bWaitGo ? TEXT(", waiting for gstn.Replay.Go") : TEXT(""));
			GoWaitStartSeconds = Now;
		}
		if (bWaitGo && !bGo && Now - GoWaitStartSeconds <= GSTNReplay::MaxHoldSeconds)
		{
			return true;
		}
		if (bWaitGo && !bGo)
		{
			UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: no gstn.Replay.Go in {Seconds} s: the clock starts without it", GSTNReplay::MaxHoldSeconds);
		}
		bPlayersReady = true;
		UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: clock starts at frame {Frame} after {Seconds} s", NextFrame,
			FString::Printf(TEXT("%.2f"), Now - PlayersWaitStartSeconds));
		return false;
	}

	if (Mode != EMode::Play || !World || BoundWorld.Get() != World || StartFrame == INDEX_NONE)
	{
		return false;
	}
	const int32 RelFrame = NextFrame - StartFrame;
	const TArray<int32>* Starting = StreamsStartingAt.Find(RelFrame);
	if (!Starting)
	{
		return false;
	}

	// Every owner part (owner class, driver class and name) must have as many live drivers as the recording had streams started by now
	TMap<FString, int32> Needed;
	for (const int32 StreamIndex : *Starting)
	{
		const FString Part = GSTNReplay::OwnerPart(File.Streams[StreamIndex].Key);
		if (Part.Contains(TEXT("|")) && !Needed.Contains(Part))	// component drivers only: an actor driver is not looked up
		{
			int32 Count = 0;
			TMap<FString, int32> PerModel;
			for (const FGSTN_ReplayStream& Stream : File.Streams)
			{
				if (Stream.FirstFrame <= RelFrame && GSTNReplay::OwnerPart(Stream.Key) == Part)
				{
					Count = FMath::Max(Count, ++PerModel.FindOrAdd(Stream.Model));
				}
			}
			Needed.Add(Part, Count);
		}
	}

	TMap<FString, int32> Live;
	for (TObjectIterator<UActorComponent> It; It; ++It)
	{
		if (It->GetWorld() == World && !It->IsTemplate() && It->IsRegistered())
		{
			const AActor* Owner = It->GetOwner();
			const FString Part = FString::Printf(TEXT("%s|%s|%s"), Owner ? *Owner->GetClass()->GetName() : TEXT("-"), *It->GetClass()->GetName(), *It->GetName());
			if (Needed.Contains(Part))
			{
				++Live.FindOrAdd(Part);
			}
		}
	}

	bool bMissing = false;
	for (const TPair<FString, int32>& Pair : Needed)
	{
		bMissing |= Live.FindRef(Pair.Key) < Pair.Value;
	}

	const double Now = FPlatformTime::Seconds();
	if (!bMissing)
	{
		if (HeldFrame == NextFrame)
		{
			UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: held frame {Frame} for {Seconds} s until its recorded instances existed", RelFrame,
				FString::Printf(TEXT("%.2f"), Now - HoldStartSeconds));
		}
		HeldFrame = INDEX_NONE;
		return false;
	}
	if (HeldFrame != NextFrame)
	{
		HeldFrame = NextFrame;
		HoldStartSeconds = Now;
		++HeldFrames;
	}
	if (Now - HoldStartSeconds > GSTNReplay::MaxHoldSeconds)
	{
		UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: the instances recorded at frame {Frame} did not appear in {Seconds} s: the clock goes on without them",
			RelFrame, GSTNReplay::MaxHoldSeconds);
		StreamsStartingAt.Remove(RelFrame);
		HeldFrame = INDEX_NONE;
		return false;
	}
	return true;
}

void FGSTN_Replay::SubmitWorldValue(const UWorld* World, int32 Frame, EGSTN_ReplayRecord Type, uint32 Value)
{
	if (Mode == EMode::None || !World || BoundWorld.Get() != World || StartFrame == INDEX_NONE)
	{
		return;
	}
	const int32 RelFrame = Frame - StartFrame;
	if (RelFrame < 0)
	{
		return;
	}
	if (Mode == EMode::Record)
	{
		File.AddRecord(RelFrame, FGSTN_ReplayRecordData::MakeUInt32(GSTN_ReplayWorldStream, Type, Value));
		return;
	}
	// The queries of a tick whose end state the playback loads ran from the unchanged state (the queued change it cannot reproduce):
	// that frame's world values differ by construction
	if (ExcusedWorldFrames.Contains(RelFrame))
	{
		++ExcusedWorldValues;
		return;
	}
	if (const FGSTN_ReplayRecordData* Record = FindRecord(RelFrame, Type, GSTN_ReplayWorldStream))
	{
		++HashesCompared;
		if (Record->AsUInt32() != Value)
		{
			ReportMismatch(RelFrame, GSTN_ReplayWorldStream, *FString::Printf(TEXT("world type %d"), int32(Type)), Record->AsUInt32(), Value);
		}
	}
}

void FGSTN_Replay::ReportMismatch(int32 RelFrame, uint16 Stream, const TCHAR* What, uint32 Expected, uint32 Got)
{
	++HashMismatches;
	++MismatchesPerStream.FindOrAdd(Stream);
	const FString StreamName = Stream == GSTN_ReplayWorldStream ? FString(TEXT("world")) : File.Streams[Stream].Key;
	if (FirstMismatchFrame == INDEX_NONE || RelFrame < FirstMismatchFrame)
	{
		FirstMismatchFrame = RelFrame;
		FirstMismatchStream = StreamName;
	}
	if (HashMismatches <= GSTNReplay::MaxMismatchLogs)
	{
		UE_LOGFMT(LogGSTNReplay, Warning, "GSTN Replay: {What} hash differs at recorded frame {Frame} on {Stream}: recorded {Expected} replayed {Got}",
			What, RelFrame, StreamName, FString::Printf(TEXT("%08x"), Expected), FString::Printf(TEXT("%08x"), Got));
	}
}

void FGSTN_Replay::LogPlaybackResult()
{
	const int32 UnmatchedRecorded = File.Streams.Num() - MatchedRecordedStreams.Num();
	const bool bOk = HashesCompared > 0 && HashMismatches == 0 && InputReadErrors == 0 && LiveWrites == 0;
	// UE_LOGFMT takes at most 16 arguments: the stream start counters go in as one preformatted field
	const FString StartCounters = FString::Printf(TEXT("offsetStreams=%d earlyStreams=%d heldFrames=%d firstUnreplayable=%d matchedLiveWrites=%d"), OffsetStreams, EarlyStreams,
		HeldFrames, FirstUnreplayableFrame, MatchedLiveWrites);
	UE_LOGFMT(LogGSTNReplay, Display,
		"GSTN Replay: RESULT {Result} hashes={Hashes} mismatches={Mismatches} first={First} stream={Stream} inputs={Inputs} missing={Missing} readErrors={ReadErrors} events={Events} endStates={EndStates} excusedWorld={Excused} liveWrites={LiveWrites} unmatchedRecorded={UnmatchedRecorded} unmatchedReplay={UnmatchedReplay} {StartCounters}",
		bOk ? TEXT("OK") : TEXT("DIVERGED"), HashesCompared, HashMismatches, FirstMismatchFrame, FirstMismatchStream.IsEmpty() ? FString(TEXT("-")) : FirstMismatchStream,
		InputsApplied, InputsMissing, InputReadErrors, EventsApplied, EndStatesApplied, ExcusedWorldValues, LiveWrites, UnmatchedRecorded, UnmatchedReplayStreams, StartCounters);
	for (const TPair<int32, int64>& Pair : MismatchesPerStream)
	{
		const FString StreamName = Pair.Key == GSTN_ReplayWorldStream ? FString(TEXT("world")) : File.Streams[Pair.Key].Key;
		UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay:   {Stream}: {Count} mismatches", StreamName, Pair.Value);
	}
}

FString FGSTN_Replay::DescribeStatus() const
{
	switch (Mode)
	{
	case EMode::Record:
		return FString::Printf(TEXT("recording %s: world %s, %d streams, %d frames"), *FilePath,
			BoundWorld.IsValid() ? *BoundWorld->GetName() : TEXT("(not bound yet)"), File.Streams.Num(), File.Frames.Num());
	case EMode::Play:
		return FString::Printf(TEXT("playing %s: world %s, %lld hashes compared, %lld mismatches, %lld inputs applied"), *FilePath,
			BoundWorld.IsValid() ? *BoundWorld->GetName() : TEXT("(not bound yet)"), HashesCompared, HashMismatches, InputsApplied);
	default:
		return TEXT("idle");
	}
}

namespace GSTNReplay
{
	static FAutoConsoleCommand RecordCommand(TEXT("gstn.Replay.Record"),
		TEXT("gstn.Replay.Record <name> [players]: with players, the server's clock waits until that many players have a pawn (the playback waits for as many); record every authority tick of the next non-client world (inputs and state hashes) to Saved/GSTNReplay/<name>.gstnrep. Stop with gstn.Replay.Stop or when the world ends."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			FGSTN_Replay::Get().StartRecording(Args.Num() > 0 ? Args[0] : TEXT("last"), Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0);
		}));

	static FAutoConsoleCommand PlayCommand(TEXT("gstn.Replay.Play"),
		TEXT("gstn.Replay.Play <name>: feed a recording's inputs to the next non-client world and compare the state hash of every instance and frame. Logs 'GSTN Replay: RESULT OK|DIVERGED ...' at the end."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			FString Error;
			if (!FGSTN_Replay::Get().StartPlayback(Args.Num() > 0 ? Args[0] : TEXT("last"), Error))
			{
				UE_LOGFMT(LogGSTNReplay, Error, "GSTN Replay: {Error}", Error);
			}
		}));

	static FAutoConsoleCommand GoCommand(TEXT("gstn.Replay.Go"),
		TEXT("With gstn.Replay.WaitForGo 1: the match setup is done, the held server clock may start (frame 1)."),
		FConsoleCommandDelegate::CreateLambda([]() { FGSTN_Replay::Get().Go(); }));

	static FAutoConsoleCommand StopCommand(TEXT("gstn.Replay.Stop"),
		TEXT("Save the recording, or end the playback and log its result."),
		FConsoleCommandDelegate::CreateLambda([]() { FGSTN_Replay::Get().Stop(); }));

	static FAutoConsoleCommand StatusCommand(TEXT("gstn.Replay.Status"),
		TEXT("Log what the replay is doing."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: {Status}", FGSTN_Replay::Get().DescribeStatus());
		}));

	static FAutoConsoleCommand InfoCommand(TEXT("gstn.Replay.Info"),
		TEXT("gstn.Replay.Info <name>: log the header and stream table of a recording."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			FGSTN_ReplayFile Replay;
			FString Error;
			const FString Path = FGSTN_ReplayFile::PathForName(Args.Num() > 0 ? Args[0] : TEXT("last"));
			if (!Replay.LoadFromFile(Path, Error))
			{
				UE_LOGFMT(LogGSTNReplay, Error, "GSTN Replay: {Error}", Error);
				return;
			}
			UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay: {Path}: map {Map}, step {Step} ms, start frame {Start}, {Players} players at start, {Frames} frames, {Inputs} inputs, {Hashes} state hashes, {Events} state snapshots, {Queries} query hashes",
				Path, Replay.Map, Replay.StepMS, Replay.StartFrame, Replay.PlayersAtStart, Replay.Frames.Num(), Replay.CountRecords(EGSTN_ReplayRecord::Input),
				Replay.CountRecords(EGSTN_ReplayRecord::StateHash), Replay.CountRecords(EGSTN_ReplayRecord::Event),
				Replay.CountRecords(EGSTN_ReplayRecord::SimQueryHash));
			for (int32 i = 0; i < Replay.Streams.Num(); ++i)
			{
				UE_LOGFMT(LogGSTNReplay, Display, "GSTN Replay:   [{Index}] {Key} from frame {First}", i, Replay.Streams[i].Key, Replay.Streams[i].FirstFrame);
			}
		}));
}
