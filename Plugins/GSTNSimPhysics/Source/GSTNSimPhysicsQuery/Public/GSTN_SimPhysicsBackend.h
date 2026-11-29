// The per-world switch between Chaos and Jolt behind the simulation's query facade (Jolt plan J2).

#pragma once

#include "CoreMinimal.h"

class FGSTN_SimPhysicsWorldScene;
class IGSTN_SimQueryBackend;
class UWorld;

/** gstn.SimQuery.Backend, read once per world when its scene would be built (begin play), never per query */
enum class EGSTN_SimQueryBackendMode : uint8
{
	/** Chaos answers, no Jolt scene is built: identical to having no backend at all */
	Chaos = 0,
	/** Jolt answers every query of the world from its static level copy */
	Jolt = 1,
	/** Chaos answers; Jolt is asked the same query and every difference over tolerance is logged with the query (development only) */
	Compare = 2,
};

/**
 * The backend the module installs in FGSTN_SimQuery once, at startup (SetBackend is process-wide, and a PIE session has a server and its
 * clients in one process). For each query it looks up the query's world: no scene (mode 0, or a world that is not a game world, or one
 * that has not begun play) forwards to FGSTN_SimQuery::GetChaosBackend(), so with the cvar at 0 every answer is Chaos's, unchanged.
 *
 * TODO(rollback F1): the mode must come from the match settings handshake of the rollback thread, the same on host and clients, before
 * matches use it. A free cvar can differ between machines and silently split the simulation.
 */
struct GSTNSIMPHYSICSQUERY_API FGSTN_SimPhysicsBackend
{
	/** The backend object installed in the facade */
	static IGSTN_SimQueryBackend& Get();

	/** Reads gstn.SimQuery.Backend and, for 1 or 2, builds World's Jolt scene (logs its hash). Called from the world's begin play */
	static void RegisterWorld(const UWorld& World);
	/** Drops World's scene (logs the compare totals in mode 2) */
	static void UnregisterWorld(const UWorld& World);

	/** World's mode (Chaos when it has no scene) and scene (null in mode Chaos) */
	static EGSTN_SimQueryBackendMode GetMode(const UWorld& World);
	static const FGSTN_SimPhysicsWorldScene* GetScene(const UWorld& World);

	/**
	 * Bound to FGSTN_SimQuery::OnBeginFrame by the module: once per simulated frame of a world with a scene, the kinematic bodies are
	 * refreshed (new and gone components, transforms) and the broadphase rebuilt if bodies came or went. Nothing for a mode-0 world
	 */
	static void BeginFrame(const UWorld* World, int32 Frame);
};
