#include "Bindings/GSTN_CommandBindingSet.h"
#include "Loadout/GSTN_CompiledBindingTable.h"
#include "Loadout/GSTN_LoadoutRules.h"
#include "Modules/ModuleManager.h"
#include "Movement/GSTN_MoverSimQueryHook.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "Simulation/GSTN_FragmentNetworkVersion.h"
#include "Simulation/GSTN_GrantTickExtension.h"
#include "Simulation/GSTN_HitBounceSim.h"

#define LOCTEXT_NAMESPACE "GSTNCombatNP"

namespace
{
	const FName TableLimitsValidatorId(TEXT("GSTN.NP.TableLimits"));
}

/**
 * Registers the limits of the combat simulation's table as a loadout validator, so a loadout whose table the simulation could not hold
 * is refused before it reaches it (a binding index is a byte in the sync state's request, a registry index an int16).
 */
class FGSTNCombatNPModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UGSTN_LoadoutRules::RegisterValidator(TableLimitsValidatorId, &FGSTNCombatNPModule::ValidateTableLimits);
		// The hit bounce (owner 2026-11-23): a move with a Hit Bounce track bounces its user off what it hits. Inert for every move without one
		FGSTN_HitBounceFragmentRegistration::Register();
		FGSTN_CombatTickExtensionRegistry::Get().Register(&HitBounceExtension);
		// Grant sets (docs/notes/plans/grant-set.md): what a held object, a pickup or the active weapon turns on, in rollback
		FGSTN_GrantFragmentRegistration::Register();
		FGSTN_CombatTickExtensionRegistry::Get().Register(&GrantExtension);
		// A client whose combat sync fragments differ from the server's is refused at connect (FGSTN_FragmentNetworkVersion)
		FGSTN_FragmentNetworkVersion::Install();
		// Mover's own sweeps and overlaps go through FGSTN_SimQuery (determinism hash, swappable backend). Same answers with Chaos
		UE::Mover::SetSceneQueryHook(&MoverSimQueryHook);
	}

	virtual void ShutdownModule() override
	{
		UGSTN_LoadoutRules::UnregisterValidator(TableLimitsValidatorId);
		FGSTN_CombatTickExtensionRegistry::Get().Unregister(&GrantExtension);
		FGSTN_GrantFragmentRegistration::Unregister();
		FGSTN_CombatTickExtensionRegistry::Get().Unregister(&HitBounceExtension);
		FGSTN_HitBounceFragmentRegistration::Unregister();
		FGSTN_FragmentNetworkVersion::Uninstall();
		UE::Mover::SetSceneQueryHook(nullptr);
	}

	static FGSTN_LoadoutRuleResult ValidateTableLimits(const FGSTN_LoadoutRulesView& View)
	{
		FGSTN_LoadoutRuleResult Result;
		if (View.Table.EntryCount > FGSTN_CommandTable::MaxBindings)
		{
			Result.Errors.Add(FText::Format(LOCTEXT("TooManyBindings", "The loadout compiles to {0} bindings, the combat simulation holds at most {1}."),
				View.Table.EntryCount, FGSTN_CommandTable::MaxBindings));
		}
		if (View.Table.RegistryAbilities.Num() > FGSTN_CompiledBindingTable::MaxRegistryEntries)
		{
			Result.Errors.Add(FText::Format(LOCTEXT("TooManyTimelines", "The loadout needs {0} timeline abilities, the combat simulation holds at most {1}."),
				View.Table.RegistryAbilities.Num(), FGSTN_CompiledBindingTable::MaxRegistryEntries));
		}
		return Result;
	}

private:
	FGSTN_HitBounceTickExtension HitBounceExtension;
	FGSTN_GrantTickExtension GrantExtension;
	FGSTN_MoverSimQueryHook MoverSimQueryHook;
};

IMPLEMENT_MODULE(FGSTNCombatNPModule, GSTNCombatNP)

#undef LOCTEXT_NAMESPACE
