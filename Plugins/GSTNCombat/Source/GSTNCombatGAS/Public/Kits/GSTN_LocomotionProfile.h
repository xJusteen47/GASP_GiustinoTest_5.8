// Combat ability-system layer: the kit's locomotion profile (Mario-style run stages, docs/notes/corsa-mario-piano.md).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Jump/GSTN_JumpDesigner.h"
#include "Movement/GSTN_AnalogWalkTypes.h"
#include "Movement/GSTN_RunStageTypes.h"
#include "Movement/GSTN_WallSlideTuningTypes.h"
#include "Rules/GSTN_KitExtension.h"
#include "GSTN_LocomotionProfile.generated.h"

class AActor;
class UGSTN_PrimaryKitDefinition;
class UGSTN_WeaponDefinition;
struct FGSTN_CompileInput;
struct FGSTN_LoadoutExtensionContext;

/**
 * How a kit moves on the ground: the run stages, the boost to the last stage, and the names of the walking mode's properties the
 * stages drive. One asset per kit (or shared), referenced by the kit through FGSTN_LocomotionKitExtension. Data only: the values are
 * copied to the pawn where the loadout is compiled (FGSTN_LocomotionAttach), so the simulation never reads the asset. Nothing here is
 * a Project Setting and no key is named: the boost is a command tag, its key is in the kit's input data.
 *
 * P2 adds the skid and the air control (RunStages.Skid / RunStages.Air), P3 the attack momentum (RunStages.AttackMomentum).
 *
 * Inheritance (owner 2026-11-28, card answer A "Blueprint children, field by field"): the class is Blueprintable, so the generic profile is a
 * Blueprint class (BP_Locomotion_Default, parent this class) and each kit's profile is a Blueprint child of it (BP_Locomotion_<Kit>). A field
 * the child never touched follows the parent: change the default and every kit that did not tune that field changes too; the details panel
 * shows the yellow reset arrow on the fields a kit did tune. The kit names the class (FGSTN_LocomotionKitExtension::ProfileClass) and the
 * values used are its class default object. The old data asset instances (DA_Locomotion_*) still work through Profile, as a fallback, until
 * the conversion (Tools/GAS/locomotion_profile_classes.py) has run on the owner's machine. A support weapon does not get a class of its own:
 * it changes the kit's values while it is active (FGSTN_LocomotionWeaponExtension), so one weapon works on top of every kit.
 */
/*
 * Details panel layout (owner 2026-11-24, "duplicates and poor organisation"): the three tuning structs are pushed out
 * (ShowOnlyInnerProperties), so every inner property shows in the category its own struct gives it. Those categories are the final layout:
 * RunStages, Skid, Walk, Air, Jump, Wall, then ModeBindings (the Blueprint variable names) and Legacy (the old skid models), both collapsed. The
 * multi-word categories are written as one word (the panel shows "Run Stages", "Mode Bindings") because PrioritizeCategories and
 * AutoCollapseCategories are space separated lists.
 * Checked on the laptop editor (Italian): a bare "Run" category is translated as the verb ("Esegui"), and AdvancedDisplay rows of pushed-out
 * structs and of this class did not show even with "show all advanced", so neither is used. Never rename a property to tidy the panel:
 * categories and display names are free, a rename needs a CoreRedirect and breaks the setup scripts that set values by name.
 */
