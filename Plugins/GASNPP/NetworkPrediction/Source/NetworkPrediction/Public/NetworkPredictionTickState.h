// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once
#include "NetworkPredictionBuffer.h"
#include "NetworkPredictionDeltaSerializationData.h"
#include "NetworkPredictionSimClock.h"


// TimeStep info that is passed into SimulationTick
struct FNetSimTimeStep
{
	// The delta time step for this tick
	int32 StepMS;

	// How much simulation time has ran up until this point. This is "Server time", e.g, everyone agrees on this time and it can
	// be used for timers/cooldowns etc in the simulation code. It can be stored in sync/aux state and reconciles pred vs authority.
	// This will be 0 the first time ::SimulationTick runs (globally for fix tick, local tick and per-sim for remote independent sims)
	int32 TotalSimulationTime;

	// The Simulation Frame number we are computing in this tick, E.g, the output frame.
	// This is the global, everyone agrees-upon frame number. E.g, the "server frame" number.	
	// This will be 1 the first time ::SimulationTick runs. (0 is the starting input and is not generated in a Tick)
	// (globally for fix tick, local tick and per-sim for remote independent sims)
	int32 Frame;

	// Lag compensation Time, This is the simulation time the client simulated proxies were rendered
	// sent by the client along with its simulations input commands and used by both client and server.
	// NOTE : for client this Lag Compensation Time and time when enemies are rendered are equal, when not resimulating.
	// Server Clamps the total duration it rewinds enemies based on Lag Compensation project setting.
	// however client should not clamp it (max is buffer duration time) when resimulating.
	// to ensure we get same targeting results server did during re-simulations.
	bool IsResimulating = false;
	
	float InterpolationTimeMS = 0.f;

	// GAS-NPP fork (exact fixed tick rate): StepMS and TotalSimulationTime are integer ms stamps derived from the frame
	// (NetworkPredictionSimClock.h). At a rate whose step is not a whole ms (60 Hz) StepMS alternates (16, 17, 17) so ms sums stay
	// exact; anything that integrates motion or scales by elapsed time per tick must use StepSeconds / StepMSExact instead.
	// Independent (variable) tick fills these from its integer ms step, so they are always valid.

	// Exact step in seconds (1 / Hz for the fixed tick)
	double StepSeconds = 0.0;

	// Exact step in ms (16.666.. at 60 Hz)
	float StepMSExact = 0.f;

	// Start time of this tick in microseconds, exact (< 1 us) at any frame
	int64 TotalSimulationTimeUS = 0;

	// Fixed tick rate in milli-Hz the times were derived from; 0 for the independent (variable) tick
	int32 RateMilliHz = 0;

	FNetSimTimeStep(int32 InStepMS, int32 InTotalSimulationTime, int32 InFrame)
		: StepMS(InStepMS)
		, TotalSimulationTime(InTotalSimulationTime)
		, Frame(InFrame)
		, StepSeconds((double)InStepMS / 1000.0)
		, StepMSExact((float)InStepMS)
		, TotalSimulationTimeUS((int64)InTotalSimulationTime * 1000)
	{
	}

	// Fixed tick step for output frame InFrame, all times derived from the start frame InFrame - 1
	static FNetSimTimeStep MakeFixed(int32 InFrame, int32 RateMilliHz)
	{
		const int32 StartFrame = InFrame - 1;
		FNetSimTimeStep Step(FNetworkPredictionSimClock::FrameStepMS(StartFrame, RateMilliHz), FNetworkPredictionSimClock::FrameToMS(StartFrame, RateMilliHz), InFrame);
		Step.StepSeconds = FNetworkPredictionSimClock::StepSeconds(RateMilliHz);
		Step.StepMSExact = (float)FNetworkPredictionSimClock::StepMSExact(RateMilliHz);
		Step.TotalSimulationTimeUS = FNetworkPredictionSimClock::FrameToUS(StartFrame, RateMilliHz);
		Step.RateMilliHz = RateMilliHz;
		return Step;
	}
};

// Data that is needed to tick the internal ticking services but is not passed to the user code
struct FServiceTimeStep
{
	// The local frame number, this is what should be used when mapping to local frame buffers for storage
	int32 LocalInputFrame;
	int32 LocalOutputFrame;

	// Ending total sim time, needed for Cue dispatching
	int32 EndTotalSimulationTime;
};


//Delta Serialization Acked Frames



// ---------------------------------------------------------------------------
// (Global) Tick state for fixed tick services
//
// Notes about Fix Ticking in NetworkPrediction:
//	1. FixedTick mode will accumulate real time and run 0-N Sim frames per engine frame.
//	2. GAS-NPP fork (exact fixed tick rate): the sim clock is the frame number; every sim time is derived from it with
//	   FNetworkPredictionSimClock (never accumulated), so 60 Hz keeps exact seconds and every machine computes the same stamps.
//	   The real time accumulator is double and only paces local ticking; peers line up on frame numbers (Offset) and time dilation.
//
//
// ---------------------------------------------------------------------------
struct FFixedTickState
{
	// Fixed tick rate in milli-Hz (60000 = 60 Hz, 62500 = 62.5 Hz). The source of every fixed tick time below.
	int32 FixedTickRateMilliHz = 30000;

	// Nominal step rounded to whole ms, for logs, heuristics and buffer sizing only. Never multiply it by a frame number:
	// use FrameToMS / FrameToUS. Sims get their step from FNetSimTimeStep (StepSeconds).
	int32 FixedStepMS = 33;

	// Exact step in seconds (1 / Hz)
	double FixedStepSeconds = 1.0 / 30.0;

