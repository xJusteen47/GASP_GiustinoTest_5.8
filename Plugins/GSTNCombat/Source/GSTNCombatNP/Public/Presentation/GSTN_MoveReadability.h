// Combat presentation, greybox readability (#141, owner 2026-12-05 1A 3A): what a move hits and how it swings, read from its own data.

#pragma once

#include "CoreMinimal.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Presentation/GSTN_MoveCosmetics.h"
#include "Simulation/GSTN_CombatAttacker.h"
#include "GSTN_MoveReadability.generated.h"

class UNiagaraSystem;

/**
 * How one move reads in greybox (UGSTN_MoveReadabilityComponent): the hitbox blade and the automatic swing trail. The component's defaults
 * answer every move; a move asset changes them for itself with this extension (UGSTN_MoveDefinition::Extensions), and a Blueprint child of the
 * component changes them for a context (Resolve Move Readability). Pure presentation data: the simulation never reads it.
 */
USTRUCT(BlueprintType, meta = (DisplayName = "Greybox Readability"))
struct GSTNCOMBATNP_API FGSTN_MoveReadabilityExt : public FGSTN_MoveDefinitionExtension
{
	GENERATED_BODY()

	/** Draw the move's open hitboxes as solid see-through shapes (the "blade"): exactly what the move hits, frame by frame */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability")
	bool bHitboxBlade = true;

	/**
	 * A ribbon behind the tip of each hitbox group, over its active frames only (owner 3A: automatic on every move; 2026-12-06: a visible trail
	 * means an active hitbox). Once the group closes, the ribbon's last particles fade within their short life. Off by itself when the move
	 * has its own trail window (a Cosmetic Window tagged Cosmetic.Trail), so an authored trail never doubles
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability")
	bool bSwingTrail = true;

	/** The trail's Niagara system; None = the component's default (NS_GSTN_SwingTrail) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability", meta = (EditCondition = "bSwingTrail"))
	TSoftObjectPtr<UNiagaraSystem> TrailEffect;

	/** Trail width over the hitbox's diameter (0.5 = half as wide as the hitbox) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability", meta = (EditCondition = "bSwingTrail", ClampMin = "0.05", ClampMax = "4"))
	float TrailWidthScale = 1.f;

	/**
	 * Frames the trail starts before the first active frame, following where a hitbox on a baked socket (a hand, a foot) will be. 0 by
	 * default (owner 2026-12-06): a visible trail reads as an active hitbox, so only a move that wants it opts in. Hitboxes in root or world
	 * space have no swing to follow
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability", meta = (EditCondition = "bSwingTrail", ClampMin = "0", ClampMax = "30"))
	int32 TrailLeadInFrames = 0;

	/** Frames the trail goes on after the last active frame, on the same socket. 0 by default, like TrailLeadInFrames */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability", meta = (EditCondition = "bSwingTrail", ClampMin = "0", ClampMax = "30"))
	int32 TrailFollowThroughFrames = 0;

	/** Use Color below for this move's blade and trail instead of the component's (the kit's) colour */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability")
	bool bOverrideColor = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability", meta = (EditCondition = "bOverrideColor"))
	FLinearColor Color = FLinearColor(1.f, 0.35f, 0.05f, 1.f);
};

/** One run of one hitbox group: what a swing trail follows */
struct GSTNCOMBATNP_API FGSTN_SwingTrailKey
{
	int32 Entry = INDEX_NONE;
	int32 RunStartFrame = INDEX_NONE;
	int32 TrackIndex = INDEX_NONE;

	bool operator==(const FGSTN_SwingTrailKey& Other) const
	{
		return Entry == Other.Entry && RunStartFrame == Other.RunStartFrame && TrackIndex == Other.TrackIndex;
	}
};

/** Where a hitbox group's trail is this frame: the tip of the group and how wide it is */
struct GSTNCOMBATNP_API FGSTN_SwingTrailPoint
{
	int32 TrackIndex = INDEX_NONE;
	FVector Location = FVector::ZeroVector;
	float Radius = 0.f;
};

/**
 * Pure rules of the greybox readability (tested in GSTNCombat.NP.Readability.*): no world, no component.
 */
struct GSTNCOMBATNP_API FGSTN_MoveReadability
{
	/** The world radius of a shape on its carrier (a sphere's radius, a capsule's, a box's largest half extent) */
	static float ShapeWorldRadius(const FGSTN_AttackerDebugShape& Shape);

	/** The world centre of a shape on its carrier */
	static FVector ShapeWorldCenter(const FGSTN_AttackerDebugShape& Shape);

	/**
	 * One trail point per hitbox group (track) of the shapes: the shape of the group farthest from From (the attacker's root: the tip of the
	 * swing, a sword's point, a fist), its radius. Groups in the order they first appear. Shapes without a track (INDEX_NONE) form one group
	 */
	static void TrailPoints(TConstArrayView<FGSTN_AttackerDebugShape> Shapes, const FVector& From, TArray<FGSTN_SwingTrailPoint>& OutPoints);

	/** True when the move authors its own trail: a cosmetic window whose tag is Cosmetic.Trail or a child of it */
	static bool HasOwnTrail(TConstArrayView<FGSTN_MoveCosmeticWindow> Windows);

	/** Opacity of a blade that closed Since seconds ago, fading out over LingerSeconds (1 while open, 0 once faded) */
	static float LingerOpacity(double SinceClosed, double LingerSeconds);
};

/**
 * Follows the presented hitbox groups frame by frame and says which trails began and which ended, like FGSTN_MoveCosmeticTracker does for
 * cosmetic windows: a diff of the presented state, never an event of the simulation. A run that a correction drops for a frame and brings
 * back is not begun again while remembered (MemorySeconds). An end is natural when the group closed while the same run went on, interrupted
 * when the run itself ended or changed (a cancel, a hit that cut the move, a correction).
 */
class GSTNCOMBATNP_API FGSTN_SwingTrailTracker
{
public:
	struct FEnded
	{
		FGSTN_SwingTrailKey Key;
		bool bInterrupted = false;
	};

	struct FDelta
	{
		TArray<FGSTN_SwingTrailKey> Began;
		TArray<FEnded> Ended;
	};

	/** Entry / RunStartFrame: the run shown (INDEX_NONE: none). LiveTracks: the hitbox groups open this frame */
	void Update(int32 Entry, int32 RunStartFrame, TConstArrayView<int32> LiveTracks, double NowSeconds, double MemorySeconds, FDelta& OutDelta);

	/** Ends everything live as interrupted */
	void EndAll(FDelta& OutDelta);

	bool IsActive(const FGSTN_SwingTrailKey& Key) const { return Active.Contains(Key); }
	int32 NumActive() const { return Active.Num(); }

private:
	TArray<FGSTN_SwingTrailKey> Active;
	TArray<TPair<FGSTN_SwingTrailKey, double>> Begun;
};
