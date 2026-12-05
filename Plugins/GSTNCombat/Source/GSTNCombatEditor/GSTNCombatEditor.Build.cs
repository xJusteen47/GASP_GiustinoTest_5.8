using UnrealBuildTool;

// Editor tooling of the combat framework (combat-m5-editor.md 3, 3b). Editor module only: nothing in a game module may
// depend on it, and no runtime module of GSTNInput* or GSTNCombat* names it (checked by grep, plan m5 E1 and E19).
//
// Allowed edges: engine editor modules, GSTNCombatCore (the timeline and hurtbox data it edits), GSTNCombatGAS (kit data
// and the Combat.Hurtbox.* tags the settings map to) and, since inline mode (E13), GSTNCombatNP: the ability class whose Timeline
// property an ability Blueprint edits inline (UGSTN_GA_BaseCombat) lives there, so the edit context and the ability validator need
// the type (plan m5 R-B exception (c), the editor -> NP edge). Not allowed: the project module, and NetworkPrediction itself (the tick
// rate is still read from the Network Prediction settings object by reflection, see UGSTN_CombatEditorSettings; the module comes in
// only through GSTNCombatNP), and GSTNCombatDebug (a sibling plugin that has no edge with this one in either direction: the debug module registers its own
// editor tab, so with the debug plugin off the tab is just not there; checked by GSTNCombat.Editor.Debug.NoDependencyOnDebugModule).
//
// Validation (E10) adds DataValidation (UEditorValidatorBase, the engine plugin of the same name), MessageLog (the findings of a Validate
// button), AssetRegistry (the kits that can carry a weapon) and GSTNInputCore (the slot validator the kit, weapon and preset checks wrap).
// GameplayAbilities is only for the ability class a test binding names; the kit data is in GSTNCombatGAS.
//
// Inline mode (E13) adds AssetTools and ContentBrowser (the save dialog and the unique name of Extract to timeline asset) and
// GSTNCombatNP (above). The Blueprint calls (FBlueprintEditorUtils, FKismetEditorUtilities) are in UnrealEd.
//
// The hit data row (E12) adds GameplayTagsEditor (the tag combo of the hit type).
//
// The simulation graph rules (CP2 of the Blueprint seams) add BlueprintGraph (the K2 nodes they walk). The sync variable base struct of the
// fork is found by its path, so AbilitySystemSimulation is not an edge of this module.
//
// The validation panel (E11) adds WorkspaceMenuStructure (the Window > GSTN Combat group its tab sits in).
//
// The Combat Move factory (CP5 of the Blueprint seams) adds ToolMenus (its Add to Kit or Weapon entry in the asset context menu of a move
// Blueprint); GSTNInputCore becomes public because the new move options carry a binding's tag requirements.
//
// UMG, RenderCore and RHI are for the offscreen snapshot tests (GSTN.Visual.*, Tests/GSTN_VisualSnapshot.h): FWidgetRenderer and the read-back.
//
// Slate arrived with the timeline panel (E4), the toolkit (UnrealEd), the asset definition (AssetDefinition) and the details panel
// (PropertyEditor) with E5. The preview scene (E6) adds AdvancedPreviewScene (the scene), AnimGraph (the preview anim instance that montages play on)
// and, through UnrealEd, the editor viewport client and the debug skeletal mesh component. The model, edit context, undo helper, layout, gesture code and
// the track editor registry use no Slate type at all: only Private/Timeline/Widgets, the toolkit and the commands do.
public class GSTNCombatEditor : ModuleRules
{
	public GSTNCombatEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// The automation tests share helper names (a fixture, a step counter) through file-scope using-directives, which a unity bundle of two
		// test files turns into ambiguities. Which files UBT bundles changes with every file added, so the module is compiled file by file.
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"GSTNCore", // FGSTN_SimRate: the fixed tick step (60 Hz)
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GSTNCombatCore",
			// The tag requirements of a kit binding are in a public header (Moves/GSTN_CombatMoveAuthoring.h, CP5)
			"GSTNInputCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"ApplicationCore",
			"AssetDefinition",
			"DeveloperSettings",
			"AssetRegistry",
			"AdvancedPreviewScene",
			"AnimGraph",
			"AssetTools",
			"BlueprintGraph",
			"ContentBrowser",
			"DataValidation",
			"EditorFramework",
			"GameplayTagsEditor",
			"GraphEditor",
			"Kismet",
			"KismetCompiler",
			"InputCore",
			"Json",
			"MessageLog",
			"Projects",
			"PropertyEditor",
			"Slate",
			"UMG",
			"RenderCore",
			"RHI",
			"SlateCore",
			"UnrealEd",
			"WorkspaceMenuStructure",
			"GameplayAbilities",
			"GSTNCombatGAS",
			"GSTNCombatNP",
			"ToolMenus"
		});
	}
}
