// Automation tests of the locomotion profile hierarchy (owner 2026-11-28): the kit extension resolves class defaults before the old asset,
// a weapon's layer changes only the values it names (multiply, add, override), the support weapons' layers drop under KitOnly, and the
// attached tuning follows the active weapon. The Blueprint inheritance itself (a child following its parent field by field) is the
// engine's and is checked in the editor by Tools/GAS/locomotion_profile_classes.py --check.

#include "Kits/GSTN_LocomotionProfile.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags LocomotionLayerTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FGSTN_LocomotionValueChange MakeChange(const TCHAR* Path, EGSTN_LocomotionChangeOp Op, float Value)
	{
		FGSTN_LocomotionValueChange Change;
		Change.Path = Path;
		Change.Op = Op;
		Change.Value = Value;
		return Change;
	}

	UGSTN_WeaponDefinition* MakeWeapon(TArray<FGSTN_LocomotionValueChange> Changes)
	{
		UGSTN_WeaponDefinition* Weapon = NewObject<UGSTN_WeaponDefinition>(GetTransientPackage());
		FGSTN_LocomotionWeaponExtension Layer;
		Layer.Changes = MoveTemp(Changes);
		Weapon->Extensions.ExtensionData.Add(FInstancedStruct::Make(Layer));
		return Weapon;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LocomotionLayerPathsTest, "GSTNCombat.GAS.Locomotion.Layer.Paths", LocomotionLayerTestFlags)
