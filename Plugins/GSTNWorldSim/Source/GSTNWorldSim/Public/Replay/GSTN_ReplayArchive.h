// Rollback plan F8: bit archives for the input-only replay.

#pragma once

#include "CoreMinimal.h"
#include "UObject/CoreNet.h"

/**
 * Writes a model's NetSerialize output without a package map. Network Prediction states are written for a connection, and some of them
 * hold object references (Mover writes the UScriptStruct of every collection element with `Ar <<`): a plain FBitWriter cannot write
 * those, and a package map's net GUIDs mean nothing in another process. Here an object is its path name without the PIE prefix and a
 * name is its string, so the same state writes the same bits in every process (the state hash relies on it) and a recorded input can
 * be read back on another machine.
 *
 * Derives from FNetBitWriter because code inside NetSerialize may assume every NP send archive is one (np.Debug.NetBytes).
 * v1 limit: a reference to an actor or component of the recorded world is written but resolves to null on read (no world mapping).
 */
class GSTNWORLDSIM_API FGSTN_ReplayBitWriter : public FNetBitWriter
{
public:
	FGSTN_ReplayBitWriter();

	using FNetBitWriter::operator<<;
	virtual FArchive& operator<<(FName& Name) override;
	virtual FArchive& operator<<(UObject*& Object) override;
	virtual FArchive& operator<<(FObjectPtr& Value) override;
	virtual FArchive& operator<<(FSoftObjectPath& Value) override;
	virtual FArchive& operator<<(FSoftObjectPtr& Value) override;
	virtual FArchive& operator<<(FWeakObjectPtr& Value) override;

	/** The written bytes (the unused bits of the last byte are zero) */
	TArray<uint8> CopyBytes() const;
};

/** Reads what FGSTN_ReplayBitWriter wrote. Objects are found by path, never loaded: a path not in memory reads as null */
class GSTNWORLDSIM_API FGSTN_ReplayBitReader : public FNetBitReader
{
public:
	FGSTN_ReplayBitReader(const uint8* Data, int64 NumBits);

	using FNetBitReader::operator<<;
	virtual FArchive& operator<<(FName& Name) override;
	virtual FArchive& operator<<(UObject*& Object) override;
	virtual FArchive& operator<<(FObjectPtr& Value) override;
	virtual FArchive& operator<<(FSoftObjectPath& Value) override;
	virtual FArchive& operator<<(FSoftObjectPtr& Value) override;
	virtual FArchive& operator<<(FWeakObjectPtr& Value) override;
};

namespace GSTNReplay
{
	/** FNV-1a 32 over bytes: the type 2 state hash (and the hash the Jolt facade compares) */
	GSTNWORLDSIM_API uint32 Fnv1a(const uint8* Data, int32 Num, uint32 Hash = 2166136261u);

	/** Path of an object as both archives write it: path name without the PIE prefix, empty for null */
	GSTNWORLDSIM_API FString ObjectToString(const UObject* Object);
	GSTNWORLDSIM_API UObject* StringToObject(const FString& Path);
}
