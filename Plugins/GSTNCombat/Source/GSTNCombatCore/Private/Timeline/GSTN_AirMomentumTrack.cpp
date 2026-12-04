// Pure combat logic (no GAS, no Network Prediction).

#include "Timeline/GSTN_AirMomentumTrack.h"

#include "Timeline/GSTN_ChargeHold.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_AirMomentumTrack)

bool FGSTN_AirMoveModifier::IsNeutral() const
{
	return AirControl == 1.f && Acceleration == 1.f && Brake == 1.f && TopSpeed == 1.f && NeutralDeceleration == 1.f && Gravity == 1.f
		&& MaxFallSpeed == 1.f && LiveMask == 0;
}

uint32 FGSTN_AirMomentumTrackLogic::TrackBit(int32 TrackIndex)
{
	return TrackIndex >= 0 && TrackIndex < 32 ? (1u << static_cast<uint32>(TrackIndex)) : 0u;
}

bool FGSTN_AirMomentumTrackLogic::IsCharging(const FGSTN_CombatTimelineData& Data, int32 Frame, int32 ChargeFrames)
{
	if (ChargeFrames <= 0 || Frame == INDEX_NONE)
	{
		return false;
	}
	const FGSTN_TimelineTrack_ChargeHold* Charge = FGSTN_ChargeHold::FindTrack(Data);
	return Charge && Frame <= Charge->StartFrame;
}

bool FGSTN_AirMomentumTrackLogic::IsLive(const FGSTN_TimelineTrack_AirMomentum& Track, int32 Frame, bool bCharging)
{
	if (!Track.Contains(Frame))
	{
		return false;
	}
	switch (Track.When)
	{
	case EGSTN_AirMomentumChargeFilter::WhileCharging:
		return bCharging;
	case EGSTN_AirMomentumChargeFilter::NotCharging:
		return !bCharging;
	case EGSTN_AirMomentumChargeFilter::Always:
	default:
		return true;
	}
}

FGSTN_AirMoveModifier FGSTN_AirMomentumTrackLogic::Resolve(const FGSTN_CombatTimelineData& Data, int32 Frame, int32 ChargeFrames)
{
	FGSTN_AirMoveModifier Out;
	if (Frame == INDEX_NONE)
	{
		return Out;
	}
	const bool bCharging = IsCharging(Data, Frame, ChargeFrames);
	for (int32 TrackIndex = 0; TrackIndex < Data.Tracks.Num(); ++TrackIndex)
	{
		const FGSTN_TimelineTrack_AirMomentum* Track = Data.Tracks[TrackIndex].GetPtr<FGSTN_TimelineTrack_AirMomentum>();
		if (!Track || !IsLive(*Track, Frame, bCharging))
		{
			continue;
		}
		Out.AirControl *= FMath::Max(Track->AirControlScale, 0.f);
		Out.Acceleration *= FMath::Max(Track->AccelerationScale, 0.f);
		Out.Brake *= FMath::Max(Track->BrakeScale, 0.f);
		Out.TopSpeed *= FMath::Max(Track->TopSpeedScale, 0.f);
		Out.NeutralDeceleration *= FMath::Max(Track->NeutralDecelerationScale, 0.f);
		Out.Gravity *= FMath::Max(Track->GravityScale, 0.f);
		Out.MaxFallSpeed *= FMath::Max(Track->MaxFallSpeedScale, 0.f);
		Out.LiveMask |= TrackBit(TrackIndex);
	}
	return Out;
}

float FGSTN_AirMomentumTrackLogic::GetEntryScale(const FGSTN_CombatTimelineData& Data, uint32 Mask, float* OutVertical)
{
	float Scale = 1.f;
	float Vertical = 1.f;
	for (int32 TrackIndex = 0; TrackIndex < Data.Tracks.Num() && TrackIndex < 32; ++TrackIndex)
	{
		if ((Mask & TrackBit(TrackIndex)) == 0)
		{
			continue;
		}
		if (const FGSTN_TimelineTrack_AirMomentum* Track = Data.Tracks[TrackIndex].GetPtr<FGSTN_TimelineTrack_AirMomentum>())
		{
			Scale *= FMath::Max(Track->EntryMomentumScale, 0.f);
			Vertical *= FMath::Max(Track->EntryVerticalMomentumScale, 0.f);
		}
	}
	if (OutVertical)
	{
		*OutVertical = Vertical;
	}
	return Scale;
}

FGSTN_AirMomentumTuning FGSTN_AirMomentumTrackLogic::ApplyToTuning(const FGSTN_AirMomentumTuning& Tuning, const FGSTN_AirMoveModifier& Modifier)
{
	FGSTN_AirMomentumTuning Out = Tuning;
	Out.AirAcceleration *= Modifier.Acceleration;
	Out.AirAccelerationSide *= Modifier.Acceleration;
	Out.AirBrake *= Modifier.Brake;
	Out.HighFrictionNeutralDeceleration *= Modifier.NeutralDeceleration;
	Out.CarryNeutralDeceleration *= Modifier.NeutralDeceleration;
	return Out;
}

FVector FGSTN_AirMomentumTrackLogic::ApplyEntryScale(const FVector& Velocity, const FVector& External, float Scale)
{
	return External + (Velocity - External) * static_cast<double>(FMath::Max(Scale, 0.f));
}

void FGSTN_AirMomentumTrackLogic::Validate(const FGSTN_CombatTimelineData& Data, const FString& Label, TArray<FString>& OutErrors)
{
	const bool bHasCharge = FGSTN_ChargeHold::FindTrack(Data) != nullptr;
	for (int32 TrackIndex = 0; TrackIndex < Data.Tracks.Num(); ++TrackIndex)
	{
		const FGSTN_TimelineTrack_AirMomentum* Track = Data.Tracks[TrackIndex].GetPtr<FGSTN_TimelineTrack_AirMomentum>();
		if (!Track)
		{
			continue;
		}
		if (Track->When != EGSTN_AirMomentumChargeFilter::Always && !bHasCharge)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Air Momentum track %d filters on the charge but the timeline has no Charge Hold track"), *Label, TrackIndex));
		}
		if (TrackIndex >= 32 && (Track->EntryMomentumScale != 1.f || Track->EntryVerticalMomentumScale != 1.f))
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Air Momentum track %d is past index 31: its Entry Momentum Scale never applies"), *Label, TrackIndex));
		}
	}
}
