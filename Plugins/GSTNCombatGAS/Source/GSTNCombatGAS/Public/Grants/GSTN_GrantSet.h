// Combat vocabulary that needs the ability system (no Network Prediction, no Mover).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "Templates/SubclassOf.h"

#include "GSTN_GrantSet.generated.h"

class UGameplayAbility;
class UGameplayEffect;

/** One effect of a grant set, with the set-by-caller magnitudes its spec gets */
USTRUCT(BlueprintType)
struct GSTNCOMBATGAS_API FGSTN_GrantEffect
{
	GENERATED_BODY()

	/**
	 * Infinite effect applied the frame the set turns on and removed, by class, the frame it turns off. A class is the key: two sets that can be
	 * on together must not name the same class (IsDataValid of the registry list checks it)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TSubclassOf<UGameplayEffect> Effect;

	/** Set-by-caller magnitudes the spec gets, by tag */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ForceInlineRow))
	TMap<FGameplayTag, float> SetByCaller;
};

/**
 * What something gives while it is on: moves bound to commands, abilities, effects and tags (docs/notes/plans/grant-set.md). The same asset
 * serves any source: an object in the hand, a power-up, a zone. The set knows nothing of who turns it on, and a source only writes the set's
 * index into the grant slots of the sync state (FGSTN_GrantSlots), so both sides change without touching the other.
 *
 * How it stays in rollback without recompiling anything mid-match: every set listed in the project's grant sets (UGSTN_GrantSettings) is
 * compiled into every loadout up front. Its bindings get GrantTag as a requirement (and a priority bonus over the kit's move on the same
 * command), its abilities are granted with the loadout and refuse to start while GrantTag is absent (UGSTN_GA_Base), and the grant tick
 * extension projects GrantTag, applies the effects and removes them, frame by frame, from the sync state. A quadruple jump is an effect that
 * adds 3 to AirJumpCount; a lighter fall is an effect on FallGravityScale: the jump reads those attributes in the same tick.
 *
 * Make a data asset of this class (or of a Blueprint child) and list it in Project Settings > Plugins > GSTN Grant Sets. No code.
 */
UCLASS(BlueprintType, Const)
class GSTNCOMBATGAS_API UGSTN_GrantSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType AssetType;

	/**
	 * Identity: one leaf under Grant (Grant.JetBox), unique among sets. It is also the tag projected while the set is on, so any binding or
	 * ability of any kit can require it. Leaves are designer content (a tag ini, e.g. Config/Tags/GSTNGrants.ini)
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grant", meta = (Categories = "Grant"))
	FGameplayTag GrantTag;

	/** Moves bound to commands while the set is on (a shot on the strong button). GrantTag is added to their requirements when compiled */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grant|Moves")
	TArray<FGSTN_AbilityBinding> Bindings;

	/**
	 * Added to every binding's priority: a set's move on a command the kit also binds wins while the set is on (above the kit's moves, below
	 * supers at the default). Lower it for a move that should lose to the kit's
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grant|Moves", meta = (ClampMin = "-1000", ClampMax = "1000"))
	int32 BindingPriorityOffset = 50;

	/** Abilities usable only while the set is on (started by events or by other abilities, not by a command) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grant|Abilities")
	TArray<TSoftClassPtr<UGameplayAbility>> Abilities;

	/** Effects while the set is on: the quadruple jump, a gravity scale, a speed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grant|Effects")
	TArray<FGSTN_GrantEffect> Effects;

	/** Extra tags projected while the set is on (Combat.State.* the kit already reads, a family tag several sets share) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grant|Tags")
	FGameplayTagContainer GrantedTags;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Every check that needs no other asset */
	void Validate(TArray<FText>& OutErrors, TArray<FText>& OutWarnings) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/**
 * The grant sets of the project (Project Settings > Plugins > GSTN Grant Sets, saved in DefaultGame.ini). Content registration, not a
 * gameplay factor: which sets exist, so every machine compiles the same list and gives each the same index.
 */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "GSTN Grant Sets"))
class GSTNCOMBATGAS_API UGSTN_GrantSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UGSTN_GrantSettings& Get() { return *GetDefault<UGSTN_GrantSettings>(); }

	/**
	 * Every set a source may turn on during a match (held objects, power-ups, zones). Each is compiled into every loadout, so keep the list to
	 * the sets the game uses. Order does not matter: the registry sorts by path
	 */
	UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Grant Sets")
	TArray<TSoftObjectPtr<UGSTN_GrantSet>> WorldGrantSets;

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};

/**
 * The index every machine gives a world grant set: position in WorldGrantSets sorted by path, from 1 (0 = none). Loads the sets, so it is read
 * where loadouts are compiled and where a source decides what to turn on (the host's pickup), never inside the per-frame tick. The signature
 * (CRC of the sorted paths) lets the match handshake refuse a client whose list differs instead of desyncing on an index.
 */
struct GSTNCOMBATGAS_API FGSTN_GrantRegistry
{
	/** The sorted sets, loaded; an entry that does not load stays as null so the indices of the others do not move */
	static const TArray<const UGSTN_GrantSet*>& GetSets();

	/** 1-based index of Set, 0 when it is not registered */
	static uint16 IndexOf(const UGSTN_GrantSet* Set);

	/** The set at a 1-based index, null for 0 or out of range */
	static const UGSTN_GrantSet* Find(uint16 Index);

	static uint32 GetSignature();

	/** Builds the list again on the next read (the settings changed, a test swapped the list) */
	static void Invalidate();

	/** Tests: use this list instead of the settings until Invalidate */
	static void SetOverrideForTests(const TArray<const UGSTN_GrantSet*>& Sets);
};

/**
 * Tests: the registry holds Sets (default: none) for this scope, then reads the settings again. A test that counts a compiled table's rows
 * uses it, since every world set in the project settings (DefaultGame.ini WorldGrantSets) adds its bindings to every compiled loadout
 */
struct FGSTN_GrantRegistryTestScope
{
	explicit FGSTN_GrantRegistryTestScope(const TArray<const UGSTN_GrantSet*>& Sets = {}) { FGSTN_GrantRegistry::SetOverrideForTests(Sets); }
	~FGSTN_GrantRegistryTestScope() { FGSTN_GrantRegistry::Invalidate(); }
	FGSTN_GrantRegistryTestScope(const FGSTN_GrantRegistryTestScope&) = delete;
	FGSTN_GrantRegistryTestScope& operator=(const FGSTN_GrantRegistryTestScope&) = delete;
};

/**
 * Starter movement effect for grant sets (owner's example 2026-11-29: an object that gives a quadruple jump and changes gravity). Infinite:
 * AirJumpCount + Combat.SetByCaller.Grant.AirJumps (AddBase, so the kit's own count stays), and the rise, cut and fall gravity scales x
 * Combat.SetByCaller.Grant.GravityScale (MultiplyCompound: the jump reads it as a factor on top of the locomotion profile, owner 2026-11-28 A).
 * Put it in a set's Effects with BOTH magnitudes (0 extra jumps, scale 1 for "unchanged"): a missing set-by-caller reads as 0, and a gravity
 * scale of 0 would float. UGSTN_GrantSet::Validate reports a missing one.
 */
UCLASS()
class GSTNCOMBATGAS_API UGSTN_GE_GrantMovement : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGSTN_GE_GrantMovement();
};
