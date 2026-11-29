// The level's static collision copied into Jolt and queried the way UWorld's queries answer (Jolt plan phases J1 and J2).

#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SceneComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Templates/Function.h"

struct FKAggregateGeom;

enum class EGSTN_JoltShapeType : uint8
{
	Sphere,
	Box,
	/** Along the shape's local Z, like Unreal's capsules and sphyls */
	Capsule,
	Convex,
	/** A landscape's collision grid (J1 landscapes): static only. Appended last so the hashed values of the others never change */
	HeightField,
};

/**
 * One static collision shape in world space, Unreal units, with the component's scale already applied (baked, not a Jolt ScaledShape: a
 * static body is built once, and a baked shape is one less transform in every query). Non-uniform scale follows UE's own approximations
 * (FKSphereElem / FKBoxElem / FKSphylElem GetFinalScaled): a sphere takes the smallest absolute scale, a box scales its extents per axis
 * of the component, a capsule takes the largest of X and Y for the radius and Z for the length. Convex points are scaled exactly.
 */
struct GSTNSIMPHYSICS_API FGSTN_JoltShapeDesc
{
	EGSTN_JoltShapeType Type = EGSTN_JoltShapeType::Box;
	FVector Location = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	/** Box: half extents along the shape's local axes */
	FVector HalfExtent = FVector::ZeroVector;
	/** Sphere and capsule radius */
	float Radius = 0.f;
	/** Capsule: half the segment between the hemisphere centres (Unreal's capsule half height minus the radius) */
	float HalfLength = 0.f;
	/** Convex: the hull's points in the shape's frame (Location, Rotation) */
	TArray<FVector> Points;

	/** Height field sample with no collision (a landscape hole): Jolt's cNoCollisionValue */
	static constexpr float NoHeight = TNumericLimits<float>::Max();

	/**
	 * Height field: SampleCount x SampleCount samples, row major (Heights[Y * SampleCount + X]). In the shape's frame (Location, Rotation)
	 * sample (X, Y) is at (X * HeightScale.X, Y * HeightScale.Y, Heights[...] * HeightScale.Z), Unreal units: HeightScale.X and .Y are the
	 * cm between samples, .Z the cm per height unit. Each grid cell is split along its (X, Y)-(X+1, Y+1) diagonal, as Chaos and Jolt both
	 * do; a NoHeight sample removes every triangle that uses it. SampleCount at least 4 (Jolt needs two blocks of two samples)
	 */
	int32 SampleCount = 0;
	FVector HeightScale = FVector::OneVector;
	TArray<float> Heights;
	/**
	 * Height field: build a triangle mesh (Jolt MeshShape) from the samples instead of a Jolt HeightFieldShape. Same triangles; the mesh
	 * keeps every height to about 0.03 mm, the height field compresses them per block of 2x2 cells to 8 bits (error up to about 0.4 cm
	 * times the slope at 1 m between samples). The fallback if compare mode shows landscape differences over tolerance
	 */
	bool bHeightFieldAsMesh = false;
};

/**
 * What the query filters need to know about a body: the collision setup of the component it came from, as UE's filter data carries it,
 * and the unique ids the ignore lists of FCollisionQueryParams name. The ids are process-local and never go into a hash
 */
struct GSTNSIMPHYSICS_API FGSTN_JoltBodyFilter
{
	ECollisionChannel ObjectType = ECC_WorldStatic;
	FCollisionResponseContainer Responses;
	/** UPrimitiveComponent::GetUniqueID of the component, matched against FCollisionQueryParams::GetIgnoredComponents */
	uint32 ComponentId = 0;
	/** GetUniqueID of the owning actor, matched against FCollisionQueryParams::GetIgnoredSourceObjects */
	uint32 ActorId = 0;
};

/**
 * A query's side of UE's collision filter. By channel: the body's response to the query channel and the query's response to the body's
 * object type, the smaller of the two wins (Ignore < Overlap < Block), exactly as the engine's query filter combines them. By object type:
 * a body is hit when its object type is in the bitfield. Ignored components and actors drop a body before either rule.
 * Not covered (documented in the README): IgnoreMask (FMaskFilter) and bTraceComplex (the scene has no complex geometry in J1).
 */
struct GSTNSIMPHYSICS_API FGSTN_JoltQueryFilter
{
	bool bObjectQuery = false;
	ECollisionChannel Channel = ECC_WorldStatic;
	/** By channel: the query's response to each object type */
	FCollisionResponseContainer QueryResponses;
	/** By object type: ECC_TO_BITFIELD of every object type to hit */
	int32 ObjectTypes = 0;
	TArray<uint32> IgnoredComponents;
	TArray<uint32> IgnoredActors;
	bool bIgnoreBlocks = false;
	bool bIgnoreTouches = false;

