// Rollback plan F8: see GSTN_ReplayFile.h

#include "Replay/GSTN_ReplayFile.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

uint32 FGSTN_ReplayRecordData::AsUInt32() const
{
	if (NumBits != 32 || Bytes.Num() != 4)
	{
		return 0;
	}
	return uint32(Bytes[0]) | (uint32(Bytes[1]) << 8) | (uint32(Bytes[2]) << 16) | (uint32(Bytes[3]) << 24);
}

FGSTN_ReplayRecordData FGSTN_ReplayRecordData::MakeUInt32(uint16 Stream, EGSTN_ReplayRecord Type, uint32 Value)
{
	FGSTN_ReplayRecordData Record;
	Record.Stream = Stream;
	Record.Type = static_cast<uint8>(Type);
	Record.NumBits = 32;
	Record.Bytes = { uint8(Value), uint8(Value >> 8), uint8(Value >> 16), uint8(Value >> 24) };
	return Record;
}

void FGSTN_ReplayFile::AddRecord(int32 Frame, FGSTN_ReplayRecordData&& Record)
{
	// Frames arrive in order from the ticks; a world value may arrive for a frame already written (a hash computed after the frame), so
	// search from the end and keep the frames sorted
	int32 Index = Frames.Num();
	while (Index > 0 && Frames[Index - 1].Frame > Frame)
	{
		--Index;
	}
	if (Index == 0 || Frames[Index - 1].Frame != Frame)
	{
		Frames.Insert(FGSTN_ReplayFrame(), Index);
		Frames[Index].Frame = Frame;
		++Index;
	}
	Frames[Index - 1].Records.Add(MoveTemp(Record));
}

void FGSTN_ReplayFile::Serialize(FArchive& Ar)
{
	uint32 FileMagic = Magic;
	uint32 FileVersion = Version;
	Ar << FileMagic << FileVersion;
	if (Ar.IsLoading() && (FileMagic != Magic || FileVersion != Version))
	{
		Ar.SetError();
		return;
	}

	Ar << Map << StepMS << StartFrame << PlayersAtStart;

	int32 NumStreams = Streams.Num();
	Ar << NumStreams;
	if (Ar.IsLoading())
	{
		if (NumStreams < 0 || NumStreams > GSTN_ReplayWorldStream)
		{
			Ar.SetError();
			return;
		}
		Streams.SetNum(NumStreams);
	}
	for (FGSTN_ReplayStream& Stream : Streams)
	{
		Ar << Stream.Model << Stream.Key << Stream.FirstFrame;
	}

	int32 NumFrames = Frames.Num();
	Ar << NumFrames;
	if (Ar.IsLoading())
	{
		if (NumFrames < 0)
		{
			Ar.SetError();
			return;
		}
		Frames.SetNum(NumFrames);
	}
	for (FGSTN_ReplayFrame& Frame : Frames)
	{
		int32 NumRecords = Frame.Records.Num();
		Ar << Frame.Frame << NumRecords;
		if (Ar.IsLoading())
		{
			if (NumRecords < 0 || Ar.IsError())
			{
				Ar.SetError();
				return;
			}
			Frame.Records.SetNum(NumRecords);
		}
		for (FGSTN_ReplayRecordData& Record : Frame.Records)
		{
			Ar << Record.Stream << Record.Type << Record.NumBits;
			int32 NumBytes = static_cast<int32>((Record.NumBits + 7) / 8);
			if (Ar.IsLoading())
			{
				if (Ar.IsError() || NumBytes > Ar.TotalSize() - Ar.Tell())
				{
					Ar.SetError();
					return;
				}
				Record.Bytes.SetNumUninitialized(NumBytes);
			}
			check(Record.Bytes.Num() == NumBytes);
			Ar.Serialize(Record.Bytes.GetData(), NumBytes);
		}
	}
}

bool FGSTN_ReplayFile::SaveToFile(const FString& Path)
{
	TArray<uint8> Data;
	FMemoryWriter Writer(Data);
	Serialize(Writer);
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	return FFileHelper::SaveArrayToFile(Data, *Path);
}

bool FGSTN_ReplayFile::LoadFromFile(const FString& Path, FString& OutError)
{
	TArray<uint8> Data;
	if (!FFileHelper::LoadFileToArray(Data, *Path))
	{
		OutError = FString::Printf(TEXT("cannot read %s"), *Path);
		return false;
	}
	FMemoryReader Reader(Data);
	Serialize(Reader);
	if (Reader.IsError())
	{
		OutError = FString::Printf(TEXT("%s is not a GSTN replay v%u or is truncated"), *Path, Version);
		return false;
	}
	return true;
}

FString FGSTN_ReplayFile::PathForName(const FString& Name)
{
	if (Name.EndsWith(TEXT(".gstnrep")) || !FPaths::IsRelative(Name))
	{
		return Name;
	}
	return FPaths::ProjectSavedDir() / TEXT("GSTNReplay") / (Name + TEXT(".gstnrep"));
}

int32 FGSTN_ReplayFile::CountRecords(EGSTN_ReplayRecord Type) const
{
	int32 Count = 0;
	for (const FGSTN_ReplayFrame& Frame : Frames)
	{
		for (const FGSTN_ReplayRecordData& Record : Frame.Records)
		{
			Count += Record.Type == static_cast<uint8>(Type) ? 1 : 0;
		}
	}
	return Count;
}
