// Air Momentum track (owner 2026-12-04: air control, acceleration, inertia, momentum carry and gravity during aerial attacks, charge and release
// apart) and the run start curve that replaced the start stamp, pure.

#include "Jump/GSTN_JumpLogic.h"
#include "Movement/GSTN_RunStageTypes.h"
#include "Tests/GSTN_CombatTestUtils.h"
#include "Timeline/GSTN_AirMomentumTrack.h"
#include "Timeline/GSTN_TimelineUtils.h"
#include "Timeline/GSTN_TimelineValidation.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNAirMomentumTrackTests
{
	constexpr int32 HoldFrame = 5;

	FGSTN_TimelineTrack_AirMomentum MakeTrack(int32 Start, int32 End, EGSTN_AirMomentumChargeFilter When)
	{
		FGSTN_TimelineTrack_AirMomentum Track;
		Track.StartFrame = Start;
		Track.EndFrame = End;
		Track.When = When;
		return Track;
	}

	/**
	 * An aerial of 30 frames with a Charge Hold on frame 5 (track 1) and two Air Momentum tracks: the charge (track 2, [5, 6), WhileCharging: floaty,
	 * drift frozen on entry) and the attack after the release (track 3, [6, 20): snappier steering, momentum kept at half)
	 */
	FGSTN_CombatTimelineData MakeAerial()
	{
		FGSTN_CombatTimelineData Data;
		Data.TotalFrames = 30;
		Data.FirstActionableFrame = 26;
		FGSTN_TimelineTrack_Hitbox Hitbox;
		Hitbox.StartFrame = 10;
		Hitbox.EndFrame = 13;
		Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_Hitbox>(Hitbox));
		Data = UGSTN_TimelineUtils::SetChargeHoldTrack(Data, HoldFrame, FGameplayTag(), TEXT("Combat.Attack"), 60);

		FGSTN_TimelineTrack_AirMomentum Charge = MakeTrack(HoldFrame, HoldFrame + 1, EGSTN_AirMomentumChargeFilter::WhileCharging);
		Charge.GravityScale = 0.25f;
		Charge.MaxFallSpeedScale = 0.5f;
		Charge.AirControlScale = 2.f;
		Charge.EntryMomentumScale = 0.f;
		Charge.EntryVerticalMomentumScale = 0.f;
		Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_AirMomentum>(Charge));

		FGSTN_TimelineTrack_AirMomentum Release = MakeTrack(HoldFrame + 1, 20, EGSTN_AirMomentumChargeFilter::Always);
		Release.AccelerationScale = 1.5f;
		Release.BrakeScale = 2.f;
		Release.TopSpeedScale = 0.8f;
		Release.NeutralDecelerationScale = 0.5f;
		Release.EntryMomentumScale = 0.5f;
		Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_AirMomentum>(Release));
		return Data;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_AirMomentumTrackResolveTest, "GSTNCombat.Core.AirMomentumTrack.Resolve", GSTN_CORE_TEST_FLAGS)
