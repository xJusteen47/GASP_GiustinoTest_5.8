// Pure combat logic (no GAS, no Network Prediction).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"
#include "Hits/GSTN_HitExtensions.h"
#include "Hits/GSTN_HitMathUtils.h"
#include "Hits/GSTN_HitResolution.h"
#include "Hits/GSTN_ImpactTypes.h"
#include "Hits/GSTN_KnockbackModel.h"
#include "Hits/GSTN_ReactionTypes.h"
#include "Hits/GSTN_RelationshipResolver.h"
#include "Hits/GSTN_TumbleRecovery.h"
#include "Rules/GSTN_CombatStep.h"
#include "Timeline/GSTN_Pushbox.h"
#include "GSTN_CombatRules.generated.h"

class UGSTN_SurfaceImpactTable;

/** How the victim's damage is counted */
UENUM(BlueprintType)
enum class EGSTN_DamageMode : uint8
{
	/** A damage percent that only grows (platform fighters) */
	Percent,
	/** A health value that falls to zero (hit point games) */
	Health,
	/** A percent bounded by MaxHealth; reaching the cap is a KO */
	PercentCapped
};

/**
 * Base of the rules data an optional plugin attaches to the rules asset (RulesExtensions, modularity-and-tags 5b), so the asset
 * never grows a property that names a feature. Data only. An entry whose struct is not loaded stays in the asset and is ignored.
 */
USTRUCT(BlueprintType, meta = (Hidden))
struct GSTNCOMBATCORE_API FGSTN_RulesExtension
{
	GENERATED_BODY()

	virtual ~FGSTN_RulesExtension() = default;
};

/**
 * The rules of a match's combat, as data (combat extension surface, modularity-and-tags 5b): the activation pipeline of
 * candidates, and the hit resolution pipeline with the tuning of hits (combat-m4-hits 3).
 *
 * It needs no GAS type, so it lives in the Core module; a step that does needs a GAS-aware plugin and is added to the list
 * by that plugin's own rules asset. The effect classes (damage, meter gain, knockback, freeze) are soft classes that the GAS
 * layer fills and resolves; the core only passes them on.
 *
 * Both pipelines hold classes, not objects: steps are stateless (see UGSTN_CombatStep). Classes are soft references, loaded once
 * by ResolvePipeline / ResolveHitPipeline outside the simulation, and the simulation only runs the resolved lists.
 *
 * Every default is the identity: the hit pipeline is empty and the model is none, so a rules asset nobody tuned resolves
 * nothing. The standard behaviour is CreateStandard, which is also what UGSTN_CombatSettings uses when it names no asset.
 */
UCLASS(BlueprintType)
class GSTNCOMBATCORE_API UGSTN_CombatRules : public UDataAsset
{
	GENERATED_BODY()

public:
	UGSTN_CombatRules();

	/** Steps in the order they run. A class that is missing (its plugin is not loaded), abstract or null is reported by validation and skipped */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Pipeline")
	TArray<TSoftClassPtr<UGSTN_CombatStep>> Pipeline;

	/**
	 * Hit resolution steps in the order they run (UGSTN_HitStep_* and the steps of optional plugins). Empty by default: the
	 * standard rules fill it. A class that is missing, abstract, null or not a hit step is reported and skipped; the names of the
	 * documented placeholders (Shield, Parry, PartResolve) are known to the validator
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	TArray<TSoftClassPtr<UGSTN_HitResolutionStep>> HitPipeline;

	/**
	 * Hit types (Combat.HitType.*) that a block or a shield cannot stop: FGSTN_HitData::IsBlockable reads this list. Unblockable by default;
	 * the link plugin adds Grab and Throw by data. An unset hit type counts as Normal
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits", meta = (Categories = "Combat.HitType"))
	TArray<FGameplayTag> NonBlockableHitTypes;

	/** Turns one hit on one victim into a reaction. None = the ComputeKnockback step writes nothing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Rules|Hits")
	TObjectPtr<UGSTN_KnockbackModel> KnockbackModel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Damage")
	EGSTN_DamageMode DamageMode = EGSTN_DamageMode::Percent;

	/** Percent: the percent at which the health weight curve ends. PercentCapped: the cap, in percent points. Health: the full health */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Damage", meta = (ClampMin = "0.001"))
	float MaxHealth = 100.f;