	// Realtime steps. That is, one of these = one fixed step in simulation time (exact ms, 16.666.. at 60 Hz).
	double FixedStepRealTimeMS = 1000.0 / 30.0;

	// Next frame to be ticked (used as input to generated PendingFrame+1)
	int32 PendingFrame=0;

	// Latest confirmed local frame number. Anything at or before this frame is "set in stone"
	int32 ConfirmedFrame=INDEX_NONE;
	
	// Maps ForwardPredicted authority frames to local frame.
	// E.g, server says "I processed your frame 1 on my frame 101" client calcs Offset as 100.
	// "LocalFrame" = "ServerFrame" - Offset. 
	int32 Offset=0;

	int32 LastOffset = 0;

	// Accumulates raw delta time into our fixed steps (double: a float loses sub-ms precision in long sessions)
	double UnspentTimeMS = 0.0;

	struct FInterpolationState
	{
		double AccumulatedTimeMS = 0.0; // accumulated real time
		int32 LatestRecvFrameAP = INDEX_NONE;	// Latest server frame we received, set by the AP
		int32 LatestRecvFrameSP = INDEX_NONE;	// Latest server frame we received, set by the SP
		int32 ToFrame = INDEX_NONE;	// Where we are interpolating to (ToFrame-1 -> ToFrame. Both should be valid at all times for anyone interpolating)
		float PCT = 0.f;

		int32 InterpolatedTimeMS = 0;
	};

	FInterpolationState Interpolation;

	struct FTimeDilationState
	{
		float TimeDilation = 1.f; 
		double FixedStepDilatedTimeMS = 1000.0 / 30.0;
	};

	FTimeDilationState TimeDilationState;

	/**
	 * GAS-NPP fork (render decoupling, 2026-11-28): how far this rendered frame is past the latest fixed tick, 0..1 of one step: the real time
	 * the accumulator holds over the real time one step consumes (the dilated step, the one the tick loop subtracts). Fixed tick smoothing
	 * blends the last two ticks by it, and any presentation that draws between two ticks (projectiles) uses the same value, so everything on
	 * screen sits at the same time. The int FixedStepMS is not the consumed step when time dilation (client catch-up) is active
	 */
	float GetPresentationAlpha() const
	{
		// Computed in double whatever the field types (the 60 Hz thread makes them double)
		const double DilatedMS = static_cast<double>(TimeDilationState.FixedStepDilatedTimeMS);
		const double StepRealMS = DilatedMS > UE_KINDA_SMALL_NUMBER ? DilatedMS : static_cast<double>(FixedStepMS);
		return StepRealMS > UE_KINDA_SMALL_NUMBER ? static_cast<float>(FMath::Clamp(static_cast<double>(UnspentTimeMS) / StepRealMS, 0.0, 1.0)) : 1.f;
	}

	FNetSimTimeStep GetNextTimeStep() const
	{
		return FNetSimTimeStep::MakeFixed(PendingFrame+1 + Offset, FixedTickRateMilliHz);
	}

	FServiceTimeStep GetNextServiceTimeStep() const
	{
		return FServiceTimeStep{PendingFrame, PendingFrame+1, FrameToMS(PendingFrame+Offset+1)};
	}

	int32 GetTotalSimTimeMS() const
	{
		return FrameToMS(PendingFrame+Offset);
	}

	// Start time of server frame ServerFrame in ms (the stamp history, cues and lag comp use)
	int32 FrameToMS(int32 ServerFrame) const
	{
		return FNetworkPredictionSimClock::FrameToMS(ServerFrame, FixedTickRateMilliHz);
	}

	// Start time of server frame ServerFrame in microseconds
	int64 FrameToUS(int32 ServerFrame) const
	{
		return FNetworkPredictionSimClock::FrameToUS(ServerFrame, FixedTickRateMilliHz);
	}

	// Fractional server frames covered by TimeMS
	double MSToFrames(double TimeMS) const
	{
		return FNetworkPredictionSimClock::MSToFrames(TimeMS, FixedTickRateMilliHz);
	}

	//Delta Serialization
	// ToDo : Get these out of tick state and make them variables in the manager.
	// and bind to them appropriate NetSend And NetRcv functions
	
	//Server Only Data
	FServerAckedFrames ServerAckedFrames;
	// Client Only Data
	FAckedFrames LocalAckedFrames;
};

// Variable tick state tracking for independent tick services
struct FVariableTickState
{
	struct FFrame
	{
		int32 DeltaMS=0;
		int32 TotalMS=0;
	};

	TNetworkPredictionBuffer<FFrame> Frames;

	FVariableTickState() : Frames(64) { }

	int32 PendingFrame = 0;
	int32 ConfirmedFrame = INDEX_NONE;

	float UnspentTimeMS = 0.f;

	struct FInterpolationState
	{
		float fTimeMS = 0.f;
		int32 LatestRecvTimeMS = 0;
	};

	FInterpolationState Interpolation;

	FNetSimTimeStep GetNextTimeStep() const
	{
		return GetNextTimeStep(Frames[PendingFrame]);
	}

	FNetSimTimeStep GetNextTimeStep(const FFrame& PendingFrameData) const
	{
		return FNetSimTimeStep{PendingFrameData.DeltaMS, PendingFrameData.TotalMS, PendingFrame+1};
	}

	FServiceTimeStep GetNextServiceTimeStep(const FFrame& PendingFrameData) const
	{
		return FServiceTimeStep{PendingFrame, PendingFrame+1, PendingFrameData.TotalMS + PendingFrameData.DeltaMS};
	}
	
};
