#include "Details/GSTN_LocomotionProfileCustomization.h"
#include "Hits/GSTN_HitboxTypes.h"
#include "Misc/AutomationTest.h"
#include "Timeline/GSTN_TimelineTypes.h"
#include "Timeline/Widgets/SGSTN_TimelineDetails.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_UX_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_UXLocomotionProfileTabsTest, "GSTNCombat.Editor.UX.LocomotionProfileTabs", GSTN_UX_TEST_FLAGS)
bool FGSTN_UXLocomotionProfileTabsTest::RunTest(const FString& Parameters)
{
	using Tab = EGSTN_LocomotionProfileTab;

	// Run Stages tab
	TestTrue(TEXT("RunStages belongs to RunStages tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("RunStages"), Tab::RunStages));
	TestTrue(TEXT("RunStages|Boost belongs to RunStages tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("RunStages|Boost"), Tab::RunStages));
	TestTrue(TEXT("Run Stage belongs to RunStages tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Run Stage|Readable Step"), Tab::RunStages));
	TestFalse(TEXT("Skid does not belong to RunStages tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Skid"), Tab::RunStages));

	// Walk & Skid tab
	TestTrue(TEXT("Walk belongs to WalkAndSkid tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Walk|Stick"), Tab::WalkAndSkid));
	TestTrue(TEXT("Skid belongs to WalkAndSkid tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Skid|Phases"), Tab::WalkAndSkid));
	TestFalse(TEXT("Jump does not belong to WalkAndSkid tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Jump"), Tab::WalkAndSkid));

	// Jump & Air tab
	TestTrue(TEXT("Jump belongs to JumpAndAir tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Jump|Derived (read only)"), Tab::JumpAndAir));
	TestTrue(TEXT("Air belongs to JumpAndAir tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Air|Drift DI"), Tab::JumpAndAir));
	TestFalse(TEXT("Wall does not belong to JumpAndAir tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Wall"), Tab::JumpAndAir));

	// Wall tab
	TestTrue(TEXT("Wall belongs to Wall tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Wall|Control|Brake"), Tab::Wall));
	TestFalse(TEXT("ModeBindings does not belong to Wall tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("ModeBindings"), Tab::Wall));

	// Bindings & Legacy tab
	TestTrue(TEXT("ModeBindings belongs to BindingsAndLegacy tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("ModeBindings|Walking Mode"), Tab::BindingsAndLegacy));
	TestTrue(TEXT("Legacy belongs to BindingsAndLegacy tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Legacy|Skid"), Tab::BindingsAndLegacy));
	TestTrue(TEXT("Locomotion belongs to BindingsAndLegacy tab"), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(TEXT("Locomotion"), Tab::BindingsAndLegacy));

	// All tab shows every category
	for (const TCHAR* Cat : { TEXT("RunStages"), TEXT("Walk"), TEXT("Skid"), TEXT("Jump"), TEXT("Air"), TEXT("Wall"), TEXT("ModeBindings"), TEXT("Legacy") })
	{
		TestTrue(FString::Printf(TEXT("All tab shows %s"), Cat), FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(Cat, Tab::All));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_UXHurtboxHidesAttackFieldsTest, "GSTNCombat.Editor.UX.HurtboxHidesAttackFields", GSTN_UX_TEST_FLAGS)
bool FGSTN_UXHurtboxHidesAttackFieldsTest::RunTest(const FString& Parameters)
{
	// Attack-only fields must be hidden when inspecting a Hurtbox track or its shapes
	for (const FName AttackProp : {
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Data),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, HitGroup),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, MaxTargetsPerGroup),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, RehitIntervalFrames),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, bSweepBetweenFrames),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, RelationshipVariants),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, ReachAxis),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, bScaleExtentWithReach),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Zone),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, bOverrideStrike),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, StrikeKind),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, HardSurfaceBehaviour),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, SweepDeflection),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, bHasRicochetResponse),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, RicochetResponse) })
	{
		TestTrue(FString::Printf(TEXT("%s is hidden on Hurtbox tracks"), *AttackProp.ToString()),
			SGSTN_TimelineDetails::IsAttackOnlyPropertyForHurtbox(AttackProp));
	}

	// Hurtbox-relevant fields must remain visible
	for (const FName KeepProp : {
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Name),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Shape),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Space),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Socket),
		GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, bAttachToGroup),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hurtbox, CountsAs),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hurtbox, bReplaceCountsAs),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, GroupName),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, bUseGroupTransform),
		GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, GroupOffset) })
	{
		TestFalse(FString::Printf(TEXT("%s stays visible on Hurtbox tracks"), *KeepProp.ToString()),
			SGSTN_TimelineDetails::IsAttackOnlyPropertyForHurtbox(KeepProp));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