UCLASS(BlueprintType, Blueprintable, AutoCollapseCategories = ("ModeBindings", "Legacy"), meta = (PrioritizeCategories = "RunStages Skid Walk Air Jump Wall"))
class GSTNCOMBATGAS_API UGSTN_LocomotionProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UGSTN_LocomotionProfile();

	/** Slots of Stages; StageCount says how many are used */
	static constexpr int32 MaxRunStages = 6;

	/** How many of the Stages slots are run stages (stage 1 = Stages[0]). 0 = run stages off */
	UPROPERTY(EditAnywhere, Category = "RunStages", meta = (ClampMin = "0", ClampMax = "6"))
	int32 StageCount = 0;

	/**
	 * Stage 1, 2, 3... in fixed slots, only the first StageCount are used. Fixed slots and not a list so a kit's Blueprint child inherits
	 * every value of every stage on its own: a list is saved whole by a child as soon as one element differs, and stops following the
	 * default (checked on disk 2026-11-29, Tools/GAS/locomotion_profile_classes.py check1/check2). Becomes RunStages.Stages in the tuning
	 */
	UPROPERTY(EditAnywhere, Category = "RunStages")
	FGSTN_RunStage Stages[6];

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunStages", meta = (ShowOnlyInnerProperties))
	FGSTN_RunStagesTuning RunStages;

	/** 1 once the stages live in the fixed slots; an asset saved before has 0 and its old list is moved in on load */
	UPROPERTY()
	int32 StagesLayoutVersion = 0;

	/** Stage Index (0 based) for tools: Python cannot reach a fixed array. Index past the slots = the default stage */
	UFUNCTION(BlueprintCallable, Category = "Locomotion|Tools")
	FGSTN_RunStage GetStage(int32 Index) const;

	/** Writes slot Index (tools, the conversion script). False past the slots */
	UFUNCTION(BlueprintCallable, Category = "Locomotion|Tools")
	bool SetStage(int32 Index, const FGSTN_RunStage& Stage);

	/** StageCount and every slot from Source (the conversion script: a data asset's stages into a class). Equal slots stay inherited */
	UFUNCTION(BlueprintCallable, Category = "Locomotion|Tools")
	void CopyStagesFrom(const UGSTN_LocomotionProfile* Source);

	/** The stages as the simulation reads them: the first StageCount slots */
	void GetUsedStages(TArray<FGSTN_RunStage>& OutStages) const;

	/**
	 * Run start curve for tools (FGSTN_RunStartStampTuning::AccelerationCurve): its keys as (frame, acceleration fraction). Empty = no curve
	 * (the legacy stamp numbers, or no start shaping). Python cannot reach a rich curve's keys
	 */
	UFUNCTION(BlueprintCallable, Category = "Locomotion|Tools")
	TArray<FVector2D> GetRunStartCurveKeys() const;

	/**
	 * Replaces the run start curve with Keys (frame, acceleration fraction; frames at 60 Hz). bStepped: each key holds until the next (a flat
	 * stamp), else linear in between (a ramp). Empty Keys = no curve (the legacy stamp numbers again, if any). The setup scripts' way to author it
	 */
	UFUNCTION(BlueprintCallable, Category = "Locomotion|Tools")
	void SetRunStartCurve(const TArray<FVector2D>& Keys, bool bStepped = false);

	/**
	 * The legacy run start stamp of this profile (Frames / AccelFraction) written as the equivalent flat curve, the legacy frames cleared: the
	 * same start, now drawn as a curve. Nothing happens when the curve already has keys or the stamp is off. True when it converted (scripts)
	 */
	UFUNCTION(BlueprintCallable, Category = "Locomotion|Tools")
	bool TryConvertRunStartStampToCurve();

	/** Details panel button of TryConvertRunStartStampToCurve (a profile class's defaults, or a data asset) */
	UFUNCTION(CallInEditor, Category = "RunStages", meta = (DisplayName = "Convert Run Start Stamp To Curve"))
	void ConvertRunStartStampToCurve();

	/**
	 * Moves an asset saved with the old list (RunStages.Stages, version 0) into the slots. Data asset instances only: a Blueprint class is
	 * newer than the slots, and its stale list must never overwrite slots it inherits. Called by PostLoad
	 */
	void MigrateLegacyStages();

	/**
	 * Properties of the walking mode (Blueprint gait variables or Mover's own) that get the stage's MaxSpeed * stats factor. The
	 * gait variables feed MaxSpeedOverride, so they are the values the mode really uses. A name the mode does not have is skipped
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ModeBindings|Walking Mode")
	TArray<FName> SpeedProperties;

	/** Properties that get the stage's Acceleration * stats factor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ModeBindings|Walking Mode")
	TArray<FName> AccelerationProperties;

	/** Properties that get the stage's TurningStrength */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ModeBindings|Walking Mode")
	TArray<FName> TurningProperties;

	/** Properties that get the stage's ReleaseBrake * stats factor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ModeBindings|Walking Mode")
	TArray<FName> BrakeProperties;

	/**
	 * Air (P2, TakeoffCap model): properties of any mode that get the air top speed while airborne, besides Mover's shared MaxSpeed which
	 * is always written. For a Blueprint air mode with its own speed variable. Empty by default
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ModeBindings|Air Mode")
	TArray<FName> AirSpeedProperties;

	/** Properties that get the air control (0..1) besides Mover's shared AirControlPercentage, which is always written. Empty by default */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ModeBindings|Air Mode")
	TArray<FName> AirControlProperties;

	/** Analog walk, walk start and air turn (owner playtest 2026-11-16). Works with the run stages on (it scales their stage 1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walk", meta = (ShowOnlyInnerProperties))
	FGSTN_AnalogWalkTuning AnalogWalk;

	/**
	 * Jump from designer numbers (owner 2026-11-18): full jump height and time to apex; the take-off speed and the gravities are derived
	 * (read-only fields below the inputs). Off = the kit's jump stats as before. The whole movement setup of a kit lives in this asset
	 * (run stages, skid, air momentum, drift DI, jump), so several kits can share it
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump", meta = (ShowOnlyInnerProperties))
	FGSTN_JumpDesignerTuning JumpDesigner;

	/**
	 * Wall (owner 2026-12-01: "li aggiungerei alla locomotion"): the wall slide, its brake and the wall jump of the kit. On a pawn whose kit has a
	 * profile these are the values the wall slide mode uses (UGSTN_WallSlideV2MovementMode); the same fields on the Mover's mode only apply to a
	 * pawn without a kit. Off = the mode's own values for this kit too
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (DisplayName = "Wall From Profile"))
	bool bWallFromProfile = true;

	/** Momentum in, drag and control along the wall, gravity toward the terminal speed, braking */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (EditCondition = "bWallFromProfile", EditConditionHides))
	FGSTN_WallSlideControlSettings WallSlide;

	/** Which input brakes the slide */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (EditCondition = "bWallFromProfile", EditConditionHides))
	FGSTN_WallBrakeInput WallBrake;

	/** The wall jump: speeds, jump squat and coyote time */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (EditCondition = "bWallFromProfile", EditConditionHides))
	FGSTN_WallJumpTuning WallJump;

	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	/** RunStages.Stages = the used slots, so the old list shown to tools and text exports never disagrees with the slots */
	void SyncLegacyStages();
};

