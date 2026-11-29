// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

// ---------------------------------------------------------------------------
// GAS-NPP fork (exact fixed tick rate, 2026-11-28)
//
// The fixed tick clock is the frame number. Every fixed tick time is derived from it, never accumulated, so a rate whose step is
// not a whole number of milliseconds (60 Hz = 16.666.. ms) keeps exact real seconds on every machine and nobody drifts:
//
//		TimeUS(F) = floor(F * 1e9 / RateMilliHz)		(int64 microseconds, error < 1 us at any frame)
//		TimeMS(F) = floor(TimeUS(F) / 1000)			(the int32 ms stamps NP has always used: history, cues, lag comp)
//		StepMS(F) = TimeMS(F + 1) - TimeMS(F)			(16, 17, 17, 16, 17, 17... at 60 Hz; sums telescope to the exact time)
//		StepSeconds = 1 / Hz							(constant: what simulations integrate with)
//
// The rate is held in milli-Hz so 62.5 Hz stays exact (62500, 16 ms per frame, every stamp identical to the old int ms clock).
// Pure integer math on the frame number: the same bits on every machine, and a rollback re-derives the same times.
// Never multiply a frame number by a step in ms: use FrameToMS / FrameToUS.
// ---------------------------------------------------------------------------
struct FNetworkPredictionSimClock
{
	// 1e6 microseconds per second, times 1000 because the rate is in milli-Hz
	static constexpr int64 RateScale = 1000000000;

	static int32 RateToMilliHz(double RateHz)
	{
		return FMath::Max(1, (int32)FMath::RoundToInt64(RateHz * 1000.0));
	}

	static int64 FloorDiv(int64 Num, int64 Den)
	{
		const int64 Q = Num / Den;
		return ((Num % Den) != 0 && ((Num < 0) != (Den < 0))) ? Q - 1 : Q;
	}

	/** Start time of frame Frame in microseconds (frame 0 = 0) */
	static int64 FrameToUS(int32 Frame, int32 RateMilliHz)
	{
		return FloorDiv((int64)Frame * RateScale, (int64)RateMilliHz);
	}

	/** Start time of frame Frame in ms, the stamp NP stores and replicates */
	static int32 FrameToMS(int32 Frame, int32 RateMilliHz)
	{
		return (int32)FloorDiv(FrameToUS(Frame, RateMilliHz), 1000);
	}

	/** Integer ms between the stamps of Frame and Frame + 1. Only for ms bookkeeping (timers that add steps); motion uses StepSeconds */
	static int32 FrameStepMS(int32 Frame, int32 RateMilliHz)
	{
		return FrameToMS(Frame + 1, RateMilliHz) - FrameToMS(Frame, RateMilliHz);
	}

	/** Exact step in seconds (1 / Hz) */
	static double StepSeconds(int32 RateMilliHz)
	{
		return 1000.0 / (double)RateMilliHz;
	}

	/** Exact step in ms (1000 / Hz), e.g. 16.666.. at 60 Hz */
	static double StepMSExact(int32 RateMilliHz)
	{
		return 1000000.0 / (double)RateMilliHz;
	}

	/** Frames (fractional) that TimeMS covers: the inverse of FrameToMS up to the sub-ms floor */
	static double MSToFrames(double TimeMS, int32 RateMilliHz)
	{
		return TimeMS * (double)RateMilliHz / 1000000.0;
	}

	/** Frame whose stamp is nearest to TimeMS */
	static int32 MSToNearestFrame(double TimeMS, int32 RateMilliHz)
	{
		return FMath::RoundToInt32(MSToFrames(TimeMS, RateMilliHz));
	}
};
