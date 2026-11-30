// Rollback plan F8: see GSTN_ReplayArchive.h

#include "Replay/GSTN_ReplayArchive.h"

#include "Engine/World.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/WeakObjectPtr.h"

namespace GSTNReplay
{
	uint32 Fnv1a(const uint8* Data, int32 Num, uint32 Hash)
	{
		for (int32 i = 0; i < Num; ++i)
		{
			Hash ^= Data[i];
			Hash *= 16777619u;
		}
		return Hash;
	}

	FString ObjectToString(const UObject* Object)
	{
		return Object ? UWorld::RemovePIEPrefix(Object->GetPathName()) : FString();
	}

	UObject* StringToObject(const FString& Path)
	{
		return Path.IsEmpty() ? nullptr : StaticFindObject(UObject::StaticClass(), nullptr, *Path);
	}
}

// Writer

FGSTN_ReplayBitWriter::FGSTN_ReplayBitWriter()
	: FNetBitWriter(nullptr, 256)
{
	SetAllowResize(true);
}

FArchive& FGSTN_ReplayBitWriter::operator<<(FName& Name)
{
	FString String = Name.ToString();
	return *this << String;
}

FArchive& FGSTN_ReplayBitWriter::operator<<(UObject*& Object)
{
	FString String = GSTNReplay::ObjectToString(Object);
	return *this << String;
}

FArchive& FGSTN_ReplayBitWriter::operator<<(FObjectPtr& Value)
{
	UObject* Object = Value.Get();
	return *this << Object;
}

FArchive& FGSTN_ReplayBitWriter::operator<<(FSoftObjectPath& Value)
{
	FString String = Value.ToString();
	return *this << String;
}

FArchive& FGSTN_ReplayBitWriter::operator<<(FSoftObjectPtr& Value)
{
	FString String = Value.ToSoftObjectPath().ToString();
	return *this << String;
}

FArchive& FGSTN_ReplayBitWriter::operator<<(FWeakObjectPtr& Value)
{
	UObject* Object = Value.Get();
	return *this << Object;
}

TArray<uint8> FGSTN_ReplayBitWriter::CopyBytes() const
{
	return TArray<uint8>(GetData(), static_cast<int32>(GetNumBytes()));
}

// Reader

FGSTN_ReplayBitReader::FGSTN_ReplayBitReader(const uint8* Data, int64 NumBits)
	: FNetBitReader(nullptr, const_cast<uint8*>(Data), NumBits)
{
}

FArchive& FGSTN_ReplayBitReader::operator<<(FName& Name)
{
	FString String;
	*this << String;
	Name = FName(*String);
	return *this;
}

FArchive& FGSTN_ReplayBitReader::operator<<(UObject*& Object)
{
	FString String;
	*this << String;
	Object = GSTNReplay::StringToObject(String);
	return *this;
}

FArchive& FGSTN_ReplayBitReader::operator<<(FObjectPtr& Value)
{
	UObject* Object = nullptr;
	*this << Object;
	Value = FObjectPtr(Object);
	return *this;
}

FArchive& FGSTN_ReplayBitReader::operator<<(FSoftObjectPath& Value)
{
	FString String;
	*this << String;
	Value.SetPath(String);
	return *this;
}

FArchive& FGSTN_ReplayBitReader::operator<<(FSoftObjectPtr& Value)
{
	FString String;
	*this << String;
	Value = FSoftObjectPtr(FSoftObjectPath(String));
	return *this;
}

FArchive& FGSTN_ReplayBitReader::operator<<(FWeakObjectPtr& Value)
{
	UObject* Object = nullptr;
	*this << Object;
	Value = Object;
	return *this;
}
