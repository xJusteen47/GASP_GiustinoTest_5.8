// Builds a game world's Jolt scene when the world begins play and drops it with the world (Jolt plan J1).

#include "GSTN_SimPhysicsSubsystem.h"

#include "Engine/World.h"
#include "GSTN_SimPhysicsBackend.h"

void UGSTN_SimPhysicsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	FGSTN_SimPhysicsBackend::RegisterWorld(InWorld);
}

void UGSTN_SimPhysicsSubsystem::Deinitialize()
{
	if (const UWorld* World = GetWorld())
	{
		FGSTN_SimPhysicsBackend::UnregisterWorld(*World);
	}
	Super::Deinitialize();
}

bool UGSTN_SimPhysicsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
