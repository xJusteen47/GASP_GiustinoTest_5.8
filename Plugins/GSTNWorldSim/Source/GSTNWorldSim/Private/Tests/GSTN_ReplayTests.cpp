// Rollback plan F8: tests of the replay file and archives (no world). The recording and playback of a match are checked with the PIE
// harness (gstn.Replay.Record / gstn.Replay.Play on the server).

#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "HAL/FileManager.h"
#include "Replay/GSTN_Replay.h"
#include "Replay/GSTN_ReplayArchive.h"
#include "Replay/GSTN_ReplayFile.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags ReplayTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

// Object references and names travel as strings, so a struct pointer written by Mover reads back as the same native object
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ReplayArchiveRoundTripTest, "GSTNWorldSim.Replay.ArchiveRoundTrip", ReplayTestFlags)
bool FGSTN_ReplayArchiveRoundTripTest::RunTest(const FString& Parameters)
{
	UObject* Struct = UPackage::StaticClass();
	UObject* Null = nullptr;
	FName Name(TEXT("GSTN_ReplayName"));
	int32 Value = 1234567;
	bool bBit = true;

	FGSTN_ReplayBitWriter Writer;
	Writer << Struct << Null << Name << Value;
	Writer.SerializeBits(&bBit, 1);
	TestFalse(TEXT("writer has no error"), Writer.IsError());

	UObject* ReadStruct = nullptr;
	UObject* ReadNull = Struct;
	FName ReadName;
	int32 ReadValue = 0;
	bool bReadBit = false;
	FGSTN_ReplayBitReader Reader(Writer.GetData(), Writer.GetNumBits());
	Reader << ReadStruct << ReadNull << ReadName << ReadValue;
	Reader.SerializeBits(&bReadBit, 1);

	TestFalse(TEXT("reader has no error"), Reader.IsError());
	TestTrue(TEXT("object reads back as the same object"), ReadStruct == Struct);
	TestTrue(TEXT("null reads back as null"), ReadNull == nullptr);
	TestEqual(TEXT("name"), ReadName, Name);
	TestEqual(TEXT("int"), ReadValue, Value);
	TestTrue(TEXT("bit"), bReadBit);
	TestEqual(TEXT("bytes cover the bits"), static_cast<int64>(Writer.CopyBytes().Num()), (Writer.GetNumBits() + 7) / 8);
	return true;
}

// Header, streams and records survive a save and load; world values for an older frame keep the frames sorted
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ReplayFileRoundTripTest, "GSTNWorldSim.Replay.FileRoundTrip", ReplayTestFlags)
bool FGSTN_ReplayFileRoundTripTest::RunTest(const FString& Parameters)
{
	FGSTN_ReplayFile Out;
	Out.Map = TEXT("/Game/Levels/Test");
	Out.StepMS = 16;
	Out.StartFrame = 7;
	Out.PlayersAtStart = 3;
	Out.Streams.Add({ TEXT("MoverNetworkPredictionModel"), TEXT("Mover|BP_Char_C|Liaison|Liaison#0"), 0 });
	Out.Streams.Add({ TEXT("GSTN_WorldSim"), TEXT("GSTN_WorldSim|AGSTN_WorldSimActor|UGSTN_WorldSimComponent|SimComponent#0"), 2 });

	FGSTN_ReplayRecordData Input;
	Input.Stream = 0;
	Input.Type = static_cast<uint8>(EGSTN_ReplayRecord::Input);
	Input.NumBits = 13;
	Input.Bytes = { 0xAB, 0x1F };
	Out.AddRecord(0, MoveTemp(Input));
	Out.AddRecord(0, FGSTN_ReplayRecordData::MakeUInt32(0, EGSTN_ReplayRecord::StateHash, 0xDEADBEEF));
	Out.AddRecord(2, FGSTN_ReplayRecordData::MakeUInt32(1, EGSTN_ReplayRecord::StateHash, 42));
	Out.AddRecord(1, FGSTN_ReplayRecordData::MakeUInt32(GSTN_ReplayWorldStream, EGSTN_ReplayRecord::SimQueryHash, 7));

	TestEqual(TEXT("frames sorted after a late world value"), Out.Frames.Num(), 3);
	TestEqual(TEXT("late frame in the middle"), Out.Frames[1].Frame, 1);

	const FString Path = FPaths::ProjectSavedDir() / TEXT("GSTNReplay") / TEXT("AutomationTest.gstnrep");
	TestTrue(TEXT("saved"), Out.SaveToFile(Path));

	FGSTN_ReplayFile In;
	FString Error;
	TestTrue(TEXT("loaded"), In.LoadFromFile(Path, Error));
	IFileManager::Get().Delete(*Path);

	TestEqual(TEXT("map"), In.Map, Out.Map);
	TestEqual(TEXT("step"), In.StepMS, 16);
	TestEqual(TEXT("start frame"), In.StartFrame, 7);
	TestEqual(TEXT("players at start"), In.PlayersAtStart, 3);
	TestEqual(TEXT("streams"), In.Streams.Num(), 2);
	TestEqual(TEXT("stream key"), In.Streams[1].Key, Out.Streams[1].Key);
	TestEqual(TEXT("stream first frame"), In.Streams[1].FirstFrame, 2);
	TestEqual(TEXT("frames"), In.Frames.Num(), 3);
	TestEqual(TEXT("input bits"), static_cast<int64>(In.Frames[0].Records[0].NumBits), int64(13));
	TestTrue(TEXT("input bytes"), In.Frames[0].Records[0].Bytes == Out.Frames[0].Records[0].Bytes);
	TestTrue(TEXT("hash"), In.Frames[0].Records[1].AsUInt32() == 0xDEADBEEFu);
	TestTrue(TEXT("world value"), In.Frames[1].Records[0].AsUInt32() == 7u);
	TestEqual(TEXT("input count"), In.CountRecords(EGSTN_ReplayRecord::Input), 1);

	// A truncated file is refused, never half loaded
	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes);
		Out.Serialize(Writer);
	}
	Bytes.SetNum(Bytes.Num() - 3);
	FMemoryReader Truncated(Bytes);
	FGSTN_ReplayFile Broken;
	Broken.Serialize(Truncated);
	TestTrue(TEXT("truncated file is an error"), Truncated.IsError());
	return true;
}

// Equal drivers get keys in order of appearance; the key never contains the actor's instance name
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ReplayStreamKeyTest, "GSTNWorldSim.Replay.StreamKey", ReplayTestFlags)
bool FGSTN_ReplayStreamKeyTest::RunTest(const FString& Parameters)
{
	TMap<FString, int32> Occurrences;
	UObject* Driver = GetMutableDefault<UPackage>();
	const FString A = FGSTN_Replay::MakeStreamKey(TEXT("Model"), Driver, Occurrences);
	const FString B = FGSTN_Replay::MakeStreamKey(TEXT("Model"), Driver, Occurrences);
	const FString C = FGSTN_Replay::MakeStreamKey(TEXT("Other"), Driver, Occurrences);
	TestEqual(TEXT("first"), A, FString(TEXT("Model|Package#0")));
	TestEqual(TEXT("second"), B, FString(TEXT("Model|Package#1")));
	TestEqual(TEXT("other model"), C, FString(TEXT("Other|Package#0")));
	return true;
}

#endif
