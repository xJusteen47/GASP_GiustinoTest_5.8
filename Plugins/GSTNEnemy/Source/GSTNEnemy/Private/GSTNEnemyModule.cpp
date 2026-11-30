#include "NativeGameplayTags.h"
#include "Modules/ModuleManager.h"

/**
 * Designer vocabulary of enemy content, declared natively so it exists whatever ini search paths the tag manager reads (a Config/Tags ini
 * registered through AddTagIniSearchPath from this module was not picked up in the 2026-11-30 desktop build). C++ never reads them: the
 * gorilla's timelines, part set, bindings and greybox visibility rules name them
 */
namespace GSTNEnemyTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GuardOpen, "Enemy.State.GuardOpen",
		"An enemy's guard is open (granted by an attack timeline's Tags track while the arms leave the front)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GuardOpenLeft, "Enemy.State.GuardOpen.Left",
		"The left arm left the guard (a left or two-arm attack): the greybox shows the left arm open");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GuardOpenRight, "Enemy.State.GuardOpen.Right",
		"The right arm left the guard (a right or two-arm attack): the greybox shows the right arm open");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ArmLostLeft, "Combat.Part.Effect.ArmLost.Left",
		"Projected while the left arm part is broken (part OnBreak Tags effect)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ArmLostRight, "Combat.Part.Effect.ArmLost.Right",
		"Projected while the right arm part is broken (part OnBreak Tags effect)");
}

IMPLEMENT_MODULE(FDefaultModuleImpl, GSTNEnemy)