/** Values of a profile as the simulation reads them (no object reference: nothing has to keep the asset alive) */
struct GSTNCOMBATGAS_API FGSTN_LocomotionSimTuning
{
	FGSTN_RunStagesTuning RunStages;
	TArray<FName> SpeedProperties;
	TArray<FName> AccelerationProperties;
	TArray<FName> TurningProperties;
	TArray<FName> BrakeProperties;
	TArray<FName> AirSpeedProperties;
	TArray<FName> AirControlProperties;
	FGSTN_AnalogWalkTuning AnalogWalk;
	/** Derived values refreshed when copied (FromProfile) */
	FGSTN_JumpDesignerTuning JumpDesigner;
	/** The wall values (UGSTN_LocomotionProfile::bWallFromProfile and the three below); the wall slide mode reads them in the simulation */
	bool bWallFromProfile = true;
	FGSTN_WallSlideControlSettings WallSlide;
	FGSTN_WallBrakeInput WallBrake;
	FGSTN_WallJumpTuning WallJump;

	static FGSTN_LocomotionSimTuning FromProfile(const UGSTN_LocomotionProfile& Profile);
};

/**
 * Gives a kit its locomotion profile, by data. An entry of the kit's extension array, like the spin and drill one, so the kit asset
 * never grows a property for it; a kit without the entry moves exactly as before (no run stages).
 */
USTRUCT(BlueprintType)
struct GSTNCOMBATGAS_API FGSTN_LocomotionKitExtension : public FGSTN_KitExtension
{
	GENERATED_BODY()

	/**
	 * The kit's profile as a Blueprint class (BP_Locomotion_<Kit>, a child of BP_Locomotion_Default): its class defaults are the values.
	 * Wins over Profile when set
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TSoftClassPtr<UGSTN_LocomotionProfile> ProfileClass;

	/**
	 * The old way: a profile data asset (DA_Locomotion_*), used when ProfileClass is empty. Kept so a kit not converted yet moves as
	 * before. Both empty = the C++ default values (FGSTN_RunStagesTuning::MakeDefault and the GASP gait names)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TSoftObjectPtr<UGSTN_LocomotionProfile> Profile;

	/** The profile this entry names (class defaults, else the asset, else the C++ defaults). Loads: outside the simulation only */
	const UGSTN_LocomotionProfile& ResolveProfile() const;
};

/** What a weapon does to one value of the kit's profile. Keep is not an option: a value with no change is kept */
UENUM(BlueprintType)
enum class EGSTN_LocomotionChangeOp : uint8
{
	/** Kit value * Value (numbers only) */
	Multiply,
	/** Kit value + Value (numbers only) */
	Add,
	/** Value replaces the kit value (for a yes/no field, 0 = no, anything else = yes; for a choice, its index) */
	Override
};

/** One changed value of the profile: Path names the field as the asset stores it, struct by struct, e.g. Stages[2].MaxSpeed */
USTRUCT(BlueprintType)
struct GSTNCOMBATGAS_API FGSTN_LocomotionValueChange
{
	GENERATED_BODY()

	/** The field (the dropdown lists every number, yes/no and choice of the profile; arrays by index, at the C++ default length) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion", meta = (GetOptions = "GSTNCombatGAS.GSTN_LocomotionLayerLibrary.GetChangeablePaths"))
	FString Path;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	EGSTN_LocomotionChangeOp Op = EGSTN_LocomotionChangeOp::Multiply;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	float Value = 1.f;
};

/**
 * A weapon's layer on top of the kit's profile (owner 2026-11-28: "one for the support weapons that uses the kit's as base"): while the
 * weapon is active the pawn moves with the kit's values plus these changes, every other value is the kit's. An entry of the weapon's
 * extension array; a weapon without it leaves the kit's values. Ignored for the support weapons when the match rules say support weapons
 * never change stats (EGSTN_SupportWeaponStats::KitOnly). Applied where the loadout is compiled, on every machine from the same data
 * (FGSTN_LocomotionLoadout), so host and clients hold the same tuning per weapon; the active weapon picks it frame by frame
 * (FGSTN_LocomotionAttach::SetActiveWeapon, written by the combat tick from its sync state, so rollback replays it).
 */
USTRUCT(BlueprintType)
struct GSTNCOMBATGAS_API FGSTN_LocomotionWeaponExtension : public FGSTN_KitExtension
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion", meta = (TitleProperty = "{Path} {Op} {Value}"))
	TArray<FGSTN_LocomotionValueChange> Changes;
};

