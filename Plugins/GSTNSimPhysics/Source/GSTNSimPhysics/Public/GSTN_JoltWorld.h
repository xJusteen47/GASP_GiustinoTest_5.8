// A deterministic Jolt physics world in Unreal units, for the rollback simulation (Jolt plan phase J0).

#pragma once

#include "CoreMinimal.h"

/** Where a query stopped, in Unreal units and axes. Body is the index AddStaticX / AddDynamicX returned, INDEX_NONE for no hit */
struct GSTNSIMPHYSICS_API FGSTN_JoltHit
{
	int32 Body = INDEX_NONE;
	/** Fraction of the way from start to end where the shape first touched (0 = already touching at the start) */
	float Time = 1.f;
	FVector Location = FVector::ZeroVector;
	FVector Normal = FVector::ZeroVector;
	float PenetrationDepth = 0.f;

	bool IsHit() const { return Body != INDEX_NONE; }
};

/**
 * One Jolt PhysicsSystem with the settings determinism needs, behind Unreal types:
 *  - Units and axes: Unreal is centimetres, Z up, left-handed; Jolt is metres, Y up, right-handed. A point maps as (X, Z, Y) / 100 (swapping
 *    two axes also flips handedness), a rotation as (-X, -Z, -Y, W). Every conversion is a fixed sequence of float operations, the same on
 *    every machine.
 *  - Single-threaded job system: the simulation tick is on the game thread and Jolt's results do not depend on the thread count, but one
 *    thread keeps the order of everything the same with nothing to configure.
 *  - Bodies are numbered in the order they are added. Two machines that add the same bodies in the same order and step with the same
 *    delta get bit-identical states (Jolt's cross-platform determinism, JPH_CROSS_PLATFORM_DETERMINISTIC).
 *  - Two object layers: static (never moves) and moving. Static never collides with static.
 *
 * Not thread-safe; owned by whoever ticks the simulation. Nothing here is a UObject: it lives as long as its owner.
 */
class GSTNSIMPHYSICS_API FGSTN_JoltWorld
{
public:
	explicit FGSTN_JoltWorld(int32 MaxBodies = 4096);
	~FGSTN_JoltWorld();

	FGSTN_JoltWorld(const FGSTN_JoltWorld&) = delete;
	FGSTN_JoltWorld& operator=(const FGSTN_JoltWorld&) = delete;

	// Bodies (return the body index, INDEX_NONE when the world is full)

	int32 AddStaticBox(const FVector& Center, const FQuat& Rotation, const FVector& HalfExtent);
	/** A triangle mesh; Indices are triples into Vertices, in Unreal's winding (front face clockwise seen from outside) */
	int32 AddStaticMesh(const TArray<FVector>& Vertices, const TArray<int32>& Indices);
	int32 AddDynamicBox(const FVector& Center, const FQuat& Rotation, const FVector& HalfExtent, const FVector& Velocity = FVector::ZeroVector);
	int32 AddDynamicSphere(const FVector& Center, float Radius, const FVector& Velocity = FVector::ZeroVector);

	/** Rebuild the broadphase after adding many static bodies (deterministic, call at the same point on every machine) */
	void OptimizeBroadPhase();

	/** Advance the world by DeltaSeconds (one collision step). Gravity is -980 cm/s^2 along Unreal's Z */
	void Step(float DeltaSeconds);

	// Queries (all bodies)

	bool RayCast(const FVector& Start, const FVector& End, FGSTN_JoltHit& OutHit) const;
	/** A capsule along Unreal's Z swept from Start to End; the closest hit */
	bool SweepCapsule(const FVector& Start, const FVector& End, float Radius, float HalfHeight, FGSTN_JoltHit& OutHit) const;
	bool SweepSphere(const FVector& Start, const FVector& End, float Radius, FGSTN_JoltHit& OutHit) const;

	// State

	int32 GetNumBodies() const;
	FTransform GetBodyTransform(int32 Body) const;
	FVector GetBodyVelocity(int32 Body) const;

	/**
	 * FNV-1a over the raw bits of every body's position, rotation, linear and angular velocity, in body order. Two machines that simulated
	 * the same frames from the same start must have the same value
	 */
	uint32 HashState() const;

	/** Jolt's full state (bodies, contacts cache) as bytes, for a rollback: RestoreState(SaveState()) then the same steps give the same result */
	TArray<uint8> SaveState() const;
	bool RestoreState(const TArray<uint8>& Data);

	/** Jolt's own init (allocator, factory, type registry): once per process, by the module */
	static void StartupJolt();
	static void ShutdownJolt();

private:
	struct FImpl;
	TUniquePtr<FImpl> Impl;
};

/** FNV-1a helpers shared by the wrapper and the tests: bit-exact, so a difference in the last bit of a float shows */
struct FGSTN_BitHash
{
	uint32 Value = 2166136261u;

	void Bytes(const void* Data, int32 Size)
	{
		const uint8* Byte = static_cast<const uint8*>(Data);
		for (int32 Index = 0; Index < Size; ++Index)
		{
			Value = (Value ^ Byte[Index]) * 16777619u;
		}
	}
	template<typename T> void Add(const T& Pod) { Bytes(&Pod, sizeof(T)); }
	void Add(const FVector& V) { Add(V.X); Add(V.Y); Add(V.Z); }
	void Add(const FGSTN_JoltHit& Hit) { Add(Hit.Body); Add(Hit.Time); Add(Hit.Location); Add(Hit.Normal); Add(Hit.PenetrationDepth); }
};