	/** Hits on allies are allowed (Ally is added to the hittable relationships) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Teams")
	bool bFriendlyFire = false;

	/**
	 * Friendly fire by hit source (M10 G7): with bFriendlyFire off, a hit whose source tag matches one of these (hierarchical) still hits
	 * allies, so a mode can let thrown objects hurt anyone they meet while melee stays team-safe. Empty (the default) = allies ignored
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Teams", meta = (Categories = "Combat.Source"))
	FGameplayTagContainer FriendlyFireSources;

	/**
	 * The relationships the TeamFilter step lets through. Self is hittable only if it is listed. Empty means Enemy and Neutral (the
	 * default is not written into the class because a class default object is built before the native tags exist)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Teams", meta = (Categories = "Combat.Relationship"))
	FGameplayTagContainer HittableRelationships;

	/** Decides a victim's relationship. None = the default rule: self, same team Ally, no team Neutral, else Enemy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Rules|Teams")
	TObjectPtr<UGSTN_RelationshipResolver> RelationshipResolver;

	/** Rewind the victims to what the attacker saw (M10). The simulation does not read it before then */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Network")
	bool bUseLagCompensation = true;

	/**
	 * The most the host rewinds for lag compensation, and the length of the history rings (the fighters' ring of the combat world subsystem,
	 * M8's minion ring). The cap of attacks on minions (PvE): 400 ms keeps players up to ~250 ms of RTT hitting what they saw
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Network", meta = (ClampMin = "0", ForceUnits = "ms"))
	int32 MaxRewindMs = 400;

	/**
	 * The most the host rewinds the other fighters (PvP, the 1v1) for a remote player's attack; never above MaxRewindMs, which sizes the ring
	 * it reads (owner decision 2026-11-28: 350 ms, raised from 200 after measuring). Lower than the PvE cap because here the victim is a person:
	 * a long rewind is a hit "behind the wall" on their screen. The view delay is RTT/2 plus the interpolation and input buffers: 60 ms of RTT
	 * with 15 ms of jitter measured 309 ms (harness hit_lagcomp), so 200 ms clipped hits already at a normal ping
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Network", meta = (ClampMin = "0", ForceUnits = "ms"))
	int32 MaxRewindMsPvP = 350;

	/** The cap of a rewind of the other fighters: MaxRewindMsPvP, never past the ring (MaxRewindMs) */
	int32 GetFighterRewindCapMs() const { return FMath::Max(FMath::Min(MaxRewindMsPvP, MaxRewindMs), 0); }

	/** How fighters' pushboxes push each other apart (FGSTN_TimelineTrack_Pushbox). One value for every fighter, so a pair's shares stay equal and opposite */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Pushbox")
	FGSTN_PushboxSettings Pushbox;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	FGSTN_DIParams DI;

	/** The angles of the Sakurai3D special angle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	FGSTN_SakuraiParams Sakurai;

	/** The global default of the hitstun condition: stagger force at or above it staggers. 0 = every hit staggers. A hurtbox or a set can override it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits", meta = (ClampMin = "0.0"))
	float StaggerThreshold = 0.f;

	/** Scales the knockback of a hit on a victim already in tumble: the knob that allows or limits long juggles */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits", meta = (ClampMin = "0.0"))
	float AirborneJuggleScale = 1.f;

	/**
	 * A knocked-back victim (launch or push back) is turned so its BACK points along the knockback, on the frame the move starts (owner
	 * 2026-11-14, as in Smash): a hit from behind or the side plays the same front-hit reactions instead of flying feet first. The turn is made on the hit frame (react-hook-4 review) and the facing is kept
	 * after the reaction until the stick is pushed. Off = the
	 * victim keeps the facing it had. Later: directional reactions (back/side) that reuse the front clips with a pre-rotation can replace it
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	bool bTurnBackAlongKnockback = true;

	/**
	 * A staggered victim hit with NO horizontal knockback (a hit stand, a straight-up launch) is turned to face the attacker on the hit frame,
	 * when the attacker stood further than TurnToAttackerMinAngleDeg off its facing (owner 2026-11-14: temporary, so a hit from behind plays the
	 * front clips the right way round until back-hit clips exist). Off = the victim keeps its facing
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	bool bTurnToAttackerWithoutKnockback = true;

	/** The smallest angle between the victim's facing and the attacker for bTurnToAttackerWithoutKnockback: 90 = only hits from behind turn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits", meta = (ClampMin = "0.0", ClampMax = "180.0", ForceUnits = "Degrees",
		EditCondition = "bTurnToAttackerWithoutKnockback"))
	float TurnToAttackerMinAngleDeg = 90.f;

	/**
	 * Tumble air recovery (owner 2026-11-16, option B): AfterHitstun lets a tumbling victim act in the air once its hitstun ends (landing
	 * without acting is still a tumble landing). A kit's FGSTN_TumbleRecoveryExtension replaces the allowed commands; a combat component's
	 * TumbleRecoveryOverride (players vs AI and dummies) replaces the mode
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	FGSTN_TumbleRecoveryRules TumbleRecovery;

	/** The shortest hitstun lock of a staggered victim (frames); read when the victim side applies the reaction (H9) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits", meta = (ClampMin = "0", ForceUnits = "Frames"))
	int32 MinStaggerLockFrames = 31;

	/** Weight against progress of damage taken, used by the HealthWeight step when the hurtbox set has no curve. Empty = flat (the step writes nothing) */
	UPROPERTY(EditAnywhere, Category = "Rules|Hits")
	FGSTN_BakedCurve DefaultWeightCurve;

