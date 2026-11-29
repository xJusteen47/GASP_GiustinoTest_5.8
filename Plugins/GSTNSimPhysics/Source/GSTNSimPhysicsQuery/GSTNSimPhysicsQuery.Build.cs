using UnrealBuildTool;

// The Jolt backend of the simulation's query facade (Jolt plan J1/J2): copies a game world's static collision into a FGSTN_JoltScene at
// begin play, answers FGSTN_SimQuery for that world (gstn.SimQuery.Backend 1) or compares Jolt with Chaos (2), and forwards everything
// else to Chaos. A separate module because the facade lives in GSTNCore and GSTNSimPhysics (Jolt itself) stays engine-only.
// Allowed edges (Tools/Modules/check_modules.py): engine modules, GSTNCore, GSTNSimPhysics. Never GAS, NP, Mover or the project module.
public class GSTNSimPhysicsQuery : ModuleRules
{
	public GSTNSimPhysicsQuery(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// The level copy computes world transforms of shapes; they must round the same way on every machine, like GSTNSimPhysics
		FPSemantics = FPSemanticsMode.Precise;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"PhysicsCore",
			"GSTNCore",
			"GSTNSimPhysics"
		});
	}
}
