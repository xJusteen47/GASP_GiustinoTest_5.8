// The rollback simulation's fixed tick rate, for code that cannot read it from the Network Prediction manager.

#pragma once

#include "CoreMinimal.h"

/**
 * The fixed tick rate of the simulation: exactly 60 Hz (owner decision 2026-11-28, option A). Move data is authored in frames of this
 * tick, speeds and accelerations per second.
 *
 * The rate lives in Config/DefaultNetworkPrediction.ini (FixedTickFrameRate) and the NP fork turns it into the clock: frame F starts at
 * floor(F * 1e6 / Hz) us, derived from the frame and never accumulated, so 1/60 s steps carry no rounding drift on any machine
 * (Plugins/GASNPP/NetworkPrediction/.../NetworkPredictionSimClock.h). Inside a simulation tick read the step from the time step
 * (FNetSimTimeStep::StepSeconds, FMoverTimeStep::StepMs) or the manager (FFixedTickState::FixedStepSeconds); this header is for pure code
 * with no time step at hand (Core math defaults, frame <-> seconds conversions of tuning, presentation that converts frames to seconds).
 * The test GSTNCombat.Editor.Settings.TickRateFromNetworkPrediction fails if the config and this constant disagree.
 *
 * Never write 0.016, 16 ms or 62.5 for the step: that was the old 62.5 Hz rate, picked only because the fork used to count whole ms.
 */
struct FGSTN_SimRate
{
	/** Ticks per second */
	static constexpr int32 Hz = 60;

	/** The rate in milli-Hz, the unit the fork's clock and FGSTN_LagCompTime take */
	static constexpr int32 MilliHz = Hz * 1000;

	/** Seconds per tick: the same double the fork's clock gives (1000.0 / MilliHz) */
	static constexpr double StepSeconds = 1000.0 / MilliHz;

	/** Seconds per tick as float, for float-typed math */
	static constexpr float StepSecondsF = static_cast<float>(StepSeconds);

	/** Exact milliseconds per tick (16.666..) */
	static constexpr double StepMs = 1000000.0 / MilliHz;

	/** Seconds that Frames ticks last */
	static constexpr double FramesToSeconds(double Frames) { return Frames * StepSeconds; }

	/** Ticks (rounded to the nearest) that Seconds last */
	static int32 SecondsToFrames(double Seconds) { return FMath::RoundToInt32(Seconds * Hz); }
};