	/** Surface impact responses (M4 7b). Soft: loaded outside the simulation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	TSoftObjectPtr<UGSTN_SurfaceImpactTable> SurfaceImpactTable;

	/** The victim layer of the surface impacts when the kit has no FGSTN_ImpactResponseExtension: everything allowed, the surface's values */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	FGSTN_ImpactResponse ImpactResponse;

	/**
	 * The hard ground bounce of a tumbling victim (owner 2026-11-16): above a speed into the floor, while in hitstun, it bounces like off a wall;
	 * below, it lands (the Defence plugin's tech bounce, then lying). Per move: the hit's Impact profile. Chain limit against endless bounces
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	FGSTN_GroundImpactRules GroundImpact;

	/**
	 * The default bounce off walls (owner 2026-11-17): the floor's hard bounce rules, and under them a small bump with its clip instead of the
	 * floor's tech bounce. Surface rows (splat, break, forced bounce) and the hit's Force still decide first
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	FGSTN_SurfaceBounceRules WallImpact;

	/** The same for ceilings (faces within 45 degrees of down); its chain is shared with the walls' */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits")
	FGSTN_SurfaceBounceRules CeilingImpact;

	/**
	 * Touchdown on the frame of contact (2026-11-17, dair V10: the landing clip came two frames after the body reached the floor). The combat
	 * tick reads Mover's ground as of the end of the previous frame, so a landing used to be decided one frame after the body touched. On: a
	 * falling fighter whose fall of this frame reaches a walkable floor (a capsule sweep from the previous frame's state, FGSTN_LandingRules::
	 * ReachesFloorThisFrame) is on the ground for the move's ground rules on this frame: Landing windows, Hold Until Landed, and the body
	 * capsule's grounded restore. Off: the behaviour before (one frame later). Data per game mode, never a project setting
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Landing")
	bool bAnticipateTouchdown = true;

	/** Extra reach of that sweep past this frame's fall (Mover keeps the capsule a couple of centimetres over the floor) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Landing", meta = (ClampMin = "0.0", ClampMax = "20.0", ForceUnits = "cm", EditCondition = "bAnticipateTouchdown"))
	float TouchdownMarginCm = 3.f;

	/** Damage of a surface impact before the surface's and the victim's ImpactDamageScale. 0 = impacts do no damage (they still stun) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Hits", meta = (ClampMin = "0.0"))
	float BaseImpactDamage = 0.f;

	/** The gameplay effect the damage request applies (filled by the GAS layer, H5) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Effects")
	TSoftClassPtr<UObject> DamageEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Effects")
	TSoftClassPtr<UObject> MeterGainEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Effects")
	TSoftClassPtr<UObject> KnockbackEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Effects")
	TSoftClassPtr<UObject> FreezeEffect;

	/** The meter the MeterGain step fills */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Effects")
	FGameplayTag MeterGainMeter;

	/** Meter gained per point of damage. 0 = the MeterGain step writes nothing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules|Effects", meta = (ClampMin = "0.0"))
	float MeterGainPerDamage = 0.f;

	/**
	 * Blueprint outcome appliers: each handles the outcome extensions of one struct type (combat-m4-hits 3b). Pure hooks; native
	 * appliers register in FGSTN_OutcomeApplierRegistry instead
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Rules|Hits")
	TArray<TObjectPtr<UGSTN_OutcomeApplier>> OutcomeAppliers;

	/** Blueprint attacker outcome extensions: the first that answers Ricochet bounces the hit. Pure hooks. None = always Normal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Rules|Hits")
	TArray<TObjectPtr<UGSTN_AttackerOutcome>> AttackerOutcomes;

	/** Rules data of optional plugins, each entry a struct derived from FGSTN_RulesExtension */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules", meta = (BaseStruct = "/Script/GSTNCombatCore.GSTN_RulesExtension", ExcludeBaseStruct))
	TArray<FInstancedStruct> RulesExtensions;