bool FGSTN_AirMomentumTrackResolveTest::RunTest(const FString& Parameters)
{
	using namespace GSTNAirMomentumTrackTests;
	const FGSTN_CombatTimelineData Data = MakeAerial();

	// Before the windows, and outside a move: neutral
	TestTrue(TEXT("startup frame: neutral"), FGSTN_AirMomentumTrackLogic::Resolve(Data, 2, 0).IsNeutral());
	TestTrue(TEXT("no frame: neutral"), FGSTN_AirMomentumTrackLogic::Resolve(Data, INDEX_NONE, 0).IsNeutral());

	// The charge: on the hold frame with at least one stalled tick
	TestFalse(TEXT("hold frame reached, not stalled yet: not charging"), FGSTN_AirMomentumTrackLogic::IsCharging(Data, HoldFrame, 0));
	TestTrue(TEXT("stalled on the hold frame: charging"), FGSTN_AirMomentumTrackLogic::IsCharging(Data, HoldFrame, 3));
	TestFalse(TEXT("past the hold frame: released"), FGSTN_AirMomentumTrackLogic::IsCharging(Data, HoldFrame + 1, 3));

	const FGSTN_AirMoveModifier Tap = FGSTN_AirMomentumTrackLogic::Resolve(Data, HoldFrame, 0);
	TestTrue(TEXT("a tap through the hold frame: the charge track stays off"), Tap.IsNeutral());

	const FGSTN_AirMoveModifier Charging = FGSTN_AirMomentumTrackLogic::Resolve(Data, HoldFrame, 4);
	TestEqual(TEXT("charge gravity"), Charging.Gravity, 0.25f, 1e-5f);
	TestEqual(TEXT("charge fall cap"), Charging.MaxFallSpeed, 0.5f, 1e-5f);
	TestEqual(TEXT("charge control"), Charging.AirControl, 2.f, 1e-5f);
	TestEqual(TEXT("charge track live"), static_cast<int32>(Charging.LiveMask), static_cast<int32>(FGSTN_AirMomentumTrackLogic::TrackBit(2)));
	float Vertical = 1.f;
	TestEqual(TEXT("charge entry: drift frozen"), FGSTN_AirMomentumTrackLogic::GetEntryScale(Data, Charging.LiveMask, &Vertical), 0.f, 1e-5f);
	TestEqual(TEXT("charge entry: vertical frozen"), Vertical, 0.f, 1e-5f);

	const FGSTN_AirMoveModifier Released = FGSTN_AirMomentumTrackLogic::Resolve(Data, HoldFrame + 1, 4);
	TestEqual(TEXT("release: gravity back to the kit's"), Released.Gravity, 1.f, 1e-5f);
	TestEqual(TEXT("release acceleration"), Released.Acceleration, 1.5f, 1e-5f);
	TestEqual(TEXT("release track live"), static_cast<int32>(Released.LiveMask), static_cast<int32>(FGSTN_AirMomentumTrackLogic::TrackBit(3)));
	TestEqual(TEXT("release entry: half the drift"), FGSTN_AirMomentumTrackLogic::GetEntryScale(Data, Released.LiveMask), 0.5f, 1e-5f);
	TestTrue(TEXT("after the window: neutral"), FGSTN_AirMomentumTrackLogic::Resolve(Data, 20, 4).IsNeutral());

	// Overlapping live windows multiply
	FGSTN_CombatTimelineData Both = Data;
	FGSTN_TimelineTrack_AirMomentum Extra = MakeTrack(8, 12, EGSTN_AirMomentumChargeFilter::NotCharging);
	Extra.AccelerationScale = 2.f;
	Both.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_AirMomentum>(Extra));
	const FGSTN_AirMoveModifier Overlap = FGSTN_AirMomentumTrackLogic::Resolve(Both, 9, 4);
	TestEqual(TEXT("overlap multiplies"), Overlap.Acceleration, 3.f, 1e-5f);
	TestEqual(TEXT("both bits"), static_cast<int32>(Overlap.LiveMask), static_cast<int32>(FGSTN_AirMomentumTrackLogic::TrackBit(3) | FGSTN_AirMomentumTrackLogic::TrackBit(4)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_AirMomentumTrackApplyTest, "GSTNCombat.Core.AirMomentumTrack.Apply", GSTN_CORE_TEST_FLAGS)
bool FGSTN_AirMomentumTrackApplyTest::RunTest(const FString& Parameters)
{
	FGSTN_AirMomentumTuning Kit;
	FGSTN_AirMoveModifier Modifier;
	Modifier.Acceleration = 2.f;
	Modifier.Brake = 0.5f;
	Modifier.NeutralDeceleration = 0.25f;
	const FGSTN_AirMomentumTuning Scaled = FGSTN_AirMomentumTrackLogic::ApplyToTuning(Kit, Modifier);
	TestEqual(TEXT("acceleration"), Scaled.AirAcceleration, Kit.AirAcceleration * 2.f, 1e-3f);
	TestEqual(TEXT("side acceleration"), Scaled.AirAccelerationSide, Kit.AirAccelerationSide * 2.f, 1e-3f);
	TestEqual(TEXT("brake"), Scaled.AirBrake, Kit.AirBrake * 0.5f, 1e-3f);
	TestEqual(TEXT("inertia, high friction"), Scaled.HighFrictionNeutralDeceleration, Kit.HighFrictionNeutralDeceleration * 0.25f, 1e-3f);
	TestEqual(TEXT("inertia, carry"), Scaled.CarryNeutralDeceleration, Kit.CarryNeutralDeceleration * 0.25f, 1e-3f);
	TestEqual(TEXT("the external push is never touched"), Scaled.ExternalDeceleration, Kit.ExternalDeceleration, 1e-3f);

	// Lower inertia keeps more of a neutral-stick drift over one frame
	FGSTN_AirMomentumInput Input;
	Input.Velocity = FVector(450.0, 0.0, 0.0);
	Input.TopSpeed = 450.f;
	const double KitDrift = FGSTN_AirMomentumLogic::Step(Kit, Input).Velocity.X;
	const double CarryDrift = FGSTN_AirMomentumLogic::Step(Scaled, Input).Velocity.X;
	TestTrue(TEXT("lower neutral deceleration: the drift carries"), CarryDrift > KitDrift);

	// The entry scale acts on the player's drift only
	const FVector Velocity(300.0, 100.0, 0.0);
	const FVector External(200.0, 0.0, 0.0);
	const FVector Entered = FGSTN_AirMomentumTrackLogic::ApplyEntryScale(Velocity, External, 0.f);
	TestTrue(TEXT("entry 0: only the external push is left"), Entered.Equals(External, 1e-3));
	TestTrue(TEXT("entry 1: unchanged"), FGSTN_AirMomentumTrackLogic::ApplyEntryScale(Velocity, External, 1.f).Equals(Velocity, 1e-3));

	// The jump gravity: the move's scale on top of the phase, and a lower terminal speed
	FGSTN_JumpParams Params;
	Params.FallGravityScale = 2.f;
	Params.MaxFallSpeed = 2000.f;
	FGSTN_JumpState State;
	State.Phase = EGSTN_JumpPhase::Falling;
	const double G = 980.0;
	const double Dt = 1.0 / 60.0;
	TestEqual(TEXT("kit fall gravity"), FGSTN_JumpLogic::LimitedGravityScale(State, Params, 0.0, G, Dt), 2.f, 1e-4f);
	TestEqual(TEXT("move gravity on top"), FGSTN_JumpLogic::LimitedGravityScale(State, Params, 0.0, G, Dt, 0.25f), 0.5f, 1e-4f);
	TestEqual(TEXT("under the halved cap: still accelerating"), FGSTN_JumpLogic::LimitedGravityScale(State, Params, 500.0, G, Dt, 1.f, 0.5f), 2.f, 1e-4f);
	TestEqual(TEXT("at the halved cap: no more speed"), FGSTN_JumpLogic::LimitedGravityScale(State, Params, 1000.0, G, Dt, 1.f, 0.5f), 0.f, 1e-4f);
	Params.MaxFallSpeed = 0.f;
	TestEqual(TEXT("no kit cap: the move's scale makes none"), FGSTN_JumpLogic::LimitedGravityScale(State, Params, 5000.0, G, Dt, 1.f, 0.5f), 2.f, 1e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_AirMomentumTrackValidateTest, "GSTNCombat.Core.AirMomentumTrack.Validate", GSTN_CORE_TEST_FLAGS)
bool FGSTN_AirMomentumTrackValidateTest::RunTest(const FString& Parameters)
{
	using namespace GSTNAirMomentumTrackTests;
	TArray<FString> Errors;
	FGSTN_AirMomentumTrackLogic::Validate(MakeAerial(), TEXT("ok"), Errors);
	TestEqual(TEXT("a charge filter with a Charge Hold is fine"), Errors.Num(), 0);

	Errors.Reset();
	FGSTN_CombatTimelineData NoCharge = UGSTN_TimelineUtils::RemoveChargeHoldTrack(MakeAerial());
	FGSTN_AirMomentumTrackLogic::Validate(NoCharge, TEXT("nocharge"), Errors);
	TestEqual(TEXT("the charge-only track without a Charge Hold is reported"), Errors.Num(), 1);

	TArray<FGSTN_TimelineMessage> Messages;
	FGSTN_TimelineValidation::Validate(NoCharge, FGSTN_TimelineValidation::MakeContext(NoCharge, 60.f), Messages);
	TestTrue(TEXT("the timeline validation carries it"), Messages.ContainsByPredicate([](const FGSTN_TimelineMessage& Message)
	{
		return !Message.bError && Message.Text.Contains(TEXT("Charge Hold"));
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_RunStartCurveTest, "GSTNCombat.Core.RunStages.StartCurve", GSTN_CORE_TEST_FLAGS)
bool FGSTN_RunStartCurveTest::RunTest(const FString& Parameters)
{
	// Owner 2026-12-04: the start stamp became a curve. The stamp is its flat special case: a converted profile runs the same frames
	auto Push = [](int32 Frame, float Speed, FVector Stick = FVector(1.0, 0.0, 0.0))
	{
		FGSTN_RunFrameInput Input;
		Input.Frame = Frame;
		Input.bGrounded = true;
		Input.GroundVelocity = FVector(Speed, 0.0, 0.0);
		Input.StickWorld = Stick;
		return Input;
	};
	auto Sequence = [&Push](const FGSTN_RunStagesTuning& Tuning, int32 Frames)
	{
		TArray<float> Out;
		FGSTN_RunStageState State;
		Out.Add(FGSTN_RunStageLogic::GetAccelerationRamp(Tuning, State));
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			FGSTN_RunStageLogic::Step(Tuning, Push(Frame, 1.f + Frame), State);
			Out.Add(FGSTN_RunStageLogic::GetAccelerationRamp(Tuning, State));
		}
		return Out;
	};

	FGSTN_RunStagesTuning Legacy = FGSTN_RunStagesTuning::MakeDefault();
	Legacy.StartStamp.Frames = 6;
	Legacy.StartStamp.AccelFraction = 0.1f;
	Legacy.Stages[0].AccelRampFrames = 5;
	Legacy.Stages[0].RampStartFraction = 0.3f;
	TestFalse(TEXT("legacy: no keys"), Legacy.StartStamp.UsesCurve());
	TestEqual(TEXT("legacy length"), Legacy.StartStamp.GetLength(), 6);

	FGSTN_RunStagesTuning Converted = Legacy;
	TestTrue(TEXT("converts"), Converted.StartStamp.ConvertLegacyToCurve());
	TestTrue(TEXT("now a curve"), Converted.StartStamp.UsesCurve());
	TestEqual(TEXT("legacy frames cleared"), Converted.StartStamp.Frames, 0);
	TestEqual(TEXT("same length"), Converted.StartStamp.GetLength(), 6);
	TestFalse(TEXT("converts once"), Converted.StartStamp.ConvertLegacyToCurve());

	const TArray<float> A = Sequence(Legacy, 16);
	const TArray<float> B = Sequence(Converted, 16);
	for (int32 Index = 0; Index < A.Num(); ++Index)
	{
		TestEqual(*FString::Printf(TEXT("frame %d: converted stamp = legacy stamp"), Index), B[Index], A[Index], 1e-5f);
	}

	// A drawn start: from in place to a kick over the stage's own, then the stage's full acceleration (no ramp after it)
	FGSTN_RunStagesTuning Drawn = Legacy;
	Drawn.StartStamp.Frames = 0;
	FRichCurve& Curve = Drawn.StartStamp.AccelerationCurve.EditorCurveData;
	Curve.SetKeyInterpMode(Curve.AddKey(0.f, 0.f), RCIM_Linear);
	Curve.SetKeyInterpMode(Curve.AddKey(4.f, 2.f), RCIM_Linear);
	Curve.SetKeyInterpMode(Curve.AddKey(8.f, 1.f), RCIM_Linear);
	Drawn.StartStamp.bStageRampAfter = false;
	TestEqual(TEXT("drawn length: frames 0..8"), Drawn.StartStamp.GetLength(), 9);
	const TArray<float> C = Sequence(Drawn, 12);
	TestEqual(TEXT("frame 0 of the push: the curve's start"), C[0], 0.f, 1e-5f);
	TestEqual(TEXT("frame 2: halfway up"), C[2], 1.f, 1e-5f);
	TestEqual(TEXT("frame 4: the kick"), C[4], 2.f, 1e-5f);
	TestEqual(TEXT("frame 8: the curve's end"), C[8], 1.f, 1e-5f);
	TestEqual(TEXT("after the curve: the stage's full acceleration, no ramp"), C[10], 1.f, 1e-5f);

	FGSTN_RunStageState Live;
	FGSTN_RunStageLogic::Step(Drawn, Push(0, 1.f), Live);
	TestTrue(TEXT("the curve is the stamp for the presentation"), FGSTN_RunStageLogic::IsStartStamp(Drawn, Live));
	return true;
}

#endif