	static FGSTN_JoltQueryFilter ByChannel(ECollisionChannel InChannel, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response);
	static FGSTN_JoltQueryFilter ByObjectType(const FCollisionObjectQueryParams& ObjectParams, const FCollisionQueryParams& Params);

	/** UE's rule for one body: Ignore (not seen), Overlap (a touch) or Block. An object-type query answers Block for every matching body */
	ECollisionResponse GetResponse(const FGSTN_JoltBodyFilter& Body) const;
	/** Cheap pre-test on the object type alone (the Jolt object layer), before the body's own responses are looked at */
	bool CanHitObjectType(ECollisionChannel ObjectType) const;
};

enum class EGSTN_JoltQueryMode : uint8
{
	/** Any blocking hit; the hit itself is not converted */
	Test,
	/** The closest blocking hit */
	Single,
	/** Touches (Overlap responses) up to and including the first blocking hit, sorted by time, then body index, then sub-shape id */
	Multi,
};

/** A hit with the body it came from. Hit has every geometric field set; Component, HitObjectHandle and PhysMaterial are the caller's */
struct GSTNSIMPHYSICS_API FGSTN_JoltSceneHit
{
	int32 Body = INDEX_NONE;
	uint32 SubShape = 0;
	FHitResult Hit;
};

struct GSTNSIMPHYSICS_API FGSTN_JoltSceneOverlap
{
	int32 Body = INDEX_NONE;
	bool bBlocking = false;
};

/**
 * A Jolt PhysicsSystem holding static and kinematic bodies, queried like UWorld. Same determinism settings as FGSTN_JoltWorld (J0): the same
 * bodies added in the same order give the same Jolt state bit for bit, and GetSceneHash proves it across machines.
 *  - Object layer = the body's collision object type (one of 32 channels); one broadphase layer, since nothing simulates.
 *  - Body index (the order of AddStaticBody / AddKinematicBody) is the Jolt user data, so a hit maps back to the caller's table without
 *    pointers. An index is never reused: a removed kinematic body leaves a hole in the numbering, so the bodies added after it keep theirs.
 *  - One body per shape element: a component with three boxes is three bodies with consecutive indices.
 *  - Kinematic bodies (J3: pawn capsules, minions, platform colliders) are placed by the caller (MoveKinematicBody) and never step. There
 *    is no PhysicsSystem::Update at all: Jolt's BodyInterface::SetPositionAndRotation updates the broadphase at once, so the next query
 *    sees the body at its new place (plan section 4.4).
 *
 * Results follow UE's conventions (cm, Z up, FHitResult): Time is the fraction of Start..End, Location is the shape's centre at the hit
 * (the impact point for a line), ImpactPoint is on the body, Normal opposes the sweep (from the impact toward the shape's centre),
 * ImpactNormal is the body's surface normal there. A shape that starts inside a body reports bStartPenetrating, Time 0, Location = Start,
 * Normal = ImpactNormal = the direction that pushes the shape out, PenetrationDepth how far.
 *
 * Not thread-safe; game thread only, like the fixed simulation tick that asks it.
 */
class GSTNSIMPHYSICS_API FGSTN_JoltScene
{
public:
	explicit FGSTN_JoltScene(int32 MaxBodies);
	~FGSTN_JoltScene();

	FGSTN_JoltScene(const FGSTN_JoltScene&) = delete;
	FGSTN_JoltScene& operator=(const FGSTN_JoltScene&) = delete;

	/**
	 * Adds one static body; returns its index, INDEX_NONE when the scene is full or the shape is degenerate (a convex hull or a height field
	 * Jolt rejects)
	 */
	int32 AddStaticBody(const FGSTN_JoltShapeDesc& Shape, const FGSTN_JoltBodyFilter& Filter);

	/**
	 * Adds one kinematic body placed at the shape's Location and Rotation (sphere, box, capsule or convex; a height field can only be
	 * static). Returns its index, INDEX_NONE when the scene is full or the shape is rejected. Indices are handed out in call order and
	 * never reused, so the order of the calls is the caller's determinism contract
	 */
	int32 AddKinematicBody(const FGSTN_JoltShapeDesc& Shape, const FGSTN_JoltBodyFilter& Filter);

	/** Places a kinematic body (its origin, the shape's frame) and updates the broadphase: the next query sees it there */
	void MoveKinematicBody(int32 Body, const FVector& Location, const FQuat& Rotation);

	/** Replaces a kinematic body's shape (a pawn capsule that changed size) and places it at the shape's Location and Rotation */
	bool SetKinematicShape(int32 Body, const FGSTN_JoltShapeDesc& Shape);

