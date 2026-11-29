// Builds a game world's Jolt scene when the world begins play and drops it with the world (Jolt plan J1).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "GSTN_SimPhysicsSubsystem.generated.h"

/**
 * Game worlds only (standalone, PIE, server and clients alike: each machine builds its own copy from the same cooked level and the scene
 * hash proves they agree). Begin play, not initialisation: by then every level loaded with the map is in the world and its components are
 * registered. Levels streamed in later are not copied (J1 limit, see the plugin README). The scene itself lives in FGSTN_SimPhysicsBackend,
 * which the facade asks; this subsystem only marks the world's start and end
 */
UCLASS()
class GSTNSIMPHYSICSQUERY_API UGSTN_SimPhysicsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
