// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "GSTNCombatEditorModule.h"

#include "Abilities/GSTN_GA_BaseCombat.h"
#include "Bake/GSTN_BakeAll.h"
#include "Details/GSTN_LegacyTimelineFields.h"
#include "Details/GSTN_LocomotionProfileCustomization.h"
#include "Details/GSTN_PrimaryKitDefinitionCustomization.h"
#include "Graph/GSTN_MoveParamPins.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Kits/GSTN_LocomotionProfile.h"
#include "Modules/ModuleManager.h"
#include "Moves/GSTN_CombatMoveFactory.h"
#include "Preview/GSTN_GizmoEdMode.h"
#include "Preview/GSTN_HitboxOverlay.h"
#include "PropertyEditorModule.h"
#include "Timeline/Details/GSTN_HitDataCustomization.h"
#include "Timeline/Details/GSTN_TimelineDataCustomization.h"
#include "Timeline/GSTN_TimelineEditorCommands.h"
#include "Timeline/GSTN_TrackEditors.h"
#include "Validation/GSTN_ValidationMessageLog.h"
#include "Validation/GSTN_ValidationTab.h"

DEFINE_LOG_CATEGORY(LogGSTNCombatEditor);

void FGSTN_CombatEditorModule::StartupModule()
{
	// The commands first: the panel reads them when it is built. Commands need Slate's binding manager, which a commandlet has too
	FGSTN_TimelineEditorCommands::Register();

	// The track editors of the M3 kinds. A plugin that adds a track registers its own the same way, from its own startup. The timeline
	// asset's definition (UGSTN_AssetDefinition_CombatTimeline) and the toolkit register by reflection and on demand: nothing to do here
	GSTNTrackEditors::RegisterBuiltIns();

	// The Message Log tab the findings of the Validate button go to. The validators themselves need no registration: Data Validation finds
	// UEditorValidatorBase classes by reflection when the editor starts
	GSTNValidationLog::RegisterListing();

	// Window > GSTN Combat > Validation, and gstn.Combat.ValidateAll (E11)
	GSTNValidationTab::Register();

	// gstn.Combat.BakeAll (E8)
	GSTNBakeAll::RegisterConsoleCommand();

	// The edit mode that lets the preview viewports show the transform widget, and the hitbox drawing they pick from (E7)
	FGSTN_GizmoEdMode::Register();
	GSTNHitboxOverlay::Register();

	// The Open Timeline Editor row of an FGSTN_CombatTimelineData, in the Class Defaults of an ability Blueprint and on a timeline asset (inline mode, E13)
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	PropertyEditor.RegisterCustomPropertyTypeLayout(FGSTN_TimelineDataCustomization::GetStructName(), FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FGSTN_TimelineDataCustomization::MakeInstance));
	// The groups, the angle dial and the knockback preview of a hit (E12), wherever an FGSTN_HitData is edited
	PropertyEditor.RegisterCustomPropertyTypeLayout(FGSTN_HitDataCustomization::GetStructName(), FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FGSTN_HitDataCustomization::MakeInstance));
	// UX-1: tabbed + compact stage layout for UGSTN_LocomotionProfile (BP_Locomotion_*, DA_Locomotion_*)
	PropertyEditor.RegisterCustomClassLayout(UGSTN_LocomotionProfile::StaticClass()->GetFName(), FOnGetDetailCustomizationInstance::CreateStatic(&FGSTN_LocomotionProfileCustomization::MakeInstance));
	// UX-4: the "Mappa Mosse" table at the top of a kit (UGSTN_PrimaryKitDefinition)
	PropertyEditor.RegisterCustomClassLayout(UGSTN_PrimaryKitDefinition::StaticClass()->GetFName(), FOnGetDetailCustomizationInstance::CreateStatic(&FGSTN_PrimaryKitDefinitionCustomization::MakeInstance));
	// Move-as-asset phase 5: the legacy timeline fields of an ability and a binding, hidden where they are empty (a move asset holds the timelines)
	PropertyEditor.RegisterCustomClassLayout(UGSTN_GA_BaseCombat::StaticClass()->GetFName(), FOnGetDetailCustomizationInstance::CreateStatic(&FGSTN_BaseCombatCustomization::MakeInstance));
	PropertyEditor.RegisterCustomPropertyTypeLayout(FGSTN_AbilityBindingCustomization::GetStructName(), FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FGSTN_AbilityBindingCustomization::MakeInstance));

	// Add to Kit or Weapon... on a move Blueprint (CP5). The Combat Move factory itself registers by reflection, like every UFactory
	GSTNCombatMoveMenu::Register();

	// The menu of declared parameters / variables on the move graph nodes, and the compile error for an undeclared one (move-as-asset phase 3)
	FGSTN_MoveParamPins::Register();
	UE_LOG(LogGSTNCombatEditor, Verbose, TEXT("GSTN Combat Editor module started"));
}

void FGSTN_CombatEditorModule::ShutdownModule()
{
	// Reverse order of startup
	FGSTN_MoveParamPins::Unregister();
	GSTNCombatMoveMenu::Unregister();
	if (FPropertyEditorModule* PropertyEditor = FModuleManager::GetModulePtr<FPropertyEditorModule>(TEXT("PropertyEditor")))
	{
		PropertyEditor->UnregisterCustomPropertyTypeLayout(FGSTN_AbilityBindingCustomization::GetStructName());
		PropertyEditor->UnregisterCustomClassLayout(UGSTN_GA_BaseCombat::StaticClass()->GetFName());
		PropertyEditor->UnregisterCustomClassLayout(UGSTN_PrimaryKitDefinition::StaticClass()->GetFName());
		PropertyEditor->UnregisterCustomClassLayout(UGSTN_LocomotionProfile::StaticClass()->GetFName());
		PropertyEditor->UnregisterCustomPropertyTypeLayout(FGSTN_HitDataCustomization::GetStructName());
		PropertyEditor->UnregisterCustomPropertyTypeLayout(FGSTN_TimelineDataCustomization::GetStructName());
	}
	GSTNHitboxOverlay::Unregister();
	FGSTN_GizmoEdMode::Unregister();
	GSTNBakeAll::UnregisterConsoleCommand();
	GSTNValidationTab::Unregister();
	GSTNValidationLog::UnregisterListing();
	GSTNTrackEditors::UnregisterBuiltIns();
	FGSTN_TimelineEditorCommands::Unregister();
}

FGSTN_CombatEditorModule* FGSTN_CombatEditorModule::Get()
{
	return FModuleManager::GetModulePtr<FGSTN_CombatEditorModule>(TEXT("GSTNCombatEditor"));
}

IMPLEMENT_MODULE(FGSTN_CombatEditorModule, GSTNCombatEditor)
