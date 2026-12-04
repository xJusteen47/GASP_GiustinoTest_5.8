// Combat vocabulary that needs the ability system (no Network Prediction, no Mover).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "StructUtils/InstancedStruct.h"
#include "GSTN_MoveDefinition.generated.h"

class UGameplayAbility;
class UGameplayEffect;
class UGSTN_CombatTimeline;
class UGSTN_MoveDefinition;

/** What kind of move an asset is. Guides the editor and the validator; the simulation never reads it */
UENUM(BlueprintType)
enum class EGSTN_MoveKind : uint8
{
	/** Only data: the timeline runs on UGSTN_GA_TimelineMove (no graph) */
	Data,
	/** Data + a graph (a child of UGSTN_GA_BaseCombat) that reacts to hits, events, frames */
	WithGraph,
	/** Named phases played by a host graph (Play Combat Timeline And Wait, Wait Command) */
	Phased,
	/** Stays active and answers its own command table (StanceMoves) before the kit's bindings */
	Stance
};

/** Where a variant is in its review (owner rule 5: an approved variant is never edited, a new one is made) */
UENUM(BlueprintType)
enum class EGSTN_MoveVariantState : uint8
{
	Draft UMETA(DisplayName = "Bozza"),
	InReview UMETA(DisplayName = "In review"),
	Approved UMETA(DisplayName = "Approvata")
};

/** One version of a move's data: its main timeline and its phases. The kit runs the move's ActiveVariant */
USTRUCT(BlueprintType)
struct GSTNCOMBATGAS_API FGSTN_MoveVariant
{
	GENERATED_BODY()

	/** "v9", "R3": unique inside the move */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant")
	FName Label;

	/** The timeline the move plays when it starts (the registry entry's override). Unchanged TL_ asset: the timeline editor works on it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant")
	TSoftObjectPtr<UGSTN_CombatTimeline> Timeline;

	/**
	 * Named phases a host graph plays (in place of PlayableTimelines / NamedTimelines for a move asset). Each enters the registry as an
	 * entry (Behaviour, phase timeline, this move), in the order of the timeline paths like every registry entry
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant")
	TMap<FName, TSoftObjectPtr<UGSTN_CombatTimeline>> Phases;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant")
	EGSTN_MoveVariantState State = EGSTN_MoveVariantState::Draft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant", meta = (MultiLine = true))
	FString Note;

	/** Hash of the timeline when the variant was approved (the editor of phase 3 writes it, the validator compares it). Empty = never approved */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Variant")
	FString ApprovalHash;

	/** This variant's values of Parameters (a tag missing here keeps the move's value) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant", meta = (Categories = "Move.Param"))
	TMap<FGameplayTag, float> ParameterOverrides;
};

/** Type of a declared move variable (proposal 6: rollback-safe state of a move, by name, in place of MoveIntSlot0..3) */
UENUM(BlueprintType)
enum class EGSTN_MoveVariableType : uint8
{
	Int,
	Bool
};

/** A move variable, declared only (phase 1): the nodes that read and write it by name come with proposal 6 */
USTRUCT(BlueprintType)
struct GSTNCOMBATGAS_API FGSTN_MoveVariableDecl
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variable")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variable")
	EGSTN_MoveVariableType Type = EGSTN_MoveVariableType::Int;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variable")
	int32 DefaultValue = 0;
};

/**
 * Base of the data a plugin keeps on a move asset (the move's cosmetic windows live in GSTNCombatNP, FGSTN_MoveCosmeticsExt). A plugin derives
 * from it; the move holds them as instanced structs, so the asset needs no field per plugin
 */
USTRUCT(BlueprintType)
struct GSTNCOMBATGAS_API FGSTN_MoveDefinitionExtension
{
	GENERATED_BODY()

	virtual ~FGSTN_MoveDefinitionExtension() = default;
};

/**
 * A move as an asset (move-as-asset plan, phase 1). Primary asset type GSTN_Move, prefix MD_. It holds the DATA of a move: its variants
 * (timelines and phases), parameters, cost, cooldown and tags; the LOGIC stays in a class (Behaviour), optional for a data-only move. A kit
 * binding names either a move or an ability class, forever: both roads stay. A binding with a move enters the compiled timeline registry as
 * (Behaviour, the active variant's timeline, this move), so moves that share a class are entries of one spec told apart by the registry.
 *
 * Everything the input system owns stays on the binding: command, slot, requirements, priority offset, buffer. UGSTN_CombatTimeline and
 * FGSTN_CombatTimelineData do not change: a variant points at a TL_ asset.
 */
