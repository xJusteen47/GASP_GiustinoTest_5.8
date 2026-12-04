#include "Grants/GSTN_GrantLoadout.h"
#include "Grants/GSTN_GrantSet.h"
#include "Kits/GSTN_LocomotionProfile.h"
#include "Loadout/GSTN_LoadoutExtensions.h"
#include "Modules/ModuleManager.h"

/**
 * Registers the locomotion loadout extension: a kit's FGSTN_LocomotionKitExtension becomes the pawn's attached run tuning wherever
 * the loadout is compiled (Mario-style run, docs/notes/corsa-mario-piano.md). A kit without the entry moves as before.
 *
 * And the grant sets' extension (docs/notes/plans/grant-set.md): every world grant set compiled into every loadout, the weapons' passives
 * gated by the active weapon.
 */
class FGSTNCombatGASModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		FGSTN_LoadoutExtension Extension;
		Extension.ContributeCompileInput = &FGSTN_LocomotionLoadout::AttachFromLoadout;
		FGSTN_LoadoutExtensionRegistry::Register(FGSTN_LocomotionLoadout::GetLoadoutExtensionId(), MoveTemp(Extension));

		FGSTN_LoadoutExtension Grants;
		Grants.Priority = FGSTN_GrantLoadout::ExtensionPriority;
		Grants.ContributeCompileInput = &FGSTN_GrantLoadout::ContributeCompileInput;
		FGSTN_LoadoutExtensionRegistry::Register(FGSTN_GrantLoadout::ExtensionId, MoveTemp(Grants));
	}

	virtual void ShutdownModule() override
	{
		FGSTN_LoadoutExtensionRegistry::Unregister(FGSTN_GrantLoadout::ExtensionId);
		FGSTN_LoadoutExtensionRegistry::Unregister(FGSTN_LocomotionLoadout::GetLoadoutExtensionId());
		// Before the object system goes: the registry keeps the loaded sets alive with strong pointers
		FGSTN_GrantRegistry::Invalidate();
		FGSTN_GrantAttach::Reset();
	}
};

IMPLEMENT_MODULE(FGSTNCombatGASModule, GSTNCombatGAS)