bool FGSTN_LocomotionLayerPathsTest::RunTest(const FString& Parameters)
{
	const TArray<FString> Paths = UGSTN_LocomotionLayerLibrary::GetChangeablePaths();
	TestTrue(TEXT("a stage's top speed is listed (its fixed slot)"), Paths.Contains(TEXT("Stages[0].MaxSpeed")));
	TestTrue(TEXT("every slot is listed"), Paths.Contains(FString::Printf(TEXT("Stages[%d].MaxSpeed"), UGSTN_LocomotionProfile::MaxRunStages - 1)));
	TestFalse(TEXT("the old stage list is not listed"), Paths.Contains(TEXT("RunStages.Stages[0].MaxSpeed")));
	TestTrue(TEXT("a jump input is listed"), Paths.Contains(TEXT("JumpDesigner.FullJumpHeight")));
	TestTrue(TEXT("a yes/no is listed"), Paths.Contains(TEXT("JumpDesigner.bEnabled")));
	TestFalse(TEXT("a derived read-only jump value is not listed"), Paths.Contains(TEXT("JumpDesigner.DerivedJumpVelocity")));
	TestFalse(TEXT("the mode bindings (names) are not listed"), Paths.ContainsByPredicate([](const FString& Path) { return Path.StartsWith(TEXT("SpeedProperties")); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LocomotionLayerApplyTest, "GSTNCombat.GAS.Locomotion.Layer.Apply", LocomotionLayerTestFlags)
bool FGSTN_LocomotionLayerApplyTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UGSTN_LocomotionProfile> Profile(NewObject<UGSTN_LocomotionProfile>(GetTransientPackage()));
	if (!TestTrue(TEXT("the default profile has run stages"), Profile->StageCount > 0))
	{
		return false;
	}
	const float Speed = Profile->Stages[0].MaxSpeed;
	const int32 Frames = Profile->Stages[0].FramesToNextStage;
	const float Height = Profile->JumpDesigner.FullJumpHeight;
	const float Deadzone = Profile->RunStages.StickDeadzone;

	const TArray<FGSTN_LocomotionValueChange> Changes = {
		MakeChange(TEXT("Stages[0].MaxSpeed"), EGSTN_LocomotionChangeOp::Multiply, 0.5f),
		MakeChange(TEXT("Stages[0].FramesToNextStage"), EGSTN_LocomotionChangeOp::Add, 10.f),
		MakeChange(TEXT("JumpDesigner.FullJumpHeight"), EGSTN_LocomotionChangeOp::Override, 200.f),
		MakeChange(TEXT("JumpDesigner.bEnabled"), EGSTN_LocomotionChangeOp::Override, 1.f),
		MakeChange(TEXT("JumpDesigner.bEnabled"), EGSTN_LocomotionChangeOp::Multiply, 2.f),
		MakeChange(TEXT("Stages[99].MaxSpeed"), EGSTN_LocomotionChangeOp::Multiply, 2.f),
		MakeChange(TEXT("RunStages.NoSuchField"), EGSTN_LocomotionChangeOp::Multiply, 2.f),
		MakeChange(TEXT("JumpDesigner.DerivedJumpVelocity"), EGSTN_LocomotionChangeOp::Override, 1.f),
		MakeChange(TEXT("SpeedProperties[0]"), EGSTN_LocomotionChangeOp::Override, 1.f),
		MakeChange(TEXT("RunStages.Stages[0].MaxSpeed"), EGSTN_LocomotionChangeOp::Multiply, 2.f),
	};
	const TArray<FString> Problems = UGSTN_LocomotionLayerLibrary::ApplyChanges(*Profile, Changes);

	TestEqual(TEXT("multiply"), Profile->Stages[0].MaxSpeed, Speed * 0.5f);
	TestEqual(TEXT("add on an integer"), Profile->Stages[0].FramesToNextStage, Frames + 10);
	TestEqual(TEXT("override"), Profile->JumpDesigner.FullJumpHeight, 200.f);
	TestTrue(TEXT("override of a yes/no"), Profile->JumpDesigner.bEnabled);
	TestEqual(TEXT("an unnamed value is kept"), Profile->RunStages.StickDeadzone, Deadzone);
	TestEqual(TEXT("multiply on a yes/no, a bad index, an unknown field, a derived value, a name and the old list are refused"), Problems.Num(), 6);
	TestNotEqual(TEXT("the source height was something else"), Height, 200.f);

	double Read = 0.0;
	TestTrue(TEXT("GetValue reads a changeable field"), UGSTN_LocomotionLayerLibrary::GetValue(*Profile, TEXT("JumpDesigner.FullJumpHeight"), Read));
	TestEqual(TEXT("GetValue value"), Read, 200.0);
	TestFalse(TEXT("GetValue refuses a bad path"), UGSTN_LocomotionLayerLibrary::GetValue(*Profile, TEXT("Stages[0"), Read));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LocomotionLayerPerWeaponTest, "GSTNCombat.GAS.Locomotion.Layer.PerWeapon", LocomotionLayerTestFlags)
bool FGSTN_LocomotionLayerPerWeaponTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UGSTN_LocomotionProfile> Kit(NewObject<UGSTN_LocomotionProfile>(GetTransientPackage()));
	Kit->Stages[0].MaxSpeed = 500.f;
	Kit->JumpDesigner.bEnabled = true;
	Kit->JumpDesigner.FullJumpHeight = 350.f;
	TStrongObjectPtr<UGSTN_WeaponDefinition> Primary(NewObject<UGSTN_WeaponDefinition>(GetTransientPackage()));
	TStrongObjectPtr<UGSTN_WeaponDefinition> Support(MakeWeapon({
		MakeChange(TEXT("Stages[0].MaxSpeed"), EGSTN_LocomotionChangeOp::Multiply, 0.8f),
		MakeChange(TEXT("JumpDesigner.FullJumpHeight"), EGSTN_LocomotionChangeOp::Override, 200.f) }));
	const TArray<const UGSTN_WeaponDefinition*> Weapons = { Primary.Get(), Support.Get() };

	TArray<FGSTN_LocomotionSimTuning> PerWeapon;
	TArray<FString> Warnings;
	FGSTN_LocomotionLoadout::BuildPerWeapon(*Kit, Weapons, true, PerWeapon, &Warnings);
	if (!TestEqual(TEXT("one tuning per weapon"), PerWeapon.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("no warning"), Warnings.Num(), 0);
	TestEqual(TEXT("the primary moves with the kit"), PerWeapon[0].RunStages.Stages[0].MaxSpeed, 500.f);
	TestEqual(TEXT("the support weapon scales the kit's value"), PerWeapon[1].RunStages.Stages[0].MaxSpeed, 400.f);
	TestTrue(TEXT("a lower jump derives a lower take-off speed"), PerWeapon[1].JumpDesigner.DerivedJumpVelocity < PerWeapon[0].JumpDesigner.DerivedJumpVelocity);
	TestEqual(TEXT("the kit's profile is untouched"), Kit->Stages[0].MaxSpeed, 500.f);

	FGSTN_LocomotionLoadout::BuildPerWeapon(*Kit, Weapons, false, PerWeapon);
	TestEqual(TEXT("KitOnly: the support weapon keeps the kit's values"), PerWeapon[1].RunStages.Stages[0].MaxSpeed, 500.f);

	FGSTN_LocomotionLoadout::BuildPerWeapon(*Kit, {}, true, PerWeapon);
	TestEqual(TEXT("no weapon (a tool's compile): the kit's tuning alone"), PerWeapon.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LocomotionStageSlotsTest, "GSTNCombat.GAS.Locomotion.StageSlots", LocomotionLayerTestFlags)
bool FGSTN_LocomotionStageSlotsTest::RunTest(const FString& Parameters)
{
	// An asset saved with the old list: version 0, its stages only in RunStages.Stages
	TStrongObjectPtr<UGSTN_LocomotionProfile> Old(NewObject<UGSTN_LocomotionProfile>(GetTransientPackage()));
	Old->StagesLayoutVersion = 0;
	Old->RunStages.Stages.SetNum(2);
	Old->RunStages.Stages[0].MaxSpeed = 401.f;
	Old->RunStages.Stages[1].MaxSpeed = 802.f;
	Old->MigrateLegacyStages();
	TestEqual(TEXT("the old list's length becomes the count"), Old->StageCount, 2);
	TestEqual(TEXT("stage 1 moved into its slot"), Old->Stages[0].MaxSpeed, 401.f);
	TestEqual(TEXT("stage 2 moved into its slot"), Old->Stages[1].MaxSpeed, 802.f);
	TestEqual(TEXT("moved once"), Old->StagesLayoutVersion, 1);
	Old->RunStages.Stages[0].MaxSpeed = 1.f;
	Old->MigrateLegacyStages();
	TestEqual(TEXT("a moved asset ignores the old list"), Old->Stages[0].MaxSpeed, 401.f);

	const FGSTN_LocomotionSimTuning Tuning = FGSTN_LocomotionSimTuning::FromProfile(*Old);
	TestEqual(TEXT("the tuning has the used slots only"), Tuning.RunStages.Stages.Num(), 2);
	TestEqual(TEXT("the tuning reads the slots"), Tuning.RunStages.Stages[1].MaxSpeed, 802.f);

	TStrongObjectPtr<UGSTN_LocomotionProfile> Copy(NewObject<UGSTN_LocomotionProfile>(GetTransientPackage()));
	Copy->CopyStagesFrom(Old.Get());
	TestEqual(TEXT("CopyStagesFrom copies the count"), Copy->StageCount, 2);
	TestEqual(TEXT("CopyStagesFrom copies the slots"), Copy->GetStage(1).MaxSpeed, 802.f);
	TestFalse(TEXT("SetStage refuses a slot past the end"), Copy->SetStage(UGSTN_LocomotionProfile::MaxRunStages, FGSTN_RunStage()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LocomotionLayerAttachTest, "GSTNCombat.GAS.Locomotion.Layer.ActiveWeapon", LocomotionLayerTestFlags)
bool FGSTN_LocomotionLayerAttachTest::RunTest(const FString& Parameters)
{
	// Any object key does: the attachment is keyed by object, the actor is never ticked
	TStrongObjectPtr<AActor> Owner(NewObject<AActor>(GetTransientPackage()));
	FGSTN_LocomotionAttach::Reset();
	TArray<FGSTN_LocomotionSimTuning> PerWeapon;
	PerWeapon.AddDefaulted(2);
	PerWeapon[0].RunStages.StickDeadzone = 0.1f;
	PerWeapon[1].RunStages.StickDeadzone = 0.2f;
	FGSTN_LocomotionAttach::Apply(Owner.Get(), MoveTemp(PerWeapon));

	const FGSTN_LocomotionSimTuning* Found = FGSTN_LocomotionAttach::Find(Owner.Get());
	TestEqual(TEXT("the primary's tuning first"), Found ? Found->RunStages.StickDeadzone : -1.f, 0.1f);
	FGSTN_LocomotionAttach::SetActiveWeapon(Owner.Get(), 1);
	Found = FGSTN_LocomotionAttach::Find(Owner.Get());
	TestEqual(TEXT("the support weapon's tuning while it is active"), Found ? Found->RunStages.StickDeadzone : -1.f, 0.2f);
	FGSTN_LocomotionAttach::SetActiveWeapon(Owner.Get(), 7);
	Found = FGSTN_LocomotionAttach::Find(Owner.Get());
	TestEqual(TEXT("an index past the list falls back to the primary"), Found ? Found->RunStages.StickDeadzone : -1.f, 0.1f);

	FGSTN_LocomotionSimTuning One;
	One.RunStages.StickDeadzone = 0.3f;
	FGSTN_LocomotionAttach::Apply(Owner.Get(), One);
	Found = FGSTN_LocomotionAttach::Find(Owner.Get());
	TestEqual(TEXT("a single tuning serves every weapon"), Found ? Found->RunStages.StickDeadzone : -1.f, 0.3f);
	FGSTN_LocomotionAttach::Reset();
	return true;
}

#endif
