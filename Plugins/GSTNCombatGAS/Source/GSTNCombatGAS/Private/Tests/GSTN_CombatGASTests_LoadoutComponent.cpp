// Automation tests of the loadout component and subsystem: the server apply path on a transient ability system (no PIE, no
// network, no Asset Manager), the rules refusing a request, and the save file with its unknown-id handling.

#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "Abilities/GameplayAbility_Montage.h"
#include "Attributes/GSTN_CombatAttributeSet.h"
#include "Attributes/GSTN_MeterAttributeSet.h"
#include "Effects/GSTN_GE_WeaponStats.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Grants/GSTN_GrantSet.h"
#include "GSTN_CombatTags.h"
#include "Input/GSTN_CombatCommandTags.h"
#include "Input/GSTN_InputSettings.h"
#include "Input/GSTN_StandardSlots.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "Kits/GSTN_CombatAssetTypes.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Kits/GSTN_SuperDefinition.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "Loadout/GSTN_LoadoutComponent.h"
#include "Loadout/GSTN_LoadoutDraft.h"
#include "Loadout/GSTN_LoadoutExtensions.h"
#include "Loadout/GSTN_LoadoutModeRules.h"
#include "Misc/ScopeExit.h"
#include "Loadout/GSTN_LoadoutSaveGame.h"
#include "Loadout/GSTN_LoadoutSubsystem.h"
#include "Tests/GSTN_GASTestTypes.h"
#include "Tests/GSTN_LoadoutTestTypes.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags LoadoutComponentTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FPrimaryAssetId KitId(const TCHAR* Name) { return FPrimaryAssetId(GSTNCombatAssetTypes::PrimaryKit(), FName(Name)); }
	FPrimaryAssetId WeaponId(const TCHAR* Name) { return FPrimaryAssetId(GSTNCombatAssetTypes::Weapon(), FName(Name)); }
	FPrimaryAssetId SuperId(const TCHAR* Name) { return FPrimaryAssetId(GSTNCombatAssetTypes::Super(), FName(Name)); }
	FPrimaryAssetId SkinId(const TCHAR* Name) { return FPrimaryAssetId(GSTNCombatAssetTypes::Skin(), FName(Name)); }

	TSoftClassPtr<UGameplayAbility> AbilityA() { return TSoftClassPtr<UGameplayAbility>(UGSTN_TestGrantAbilityA::StaticClass()); }
	TSoftClassPtr<UGameplayAbility> AbilityB() { return TSoftClassPtr<UGameplayAbility>(UGSTN_TestGrantAbilityB::StaticClass()); }
	TSoftClassPtr<UGameplayAbility> AbilityC() { return TSoftClassPtr<UGameplayAbility>(UGSTN_TestGrantAbilityC::StaticClass()); }

	FGSTN_AbilityBinding MakeBinding(const FGameplayTag& Command, const TSoftClassPtr<UGameplayAbility>& Ability)
	{
		FGSTN_AbilityBinding Binding;
		Binding.Command = Command;
		Binding.Ability = Ability;
		return Binding;
	}

	bool AnyContains(const TArray<FString>& Messages, const TCHAR* Needle)
	{
		return Messages.ContainsByPredicate([Needle](const FString& Message) { return Message.Contains(Needle); });
	}

	/** A loadout that exercises every part the persistence has to keep */
	FGSTN_LoadoutData MakeRichLoadout()
	{
		FGSTN_LoadoutData Data;
		Data.PrimaryKit = KitId(TEXT("KitA"));
		Data.AdditionalWeapons = { WeaponId(TEXT("W1")), WeaponId(TEXT("W2")), WeaponId(TEXT("W3")) };
		Data.Supers = { SuperId(TEXT("S1")), FPrimaryAssetId(), SuperId(TEXT("S3")) };
		Data.Skin = SkinId(TEXT("Skin1"));

		FGSTN_SlotCustomisation Customisation;
		Customisation.WeaponIndex = 3;
		Customisation.Command = GSTNCommandTags::Attack_Neutral.GetTag();
		Customisation.AlternativeAbility = TSoftClassPtr<UObject>(UGameplayAbility_Montage::StaticClass());
		Data.SlotCustomisations.Add(Customisation);

		FGSTN_LoadoutValue Value;
		Value.Value = 0.5f;
		Data.DesignerValues.Add(GSTNCombatTags::State_Busy.GetTag(), Value);
		return Data;
	}

	/**
	 * A transient world with an ability system, in-memory kits and a weapon, and a loadout component that resolves their ids.
	 * Declaration order is destruction order backwards: the objects go before the world.
	 */
	struct FLoadoutFixture
	{
		GSTNCombatGASTest::FRig Rig;
		TStrongObjectPtr<UGSTN_InputSlotSet> Base;
		TStrongObjectPtr<UGSTN_WeaponDefinition> Weapon;
		TStrongObjectPtr<UGSTN_PrimaryKitDefinition> KitA;
		TStrongObjectPtr<UGSTN_PrimaryKitDefinition> KitB;
		TStrongObjectPtr<UGSTN_TestLoadoutComponent> Component;
		TStrongObjectPtr<UGSTN_TestLoadoutListener> Listener;

		FLoadoutFixture()
		{
			Base.Reset(NewObject<UGSTN_InputSlotSet>(GetTransientPackage()));
			for (const FGSTN_InputSlotSpec& Spec : UGSTN_StandardSlots::Build())
			{
				Base->Slots.AddDefaulted_GetRef().Inline = Spec;
			}

			// The primary weapon: a stats effect (+100 walk speed) and one passive
			Weapon.Reset(NewObject<UGSTN_WeaponDefinition>(GetTransientPackage()));
			Weapon->StatsEffect = TSoftClassPtr<UGSTN_GE_WeaponStats>(UGSTN_TestWeaponStatsA::StaticClass());
			Weapon->StatModifiers = { { GSTNCombatGASTest::Stat_TestSpeed, 100.f } };
			Weapon->PassivesWhileActive = { AbilityC() };

			// Kit A: one command bound to ability A, ability B triggered, walk speed 700, the weapon above
			KitA.Reset(NewObject<UGSTN_PrimaryKitDefinition>(GetTransientPackage()));
			KitA->CommandSet.BaseSet = TSoftObjectPtr<UGSTN_InputSlotSet>(Base.Get());
			KitA->KitBindings = { MakeBinding(GSTNCommandTags::Strong_Neutral.GetTag(), AbilityA()) };
			KitA->TriggeredAbilities = { AbilityB() };
			KitA->Stats.Values = { { GSTNCombatGASTest::Stat_TestSpeed, 700.f }, { GSTNCombatGASTest::Stat_TestMeterMax, 250.f } };
			KitA->InitStatsEffect = TSoftClassPtr<UGameplayEffect>(UGSTN_TestKitInitEffect::StaticClass());
			KitA->PrimaryWeapon = TSoftObjectPtr<UGSTN_WeaponDefinition>(Weapon.Get());

			// Kit B: nothing bound, ability B triggered, walk speed 500, no weapon
			KitB.Reset(NewObject<UGSTN_PrimaryKitDefinition>(GetTransientPackage()));
			KitB->CommandSet.BaseSet = TSoftObjectPtr<UGSTN_InputSlotSet>(Base.Get());
			KitB->TriggeredAbilities = { AbilityB() };
			KitB->Stats.Values = { { GSTNCombatGASTest::Stat_TestSpeed, 500.f }, { GSTNCombatGASTest::Stat_TestMeterMax, 250.f } };
			KitB->InitStatsEffect = TSoftClassPtr<UGameplayEffect>(UGSTN_TestKitInitEffect::StaticClass());

			Component.Reset(MakeComponent(Rig.ASC));
			Listener.Reset(NewObject<UGSTN_TestLoadoutListener>(GetTransientPackage()));
			Component->OnLoadoutApplied.AddDynamic(Listener.Get(), &UGSTN_TestLoadoutListener::OnApplied);
		}

		/** Another loadout component on the same owner, answering the same ids. Target null = the pawn is not there yet */
		UGSTN_TestLoadoutComponent* MakeComponent(UAbilitySystemComponent* Target) const
		{
			UGSTN_TestLoadoutComponent* Made = NewObject<UGSTN_TestLoadoutComponent>(Rig.ASC->GetOwner());
			Made->RegisterComponent();
			Made->Target = Target;
			Made->Assets.Add(KitId(TEXT("KitA")), KitA.Get());
			Made->Assets.Add(KitId(TEXT("KitB")), KitB.Get());
			Made->Assets.Add(WeaponId(TEXT("W1")), Weapon.Get());
			return Made;
		}

		FGSTN_LoadoutData RequestKit(const TCHAR* Name) const
		{
			FGSTN_LoadoutData Request;
			Request.PrimaryKit = KitId(Name);
			return Request;
		}

		bool HasAbility(TSubclassOf<UGameplayAbility> Class) const
		{
			return Rig.ASC->FindAbilitySpecFromClass(Class) != nullptr;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutSaveRoundTripTest, "GSTNCombat.GAS.Loadout.SaveRoundTrip", LoadoutComponentTestFlags)
bool FGSTN_LoadoutSaveRoundTripTest::RunTest(const FString& Parameters)
{
	// The subsystem lives within a local player; one that was never initialised is enough, its storage is replaced
	TStrongObjectPtr<ULocalPlayer> Player(NewObject<ULocalPlayer>(GEngine));
	TStrongObjectPtr<UGSTN_TestLoadoutSubsystem> First(NewObject<UGSTN_TestLoadoutSubsystem>(Player.Get()));

	const FGSTN_LoadoutData Rich = MakeRichLoadout();
	FGSTN_LoadoutData Plain;
	Plain.PrimaryKit = KitId(TEXT("KitB"));

	TestFalse(TEXT("a preset needs a name"), First->SaveLoadout(FString(), Rich));
	TestTrue(TEXT("a preset is saved"), First->SaveLoadout(TEXT("Rich"), Rich));
	TestTrue(TEXT("a second preset is saved"), First->SaveLoadout(TEXT("Plain"), Plain));
	TestTrue(TEXT("the bytes reached the storage"), First->Storage.Num() > 0);

	// A fresh subsystem over the same bytes is a new session
	TStrongObjectPtr<UGSTN_TestLoadoutSubsystem> Second(NewObject<UGSTN_TestLoadoutSubsystem>(Player.Get()));
	Second->Storage = First->Storage;

	const TArray<FString> Names = Second->ListLoadouts();
	if (TestEqual(TEXT("both presets are listed"), Names.Num(), 2))
	{
		TestEqual(TEXT("sorted, first"), Names[0], FString(TEXT("Plain")));
		TestEqual(TEXT("sorted, second"), Names[1], FString(TEXT("Rich")));
	}

	FGSTN_LoadoutData Loaded;
	TestTrue(TEXT("the rich preset loads"), Second->LoadLoadout(TEXT("Rich"), Loaded));
	TestTrue(TEXT("and equals what was saved: ids, customisation, designer value, skin"), Loaded == Rich);
	TestTrue(TEXT("the plain preset loads"), Second->LoadLoadout(TEXT("Plain"), Loaded));
	TestTrue(TEXT("and equals what was saved"), Loaded == Plain);

	FGSTN_LoadoutData Untouched = Rich;
	TestFalse(TEXT("an unknown preset does not load"), Second->LoadLoadout(TEXT("Nope"), Untouched));
	TestTrue(TEXT("and leaves the output alone"), Untouched == Rich);

	// Replace, then delete
	TestTrue(TEXT("saving under an existing name replaces it"), Second->SaveLoadout(TEXT("Plain"), Rich));
	Second->LoadLoadout(TEXT("Plain"), Loaded);
	TestTrue(TEXT("the replacement is what loads"), Loaded == Rich);
	TestTrue(TEXT("a preset is deleted"), Second->DeleteLoadout(TEXT("Plain")));
	TestFalse(TEXT("and is gone"), Second->HasLoadout(TEXT("Plain")));
	TestFalse(TEXT("deleting it again does nothing"), Second->DeleteLoadout(TEXT("Plain")));

	// The save game object alone round-trips through bytes
	TStrongObjectPtr<UGSTN_LoadoutSaveGame> Save(NewObject<UGSTN_LoadoutSaveGame>(GetTransientPackage()));
	Save->Loadouts.Add(TEXT("X"), Rich);
	TArray<uint8> Bytes;
	TestTrue(TEXT("the save game serializes"), Save->ToBytes(Bytes));
	UGSTN_LoadoutSaveGame* Read = UGSTN_LoadoutSaveGame::FromBytes(Bytes);
	if (TestNotNull(TEXT("and reads back"), Read))
	{
		const FGSTN_LoadoutData* X = Read->Loadouts.Find(TEXT("X"));
		TestTrue(TEXT("with the same loadout"), X && *X == Rich);
	}
	TestNull(TEXT("no bytes read nothing"), UGSTN_LoadoutSaveGame::FromBytes(TArray<uint8>()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutUnknownIdDroppedTest, "GSTNCombat.GAS.Loadout.UnknownIdDropped", LoadoutComponentTestFlags)
bool FGSTN_LoadoutUnknownIdDroppedTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<ULocalPlayer> Player(NewObject<ULocalPlayer>(GEngine));
	TStrongObjectPtr<UGSTN_TestLoadoutSubsystem> Subsystem(NewObject<UGSTN_TestLoadoutSubsystem>(Player.Get()));

	// Weapons W1..W3 are loadout weapons 1..3. Customisations: on W3, on W2 (to be dropped) and on the kit's own weapon
	FGSTN_LoadoutData Data = MakeRichLoadout();
	FGSTN_SlotCustomisation OnW2 = Data.SlotCustomisations[0];
	OnW2.WeaponIndex = 2;
	FGSTN_SlotCustomisation OnPrimary = Data.SlotCustomisations[0];
	OnPrimary.WeaponIndex = 0;
	Data.SlotCustomisations.Add(OnW2);
	Data.SlotCustomisations.Add(OnPrimary);
	Subsystem->SaveLoadout(TEXT("Old"), Data);

	// Content moved on: W2, super S1 and the skin no longer exist
	Subsystem->bEverythingKnown = false;
	Subsystem->Known = { KitId(TEXT("KitA")), WeaponId(TEXT("W1")), WeaponId(TEXT("W3")), SuperId(TEXT("S3")) };

	FGSTN_LoadoutData Loaded;
	TestTrue(TEXT("the preset still loads"), Subsystem->LoadLoadout(TEXT("Old"), Loaded));
	TestTrue(TEXT("the kit is kept"), Loaded.PrimaryKit == KitId(TEXT("KitA")));
	if (TestEqual(TEXT("the unknown weapon left the list"), Loaded.AdditionalWeapons.Num(), 2))
	{
		TestTrue(TEXT("W1 kept its place"), Loaded.AdditionalWeapons[0] == WeaponId(TEXT("W1")));
		TestTrue(TEXT("W3 moved up"), Loaded.AdditionalWeapons[1] == WeaponId(TEXT("W3")));
	}
	if (TestEqual(TEXT("super slots keep their positions"), Loaded.Supers.Num(), 3))
	{
		TestFalse(TEXT("the unknown super left its slot empty"), Loaded.Supers[0].IsValid());
		TestFalse(TEXT("the slot that was empty still is"), Loaded.Supers[1].IsValid());
		TestTrue(TEXT("the known super stayed"), Loaded.Supers[2] == SuperId(TEXT("S3")));
	}
	TestFalse(TEXT("the unknown skin was cleared"), Loaded.Skin.IsValid());
	if (TestEqual(TEXT("the customisation of the dropped weapon went with it"), Loaded.SlotCustomisations.Num(), 2))
	{
		// Order of the list is kept: W3's (was weapon 3, now 2) then the primary's
		TestEqual(TEXT("W3's customisation follows its weapon to index 2"), Loaded.SlotCustomisations[0].WeaponIndex, 2);
		TestEqual(TEXT("the primary weapon's is untouched"), Loaded.SlotCustomisations[1].WeaponIndex, 0);
	}
	TestEqual(TEXT("the designer values are untouched"), Loaded.DesignerValues.Num(), 1);

	// The file keeps what was saved: when the content comes back, so does the preset
	Subsystem->bEverythingKnown = true;
	FGSTN_LoadoutData Restored;
	Subsystem->LoadLoadout(TEXT("Old"), Restored);
	TestTrue(TEXT("a content that returns restores the saved preset"), Restored == Data);

	// The static does the same on a value, and counts: W2, S1, skin and the customisation of W2
	FGSTN_LoadoutData Copy = Data;
	const int32 Dropped = UGSTN_LoadoutSaveGame::DropUnknownAssets(Copy, [](const FPrimaryAssetId& Id) { return Id == KitId(TEXT("KitA")) || Id == WeaponId(TEXT("W1")) || Id == WeaponId(TEXT("W3")) || Id == SuperId(TEXT("S3")); }, TEXT("Direct"));
	TestEqual(TEXT("four things were dropped"), Dropped, 4);
	TestTrue(TEXT("the same result as through the subsystem"), Copy == Loaded);

	// An unknown kit clears the kit: the server's rules refuse such a loadout, which is the right outcome
	Subsystem->bEverythingKnown = false;
	Subsystem->Known = { WeaponId(TEXT("W1")) };
	Subsystem->LoadLoadout(TEXT("Old"), Loaded);
	TestFalse(TEXT("an unknown kit is dropped"), Loaded.PrimaryKit.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutRulesRejectInvalidTest, "GSTNCombat.GAS.Loadout.RulesRejectInvalid", LoadoutComponentTestFlags)
bool FGSTN_LoadoutRulesRejectInvalidTest::RunTest(const FString& Parameters)
{
	FLoadoutFixture Fixture;
	UGSTN_TestLoadoutComponent& Component = *Fixture.Component;
	TArray<FString> Errors;

	// No kit at all
	TestFalse(TEXT("- an empty loadout is rejected"), Component.AcceptLoadout(FGSTN_LoadoutData(), Errors));
	TestTrue(TEXT("by the kit rule"), AnyContains(Errors, TEXT("names no kit")));

	// A kit id the content source does not know
	TestFalse(TEXT("- an unknown kit is rejected"), Component.AcceptLoadout(Fixture.RequestKit(TEXT("Missing")), Errors));
	TestTrue(TEXT("by the kit rule"), AnyContains(Errors, TEXT("does not exist")));

	// An additional weapon that does not exist
	FGSTN_LoadoutData NoWeapon = Fixture.RequestKit(TEXT("KitA"));
	NoWeapon.AdditionalWeapons = { WeaponId(TEXT("Missing")) };
	TestFalse(TEXT("- an unknown additional weapon is rejected"), Component.AcceptLoadout(NoWeapon, Errors));
	TestTrue(TEXT("by the weapon rule"), AnyContains(Errors, TEXT("does not exist")));

	// A weapon that exists, but the kit's query (empty) allows none
	FGSTN_LoadoutData NotAllowed = Fixture.RequestKit(TEXT("KitA"));
	NotAllowed.AdditionalWeapons = { WeaponId(TEXT("W1")) };
	TestFalse(TEXT("- a weapon the kit does not allow is rejected"), Component.AcceptLoadout(NotAllowed, Errors));
	TestTrue(TEXT("by the weapon rule"), AnyContains(Errors, TEXT("not one the kit may carry")));

	// A super in a slot the kit does not have
	FGSTN_LoadoutData NoSlot = Fixture.RequestKit(TEXT("KitA"));
	NoSlot.Supers = { SuperId(TEXT("S1")) };
	TestFalse(TEXT("- a super beyond the kit's slots is rejected"), Component.AcceptLoadout(NoSlot, Errors));
	TestTrue(TEXT("by the super rule"), AnyContains(Errors, TEXT("super slots")));

	// A refusal changes nothing, anywhere
	TestFalse(TEXT("no loadout was applied"), Component.HasLoadout());
	TestEqual(TEXT("the revision did not move"), Component.GetRevision(), 0);
	TestEqual(TEXT("nobody was told"), Fixture.Listener->Count, 0);
	TestEqual(TEXT("no ability was granted"), Fixture.Rig.ASC->GetActivatableAbilities().Num(), 0);
	TestEqual(TEXT("and no table was compiled"), Component.GetCompiledTable().Entries.Num(), 0);

	// The same component still accepts a valid request afterwards
	TestTrue(TEXT("+ a valid loadout is accepted after the refusals"), Component.AcceptLoadout(Fixture.RequestKit(TEXT("KitA")), Errors));
	TestEqual(TEXT("with no findings"), Errors.Num(), 0);
	TestEqual(TEXT("revision 1"), Component.GetRevision(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutApplyOnHostWithoutOnRepTest, "GSTNCombat.GAS.Loadout.ApplyOnHostWithoutOnRep", LoadoutComponentTestFlags)
bool FGSTN_LoadoutApplyOnHostWithoutOnRepTest::RunTest(const FString& Parameters)
{
	// The rows and findings are counted: no world grant set from the project settings adds its bindings
	const FGSTN_GrantRegistryTestScope NoWorldGrantSets;
	FLoadoutFixture Fixture;
	UGSTN_TestLoadoutComponent& Component = *Fixture.Component;
	UAbilitySystemComponent& ASC = *Fixture.Rig.ASC;
	const FGameplayAttribute WalkSpeed = UGSTN_CombatAttributeSet::GetWalkSpeedAttribute();

	// Nothing here calls OnRep_Applied: the host never receives the replication of what it sets itself
	TArray<FString> Errors;
	const FGSTN_LoadoutData RequestA = Fixture.RequestKit(TEXT("KitA"));
	TestTrue(TEXT("the server accepts the loadout"), Component.AcceptLoadout(RequestA, Errors));
	TestEqual(TEXT("with no findings"), Errors.Num(), 0);
	TestTrue(TEXT("it is the applied loadout"), Component.GetApplied() == RequestA);
	TestEqual(TEXT("the revision counted it"), Component.GetRevision(), 1);
	TestEqual(TEXT("the applied broadcast came once, from the accept path"), Fixture.Listener->Count, 1);
	TestEqual(TEXT("with the revision"), Fixture.Listener->LastRevision, 1);
	TestFalse(TEXT("the grant did not wait for a pawn"), Component.IsGrantPending());

	// The assets were resolved once and the table compiled on this machine
	TestTrue(TEXT("the kit is resolved"), Component.GetResolvedKit() == Fixture.KitA.Get());
	TestTrue(TEXT("and the primary weapon is weapon 0"), Component.GetResolvedLoadout().Weapons.Num() == 1 && Component.GetResolvedLoadout().Weapons[0] == Fixture.Weapon.Get());
	TestEqual(TEXT("the table carries the revision"), Component.GetCompiledTable().Revision, 1);
	// Grant sets: every weapon's PassivesWhileActive is granted with the loadout and gated by the active weapon (FGSTN_GrantLoadout)
	TestEqual(TEXT("and lists the bound, the triggered ability and the weapon's passive for granting"), Component.GetCompiledTable().GrantedAbilities.Num(), 3);

	// Grants visible on the ability system, outside any simulation
	TestTrue(TEXT("the bound ability is granted"), Fixture.HasAbility(UGSTN_TestGrantAbilityA::StaticClass()));
	TestTrue(TEXT("the triggered ability is granted"), Fixture.HasAbility(UGSTN_TestGrantAbilityB::StaticClass()));
	TestTrue(TEXT("the primary weapon's passive is granted"), Fixture.HasAbility(UGSTN_TestGrantAbilityC::StaticClass()));
	TestEqual(TEXT("the kit's init effect set the base speed"), ASC.GetNumericAttributeBase(WalkSpeed), 700.f);
	TestEqual(TEXT("and the meter maximum"), ASC.GetNumericAttributeBase(UGSTN_MeterAttributeSet::GetExMeterMaxAttribute()), 250.f);
	TestTrue(TEXT("the primary weapon's stats effect is active"), UGSTN_GE_WeaponStats::IsApplied(ASC, UGSTN_TestWeaponStatsA::StaticClass()));
	TestEqual(TEXT("and adds its speed on top"), ASC.GetNumericAttribute(WalkSpeed), 800.f);

	// Asking for the same loadout again is a no-op
	TestTrue(TEXT("the same request is accepted"), Component.AcceptLoadout(RequestA, Errors));
	TestEqual(TEXT("without a new revision"), Component.GetRevision(), 1);
	TestEqual(TEXT("or a new broadcast"), Fixture.Listener->Count, 1);

	// A different loadout replaces the grants: kit A's ability, the passive and the weapon's effect go, B stays
	const FGSTN_LoadoutData RequestB = Fixture.RequestKit(TEXT("KitB"));
	TestTrue(TEXT("a second loadout is accepted"), Component.AcceptLoadout(RequestB, Errors));
	TestEqual(TEXT("revision 2"), Component.GetRevision(), 2);
	TestEqual(TEXT("and a second broadcast"), Fixture.Listener->Count, 2);
	TestFalse(TEXT("kit A's ability was removed"), Fixture.HasAbility(UGSTN_TestGrantAbilityA::StaticClass()));
	TestFalse(TEXT("the old weapon's passive was removed"), Fixture.HasAbility(UGSTN_TestGrantAbilityC::StaticClass()));
	TestTrue(TEXT("the ability both kits trigger is there"), Fixture.HasAbility(UGSTN_TestGrantAbilityB::StaticClass()));
	TestFalse(TEXT("the old weapon's stats effect was removed"), UGSTN_GE_WeaponStats::IsApplied(ASC, UGSTN_TestWeaponStatsA::StaticClass()));
	TestEqual(TEXT("the new kit's stats are in"), ASC.GetNumericAttribute(WalkSpeed), 500.f);
	TestEqual(TEXT("the table is the new one"), Component.GetCompiledTable().Revision, 2);

	// A pawn that is not there yet: the grant waits, and a later apply delivers it
	TStrongObjectPtr<UGSTN_TestLoadoutComponent> Late(Fixture.MakeComponent(nullptr));
	TestFalse(TEXT("kit A's ability is not there before"), Fixture.HasAbility(UGSTN_TestGrantAbilityA::StaticClass()));
	TestTrue(TEXT("a loadout is accepted without a pawn"), Late->AcceptLoadout(RequestA, Errors));
	TestTrue(TEXT("the grant waits"), Late->IsGrantPending());
	TestFalse(TEXT("nothing was granted"), Fixture.HasAbility(UGSTN_TestGrantAbilityA::StaticClass()));
	TestEqual(TEXT("the table is compiled anyway (every machine needs it)"), Late->GetCompiledTable().Revision, 1);

	Late->Target = &ASC;
	Late->ApplyAppliedLoadout();
	TestFalse(TEXT("the pawn arrived"), Late->IsGrantPending());
	TestTrue(TEXT("and the abilities are granted"), Fixture.HasAbility(UGSTN_TestGrantAbilityA::StaticClass()));
	TestTrue(TEXT("with the weapon's passive"), Fixture.HasAbility(UGSTN_TestGrantAbilityC::StaticClass()));
	TestEqual(TEXT("under the same revision"), Late->GetRevision(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutExtensionHooksTest, "GSTNCombat.GAS.Loadout.ExtensionHooks", LoadoutComponentTestFlags)
bool FGSTN_LoadoutExtensionHooksTest::RunTest(const FString& Parameters)
{
	// Two extensions registered in the "wrong" order: they must run in id order, whatever the registration order
	struct FScopedExtensions
	{
		TArray<FName> ContributeOrder;
		int32 GrantedCount = 0;
		int32 ClearedCount = 0;
		const UGSTN_PrimaryKitDefinition* GrantedKit = nullptr;
		const UObject* GrantedContext = nullptr;
		const UObject* CompileContext = nullptr;

		FScopedExtensions()
		{
			FGSTN_LoadoutExtension Second;
			Second.ContributeCompileInput = [this](const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input)
			{
				ContributeOrder.Add(TEXT("B.Second"));
			};
			FGSTN_LoadoutExtensionRegistry::Register(TEXT("B.Second"), MoveTemp(Second));

			FGSTN_LoadoutExtension First;
			First.ContributeCompileInput = [this](const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input)
			{
				ContributeOrder.Add(TEXT("A.First"));
				CompileContext = Context.WorldContext;
				// Contributes an ability the kit did not author, so the grant shows the contribution reached the table
				Input.Kit.TriggeredAbilities.AddUnique(AbilityC().ToSoftObjectPath());
			};
			First.OnGranted = [this](const FGSTN_LoadoutExtensionContext& Context, UAbilitySystemComponent& ASC)
			{
				++GrantedCount;
				GrantedKit = Context.Resolved ? Context.Resolved->Kit : nullptr;
				GrantedContext = Context.WorldContext;
			};
			First.OnCleared = [this](UAbilitySystemComponent& ASC) { ++ClearedCount; };
			FGSTN_LoadoutExtensionRegistry::Register(TEXT("A.First"), MoveTemp(First));
		}

		~FScopedExtensions()
		{
			FGSTN_LoadoutExtensionRegistry::Unregister(TEXT("A.First"));
			FGSTN_LoadoutExtensionRegistry::Unregister(TEXT("B.Second"));
		}
	};

	const int32 Before = FGSTN_LoadoutExtensionRegistry::GetCount();
	FScopedExtensions Extensions;
	TestEqual(TEXT("two extensions registered"), FGSTN_LoadoutExtensionRegistry::GetCount(), Before + 2);
	TestTrue(TEXT("by id"), FGSTN_LoadoutExtensionRegistry::IsRegistered(TEXT("A.First")));

	FLoadoutFixture Fixture;
	UGSTN_TestLoadoutComponent& Component = *Fixture.Component;
	UAbilitySystemComponent& ASC = *Fixture.Rig.ASC;
	TArray<FString> Errors;

	// Kit B has no weapon, so ability C is granted only through the extension's contribution
	TestTrue(TEXT("kit B is accepted"), Component.AcceptLoadout(Fixture.RequestKit(TEXT("KitB")), Errors));
	TestTrue(TEXT("the contributed ability is granted"), Fixture.HasAbility(UGSTN_TestGrantAbilityC::StaticClass()));
	TestTrue(TEXT("the kit's own triggered ability too"), Fixture.HasAbility(UGSTN_TestGrantAbilityB::StaticClass()));
	TestEqual(TEXT("granted once"), Extensions.GrantedCount, 1);
	TestEqual(TEXT("nothing cleared yet"), Extensions.ClearedCount, 0);
	TestTrue(TEXT("the grant hook sees the resolved kit"), Extensions.GrantedKit == Fixture.KitB.Get());
	TestTrue(TEXT("and the component as world context"), Extensions.GrantedContext == &Component);
	TestTrue(TEXT("the compile hook sees the same context"), Extensions.CompileContext == &Component);

	// Id order, not registration order; the validation compile and the apply compile both ran the hooks
	TestTrue(TEXT("the hooks ran"), Extensions.ContributeOrder.Num() >= 2);
	bool bOrdered = Extensions.ContributeOrder.Num() % 2 == 0;
	for (int32 Index = 0; bOrdered && Index < Extensions.ContributeOrder.Num(); Index += 2)
	{
		bOrdered = Extensions.ContributeOrder[Index] == TEXT("A.First") && Extensions.ContributeOrder[Index + 1] == TEXT("B.Second");
	}
	TestTrue(TEXT("in id order"), bOrdered);

	// A new loadout clears the old grants through the hook before granting again
	TestTrue(TEXT("kit A is accepted"), Component.AcceptLoadout(Fixture.RequestKit(TEXT("KitA")), Errors));
	TestEqual(TEXT("cleared once"), Extensions.ClearedCount, 1);
	TestEqual(TEXT("granted again"), Extensions.GrantedCount, 2);
	TestTrue(TEXT("with the new kit"), Extensions.GrantedKit == Fixture.KitA.Get());
	return true;
}

// The kit pickup swap test moved to GSTNPickups with the pickup (M11 L2): GSTNPickups.Take.*

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutSpecialSwapTest, "GSTNCombat.GAS.Loadout.SpecialSwap", LoadoutComponentTestFlags)
bool FGSTN_LoadoutSpecialSwapTest::RunTest(const FString& Parameters)
{
	// M11 L3: a special changed in a match among the weapon's allowed alternatives, gated by the mode rule
	FLoadoutFixture Fixture;
	const FGameplayTag Special = GSTNCommandTags::Special_Neutral.GetTag();
	Fixture.Weapon->AllowedAlternatives.Add(Special).Abilities = { AbilityB() };
	UGSTN_TestLoadoutComponent& Component = *Fixture.Component;
	TArray<FString> Errors;
	const TSoftClassPtr<UObject> AltB(AbilityB().ToSoftObjectPath());
	const TSoftClassPtr<UObject> AltC(AbilityC().ToSoftObjectPath());

	// The pure edit: one entry per (weapon, command), null removes it
	FGSTN_LoadoutData Edited = UGSTN_LoadoutComponent::WithSpecial(Fixture.RequestKit(TEXT("KitA")), 0, Special, AltB);
	Edited = UGSTN_LoadoutComponent::WithSpecial(Edited, 0, Special, AltC);
	TestEqual(TEXT("a second edit replaces the first"), Edited.SlotCustomisations.Num(), 1);
	TestTrue(TEXT("with the newer alternative"), Edited.SlotCustomisations[0].AlternativeAbility == AltC);
	TestEqual(TEXT("a null alternative removes it"), UGSTN_LoadoutComponent::WithSpecial(Edited, 0, Special, TSoftClassPtr<UObject>()).SlotCustomisations.Num(), 0);

	TestFalse(TEXT("- no swap without a loadout"), Component.AcceptSpecialSwap(0, Special, AltB, Errors));
	TestTrue(TEXT("+ kit A accepted"), Component.AcceptLoadout(Fixture.RequestKit(TEXT("KitA")), Errors));

	// The choices a UI or a cycle walks: the weapon's own ability (null) first, then the allowed ones
	TArray<TSoftClassPtr<UObject>> Choices;
	Component.GetSpecialChoices(0, Special, Choices);
	TestEqual(TEXT("own + one alternative"), Choices.Num(), 2);
	TestTrue(TEXT("the next special after the weapon's own is B"), Component.GetNextSpecial(0, Special) == AltB);
	TestTrue(TEXT("and the previous one wraps to B as well"), Component.GetNextSpecial(0, Special, -1) == AltB);
	Component.GetSpecialChoices(0, GSTNCommandTags::Attack_Neutral.GetTag(), Choices);
	TestEqual(TEXT("a command without alternatives offers nothing"), Choices.Num(), 0);

	// Default rules: specials change in the loadout only
	UGSTN_LoadoutModeRules& Rules = FGSTN_ActiveGameRules::GetMutablePieceForDev<UGSTN_LoadoutModeRules>();
	const bool bWasAllowed = Rules.bAllowSpecialSwapInMatch;
	ON_SCOPE_EXIT { Rules.bAllowSpecialSwapInMatch = bWasAllowed; };
	Rules.bAllowSpecialSwapInMatch = false;
	TestFalse(TEXT("- the mode refuses a swap in a match"), Component.AcceptSpecialSwap(0, Special, AltB, Errors));
	TestTrue(TEXT("by the mode rule"), AnyContains(Errors, TEXT("does not allow changing specials")));
	TestEqual(TEXT("the revision did not move"), Component.GetRevision(), 1);

	Rules.bAllowSpecialSwapInMatch = true;
	TestTrue(TEXT("+ the mode allows it: B accepted"), Component.AcceptSpecialSwap(0, Special, AltB, Errors));
	TestEqual(TEXT("a new revision"), Component.GetRevision(), 2);
	TestTrue(TEXT("B is the chosen special"), Component.GetChosenSpecial(0, Special) == AltB);
	TestTrue(TEXT("and the cycle goes back to the weapon's own"), Component.GetNextSpecial(0, Special).IsNull());

	TestFalse(TEXT("- an alternative the weapon does not allow is refused"), Component.AcceptSpecialSwap(0, Special, AltC, Errors));
	TestTrue(TEXT("by the loadout rules"), AnyContains(Errors, TEXT("does not allow")));
	TestTrue(TEXT("B is still chosen"), Component.GetChosenSpecial(0, Special) == AltB);

	TestTrue(TEXT("+ back to the weapon's own"), Component.AcceptSpecialSwap(0, Special, TSoftClassPtr<UObject>(), Errors));
	TestTrue(TEXT("no customisation left"), Component.GetApplied().SlotCustomisations.IsEmpty());
	TestEqual(TEXT("revision 3"), Component.GetRevision(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutKitSwapMetersTest, "GSTNCombat.GAS.Loadout.KitSwapMeters", LoadoutComponentTestFlags)
bool FGSTN_LoadoutKitSwapMetersTest::RunTest(const FString& Parameters)
{
	FLoadoutFixture Fixture;
	UGSTN_TestLoadoutComponent& Component = *Fixture.Component;
	UAbilitySystemComponent& ASC = *Fixture.Rig.ASC;
	const FGameplayAttribute Ex = UGSTN_MeterAttributeSet::GetExMeterAttribute();
	UGSTN_LoadoutModeRules& Rules = FGSTN_ActiveGameRules::GetMutablePieceForDev<UGSTN_LoadoutModeRules>();
	const EGSTN_KitSwapMeters WasRule = Rules.KitSwapMeters;
	ON_SCOPE_EXIT { Rules.KitSwapMeters = WasRule; };

	TArray<FString> Errors;
	TestTrue(TEXT("+ kit A"), Component.AcceptLoadout(Fixture.RequestKit(TEXT("KitA")), Errors));
	ASC.SetNumericAttributeBase(Ex, 120.f);

	Rules.KitSwapMeters = EGSTN_KitSwapMeters::Keep;
	TestTrue(TEXT("+ kit swap to B (Keep)"), Component.AcceptKitSwap(Fixture.RequestKit(TEXT("KitB")), Errors));
	TestEqual(TEXT("the Ex meter kept its value"), ASC.GetNumericAttributeBase(Ex), 120.f);

	// A smaller maximum on the new kit caps the kept value
	Fixture.KitA->Stats.Values = { { GSTNCombatGASTest::Stat_TestSpeed, 700.f }, { GSTNCombatGASTest::Stat_TestMeterMax, 100.f } };
	TestTrue(TEXT("+ kit swap back to A, max 100 (Keep)"), Component.AcceptKitSwap(Fixture.RequestKit(TEXT("KitA")), Errors));
	TestEqual(TEXT("capped at the new maximum"), ASC.GetNumericAttributeBase(Ex), 100.f);

	Rules.KitSwapMeters = EGSTN_KitSwapMeters::Reset;
	TestTrue(TEXT("+ kit swap to B (Reset)"), Component.AcceptKitSwap(Fixture.RequestKit(TEXT("KitB")), Errors));
	TestEqual(TEXT("the Ex meter starts empty"), ASC.GetNumericAttributeBase(Ex), 0.f);

	// A refused swap leaves the meters alone
	ASC.SetNumericAttributeBase(Ex, 80.f);
	TestFalse(TEXT("- an unknown kit is refused"), Component.AcceptKitSwap(Fixture.RequestKit(TEXT("Missing")), Errors));
	TestEqual(TEXT("the meter did not move"), ASC.GetNumericAttributeBase(Ex), 80.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutScreenTest, "GSTNCombat.GAS.Loadout.Screen", LoadoutComponentTestFlags)
bool FGSTN_LoadoutScreenTest::RunTest(const FString& Parameters)
{
	// M11 loadout screen: the rows come from data (kits, the weapon's special alternatives, registered providers), options the rules
	// refuse are skipped, and nothing reaches the server until the screen sends the draft
	FLoadoutFixture Fixture;
	const FGameplayTag Special = GSTNCommandTags::Special_Neutral.GetTag();
	Fixture.Weapon->AllowedAlternatives.Add(Special).Abilities = { AbilityB() };
	UGSTN_TestLoadoutComponent& Component = *Fixture.Component;
	Component.Assets.Add(KitId(TEXT("KitC")), nullptr);
	// Kit B has no primary weapon, so with a support slot it would offer W1 as support: support rows are ScreenSupportAndSuper's job
	Fixture.KitB->MaxAdditionalWeapons = 0;

	TArray<FGSTN_LoadoutChoiceRow> Rows;
	Component.GatherChoices(Fixture.RequestKit(TEXT("KitA")), Rows);
	TestEqual(TEXT("kit A: a kit row and one special row"), Rows.Num(), 2);
	if (Rows.Num() != 2)
	{
		return false;
	}
	TestEqual(TEXT("the kit row comes first"), Rows[0].Id, FName(TEXT("Kit")));
	TestEqual(TEXT("three kits offered"), Rows[0].Options.Num(), 3);
	TestEqual(TEXT("kit A is the selected kit"), Rows[0].Selected, 0);
	TestFalse(TEXT("the missing kit C is refused by the rules"), Rows[0].Options[2].bValid);
	TestFalse(TEXT("with a finding to show"), Rows[0].Options[2].Problem.IsEmpty());
	TestEqual(TEXT("special row: the weapon's own and B"), Rows[1].Options.Num(), 2);
	TestEqual(TEXT("the weapon's own is selected"), Rows[1].Selected, 0);

	// A plugin's rows sit by priority between the kit (0) and the specials (100)
	{
		FGSTN_LoadoutChoiceRegistry::Register(TEXT("Test.Screen"), 50, [](const FGSTN_LoadoutChoiceContext& Context, TArray<FGSTN_LoadoutChoiceRow>& OutRows)
		{
			FGSTN_LoadoutChoiceRow& Row = OutRows.AddDefaulted_GetRef();
			Row.Id = TEXT("Test");
			Row.Options.AddDefaulted_GetRef().Result = Context.Draft;
		});
		ON_SCOPE_EXIT { FGSTN_LoadoutChoiceRegistry::Unregister(TEXT("Test.Screen")); };
		Component.GatherChoices(Fixture.RequestKit(TEXT("KitA")), Rows, false);
		TestEqual(TEXT("three rows with the provider"), Rows.Num(), 3);
		TestTrue(TEXT("the provider's row is in the middle"), Rows.Num() == 3 && Rows[1].Id == FName(TEXT("Test")));
	}

	// The draft: starts on the first kit the rules accept, cycles skipping refused options
	FGSTN_LoadoutDraft Draft;
	Draft.Begin(Component, FGSTN_LoadoutData());
	TestTrue(TEXT("an empty start takes kit A"), Draft.GetData().PrimaryKit == KitId(TEXT("KitA")));
	TestTrue(TEXT("and is valid"), Draft.IsValid());
	TestTrue(TEXT("cursor down to the special"), Draft.MoveCursor(1) && Draft.GetCursor() == 1);
	TestTrue(TEXT("right picks B"), Draft.Cycle(1));
	TestTrue(TEXT("B is in the draft"), Draft.GetData().SlotCustomisations.Num() == 1 && Draft.GetData().SlotCustomisations[0].AlternativeAbility == TSoftClassPtr<UObject>(AbilityB().ToSoftObjectPath()));
	TestTrue(TEXT("right again wraps to the weapon's own"), Draft.Cycle(1) && Draft.GetData().SlotCustomisations.IsEmpty());
	TestTrue(TEXT("cursor up wraps... to the kit row"), Draft.MoveCursor(-1) && Draft.GetCursor() == 0);
	TestTrue(TEXT("right picks kit B"), Draft.Cycle(1) && Draft.GetData().PrimaryKit == KitId(TEXT("KitB")));
	TestEqual(TEXT("kit B has no weapon: only the kit row"), Draft.GetRows().Num(), 1);
	TestTrue(TEXT("right skips the refused kit C and wraps to kit A"), Draft.Cycle(1) && Draft.GetData().PrimaryKit == KitId(TEXT("KitA")));
	TestTrue(TEXT("left goes back to kit B, skipping C"), Draft.Cycle(-1) && Draft.GetData().PrimaryKit == KitId(TEXT("KitB")));
	TestEqual(TEXT("nothing was sent"), Component.GetRevision(), 0);

	// Started from a saved loadout whose kit is gone: the first valid kit instead
	FGSTN_LoadoutDraft Stale;
	Stale.Begin(Component, Fixture.RequestKit(TEXT("KitC")));
	TestTrue(TEXT("a stale start falls back to kit A"), Stale.GetData().PrimaryKit == KitId(TEXT("KitA")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LoadoutScreenSupportSuperTest, "GSTNCombat.GAS.Loadout.ScreenSupportAndSuper", LoadoutComponentTestFlags)
bool FGSTN_LoadoutScreenSupportSuperTest::RunTest(const FString& Parameters)
{
	// M11 leftover: the screen offers a support weapon row (MaxAdditionalWeapons slots, the primary weapon never offered) and a row per super
	// slot (SuperSlotCount), each with "none" first and the assets' DisplayName as labels
	FLoadoutFixture Fixture;
	UGSTN_TestLoadoutComponent& Component = *Fixture.Component;
	TStrongObjectPtr<UGSTN_WeaponDefinition> Support(NewObject<UGSTN_WeaponDefinition>(GetTransientPackage()));
	Support->DisplayName = FText::FromString(TEXT("Lanciarazzi"));
	TStrongObjectPtr<UGSTN_SuperDefinition> Super(NewObject<UGSTN_SuperDefinition>(GetTransientPackage()));
	Component.Assets.Add(WeaponId(TEXT("W2")), Support.Get());
	Component.Assets.Add(SuperId(TEXT("S1")), Super.Get());
	Fixture.KitA->SuperSlotCount = 1;

	TArray<FGSTN_LoadoutChoiceRow> Rows;
	Component.GatherChoices(Fixture.RequestKit(TEXT("KitA")), Rows, false);
	TestEqual(TEXT("kit, support weapon, super"), Rows.Num(), 3);
	if (Rows.Num() != 3)
	{
		return false;
	}
	TestEqual(TEXT("support row id"), Rows[1].Id, FName(TEXT("Support.0")));
	TestEqual(TEXT("support: none and W2 (W1 is the primary)"), Rows[1].Options.Num(), 2);
	TestEqual(TEXT("none is selected"), Rows[1].Selected, 0);
	TestEqual(TEXT("the weapon's DisplayName is the label"), Rows[1].Options[1].Label.ToString(), FString(TEXT("Lanciarazzi")));
	TestTrue(TEXT("picking W2 adds it"), Rows[1].Options[1].Result.AdditionalWeapons == TArray<FPrimaryAssetId>{ WeaponId(TEXT("W2")) });
	TestEqual(TEXT("super row id"), Rows[2].Id, FName(TEXT("Super.0")));
	TestEqual(TEXT("super: none and S1"), Rows[2].Options.Num(), 2);
	TestEqual(TEXT("an unnamed super shows its asset name"), Rows[2].Options[1].Label.ToString(), FString(TEXT("S1")));
	TestTrue(TEXT("picking S1 fills slot 0"), Rows[2].Options[1].Result.Supers.Num() == 1 && Rows[2].Options[1].Result.Supers[0] == SuperId(TEXT("S1")));

	// With W2 picked, its option is the draft itself (selected) and "none" removes it
	// Copied first: GatherChoices empties Rows, so passing the option's Result by reference would read freed memory
	const FGSTN_LoadoutData WithW2 = Rows[1].Options[1].Result;
	Component.GatherChoices(WithW2, Rows, false);
	TestTrue(TEXT("W2 selected"), Rows.Num() == 3 && Rows[1].Selected == 1);
	TestTrue(TEXT("none removes it"), Rows.Num() == 3 && Rows[1].Options[0].Result.AdditionalWeapons.IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
