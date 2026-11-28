using UnrealBuildTool;

// Combat content built on the input core: the standard button and command tags and the default fighting-game command
// set. Pure and deterministic like the input core, so it must never depend on GameplayAbilities,
// AbilitySystemSimulation, NetworkPrediction or Mover (the simulation adapter lives in GSTNCombatNP).
public class GSTNCombatCore : ModuleRules
{
	public GSTNCombatCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GSTNInputCore",
			"GSTNSurfaceCore",
			"DeveloperSettings"
		});

		// The module registers the plugin's tag ini folder at startup
		PrivateDependencyModuleNames.Add("Projects");
		// IO-2c: the layout test sets an active GameRules asset. Public: Core headers use FGSTN_SimRate (Sim/GSTN_SimRate.h), the fixed tick step
		PublicDependencyModuleNames.Add("GSTNCore");
		// E17: the GSTNCombat trace channel and events (UE_TRACE_*) live in this module
		PrivateDependencyModuleNames.Add("TraceLog");
	}
}
