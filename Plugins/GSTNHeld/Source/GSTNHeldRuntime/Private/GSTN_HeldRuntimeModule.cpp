// Held objects, world side (needs the GAS-NPP fork).

#include "GSTN_HeldAbilities.h"
#include "GSTN_HeldGrant.h"
#include "GSTN_HeldSettings.h"
#include "GSTN_HeldSim.h"
#include "GSTN_HeldSlots.h"
#include "GSTN_HeldTags.h"
#include "GSTN_InteractSettings.h"
#include "GSTN_KitInteract.h"
#include "Input/GSTN_LinkSlots.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Misc/CoreDelegates.h"
#include "Engine/Engine.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Loadout/GSTN_LoadoutExtensions.h"
#include "Modules/ModuleManager.h"
#include "Simulation/GSTN_CombatTickExtension.h"
#include "Movement/GSTN_LinkThrownFlight.h"
#include "State/GSTN_LinkEscapeScale.h"

namespace
{
	const FName LoadoutExtensionId(TEXT("GSTNHeld"));

	FSoftObjectPath AbilityOrDefault(const FSoftClassPath& Override, const UClass* Default)
	{
		return Override.IsValid() ? FSoftObjectPath(Override.ToString()) : FSoftObjectPath(Default);
	}
}

/**
 * Registers the tag projection before the first simulation tick, the Held link type once the engine exists (the link registry is an engine
 * subsystem; M10 G1: the hold is a GSTNLink Hand link), the held command tier, and the
 * loadout extension that binds pickup, drop and throw in every compiled kit (the owner's default buttons, no kit Blueprint edited by hand);
 * removes them at shutdown
 */
class FGSTNHeldRuntimeModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		FGSTN_CombatTickExtensionRegistry::Get().Register(&TickExtension);
		// Grant sets G2: the object's grant set reaches the holder's grant slot with the hold
		FGSTN_HeldGrant::Register();
		if (GEngine)
		{
			FGSTN_HeldLinkType::Register();
		}
		else
		{
			PostEngineInitHandle = FCoreDelegates::GetOnPostEngineInit().AddStatic(&FGSTN_HeldLinkType::Register);
		}
		UGSTN_HeldSettings::Get().PushToInputSettings();

		// M11 K2: while an enemy is lifted the held throw owns the stick, so GSTNLink drops the kit throws the settings pick (read when a kit compiles)
		{
			FGameplayTagContainer BlockAll;
			FGameplayTagContainer BlockStickOnly;
			FGSTN_EnemyLiftRules::KitThrowBlockers(UGSTN_HeldRules::Get().ThrownEnemies, BlockAll, BlockStickOnly);
			UGSTN_LinkSlots::SetThrowBlockers(LoadoutExtensionId, BlockAll, BlockStickOnly);
		}
		// Owner 2026-12-01 (option A): the lifted enemy's escape timer runs at the tuning's scale while its grabber aims the throw
		if (UGSTN_HeldRules::Get().ThrownEnemies.bEnabled)
		{
			FGSTN_LinkEscapeScale::Set(LoadoutExtensionId, GSTNHeldTags::Held_AimingEnemy, UGSTN_HeldRules::Get().ThrownEnemies.EscapeTimeScaleWhileAiming);
			// Owner 2026-12-01, option A: a thrown enemy flies the shot's arc (the exits of NoteEnemyThrown carry GSTNLinkExitFlags::ThrownFlight)
			FGSTN_LinkThrownFlight::SetGravity(LoadoutExtensionId, UGSTN_HeldRules::Get().ThrownEnemies.GetBodyFlightGravity());
		}

		// The pickup meaning the objects' GSTNInteract records carry (M10 G2), unless the project's interact settings list it already. GSTNLink's
		// probe reads these settings when it compiles its meaning table, so the meaning is there before any registry or world exists
		UGSTN_InteractSettings* Interact = GetMutableDefault<UGSTN_InteractSettings>();
		const FGameplayTag Pickup = GSTNHeldTags::Interact_Target_Pickup;
		if (!Interact->Meanings.ContainsByPredicate([&Pickup](const FGSTN_InteractMeaning& Meaning) { return Meaning.Tag == Pickup; }))
		{
			FGSTN_InteractMeaning& Meaning = Interact->Meanings.AddDefaulted_GetRef();
			Meaning.Tag = Pickup;
			Meaning.DefaultPriority = FMath::Clamp(UGSTN_HeldRules::Get().PickupMeaningPriority, 0, 255);
			Meaning.HoldVerb = NSLOCTEXT("GSTNHeld", "PickupVerb", "Pick up");
			bAddedPickupMeaning = true;
		}
		// M11 K1: the kits on the ground carry Interact.Target.Kit, under the same table
		const FGameplayTag Kit = GSTNHeldTags::Interact_Target_Kit;
		if (UGSTN_HeldRules::Get().KitSwap.bEnabled
			&& !Interact->Meanings.ContainsByPredicate([&Kit](const FGSTN_InteractMeaning& Meaning) { return Meaning.Tag == Kit; }))
		{
			FGSTN_InteractMeaning& Meaning = Interact->Meanings.AddDefaulted_GetRef();
			Meaning.Tag = Kit;
			Meaning.DefaultPriority = FMath::Clamp(UGSTN_HeldRules::Get().KitSwap.MeaningPriority, 0, 255);
			Meaning.HoldVerb = NSLOCTEXT("GSTNHeld", "KitSwapVerb", "Swap kit");
			bAddedKitMeaning = true;
		}

		FGSTN_LoadoutExtension Extension;
		// Reads only the resolved kit and the project settings, which every machine of a match shares, so every machine compiles the same table
		Extension.ContributeCompileInput = [](const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input)
		{
			const UGSTN_HeldSettings& Settings = UGSTN_HeldSettings::Get();
			const UGSTN_HeldRules& Rules = UGSTN_HeldRules::Get();
			// Which logical buttons the held and swap slots read (M11 slice 3b): settings, every machine the same
			const FGSTN_HeldSlotInputs SlotInputs = FGSTN_HeldSlotInputs::FromSettings();
			const UGSTN_PrimaryKitDefinition* Kit = Context.Resolved ? Context.Resolved->Kit : nullptr;
			// M11 K1: every kit asset can be swapped for a kit on the ground, so a kit taken from the ground can be swapped again. A kit built in
			// memory by code (the GSTNCombat tests, which count their table rows) is never on the ground and keeps its authored table
			if (Rules.KitSwap.bEnabled && Kit && Kit->IsAsset())
			{
				UGSTN_HeldSlots::AppendKitSwapBinding(FSoftObjectPath(UGSTN_GA_KitSwap::StaticClass()), Rules.KitSwap.GetHoldFrames(), Input.Kit.Bindings, SlotInputs);
			}
			if (Settings.WantsDefaultBindings(Kit ? FSoftObjectPath(Kit) : FSoftObjectPath()))
			{
				UGSTN_HeldSlots::AppendKitBindings(AbilityOrDefault(Settings.PickupAbility, UGSTN_GA_HeldPickup::StaticClass()),
					AbilityOrDefault(Settings.DropAbility, UGSTN_GA_HeldDrop::StaticClass()),
					AbilityOrDefault(Settings.ThrowAbility, UGSTN_GA_HeldThrow::StaticClass()), Input.Kit.Bindings, SlotInputs);
				// M10 G6: what each size class takes away while carrying (after the held bindings: they are never banned)
				UGSTN_HeldSlots::ApplySizeBans(Rules.SizeClasses, Input.Kit.Bindings);
				for (FGSTN_WeaponCompileInput& Weapon : Input.Weapons)
				{
					UGSTN_HeldSlots::ApplySizeBans(Rules.SizeClasses, Weapon.Bindings);
				}
			}
		};
		FGSTN_LoadoutExtensionRegistry::Register(LoadoutExtensionId, MoveTemp(Extension));
	}

	virtual void ShutdownModule() override
	{
		FGSTN_LoadoutExtensionRegistry::Unregister(LoadoutExtensionId);
		UGSTN_LinkSlots::ClearThrowBlockers(LoadoutExtensionId);
		FGSTN_LinkEscapeScale::Clear(LoadoutExtensionId);
		FGSTN_LinkThrownFlight::Clear(LoadoutExtensionId);
		if (bAddedPickupMeaning && UObjectInitialized())
		{
			const FGameplayTag Pickup = GSTNHeldTags::Interact_Target_Pickup;
			GetMutableDefault<UGSTN_InteractSettings>()->Meanings.RemoveAll([&Pickup](const FGSTN_InteractMeaning& Meaning) { return Meaning.Tag == Pickup; });
		}
		if (bAddedKitMeaning && UObjectInitialized())
		{
			const FGameplayTag Kit = GSTNHeldTags::Interact_Target_Kit;
			GetMutableDefault<UGSTN_InteractSettings>()->Meanings.RemoveAll([&Kit](const FGSTN_InteractMeaning& Meaning) { return Meaning.Tag == Kit; });
		}
		UGSTN_HeldSettings::RemoveFromInputSettings();
		FGSTN_HeldGrant::Unregister();
		FGSTN_CombatTickExtensionRegistry::Get().Unregister(&TickExtension);
		FCoreDelegates::GetOnPostEngineInit().Remove(PostEngineInitHandle);
		FGSTN_HeldLinkType::Unregister();
	}

private:
	FGSTN_HeldTickExtension TickExtension;
	bool bAddedPickupMeaning = false;
	bool bAddedKitMeaning = false;
	FDelegateHandle PostEngineInitHandle;
};

IMPLEMENT_MODULE(FGSTNHeldRuntimeModule, GSTNHeldRuntime);
