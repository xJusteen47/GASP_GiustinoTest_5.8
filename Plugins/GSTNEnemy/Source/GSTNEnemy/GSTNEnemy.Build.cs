using UnrealBuildTool;

// Enemies that are fighters (medium enemies, bosses). Allowed edges: engine, AIModule, GAS (tags of the owner), GSTNInputNP (the AI input
// source the brain extends), GSTNCombatCore/GSTNCombatGAS (loadout data and component). Never the project module, Network Prediction code of
// its own, GSTNParts or GSTNLink: the brain reads gameplay tags only, so a part or a grab reaches it as a tag the content names.
public class GSTNEnemy : ModuleRules
{
	public GSTNEnemy(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GameplayAbilities",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"GSTNInputCore",
			"GSTNInputNP",
			"GSTNCombatCore",
			"GSTNCombatGAS"
		});
	}
}
