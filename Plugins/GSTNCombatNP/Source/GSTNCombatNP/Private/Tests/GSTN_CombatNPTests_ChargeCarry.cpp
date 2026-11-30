// Progress carry through a cancel window (owner 2026-11-30, the Overlord's wave H -> V: "la carica vale per entrambi", an option, plus a grace so the
// crouch press need not be frame perfect): FGSTN_CombatTimelineLogic::ComputeCarry maps the old move's frame onto the new one through the Charge Hold
// frames and clamps it, the option and the grace decide whether anything is carried, and a carried move stands on its hold frame only for the charge
// left (MaxHoldFrames minus the carried one). Pure: sync state in, sync state out.

#include "Input/GSTN_ButtonMap.h"
#include "Input/GSTN_InputSample.h"
#include "Misc/AutomationTest.h"
#include "Simulation/GSTN_CombatSimTypes.h"
#include "Simulation/GSTN_CombatTimelineLogic.h"
#include "Simulation/GSTN_TimelineTrackHook.h"
#include "Timeline/GSTN_ChargeHold.h"
#include "Timeline/GSTN_TimelineUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_NP_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace GSTNChargeCarryTests
{
	/** A move with a Charge Hold on HoldFrame (max 60) and no hitbox, so only the old frame limits the carry */
	FGSTN_CombatTimelineData MakeData(const FGameplayTag& Button, int32 HoldFrame)
	{
		FGSTN_CombatTimelineData Data;
		Data.TotalFrames = 50;
		Data.FirstActionableFrame = 42;
		Data.OverrideFrames = 0;
		return UGSTN_TimelineUtils::SetChargeHoldTrack(Data, HoldFrame, Button, NAME_None, 60);
	}

	FGSTN_TimelineTrack_CancelWindow MakeWindow(bool bCarry, int32 Grace)
	{
		FGSTN_TimelineTrack_CancelWindow Window;
		Window.bCarryProgress = bCarry;
		Window.CarryGraceFrames = Grace;
		return Window;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ChargeCarryRuleTest, "GSTNCombat.NP.ChargeHold.CarryRule", GSTN_NP_TEST_FLAGS)
bool FGSTN_ChargeCarryRuleTest::RunTest(const FString& Parameters)
{
	using namespace GSTNChargeCarryTests;
	const FGameplayTag Button = FGameplayTag::RequestGameplayTag(TEXT("Input.Button.Attack"), false);
	if (!Button.IsValid())
	{
		AddWarning(TEXT("Input.Button.Attack is not registered: skipped"));
		return true;
	}
	const FGSTN_CombatTimelineData H = MakeData(Button, 6);
	const FGSTN_CombatTimelineData V = MakeData(Button, 4);
	FGSTN_CombatTimelineData Plain;
	Plain.TotalFrames = 50;
	Plain.FirstActionableFrame = 42;

	// The option on: the hold frame maps onto the hold frame, the charge comes along
	const FGSTN_TimelineTrack_CancelWindow On = MakeWindow(true, 0);
	FGSTN_TimelineCarry Carry = FGSTN_CombatTimelineLogic::ComputeCarry(On, 6, 40, 20, &H, V);
	TestTrue(TEXT("option: carried"), Carry.bCarry);
	TestEqual(TEXT("H's hold frame 6 -> V's hold frame 4"), Carry.TimelineFrame, 4);
	TestEqual(TEXT("the charge comes along"), Carry.ChargeFrames, 20);
	// Before the hold: shifted by the same difference, never below 0
	TestEqual(TEXT("frame 3 of H -> frame 1 of V"), FGSTN_CombatTimelineLogic::ComputeCarry(On, 3, 3, 0, &H, V).TimelineFrame, 1);
	TestEqual(TEXT("frame 1 of H -> frame 0 of V (clamped)"), FGSTN_CombatTimelineLogic::ComputeCarry(On, 1, 1, 0, &H, V).TimelineFrame, 0);
	// Never further on than the old move went (V -> H: hold 4 -> 6 would be frame 6 out of frame 4)
	TestEqual(TEXT("clamped to the old frame"), FGSTN_CombatTimelineLogic::ComputeCarry(On, 4, 10, 5, &V, H).TimelineFrame, 4);
	// No hold on one side: the frame as it is, no charge without a hold on the new move
	TestEqual(TEXT("no hold on the old move: the same frame"), FGSTN_CombatTimelineLogic::ComputeCarry(On, 3, 3, 0, &Plain, V).TimelineFrame, 3);
	TestEqual(TEXT("no hold on the new move: no charge"), FGSTN_CombatTimelineLogic::ComputeCarry(On, 6, 20, 14, &H, Plain).ChargeFrames, 0);
	// The cap of the new move
	TestEqual(TEXT("charge capped at MaxHoldFrames"), FGSTN_CombatTimelineLogic::ComputeCarry(On, 6, 80, 70, &H, V).ChargeFrames, 60);
	// The start tick of the old move carries nothing (frame 0)
	TestFalse(TEXT("frame 0: nothing to carry"), FGSTN_CombatTimelineLogic::ComputeCarry(On, 0, 0, 0, &H, V).bCarry);

	// The option off: only the grace carries
	const FGSTN_TimelineTrack_CancelWindow Grace = MakeWindow(false, 12);
	Carry = FGSTN_CombatTimelineLogic::ComputeCarry(Grace, 6, 12, 6, &H, V);
	TestTrue(TEXT("inside the grace: carried"), Carry.bCarry);
	TestEqual(TEXT("inside the grace: the charge"), Carry.ChargeFrames, 6);
	Carry = FGSTN_CombatTimelineLogic::ComputeCarry(Grace, 6, 13, 7, &H, V);
	TestFalse(TEXT("past the grace: the new move starts from 0"), Carry.bCarry);
	TestEqual(TEXT("past the grace: no charge"), Carry.ChargeFrames, 0);
	TestFalse(TEXT("no option, no grace: nothing"), FGSTN_CombatTimelineLogic::ComputeCarry(MakeWindow(false, 0), 6, 1, 0, &H, V).bCarry);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ChargeCarryClockTest, "GSTNCombat.NP.ChargeHold.CarryClock", GSTN_NP_TEST_FLAGS)
bool FGSTN_ChargeCarryClockTest::RunTest(const FString& Parameters)
{
	using namespace GSTNChargeCarryTests;
	const FGameplayTag Button = FGameplayTag::RequestGameplayTag(TEXT("Input.Button.Attack"), false);
	if (!Button.IsValid())
	{
		AddWarning(TEXT("Input.Button.Attack is not registered: skipped"));
		return true;
	}
	const FGSTN_ButtonMap Buttons(TArray<FGameplayTag>{ Button });
	const FGSTN_CombatTimelineData V = MakeData(Button, 4);
	FGSTN_CombatSyncCore Core;
	FGSTN_TimelineOutput Output;
	Output.Reserve(V);
	FGSTN_TrackHookEnvironment Environment;
	Environment.Buttons = &Buttons;

	auto AppendInput = [&Core](int32 InputFrame, bool bHeld, bool bPressed)
	{
		FGSTN_InputSample Sample;
		Sample.Frame = InputFrame;
		Sample.Held = bHeld ? 1u : 0u;
		Sample.Pressed = bPressed ? 1u : 0u;
		Core.Input.History.Append(Sample);
	};

	// The button went down before the switch (the special that started H) and is still held
	AppendInput(90, true, true);
	for (int32 InputFrame = 91; InputFrame <= 100; ++InputFrame)
	{
		AppendInput(InputFrame, true, false);
	}
	FGSTN_TimelineCarry Carry;
	Carry.bCarry = true;
	Carry.TimelineFrame = 4;
	Carry.ChargeFrames = 10;
	FGSTN_CombatTimelineLogic::Start(Core, 100, 3, EGSTN_ActivationSource::Command);
	FGSTN_CombatTimelineLogic::ApplyCarry(Core, Carry);
	FGSTN_CombatTimelineLogic::EvaluateStart(Core, 100, V, 0, Output, &Environment);
	TestEqual(TEXT("the start frame stays this frame (the ability starts on it)"), Core.TimelineStartFrame, 100);
	TestEqual(TEXT("begins on the carried frame"), Output.Frame, 4);
	TestEqual(TEXT("keeps the carried charge"), static_cast<int32>(Core.ChargeFrames), 10);

	int32 Frame = 100;
	int32 Stalls = 0;
	for (int32 Tick = 0; Tick < 80; ++Tick)
	{
		++Frame;
		Core.Requests.PruneBefore(Frame);
		FGSTN_CombatTimelineLogic::AdvanceClock(Core, Frame, &V, 0, true, Output, false, nullptr, &Environment);
		AppendInput(Frame, true, false);
		if (!Output.bChargeHoldStall)
		{
			break;
		}
		++Stalls;
		TestEqual(TEXT("stands on the hold frame"), Output.Frame, 4);
	}
	TestEqual(TEXT("holds only the charge left (60 - 10)"), Stalls, 50);
	TestEqual(TEXT("ends fully charged"), static_cast<int32>(Core.ChargeFrames), 60);
	TestEqual(TEXT("then the startup plays on"), Output.Frame, 5);
	return true;
}

#endif