	/** Replaces a body's filter data (a component whose responses or object type changed); the object layer follows the object type */
	void SetBodyFilter(int32 Body, const FGSTN_JoltBodyFilter& Filter);

	/** Removes a kinematic body from Jolt; its index stays unused */
	void RemoveKinematicBody(int32 Body);

	/** Rebuilds the broadphase after the last AddStaticBody, and after kinematic bodies were added or removed (deterministic: call it at the
	 *  same point on every machine) */
	void Finish();

	/** Every index handed out so far, removed kinematic bodies included */
	int32 GetNumBodies() const;
	bool IsBodyAlive(int32 Body) const;
	bool IsKinematicBody(int32 Body) const;
	const FGSTN_JoltBodyFilter& GetBodyFilter(int32 Body) const;
	/** Where Jolt holds a body (its origin), in Unreal units; identity for an invalid or removed body */
	FTransform GetBodyTransform(int32 Body) const;

	/**
	 * FNV-1a over every static body in index order: its filter data (object type, responses), shape type, the shape's numbers as Jolt holds
	 * them (metres, Y up, after Jolt built the shape; every sample of a height field) and its position and rotation. Two machines that built
	 * the same level must agree. Kinematic bodies are left out: they come and go and move, see GetKinematicHash
	 */
	uint32 GetSceneHash() const;

	/**
	 * The same per-body hash over the live kinematic bodies only, in index order, with their current place: a per-frame "dynamic hash",
	 * kept apart from the scene hash so the level's hash stays one number per map. Equal on two machines only if both added the same
	 * kinematic bodies in the same order (J4 checks that)
	 */
	uint32 GetKinematicHash() const;

	/**
	 * A line (Shape is a line or nearly zero) or a shape swept from Start to End with rotation Rot. Returns whether a blocking hit was
	 * found. OutHits: Test leaves it empty, Single holds the one blocking hit, Multi the touches and the blocking hit in the facade's order
	 */
	bool Trace(const FVector& Start, const FVector& End, const FQuat& Rot, const FCollisionShape& Shape, const FGSTN_JoltQueryFilter& Filter,
		EGSTN_JoltQueryMode Mode, TArray<FGSTN_JoltSceneHit>& OutHits) const;

	/**
	 * Bodies overlapping Shape at Pos, Rot. Returns whether a blocking one was found. Test stops at the first blocking body; Multi lists every
	 * body with a Block or Overlap response, once, in body index order. A line shape overlaps nothing (as in UE)
	 */
	bool Overlap(const FVector& Pos, const FQuat& Rot, const FCollisionShape& Shape, const FGSTN_JoltQueryFilter& Filter, EGSTN_JoltQueryMode Mode,
		TArray<FGSTN_JoltSceneOverlap>& OutOverlaps) const;

	// Helpers with no Jolt in them (tests call them directly)

	/**
	 * The shapes of a body setup's simple collision, placed with ComponentToWorld (location, rotation, scale). Elements whose own collision
	 * has no query part are left out; tapered capsules and level sets are not supported and counted in OutUnsupported
	 */
	static void AppendShapesFromAggGeom(const FKAggregateGeom& Geom, const FTransform& ComponentToWorld, TArray<FGSTN_JoltShapeDesc>& OutShapes,
		int32& OutUnsupported);

	/**
	 * UPrimitiveComponent::MoveComponent's pull-back: every sweep hit of a move is moved back along the move by 10 % of the move, but at
	 * least 0.1 cm and at most 1 cm, plus 0.1 % of the move, so the component never ends exactly on the surface. Same formula as the
	 * engine's PullBackHit (and Mover's copy in AsyncMovementUtils.cpp)
	 */
	static float PullBackTime(float Time, float MoveDistance);

	/**
	 * MoveComponent's choice of the blocking hit among a move's sweep hits (sorted by time, pulled back): start-penetrating hits the move
	 * leaves (ImpactNormal along Delta) are ignored unless MOVECOMP_NeverIgnoreBlockingOverlaps; of the remaining start-penetrating hits,
	 * the one whose ImpactNormal most opposes Delta; otherwise the first blocking hit. ExtraIgnore adds the caller's rules (based actors,
	 * UPrimitiveComponent::ShouldComponentIgnoreHitResult). Returns the index, INDEX_NONE when nothing blocks
	 */
	static int32 FindMoveBlockingHit(const TArray<FHitResult>& Hits, const FVector& Delta, EMoveComponentFlags MoveFlags,
		TFunctionRef<bool(const FHitResult&)> ExtraIgnore);

private:
	struct FImpl;
	TUniquePtr<FImpl> Impl;
};