	/**
	 * Loads the classes of Pipeline and keeps the usable ones, in order. Call it once when the match's rules are chosen
	 * (BeginPlay), never while simulating. Calling it again rebuilds the list
	 */
	void ResolvePipeline();

	/**
	 * The same for HitPipeline. Each skipped entry is logged; when OutReports is given the reasons are also appended to it (the
	 * automation tests read them)
	 */
	void ResolveHitPipeline(TArray<FString>* OutReports = nullptr);

	/** The classes ResolvePipeline kept */
	const TArray<TSubclassOf<UGSTN_CombatStep>>& GetResolvedPipeline() const { return ResolvedPipeline; }

	/** The classes ResolveHitPipeline kept */
	const TArray<TSubclassOf<UGSTN_HitResolutionStep>>& GetResolvedHitPipeline() const { return ResolvedHitPipeline; }

	/**
	 * Runs the resolved steps on View in order; the first Reject ends it and is the result, otherwise the result is
	 * Continue. Safe to call from the simulation: it reads only the resolved list and the step class defaults.
	 */
	FGSTN_CombatStepResult RunPipeline(const FGSTN_CombatStepView& View) const;

	/** The relationship of a victim for an attacker: the resolver's, else the default rule. Pure */
	FGameplayTag ResolveRelationship(const FGSTN_RelationshipQuery& Query) const;

	/** True when the TeamFilter step lets a hit on this relationship through */
	bool IsRelationshipHittable(const FGameplayTag& Relationship) const;

	/** IsRelationshipHittable, plus allies when SourceTag matches FriendlyFireSources (M10 G7). Pure */
	bool IsRelationshipHittableBySource(const FGameplayTag& Relationship, const FGameplayTag& SourceTag) const;

	/**
	 * How far the victim has come along the health weight curve, 0 to 1, from the damage taken before the current hit: Health
	 * counts 1 - HealthFraction, the percent modes count the damage percent over MaxHealth.
	 */
	float GetDamageProgress(const FGSTN_HitVictimView& Victim) const;

	/**
	 * The standard rules (the built-in equivalent of the GSTN_CombatRules_Standard asset): the whole hit pipeline with the weight
	 * driven model, the health weight in it, a push back threshold of 0.3 and a launch threshold of 0.6 of the tumble threshold,
	 * friendly fire off, Enemy and Neutral hittable, a weight that falls from 1.0 to 0.6 over the damage range. The hit pipeline is
	 * resolved. Outer owns the object (the transient package for a built-in copy)
	 */
	static UGSTN_CombatRules* CreateStandard(UObject* Outer);

	/**
	 * Writes the standard rules into Rules (what CreateStandard does on a new object), replacing the pipeline, the model, the teams and
	 * the weight curve: the one place that knows them, so the GSTN_CombatRules_Standard asset (made by Tools/GAS/setup_gas_assets.py) and the
	 * built-in copy cannot drift. Fields the standard rules do not name (the damage effect, the impact table) are left as they are.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Rules")
	static void FillStandard(UGSTN_CombatRules* Rules);

	/**
	 * Editor tooling (scripts): replaces the rules' knockback model with a new one of ModelClass, outered to the rules, copying the shared
	 * Tuning (thresholds, hitstun, hitstop, weight, balloon) so only the knockback formula changes. The model's own properties start at
	 * their defaults. Returns the new model (null for a null or abstract class). The caller saves the asset
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Rules")
	static UGSTN_KnockbackModel* SwitchKnockbackModel(UGSTN_CombatRules* Rules, TSubclassOf<UGSTN_KnockbackModel> ModelClass);

	/**
	 * Editor tooling (scripts): bakes DefaultWeightCurve as a straight line (1, 1 = flat, what the percent models need; 1, 0.6 = the
	 * standard weight driven curve). The curve has no Blueprint type, so scripts set it here. Returns false for null rules
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Rules")
	static bool SetDefaultWeightCurveLinear(UGSTN_CombatRules* Rules, float AtZero, float AtOne);

	/** Editor tooling (scripts): the DefaultWeightCurve at T in [0, 1] (1 when not authored) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Rules")
	static float EvaluateDefaultWeightCurve(const UGSTN_CombatRules* Rules, float T);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
	UPROPERTY(Transient)
	TArray<TSubclassOf<UGSTN_CombatStep>> ResolvedPipeline;

	UPROPERTY(Transient)
	TArray<TSubclassOf<UGSTN_HitResolutionStep>> ResolvedHitPipeline;
};
