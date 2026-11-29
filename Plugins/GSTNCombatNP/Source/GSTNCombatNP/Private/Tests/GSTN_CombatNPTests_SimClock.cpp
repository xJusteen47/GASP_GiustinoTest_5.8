// Automation tests of the fork's fixed tick clock (exact 60 Hz, owner decision 2026-11-28 option A): every time is derived from the frame
// number, so a step that is not a whole ms never drifts, the ms stamps telescope, and 62.5 Hz gives the very stamps of the old int ms clock.
// No world: the clock is pure integer math.

#include "Misc/AutomationTest.h"
#include "NetworkPredictionSimClock.h"
#include "NetworkPredictionTickState.h"
#include "Sim/GSTN_SimRate.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_CLOCK_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_SimClockNoDriftTest, "GSTNCombat.NP.SimClock.NoDrift", GSTN_CLOCK_TEST_FLAGS)
bool FGSTN_SimClockNoDriftTest::RunTest(const FString& Parameters)
{
	constexpr int32 Rate = 60000;
	TestEqual(TEXT("60 Hz in milli-Hz"), FNetworkPredictionSimClock::RateToMilliHz(60.0), Rate);
	TestEqual(TEXT("62.5 Hz in milli-Hz"), FNetworkPredictionSimClock::RateToMilliHz(62.5), 62500);

	// Whole seconds land on whole seconds at any distance: a second, a minute, an hour, a day of play
	for (const int32 Seconds : { 1, 60, 3600, 86400 })
	{
		TestEqual(*FString::Printf(TEXT("%d s in us"), Seconds), FNetworkPredictionSimClock::FrameToUS(Seconds * 60, Rate), static_cast<int64>(Seconds) * 1000000);
		TestEqual(*FString::Printf(TEXT("%d s in ms"), Seconds), FNetworkPredictionSimClock::FrameToMS(Seconds * 60, Rate), Seconds * 1000);
	}

	// The error against the true time F / 60 s is below 1 us at every frame, and the whole ms steps add up to the stamps
	int64 SumStepsMS = 0;
	int32 WorstErrorNs = 0;
	for (int32 Frame = 0; Frame < 216000; ++Frame)
	{
		const int64 TrueNs = static_cast<int64>(Frame) * 1000000000 / 60;
		WorstErrorNs = FMath::Max(WorstErrorNs, static_cast<int32>(TrueNs - FNetworkPredictionSimClock::FrameToUS(Frame, Rate) * 1000));
		const int32 StepMS = FNetworkPredictionSimClock::FrameStepMS(Frame, Rate);
		if (StepMS != 16 && StepMS != 17)
		{
			AddError(FString::Printf(TEXT("frame %d: whole ms step %d, expected 16 or 17"), Frame, StepMS));
			break;
		}
		SumStepsMS += StepMS;
	}
	TestTrue(TEXT("every stamp is within 1 us of the true time"), WorstErrorNs < 1000);
	TestEqual(TEXT("an hour of whole ms steps adds up to exactly an hour"), SumStepsMS, static_cast<int64>(3600000));
	TestEqual(TEXT("the step in seconds is the project constant"), FNetworkPredictionSimClock::StepSeconds(Rate), FGSTN_SimRate::StepSeconds);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_SimClockOldRateTest, "GSTNCombat.NP.SimClock.SixtyTwoFiveUnchanged", GSTN_CLOCK_TEST_FLAGS)
bool FGSTN_SimClockOldRateTest::RunTest(const FString& Parameters)
{
	// At 62.5 Hz the clock is the old int ms clock: F * 16 ms, a 16 ms step every frame
	int32 Mismatch = 0;
	for (int32 Frame = -100; Frame < 100000; ++Frame)
	{
		Mismatch += FNetworkPredictionSimClock::FrameToMS(Frame, 62500) != Frame * 16 ? 1 : 0;
		Mismatch += FNetworkPredictionSimClock::FrameStepMS(Frame, 62500) != 16 ? 1 : 0;
	}
	TestEqual(TEXT("62.5 Hz stamps equal F * 16"), Mismatch, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_SimClockTimeStepTest, "GSTNCombat.NP.SimClock.FixedTimeStep", GSTN_CLOCK_TEST_FLAGS)
bool FGSTN_SimClockTimeStepTest::RunTest(const FString& Parameters)
{
	// The fixed tick state hands every simulation the frame-derived times: start stamp, whole ms step to the next stamp, exact step
	FFixedTickState State;
	State.FixedTickRateMilliHz = 60000;
	State.PendingFrame = 59;
	State.Offset = 0;
	const FNetSimTimeStep Step = State.GetNextTimeStep();
	TestEqual(TEXT("output frame"), Step.Frame, 60);
	TestEqual(TEXT("start stamp of frame 59"), Step.TotalSimulationTime, 983);
	TestEqual(TEXT("whole ms to the next stamp (1000)"), Step.StepMS, 17);
	TestEqual(TEXT("exact start in us"), Step.TotalSimulationTimeUS, static_cast<int64>(983333));
	TestEqual(TEXT("exact step in seconds"), Step.StepSeconds, 1.0 / 60.0);
	TestTrue(TEXT("exact step in ms"), FMath::IsNearlyEqual(Step.StepMSExact, 1000.f / 60.f, 1e-4f));
	TestEqual(TEXT("the rate travels with the step"), Step.RateMilliHz, 60000);
	TestEqual(TEXT("the service step ends on the stamp of frame 60"), State.GetNextServiceTimeStep().EndTotalSimulationTime, 1000);
	TestEqual(TEXT("sim time of the pending frame"), State.GetTotalSimTimeMS(), 983);

	// A forward-predicted offset shifts the server frame, the stamps follow it
	State.Offset = 3;
	TestEqual(TEXT("offset frame stamp"), State.GetTotalSimTimeMS(), 1033);

	// The independent tick keeps building steps from whole ms: the exact fields follow them
	const FNetSimTimeStep Variable(20, 400, 7);
	TestEqual(TEXT("variable step seconds"), Variable.StepSeconds, 0.02);
	TestEqual(TEXT("variable start us"), Variable.TotalSimulationTimeUS, static_cast<int64>(400000));
	TestEqual(TEXT("variable has no fixed rate"), Variable.RateMilliHz, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
