// Installs the Jolt/Chaos switch in the simulation's query facade for the life of the module.

#include "GSTN_SimPhysicsBackend.h"
#include "GSTN_SimPhysicsLog.h"
#include "Modules/ModuleManager.h"
#include "Sim/GSTN_SimQuery.h"

DEFINE_LOG_CATEGORY(LogGSTNSimPhysics);

/**
 * SetBackend is process-wide, so the switch is installed once and decides per world; with gstn.SimQuery.Backend at 0 no world has a scene
 * and every query goes to the Chaos backend exactly as without this module
 */
class FGSTNSimPhysicsQueryModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		FGSTN_SimQuery::SetBackend(&FGSTN_SimPhysicsBackend::Get());
	}

	virtual void ShutdownModule() override
	{
		if (&FGSTN_SimQuery::GetBackend() == &FGSTN_SimPhysicsBackend::Get())
		{
			FGSTN_SimQuery::SetBackend(nullptr);
		}
	}
};

IMPLEMENT_MODULE(FGSTNSimPhysicsQueryModule, GSTNSimPhysicsQuery)
