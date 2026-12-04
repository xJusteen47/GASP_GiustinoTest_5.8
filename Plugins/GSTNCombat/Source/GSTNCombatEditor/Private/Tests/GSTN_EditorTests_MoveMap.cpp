// UX-4: the kit's "Mappa Mosse" rows (FGSTN_KitMoveMap), pure.

#include "Details/GSTN_KitMoveMap.h"
#include "Hits/GSTN_HurtboxTypes.h"
#include "Validation/GSTN_VolumeValidator.h"
#include "GameplayTagsManager.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNMoveMapTest
{
	/** A tag by name; the test runs only with the project's tags registered (Input.Context.* and Command.* are native/ini tags) */
	static FGameplayTag Tag(const TCHAR* Name)
	{
		return UGameplayTagsManager::Get().RequestGameplayTag(FName(Name), false);
	}

	static FGSTN_AbilityBinding Binding(const FGameplayTag& Command, const FGameplayTag& Context, const TCHAR* AbilityPath)
	{
		FGSTN_AbilityBinding B;
		B.Command = Command;
		if (Context.IsValid())
		{
			B.Requirements.RequireTags.AddTag(Context);
		}
		if (AbilityPath)
		{
			B.Ability = TSoftClassPtr<UGameplayAbility>(FSoftObjectPath(AbilityPath));
		}
		return B;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_MoveMapRowsTest, "GSTNCombat.Editor.UX.MoveMapRows", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_MoveMapRowsTest::RunTest(const FString& Parameters)
{
	using namespace GSTNMoveMapTest;
	const FGameplayTag Ground = Tag(TEXT("Input.Context.Grounded"));
	const FGameplayTag Air = Tag(TEXT("Input.Context.Airborne"));
	// Three native command tags of GSTNCombatCore, used as plain keys
	const FGameplayTag A = Tag(TEXT("Command.Attack.Neutral"));
	const FGameplayTag B = Tag(TEXT("Command.Strong.Neutral"));
	const FGameplayTag C = Tag(TEXT("Command.Special"));
	if (!TestTrue(TEXT("sanity: the tags exist"), Ground.IsValid() && Air.IsValid() && A.IsValid() && B.IsValid() && C.IsValid()))
	{
		return false;
	}

	TArray<FGSTN_AbilityBinding> Kit = {
		Binding(A, Ground, TEXT("/Game/Test/GA_Jab.GA_Jab_C")),
		Binding(A, Air, TEXT("/Game/Test/GA_NAir.GA_NAir_C")),
		Binding(B, Ground, nullptr),                                 // no ability
		Binding(B, Ground, TEXT("/Game/Test/GA_Dash.GA_Dash_C")),    // same key twice: conflict
	};
	TArray<FGSTN_AbilityBinding> Weapon = {
		Binding(A, Ground, TEXT("/Game/Test/GA_Sword.GA_Sword_C")),  // the kit has the same key: shadowed
	};
	const TArray<FGSTN_MoveMapRow> Rows = FGSTN_KitMoveMap::Build({ A, B, C }, Kit, Weapon, TEXT("WPN_Sword"));
	TestEqual(TEXT("4 kit rows + 1 weapon row + 1 unbound command"), Rows.Num(), 6);

	auto Find = [&Rows](const FGameplayTag& Command, const FString& Source, EGSTN_MoveMapStatus Status)
	{
		return Rows.ContainsByPredicate([&](const FGSTN_MoveMapRow& R) { return R.Command == Command && R.Source == Source && R.Status == Status; });
	};
	TestTrue(TEXT("ground jab ok"), Rows.ContainsByPredicate([&](const FGSTN_MoveMapRow& R)
		{ return R.Command == A && R.Context == TEXT("Ground") && R.Ability == TEXT("GA_Jab") && R.Status == EGSTN_MoveMapStatus::Ok; }));
	TestTrue(TEXT("air row labelled Air"), Rows.ContainsByPredicate([&](const FGSTN_MoveMapRow& R) { return R.Command == A && R.Context == TEXT("Air"); }));
	TestTrue(TEXT("same key twice in the kit: conflict"), Find(B, TEXT("Kit"), EGSTN_MoveMapStatus::Conflict));
	TestTrue(TEXT("weapon binding the kit covers: shadowed"), Find(A, TEXT("Weapon: WPN_Sword"), EGSTN_MoveMapStatus::Shadowed));
	TestTrue(TEXT("command nobody binds: unbound"), Find(C, TEXT("-"), EGSTN_MoveMapStatus::Unbound));

	FGSTN_TagRequirements None;
	TestEqual(TEXT("no requirement: Any"), FGSTN_KitMoveMap::ContextLabel(None), FString(TEXT("Any")));
	FGSTN_TagRequirements NotAir;
	NotAir.IgnoreTags.AddTag(Air);
	TestEqual(TEXT("ignored tag shown"), FGSTN_KitMoveMap::ContextLabel(NotAir), FString(TEXT("Any, not Airborne")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_VolumeChecksTest, "GSTNCombat.Editor.UX.VolumeChecks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FGSTN_VolumeChecksTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("no set: one warning"), UGSTN_CombatVolumeValidator::CheckHurtboxes(nullptr, 90.f, 34.f).Warnings.Num(), 1);
	UGSTN_HurtboxSetDefinition* Set = NewObject<UGSTN_HurtboxSetDefinition>(GetTransientPackage());
	TestEqual(TEXT("empty set: an error"), UGSTN_CombatVolumeValidator::CheckHurtboxes(Set, 90.f, 34.f).Errors.Num(), 1);

	FGSTN_Hurtbox Body;
	Body.Name = TEXT("Body");
	Body.Shape.Extent = FVector(30.0, 30.0, 80.0);
	Body.Shape.Local.SetLocation(FVector(0.0, 0.0, 0.0));
	Set->Hurtboxes.Add(Body);
	FGSTN_VolumeFindings Fit = UGSTN_CombatVolumeValidator::CheckHurtboxes(Set, 90.f, 34.f);
	TestTrue(TEXT("a set that fits the capsule: clean"), Fit.Errors.IsEmpty() && Fit.Warnings.IsEmpty());

	FGSTN_Hurtbox Giant = Body;
	Giant.Name = TEXT("Giant");
	Giant.Shape.Extent = FVector(200.0, 200.0, 200.0);
	Set->Hurtboxes.Add(Giant);
	FGSTN_Hurtbox Far = Body;
	Far.Name = TEXT("Far");
	Far.Shape.Local.SetLocation(FVector(0.0, 0.0, 500.0));
	Set->Hurtboxes.Add(Far);
	TestEqual(TEXT("a giant shape and a far one: two warnings"), UGSTN_CombatVolumeValidator::CheckHurtboxes(Set, 90.f, 34.f).Warnings.Num(), 2);
	Set->Hurtboxes[2].bFollowBone = true;
	TestEqual(TEXT("a shape that follows a bone is not distance checked"), UGSTN_CombatVolumeValidator::CheckHurtboxes(Set, 90.f, 34.f).Warnings.Num(), 1);
	TestTrue(TEXT("no capsule: no scale check"), UGSTN_CombatVolumeValidator::CheckHurtboxes(Set, 0.f, 0.f).Warnings.IsEmpty());
	TestTrue(TEXT("no part set: nothing missing"), UGSTN_CombatVolumeValidator::FindMissingPartHurtboxes(nullptr, Set).IsEmpty());
	return true;
}

#endif
