#include "GSTN_JoltWorld.h"
#include "Modules/ModuleManager.h"

/** Starts Jolt's process-wide state (allocator hooks, factory, type registry) with the module, so a world can be made at any time after */
class FGSTNSimPhysicsModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override { FGSTN_JoltWorld::StartupJolt(); }
	virtual void ShutdownModule() override { FGSTN_JoltWorld::ShutdownJolt(); }
};

IMPLEMENT_MODULE(FGSTNSimPhysicsModule, GSTNSimPhysics)