UCLASS(BlueprintType, meta = (DisplayName = "GSTN Move Definition"))
class GSTNCOMBATGAS_API UGSTN_MoveDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The move's name in the move notation (F.L, N.S, Cr.N.L), shown in the editor and the debugger */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move", meta = (Categories = "Move.Notation"))
	FGameplayTag Notation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move")
	EGSTN_MoveKind Kind = EGSTN_MoveKind::Data;

	/**
	 * The logic: a child of UGSTN_GA_BaseCombat (Blueprint or C++). Empty = UGSTN_GA_TimelineMove, the data-only move. One class serves many
	 * moves: the graph reads the timeline of the move that started it
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move")
	TSoftClassPtr<UGameplayAbility> Behaviour;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Variants")
	TArray<FGSTN_MoveVariant> Variants;

	/** The variant a kit runs. None (or a label no variant has) = the first variant */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Variants")
	FName ActiveVariant;

	/** Numbers the graph reads by tag (charge frames, multipliers); a variant may override each */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Parameters", meta = (Categories = "Move.Param"))
	TMap<FGameplayTag, float> Parameters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Parameters")
	TArray<FGSTN_MoveVariableDecl> Variables;

	/**
	 * The move's identity tags, as a class's Asset Tags are for it: what the move events carry, what a kit mod filter and the hit
	 * descriptions match, and what CancelAbilitiesWithTag / BlockAbilitiesWithTag of another ability and an interrupt policy find. The
	 * Behaviour class's own asset tags still apply on top
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Tags")
	FGameplayTagContainer MoveTags;

	/** Owned while the move runs (projected from the combat state as loose tags, so they roll back with it), on top of the class's */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Tags")
	FGameplayTagContainer ActivationOwnedTags;

	/** The owner must have all of them for the move to start (checked on the entry that starts, on top of the class's) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Tags")
	FGameplayTagContainer ActivationRequiredTags;

	/** The move does not start while the owner has any of them (on top of the class's) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Tags")
	FGameplayTagContainer ActivationBlockedTags;

	/** Cost of this move (None = the Behaviour class's own cost effect) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Cost")
	TSubclassOf<UGameplayEffect> CostEffect;

	/** Cooldown of this move (None = the Behaviour class's own) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Cost")
	TSubclassOf<UGameplayEffect> CooldownEffect;

	/**
	 * Stance moves (Kind Stance): command -> move, each a complete binding (command, requirements, priority, buffer). They enter the
	 * timeline registry when a kit loads this move; the stance graph of phase 2 answers them with Wait Command
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Stance")
	TArray<FGSTN_AbilityBinding> StanceMoves;

	/** The stance's entry phase (played once on entering), then StanceLoopPhase over and over (UGSTN_GA_StanceBase) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Stance")
	FName StanceEnterPhase = TEXT("Entra");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Stance")
	FName StanceLoopPhase = TEXT("Loop");

	/** The stance ends after this many combat frames (hitstop frames do not count). 0 = no time limit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Stance", meta = (ClampMin = "0", ForceUnits = "Frames"))
	int32 StanceMaxFrames = 0;

	/** A command that ends the stance (claimed before the kit's bindings, like the stance moves). None = no exit command */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Stance", meta = (Categories = "Command"))
	FGameplayTag StanceExitCommand;

	/** The stance ends when the button that started it is released (a held guard) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Stance")
	bool bStanceExitOnRelease = false;

	/** The stance ends when the character is hit (owner 2026-12-04, answer C: yes by default, each stance may say no) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Stance")
	bool bStanceExitWhenHit = true;

	/**
	 * Moves this move's graph may start (Start Combat Move) or chain into (a follow-up, a landing continuation): they enter the registry when
	 * a kit loads this move. A follow-up whose class several moves share is resolved through this list
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Reach")
	TArray<TSoftObjectPtr<UGSTN_MoveDefinition>> ReachableMoves;

	/** Plugin data on the move (cosmetic windows: FGSTN_MoveCosmeticsExt in GSTNCombatNP) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move|Extensions", meta = (BaseStruct = "/Script/GSTNCombatGAS.GSTN_MoveDefinitionExtension", ExcludeBaseStruct))
	TArray<FInstancedStruct> Extensions;

	/** The class the data-only move runs on when Behaviour is empty (UGSTN_GA_TimelineMove, in GSTNCombatNP: named by path, this module cannot see it) */
	static FSoftObjectPath GetDefaultBehaviourPath();

	/** Behaviour's path, or the default's */
	FSoftObjectPath GetBehaviourPath() const;

	/** The variant labelled Label; None = ActiveVariant. Falls back to the first variant; null when the move has none */
	const FGSTN_MoveVariant* ResolveVariant(FName Label = NAME_None) const;

	/**
	 * The move's own activation tags against the owner's tags: all ActivationRequiredTags owned and none of ActivationBlockedTags; the first
	 * tag that fails goes to OutRelevantTags (as UGameplayAbility::DoesAbilitySatisfyTagRequirements does). Pure
	 */
	bool AreActivationTagsMet(const FGameplayTagContainer& OwnedTags, FGameplayTagContainer* OutRelevantTags = nullptr) const;

	/** Declared variables a move keeps at most: they live in the ability's rollback slots (UGSTN_GA_BaseCombat MoveIntSlot0..3, MoveBoolMask) */
	static constexpr int32 MaxIntVariables = 4;
	static constexpr int32 MaxBoolVariables = 8;

	/**
	 * Where variable Name lives: its type and its slot (the n-th Int variable is Int slot n, the n-th Bool is bit n of the bool mask), in the order
	 * of Variables. False when it is not declared or beyond the slots. Pure
	 */
	bool FindVariable(FName Name, EGSTN_MoveVariableType& OutType, int32& OutSlot) const;

	/** True when the move can leave its stance by itself (a time limit, an exit command, the release of its button or a stance move) */
	bool HasStanceExit() const;

	/** The value of a parameter for a variant (its override, else the move's); Fallback when neither has it */
	float GetParameter(const FGameplayTag& Parameter, FName VariantLabel = NAME_None, float Fallback = 0.f) const;

	/** The first extension of type T, or null */
	template <typename T>
	const T* FindExtension() const
	{
		for (const FInstancedStruct& Extension : Extensions)
		{
			if (const T* Found = Extension.GetPtr<T>())
			{
				return Found;
			}
		}
		return nullptr;
	}

	/** Errors make the asset invalid (no variant, a variant without a timeline, two variants with one label, a stance move without a move or ability) */
	void Validate(TArray<FText>& OutErrors, TArray<FText>& OutWarnings) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
