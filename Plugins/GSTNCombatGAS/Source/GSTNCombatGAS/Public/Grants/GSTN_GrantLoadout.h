// Combat vocabulary that needs the ability system (no Network Prediction, no Mover).

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "UObject/SoftObjectPath.h"

class AActor;
class UAbilitySystemComponent;
class UGameplayEffect;
struct FGSTN_CompileInput;
struct FGSTN_LoadoutExtensionContext;

/** One grant set as the simulation uses it: everything loaded, no asset read in the tick */
struct GSTNCOMBATGAS_API FGSTN_ResolvedGrant
{
	/** Projected while the set is on; the gate of its abilities. Invalid = nothing to project and no gate */
	FGameplayTag ActiveTag;
	FGameplayTagContainer GrantedTags;

	struct FEffect
	{
		TSubclassOf<UGameplayEffect> Class;
		TMap<FGameplayTag, float> SetByCaller;
		/** Set-by-caller magnitudes by name, for an effect that reads names (UGSTN_GE_BackpackMovement) */
		TMap<FName, float> SetByCallerNames;
	};
	TArray<FEffect> Effects;

	/** The ability classes that may only start while ActiveTag is on (sorted paths) */
	TArray<FSoftObjectPath> Abilities;
};

/**
 * The grant sets an entity plays with, resolved where its loadout is compiled, on every machine from the same data (the same idea as
 * FGSTN_LocomotionAttach: no OnRep, no IsServer branch). World holds the registry's sets ([0] = index 1); Weapons holds the loadout weapons'
 * implicit sets ([0] = the primary), whose ActiveTag is the weapon's identity leaf and whose abilities are its PassivesWhileActive.
 * Game thread only.
 */
class GSTNCOMBATGAS_API FGSTN_GrantAttach
{
public:
	struct FEntry
	{
		TArray<FGSTN_ResolvedGrant> World;
		TArray<FGSTN_ResolvedGrant> Weapons;
		/**
		 * Grant sets G3: always on while this loadout is in place (FGSTN_LoadoutExtension::ContributeLoadoutGrants: a backpack, a mod). Their
		 * abilities are the loadout's own (never gated); their effects are kept applied by the grant tick extension
		 */
		TArray<FGSTN_ResolvedGrant> Loadout;
		/** Effect classes the previous loadout's always-on grants had and this one has not: the grant tick extension removes them */
		TArray<TSubclassOf<UGameplayEffect>> Retired;
		/** Ability classes the loadout grants for good (the kit's, a backpack's, a weapon's binding): never gated, whatever a set also lists */
		TSet<FSoftObjectPath> Ungated;
	};

	/** Null when the entity's loadout was never compiled with the grant extension */
	static const FEntry* Find(const AActor* Owner);

	/** The resolved set of a source's slot (GSTNGrantSources): Weapon reads Weapons[SetIndex], any other source World[SetIndex - 1] */
	static const FGSTN_ResolvedGrant* Resolve(const AActor* Owner, uint8 Source, uint16 SetIndex);

	static void Apply(const AActor* Owner, FEntry&& Entry);
	static void Clear(const AActor* Owner);

	/**
	 * May AbilityClass start on Owner now? True unless a set lists the class and none of the sets that list it has its ActiveTag on the
	 * ability system. Reads loose tags only (projected by the grant tick extension from the sync state), so it answers the same on every
	 * machine for a frame. True for an entity without an entry and for an ungated class
	 */
	static bool IsAbilityAllowed(const AActor* Owner, const UClass* AbilityClass, const UAbilitySystemComponent& AbilitySystem);

	/** Drops every attachment (tests, module shutdown) */
	static void Reset();
};

/**
 * The grant sets' loadout extension (registered as "GSTNGrants", priority 1000: after every other extension, so what a backpack or a mod
 * added counts as the loadout's own and is never gated). Game thread, outside the simulation; loads the sets it reads.
 */
struct GSTNCOMBATGAS_API FGSTN_GrantLoadout
{
	static const FName ExtensionId;
	static constexpr int32 ExtensionPriority = 1000;

	/**
	 * Adds every world set's bindings (GrantTag required, BindingPriorityOffset added) and abilities, and every loadout weapon's
	 * PassivesWhileActive, to the compile input, then attaches the resolved sets to the loadout's owner. The weapons' passives used to be
	 * granted for the primary only and never removed: they are now granted for every weapon and gated by the active weapon's identity tag
	 */
	static void ContributeCompileInput(const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input);
};