/** The weapon layer's field access, by reflection on the profile class (game thread, outside the simulation) */
UCLASS()
class GSTNCOMBATGAS_API UGSTN_LocomotionLayerLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Every path a weapon may change: the numbers, yes/no and choices of the profile, structs opened, arrays by index at the C++ default
	 * length. Not the mode bindings (names), not the read-only derived jump values (they follow the inputs)
	 */
	UFUNCTION()
	static TArray<FString> GetChangeablePaths();

	/** Reads one value as a number (yes/no as 0/1, a choice as its index). False when the path does not name a changeable field */
	static bool GetValue(const UGSTN_LocomotionProfile& Profile, const FString& Path, double& OutValue);

	/**
	 * Applies the changes in order to Profile (a transient copy, never an asset). Returns the changes that did not apply (unknown path,
	 * index past the array, Multiply/Add on a yes/no or a choice) as readable lines; those are skipped, the others still apply
	 */
	static TArray<FString> ApplyChanges(UGSTN_LocomotionProfile& Profile, TConstArrayView<FGSTN_LocomotionValueChange> Changes);
};

/**
 * Which locomotion tuning an entity plays with: resolved on every machine from the kit (the loadout extension calls Apply wherever
 * the loadout is compiled, host and clients alike: no OnRep, no IsServer branch). Same idea as FGSTN_SpinDrillAttach. Game thread only.
 */
class GSTNCOMBATGAS_API FGSTN_LocomotionAttach
{
public:
	/**
	 * The tuning attached to Owner for its active weapon (the kit's when that weapon has no layer), null when its kit has no locomotion
	 * entry (run stages off)
	 */
	static const FGSTN_LocomotionSimTuning* Find(const AActor* Owner);

	/** One tuning for every weapon, kit and weapon too */
	static void Apply(const AActor* Owner, const FGSTN_LocomotionSimTuning& Tuning);

	/**
	 * One tuning per weapon of the loadout, in loadout order ([0] the primary). The active weapon index is kept when it is still in range,
	 * else 0: the combat tick writes it again on its next frame anyway
	 */
	static void Apply(const AActor* Owner, TArray<FGSTN_LocomotionSimTuning>&& PerWeapon);

	/**
	 * Which weapon's tuning Find returns. Written by the combat simulation at the end of every simulated frame (and by its finalize for a
	 * proxy that only interpolates) from its sync state's ActiveWeaponIndex, before Mover ticks the same frame: like the frame's stick, a
	 * re-simulation writes it again for the frame it replays, so it is never state of its own. An index past the list falls back to [0]
	 */
	static void SetActiveWeapon(const AActor* Owner, int32 WeaponIndex);

	static void Clear(const AActor* Owner);

	/** Drops every attachment (tests only) */
	static void Reset();
};

/** The loadout side: the kit extension resolved into the pawn's attached tuning */
struct GSTNCOMBATGAS_API FGSTN_LocomotionLoadout
{
	static const FGSTN_LocomotionKitExtension* FindKitExtension(const UGSTN_PrimaryKitDefinition* Kit);

	/** The weapon's layer, null when it has none */
	static const FGSTN_LocomotionWeaponExtension* FindWeaponExtension(const UGSTN_WeaponDefinition* Weapon);

	/**
	 * The tuning of each weapon of the loadout: the kit's profile with the weapon's layer on top ([0] the primary). bSupportLayers false
	 * skips the layers of the weapons after the primary (EGSTN_SupportWeaponStats::KitOnly). Problems of a layer (an unknown path) go to
	 * OutWarnings and that change is skipped. Loads: outside the simulation only
	 */
	static void BuildPerWeapon(const UGSTN_LocomotionProfile& KitProfile, TConstArrayView<const UGSTN_WeaponDefinition*> Weapons, bool bSupportLayers,
		TArray<FGSTN_LocomotionSimTuning>& OutPerWeapon, TArray<FString>* OutWarnings = nullptr);

	/** The loadout extension the module registers: attaches the kit's profile values to the loadout's owner, or detaches */
	static void AttachFromLoadout(const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input);

	static FName GetLoadoutExtensionId();
};
