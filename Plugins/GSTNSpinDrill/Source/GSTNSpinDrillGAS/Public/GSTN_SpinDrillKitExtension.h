// Spin and drill, ability-system half.

#pragma once

#include "CoreMinimal.h"
#include "Rules/GSTN_KitExtension.h"
#include "GSTN_SpinDrillKitExtension.generated.h"

class UGSTN_PrimaryKitDefinition;
class UGSTN_GA_DrillBore;
class UGSTN_SpinDrillTuning;
struct FGSTN_BindingInput;
struct FGSTN_CompileInput;
struct FGSTN_SpinInputTuning;
struct FGSTN_LoadoutExtensionContext;

/**
 * Gives a kit its spin and drill tuning, by data (spin-drill.md 4, 6). An entry of the kit's extension array, so the kit asset never grows a
 * property that names the drill; a combat build without this plugin keeps the entry and ignores it. The spin itself comes from the kit's
 * command bindings (Command.Movement.Spin.* to the spin ability classes); this entry only says which numbers they play with. A kit that binds
 * the spin without the entry plays with the defaults of the tuning structs.
 *
 * The tuning is soft: the loadout extension loads it where the loadout is compiled (host and clients alike) and attaches the values to the
 * pawn (FGSTN_SpinDrillAttach), so the simulation never reads the asset.
 */
USTRUCT(BlueprintType)
struct GSTNSPINDRILLGAS_API FGSTN_SpinDrillKitExtension : public FGSTN_KitExtension
{
	GENERATED_BODY()

	/** The kit's tuning. Empty = the project's default tuning (GSTN Spin and Drill settings, DefaultTuning), else the defaults of the structs */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SpinDrill")
	TSoftObjectPtr<UGSTN_SpinDrillTuning> Tuning;

	/**
	 * The bore the drill tick extension starts at the latch (a timeline with a FGSTN_BoreTrack). Added to the kit's triggered abilities when the
	 * loadout is compiled, so the kit asset does not list it. Empty = no bore: the dive's timeline holds the latch (D9 part 1 behaviour)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SpinDrill")
	TSoftClassPtr<UGSTN_GA_DrillBore> BoreAbility;

	FGSTN_SpinDrillKitExtension();
};

/** The loadout side of the spin and drill: the kit extension resolved into the pawn's attached tuning */
struct GSTNSPINDRILLGAS_API FGSTN_SpinDrillLoadout
{
	/** The kit's entry, null when it has none */
	static const FGSTN_SpinDrillKitExtension* FindKitExtension(const UGSTN_PrimaryKitDefinition* Kit);

	/**
	 * The loadout extension this module registers: attaches the kit's tuning (or the defaults when the entry names none) to the loadout's
	 * owner wherever the loadout is compiled; a kit without the entry detaches, and the pawn plays with the defaults. Adds the entry's
	 * BoreAbility to the kit's triggered abilities (D9 part 2), so the timeline registry holds the bore the latch starts
	 */
	static void AttachFromLoadout(const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input);

	static FName GetLoadoutExtensionId();

	/**
	 * The stick's degrees and time (owner 2026-12-01) written over the Spin condition of every Command.Movement.Spin.* binding that carries its
	 * slot inline (the default spin bindings do). Returns how many conditions changed
	 */
	static int32 ApplySpinInput(const FGSTN_SpinInputTuning& InputTuning, TArray<FGSTN_BindingInput>& Bindings);
};
