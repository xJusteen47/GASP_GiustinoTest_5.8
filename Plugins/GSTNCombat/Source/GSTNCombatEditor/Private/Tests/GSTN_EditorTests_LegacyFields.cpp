// Move-as-asset phase 5: the legacy timeline fields are hidden in the editor where they are empty, and stay what they were in C++.

#include "Abilities/GSTN_GA_BaseCombat.h"
#include "Details/GSTN_LegacyTimelineFields.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "Misc/AutomationTest.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LegacyTimelineFieldsTest, "GSTNCombat.Editor.MoveAsset.LegacyFields", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_LegacyTimelineFieldsTest::RunTest(const FString& Parameters)
{
	using F = FGSTN_LegacyTimelineFields;

	// C++: the fields are what they were (the C++ tests and the runtime read and write them)
	for (const FName Field : F::AbilityFields())
	{
		const FProperty* Property = FindFProperty<FProperty>(UGSTN_GA_BaseCombat::StaticClass(), Field);
		TestTrue(FString::Printf(TEXT("%s is still an editable, Blueprint-readable property of the combat ability"), *Field.ToString()),
			Property && Property->HasAllPropertyFlags(CPF_Edit | CPF_BlueprintVisible | CPF_BlueprintReadOnly));
	}
	TestNotNull(TEXT("and the binding's Timeline Override too"), FindFProperty<FProperty>(FGSTN_AbilityBinding::StaticStruct(), F::BindingField()));

	// A new ability Blueprint (the Behaviour of a move): nothing in the four fields, they are hidden
	const FString Name = FString::Printf(TEXT("GA_LegacyFields_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	TStrongObjectPtr<UPackage> Package(CreatePackage(*(FString(TEXT("/Temp/")) + Name)));
	TStrongObjectPtr<UBlueprint> Blueprint(FKismetEditorUtilities::CreateBlueprint(UGSTN_GA_BaseCombat::StaticClass(), Package.Get(), FName(*Name), BPTYPE_Normal,
		UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass(), FName(TEXT("GSTNLegacyFieldsTest"))));
	UGSTN_GA_BaseCombat* Defaults = Blueprint.IsValid() && Blueprint->GeneratedClass ? Cast<UGSTN_GA_BaseCombat>(Blueprint->GeneratedClass->GetDefaultObject()) : nullptr;
	if (!TestNotNull(TEXT("the Blueprint and its defaults are made"), Defaults))
	{
		return false;
	}
	const TArray<const UGSTN_GA_BaseCombat*> One = { Defaults };
	TestFalse(TEXT("a new Blueprint has no timeline of its own"), F::HasAbilityTimelines(*Defaults));
	TestTrue(TEXT("so its legacy fields are hidden"), F::ShouldHideAbilityFields(One, false));
	TestFalse(TEXT("unless the project shows them (Show Legacy Timeline Fields)"), F::ShouldHideAbilityFields(One, true));

	// A class with data in any field (bound directly in a kit, as today's examples and archetypes): shown
	Defaults->Timeline.TotalFrames = 30;
	TestFalse(TEXT("an inline timeline keeps the fields visible"), F::ShouldHideAbilityFields(One, false));
	Defaults->Timeline = FGSTN_CombatTimelineData();
	TStrongObjectPtr<UGSTN_CombatTimeline> Timeline(NewObject<UGSTN_CombatTimeline>(GetTransientPackage()));
	Defaults->TimelineAsset = Timeline.Get();
	TestFalse(TEXT("a Timeline Asset keeps them visible"), F::ShouldHideAbilityFields(One, false));
	Defaults->TimelineAsset.Reset();
	Defaults->NamedTimelines.Add(TEXT("Loop"), FGSTN_CombatTimelineData());
	TestFalse(TEXT("a named timeline keeps them visible"), F::ShouldHideAbilityFields(One, false));
	Defaults->NamedTimelines.Reset();
	Defaults->PlayableTimelines.Add(Timeline.Get());
	TestFalse(TEXT("a playable timeline keeps them visible"), F::ShouldHideAbilityFields(One, false));
	Defaults->PlayableTimelines.Reset();
	TestTrue(TEXT("empty again: hidden again"), F::ShouldHideAbilityFields(One, false));
	TestFalse(TEXT("nothing edited: nothing hidden"), F::ShouldHideAbilityFields({}, false));

	// A binding: the override is hidden while it is empty
	FGSTN_AbilityBinding Binding;
	TestTrue(TEXT("an empty Timeline Override is hidden"), F::ShouldHideBindingOverride(Binding, false));
	TestFalse(TEXT("unless the project shows it"), F::ShouldHideBindingOverride(Binding, true));
	Binding.TimelineOverride = Timeline.Get();
	TestFalse(TEXT("a binding with an override keeps it"), F::ShouldHideBindingOverride(Binding, false));

	Package->ClearDirtyFlag();
	Blueprint->ClearFlags(RF_Standalone | RF_Public);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
