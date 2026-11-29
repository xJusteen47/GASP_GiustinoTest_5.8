// Rollback plan F8: the input-only replay file (.gstnrep).

#pragma once

#include "CoreMinimal.h"

/**
 * Record types. Each owner adds its own and never reuses a number: 1-3, 5 and 6 are the replay's, 4 is the SimQuery frame hash
 * (FGSTN_SimQuery::GetFrameHash, Jolt plan), on the world stream.
 */
enum class EGSTN_ReplayRecord : uint8
{
	/** The input the authority tick consumed, written by the model's NetSerialize (replayed bit for bit) */
	Input = 1,
	/** FNV-1a 32 of the sync then aux state the tick produced, written the same way (compared on replay) */
	StateHash = 2,
	/**
	 * The sync then aux state a tick started from, when it is not what the previous tick of the stream produced (and on the stream's
	 * first tick): something wrote the authority state outside the simulation (a teleport, a server-only effect, a test harness). The
	 * replay loads it before the same tick, so it reproduces the write; the count shows how much the match still mixes simulation and
	 * outside writes (owner decision B wants none besides the first)
	 */
	Event = 3,
	/** Reserved for the Jolt plan: hash of the frame's FGSTN_SimQuery queries */
	SimQueryHash = 4,
	/**
	 * The sync then aux state a tick produced, kept for the ticks after a change queued outside the simulation (a Mover instant effect
	 * from server code): the playback loads it after the same tick
	 */
	EndState = 5,
	/** A change outside the simulation that no state carries (an ability granted or removed by server code): the replay cannot reproduce
	 * it, so a divergence from this frame on is expected. 32 bit payload: the number of such changes in the frame */
	Unreplayable = 6,
};

/** Stream id of records that belong to the world and not to one simulation instance (type 4) */
inline constexpr uint16 GSTN_ReplayWorldStream = 0xFFFF;

/** One simulation instance of the recording */
struct FGSTN_ReplayStream
{
	/** Model name (ModelDef::GetName) */
	FString Model;
	/** Stable key of the driver: model, owner class, driver name and the order the key first appeared in. See FGSTN_Replay::MakeStreamKey */
	FString Key;
	/** Frame of its first record, relative to the recording's start frame */
	int32 FirstFrame = 0;
};

struct FGSTN_ReplayRecordData
{
	uint16 Stream = 0;
	uint8 Type = 0;
	uint32 NumBits = 0;
	TArray<uint8> Bytes;

	/** The record as a 32 bit value (hash records) or 0 when it is not 32 bits long */
	uint32 AsUInt32() const;
	static FGSTN_ReplayRecordData MakeUInt32(uint16 Stream, EGSTN_ReplayRecord Type, uint32 Value);
};

struct FGSTN_ReplayFrame
{
	/** Frame relative to the recording's start frame */
	int32 Frame = 0;
	TArray<FGSTN_ReplayRecordData> Records;
};

/**
 * Header (magic GSRP, version, map, step ms, absolute start frame, players at start, stream table), then the frames in order, each with its records.
 * Byte archive, little endian. A recording is written whole when it stops, so the stream table is complete.
 */
struct GSTNWORLDSIM_API FGSTN_ReplayFile
{
	static constexpr uint32 Magic = 0x50525347;	// "GSRP"
	static constexpr uint32 Version = 2;

	FString Map;
	int32 StepMS = 0;
	int32 StartFrame = 0;
	/** Players (with a pawn) the server waited for before its first tick, 0 = no wait. The playback waits for as many (v2) */
	int32 PlayersAtStart = 0;
	TArray<FGSTN_ReplayStream> Streams;
	TArray<FGSTN_ReplayFrame> Frames;

	/** Adds a record to Frame (relative), adding the frame in order when it is not there yet */
	void AddRecord(int32 Frame, FGSTN_ReplayRecordData&& Record);

	void Serialize(FArchive& Ar);
	bool SaveToFile(const FString& Path);
	bool LoadFromFile(const FString& Path, FString& OutError);

	/** Saved/GSTNReplay/<Name>.gstnrep (Name may already be a full path) */
	static FString PathForName(const FString& Name);

	/** Count of records of one type, for the info command */
	int32 CountRecords(EGSTN_ReplayRecord Type) const;
};
