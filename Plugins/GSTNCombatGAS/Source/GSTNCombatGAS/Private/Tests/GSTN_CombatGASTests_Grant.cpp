// Automation tests of the grant sets' loadout extension (docs/notes/plans/grant-set.md): what a world set adds to every compiled loadout,
// the registry's order, and the weapons' passives. No world, no simulation.

#include "Misc/AutomationTest.h"
#include "Abilities/GameplayAbility.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "Grants/GSTN_GrantLoadout.h"
#include "Grants/GSTN_GrantSet.h"
#include "GSTN_CombatCoreTags.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "Loadout/GSTN_CompiledBindingTable.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Loadout/GSTN_LoadoutExtensions.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags GrantTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Restores the registry from the settings when the test ends, whatever it checked */
	struct FRegistryScope
	{
		~FRegistryScope() { FGSTN_GrantRegistry::Invalidate(); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GrantCompileWorldSetTest, "GSTNCombat.GAS.Grant.CompileWorldSet", GrantTestFlags)
bool FGSTN_GrantCompileWorldSetTest::RunTest(const FString& Parameters)
{
	FRegistryScope Scope;
	const FGameplayTag GrantTag = GSTNCombatTags::Root_Grant.GetTag();

	TStrongObjectPtr<UGSTN_GrantSet> Set(NewObject<UGSTN_GrantSet>(GetTransientPackage()));
	Set->GrantTag = GrantTag;
	FGSTN_AbilityBinding& Binding = Set->Bindings.AddDefaulted_GetRef();
	Binding.Command = GrantTag;
	Binding.Ability = TSoftClassPtr<UGameplayAbility>(UGameplayAbility::StaticClass());
	Binding.PriorityOffset = 5;
	Set->BindingPriorityOffset = 50;

	FGSTN_GrantRegistry::SetOverrideForTests({ nullptr, Set.Get() });
	TestEqual(TEXT("a set that does not load keeps its index"), static_cast<int32>(FGSTN_GrantRegistry::IndexOf(Set.Get())), 2);
	TestNull(TEXT("index 0 is none"), FGSTN_GrantRegistry::Find(0));

	FGSTN_CompileInput Input;
	FGSTN_LoadoutExtensionContext Context;
	FGSTN_GrantLoadout::ContributeCompileInput(Context, Input);
	if (TestEqual(TEXT("one binding compiled into the kit"), Input.Kit.Bindings.Num(), 1))
	{
		const FGSTN_BindingInput& Compiled = Input.Kit.Bindings[0];
		TestTrue(TEXT("it requires the set's tag"), Compiled.Requirements.RequireTags.HasTagExact(GrantTag));
		TestEqual(TEXT("its own offset plus the set's"), Compiled.PriorityOffset, 55);
	}
	TestTrue(TEXT("its ability is not a passive of the kit (the binding grants it)"), !Input.Kit.Passives.Contains(FSoftObjectPath(UGameplayAbility::StaticClass())));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GrantWeaponPassivesTest, "GSTNCombat.GAS.Grant.WeaponPassives", GrantTestFlags)
bool FGSTN_GrantWeaponPassivesTest::RunTest(const FString& Parameters)
{
	FRegistryScope Scope;
	FGSTN_GrantRegistry::SetOverrideForTests({});

	// A support weapon's passive used to be granted never: now every weapon's is granted with the loadout
	TStrongObjectPtr<UGSTN_WeaponDefinition> Primary(NewObject<UGSTN_WeaponDefinition>(GetTransientPackage()));
	TStrongObjectPtr<UGSTN_WeaponDefinition> Support(NewObject<UGSTN_WeaponDefinition>(GetTransientPackage()));
	Support->PassivesWhileActive = { TSoftClassPtr<UGameplayAbility>(UGameplayAbility::StaticClass()) };

	FGSTN_ResolvedLoadout Resolved;
	Resolved.Weapons = { Primary.Get(), Support.Get() };
	FGSTN_LoadoutExtensionContext Context;
	Context.Resolved = &Resolved;
	FGSTN_CompileInput Input;
	FGSTN_GrantLoadout::ContributeCompileInput(Context, Input);
	TestTrue(TEXT("the support weapon's passive is granted"), Input.Kit.Passives.Contains(FSoftObjectPath(UGameplayAbility::StaticClass())));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GrantSetValidateTest, "GSTNCombat.GAS.Grant.Validate", GrantTestFlags)
bool FGSTN_GrantSetValidateTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UGSTN_GrantSet> Set(NewObject<UGSTN_GrantSet>(GetTransientPackage()));
	TArray<FText> Errors;
	TArray<FText> Warnings;
	Set->Validate(Errors, Warnings);
	TestEqual(TEXT("no GrantTag is an error"), Errors.Num(), 1);

	// The root itself is not a leaf
	Set->GrantTag = GSTNCombatTags::Root_Grant.GetTag();
	Errors.Reset();
	Set->Validate(Errors, Warnings);
	TestEqual(TEXT("the root is not an identity"), Errors.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GrantLoadoutGrantsTest, "GSTNCombat.GAS.Grant.LoadoutGrants", GrantTestFlags)
bool FGSTN_GrantLoadoutGrantsTest::RunTest(const FString& Parameters)
{
	// G3: what an extension contributes as an always-on grant reaches the entry; a class the next loadout drops is retired
	FRegistryScope Scope;
	FGSTN_GrantRegistry::SetOverrideForTests({});
	const FName TestId(TEXT("GSTNTest.LoadoutGrants"));
	bool bGive = true;
	FGSTN_LoadoutExtension Extension;
	Extension.ContributeLoadoutGrants = [&bGive](const FGSTN_LoadoutExtensionContext&, TArray<FGSTN_ResolvedGrant>& OutGrants)
	{
		if (bGive)
		{
			FGSTN_ResolvedGrant& Grant = OutGrants.AddDefaulted_GetRef();
			FGSTN_ResolvedGrant::FEffect& Effect = Grant.Effects.AddDefaulted_GetRef();
			Effect.Class = UGameplayEffect::StaticClass();
			Effect.SetByCallerNames.Add(TEXT("Test.Magnitude"), 2.f);
		}
	};
	FGSTN_LoadoutExtensionRegistry::Register(TestId, MoveTemp(Extension));

	TArray<FGSTN_ResolvedGrant> Grants;
	FGSTN_LoadoutExtensionRegistry::RunContributeLoadoutGrants(FGSTN_LoadoutExtensionContext(), Grants);
	TestEqual(TEXT("the extension's grant is collected"), Grants.Num(), 1);

	TStrongObjectPtr<AActor> Owner(NewObject<AActor>(GetTransientPackage()));
	FGSTN_GrantAttach::FEntry First;
	First.Loadout = Grants;
	FGSTN_GrantAttach::Apply(Owner.Get(), MoveTemp(First));
	const FGSTN_GrantAttach::FEntry* Entry = FGSTN_GrantAttach::Find(Owner.Get());
	TestTrue(TEXT("the entry keeps the loadout grant, nothing retired"), Entry && Entry->Loadout.Num() == 1 && Entry->Retired.Num() == 0);

	FGSTN_GrantAttach::Apply(Owner.Get(), FGSTN_GrantAttach::FEntry());
	Entry = FGSTN_GrantAttach::Find(Owner.Get());
	TestTrue(TEXT("a loadout without it retires its effect class"), Entry && Entry->Loadout.Num() == 0 && Entry->Retired.Num() == 1
		&& Entry->Retired[0] == UGameplayEffect::StaticClass());

	FGSTN_GrantAttach::FEntry Again;
	Again.Loadout = Grants;
	FGSTN_GrantAttach::Apply(Owner.Get(), MoveTemp(Again));
	Entry = FGSTN_GrantAttach::Find(Owner.Get());
	TestTrue(TEXT("taken again: no longer retired"), Entry && Entry->Retired.Num() == 0);

	FGSTN_GrantAttach::Clear(Owner.Get());
	FGSTN_LoadoutExtensionRegistry::Unregister(TestId);
	return true;
}

#endif
