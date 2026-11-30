// A brain for enemies that are full fighters: it decides on the authority and writes the same input command a player sends.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Math/RandomStream.h"
#include "Sources/GSTN_InputSource.h"
#include "GSTN_FighterBrainSource.generated.h"

class APawn;

/**
 * One thing the brain may do: ask for a command by tag when the target is in range and in front. The command still needs a binding
 * of the kit that holds in the current context (UGSTN_AIInputSource::RequestCommand), so a move the kit locks (an arm attack while
 * that arm is broken, through the binding's tag requirements) is refused there too; RequiredTags/BlockedTags here only keep the brain
 * from wasting a decision on it.
 */
USTRUCT(BlueprintType)
struct GSTNENEMY_API FGSTN_FighterBrainAction
{
	GENERATED_BODY()

	/** Shown in the debug log */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain")
	FName Name = NAME_None;

	/** The command asked for (Command.*), as a designer puts it in a kit move slot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (Categories = "Command"))
	FGameplayTag Command;

	/** Distance to the target, capsule centre to capsule centre on the ground plane */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MinRangeCm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MaxRangeCm = 250.f;

	/** The target must be within this angle of the facing: a slow turner has to turn first */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0", ClampMax = "180.0", ForceUnits = "deg"))
	float MaxFacingErrorDeg = 35.f;

	/** Fixed frames before this action may be chosen again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0"))
	int32 CooldownFrames = 90;

	/** Relative chance among the actions that pass */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0"))
	float Weight = 1.f;

	/** The owner must have all of these (e.g. Combat.Part.Effect.ArmLost.Left for the armless moves) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain")
	FGameplayTagContainer RequiredTags;

	/** The owner must have none of these (e.g. the arm swing is blocked by its arm's ArmLost tag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain")
	FGameplayTagContainer BlockedTags;

	/** The target must have none of these (e.g. do not grab a target already held) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain")
	FGameplayTagContainer TargetBlockedTags;
};

/** How the brain moves and how often it acts. Values are frames of the fixed tick and centimetres */
USTRUCT(BlueprintType)
struct GSTNENEMY_API FGSTN_FighterBrainTuning
{
	GENERATED_BODY()

	/** Pawns farther than this are not seen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float SightRangeCm = 4000.f;

	/** Walks toward the target until this close, then only turns to face it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float StopDistanceCm = 220.f;

	/** Stick size while walking toward the target (the walk speed itself is the kit's locomotion) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ApproachStick = 1.f;

	/** Stick size used only to turn in place toward a target that is close but not in front (below the walk threshold where possible) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TurnStick = 0.25f;

	/**
	 * The fastest the brain turns the body, degrees per second (0 = no limit): the stick never points further than this from the facing,
	 * so the movement's facing follows no faster. A slow turner (the gorilla) is outflanked by a player who runs around it
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0.0", ForceUnits = "deg/s"))
	float MaxTurnRateDegPerSec = 0.f;

	/** Frames between two decisions (30 Hz decisions at a 60 Hz tick with 2) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "1"))
	int32 DecisionIntervalFrames = 2;

	/** Fixed frames the brain waits after any action before it may pick the next one (the breathing room the player punishes in) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0"))
	int32 MinFramesBetweenActions = 45;

	/** Frames a target must stay in an action's range before the brain uses it (a reaction time, so walking past is not punished at once) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain", meta = (ClampMin = "0"))
	int32 ReactionFrames = 12;

	/** While the owner has any of these the brain asks for nothing and lets go of the stick (hitstun, a move running, held by a grab) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain")
	FGameplayTagContainer BusyTags;

	/** Seed of the choice among actions (the brain runs on the authority only: its choices travel as input, so any seed is safe) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain")
	int32 RandomSeed = 1;
};

/**
 * Input source that thinks: on the machine that controls the pawn (the server for an AI pawn), every DecisionIntervalFrames it picks a
 * target, walks toward it with the stick, and asks for one of its actions by command tag when the target is in range and in front.
 * Everything it decides goes into the input command, which Network Prediction stores, sends and replays; it is never called during a
 * re-simulation, so it may read anything (positions, tags) and keep any state. Rule 1 of CLAUDE.md is about the simulation, which this
 * is not: the simulation only sees the command.
 *
 * Put it in the combat component's InputSource on the enemy's Blueprint. ChooseTarget and ChooseAction can be overridden in a Blueprint
 * child of this class; the defaults are "nearest pawn a player controls" and "weighted random among the actions that pass".
 */
UCLASS(Blueprintable, BlueprintType, EditInlineNew, DefaultToInstanced)
class GSTNENEMY_API UGSTN_FighterBrainSource : public UGSTN_AIInputSource
{
	GENERATED_BODY()

public:
	virtual void ProduceInput(const FGSTN_InputSourceContext& Context, int32 DeltaTimeMS, FGSTN_InputCmd& Out) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain")
	FGSTN_FighterBrainTuning Tuning;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain")
	TArray<FGSTN_FighterBrainAction> Actions;

	/** The pawn to fight. Default: the nearest pawn within SightRangeCm that a player controls */
	UFUNCTION(BlueprintNativeEvent, Category = "Brain")
	APawn* ChooseTarget(APawn* Me) const;

	/** Which of Candidates (indices into Actions, all passing) to use; INDEX_NONE uses none. Default: weighted random */
	UFUNCTION(BlueprintNativeEvent, Category = "Brain")
	int32 ChooseAction(APawn* Me, APawn* Target, float DistanceCm, const TArray<int32>& Candidates);

	/** Fixed frames this brain has produced (its own clock; resets never) */
	UFUNCTION(BlueprintPure, Category = "Brain")
	int32 GetBrainFrame() const { return BrainFrame; }

private:
	/** One decision: target, stick, maybe a command */
	void Think(APawn& Me);

	/** Does Action pass its range, facing and tag checks now? */
	bool Passes(const FGSTN_FighterBrainAction& Action, int32 Index, const FGameplayTagContainer& OwnTags, const FGameplayTagContainer& TargetTags,
		float DistanceCm, float FacingErrorDeg) const;

	int32 BrainFrame = 0;
	int32 LastActionFrame = -100000;
	/** Frame at which each action may be used again, parallel to Actions */
	TArray<int32> ReadyFrame;
	/** Frame since which each action has passed its checks without a break, parallel to Actions (INDEX_NONE = not passing) */
	TArray<int32> PassingSince;
	FRandomStream Random;
	bool bRandomSeeded = false;
};
