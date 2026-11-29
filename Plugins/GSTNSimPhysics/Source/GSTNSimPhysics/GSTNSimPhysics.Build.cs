using System.IO;
using UnrealBuildTool;

// Jolt Physics compiled inside this module (ThirdParty/JoltPhysics, MIT, v5.3.0) plus the Unreal-side wrappers (FGSTN_JoltWorld for J0,
// FGSTN_JoltScene for the level copy and the queries of J1/J2). Every file that touches a Jolt type lives here: Jolt's classes carry no
// export macro unless built as a shared library, so another module (in a modular editor build, another DLL) could not link against them.
// Other modules use the exported wrappers, which speak Unreal types only (GSTNSimPhysicsQuery, same plugin).
// Engine modules only (Tools/Modules/check_modules.py): never another GSTN module, so GSTNCore and the facade stay out of the Jolt layer.
//
// Determinism (plan fisica/jolt-piano-2026-11-28.md section 3): JPH_CROSS_PLATFORM_DETERMINISTIC disables fused multiply-add inside Jolt,
// and FPSemantics Precise keeps the compiler from contracting a*b+c on its own (/fp:precise on MSVC, -ffp-contract=off on Clang). The
// same flags apply to the wrapper, whose unit conversions are part of the simulated numbers.
public class GSTNSimPhysics : ModuleRules
{
	public GSTNSimPhysics(ReadOnlyTargetRules Target) : base(Target)
	{
		// Jolt's .cpp files include their own headers first and must not get an Unreal PCH; no unity: Jolt has file-local helpers with the
		// same names in different files
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		FPSemantics = FPSemanticsMode.Precise;
		CppStandard = CppStandardVersion.Cpp20;

		// Jolt is clean at its own warning level; Unreal's stricter set (undefined macros in #if, shadowing) is not its contract
		CppCompileWarningSettings.UndefinedIdentifierWarningLevel = WarningLevel.Off;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		bEnableExceptions = false;

		PublicIncludePaths.Add(Path.Combine(ModuleDirectory, "ThirdParty", "JoltPhysics"));

		// Every unit that includes a Jolt header must see the same JPH_ defines, or class layouts differ: public, so the tests and any
		// future user module agree with the library
		PublicDefinitions.Add("JPH_CROSS_PLATFORM_DETERMINISTIC=1");

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			// FKAggregateGeom (the shapes of a body setup) for FGSTN_JoltScene::AppendShapesFromAggGeom
			"PhysicsCore"
		});
	}
}
