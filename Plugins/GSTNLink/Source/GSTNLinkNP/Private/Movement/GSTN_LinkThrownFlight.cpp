// Links, Network Prediction half: the flight of a thrown body (owner 2026-12-01, option A "the body follows the throw").

#include "Movement/GSTN_LinkThrownFlight.h"

#include "AbilitySystemComponent.h"
#include "MoverComponent.h"
#include "MoverDataModelTypes.h"
#include "MoverSimulationTypes.h"
#include "MoverTypes.h"

namespace
{
	struct FFlightGravityEntry
	{
		FName Source;
		float Gravity = 0.f;
	};

	TArray<FFlightGravityEntry>& FlightGravities()
	{
		static TArray<FFlightGravityEntry> Instance;
		return Instance;
	}
}

void FGSTN_LinkThrownFlight::SetGravity(FName Source, float AccelCmPerS2)
{
	TArray<FFlightGravityEntry>& List = FlightGravities();
	FFlightGravityEntry* Found = List.FindByPredicate([&](const FFlightGravityEntry& Entry) { return Entry.Source == Source; });
	FFlightGravityEntry& Entry = Found ? *Found : List.AddDefaulted_GetRef();
	Entry.Source = Source;
	Entry.Gravity = FMath::Max(AccelCmPerS2, 0.f);
}

void FGSTN_LinkThrownFlight::Clear(FName Source)
{
	FlightGravities().RemoveAll([&](const FFlightGravityEntry& Entry) { return Entry.Source == Source; });
}

float FGSTN_LinkThrownFlight::GetGravity()
{
	float Largest = 0.f;
	for (const FFlightGravityEntry& Entry : FlightGravities())
	{
		Largest = FMath::Max(Largest, Entry.Gravity);
	}
	return Largest;
}

FVector FGSTN_LinkThrownFlight::GravityCorrection(const FVector& Up, float Gravity, const FVector& MoverGravity, double Dt)
{
	return (-Up.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector) * static_cast<double>(Gravity) - MoverGravity) * Dt;
}

FName FGSTN_LinkThrownFlight::VelocityX() { static const FName Name(TEXT("GSTN.LinkFlight.VelocityX")); return Name; }
FName FGSTN_LinkThrownFlight::VelocityY() { static const FName Name(TEXT("GSTN.LinkFlight.VelocityY")); return Name; }
FName FGSTN_LinkThrownFlight::VelocityZ() { static const FName Name(TEXT("GSTN.LinkFlight.VelocityZ")); return Name; }
FName FGSTN_LinkThrownFlight::Gravity() { static const FName Name(TEXT("GSTN.LinkFlight.Gravity")); return Name; }

bool FGSTN_LinkThrownFlight::Apply(UAbilitySystemComponent* AbilitySystem, const FVector& Velocity, float InGravity)
{
	if (!AbilitySystem || InGravity <= 0.f || Velocity.IsNearlyZero())
	{
		return false;
	}
	const FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UGSTN_GE_LinkThrownFlight::StaticClass(), 1.f, AbilitySystem->MakeEffectContext());
	if (!Spec.IsValid())
	{
		return false;
	}
	FGameplayEffectSpec& Data = *Spec.Data.Get();
	Data.SetSetByCallerMagnitude(VelocityX(), static_cast<float>(Velocity.X));
	Data.SetSetByCallerMagnitude(VelocityY(), static_cast<float>(Velocity.Y));
	Data.SetSetByCallerMagnitude(VelocityZ(), static_cast<float>(Velocity.Z));
	Data.SetSetByCallerMagnitude(Gravity(), InGravity);
	AbilitySystem->ApplyGameplayEffectSpecToSelf(Data);
	return true;
}

bool FGSTN_LinkThrownFlight::IsFalling(const AActor* Body)
{
	const UMoverComponent* Mover = Body ? Body->FindComponentByClass<UMoverComponent>() : nullptr;
	return Mover && Mover->GetMovementModeName() == DefaultModeNames::Falling;
}

FGSTN_LayeredMove_LinkThrownFlight::FGSTN_LayeredMove_LinkThrownFlight()
{
	MixMode = EMoveMixMode::OverrideVelocity;
	DurationMs = 0.f;
}

bool FGSTN_LayeredMove_LinkThrownFlight::GenerateMove(const FMoverTickStartData& StartState, const FMoverTimeStep& TimeStep, const UMoverComponent* MoverComp,
	UMoverBlackboard* SimBlackboard, FProposedMove& OutProposedMove)
{
	const double StepMs = FMath::Max<double>(TimeStep.StepMs, UE_SMALL_NUMBER);
	ElapsedFrames = FMath::Max(FMath::RoundToInt((TimeStep.BaseSimTimeMs - StartSimTimeMs) / StepMs), 0);
	if (ElapsedFrames == 0)
	{
		// The launch, as the exit gives it: Mover honours the preferred mode on a move's first tick only
		OutProposedMove.MixMode = EMoveMixMode::OverrideVelocity;
		OutProposedMove.LinearVelocity = Velocity;
		OutProposedMove.PreferredMode = DefaultModeNames::Falling;
		return true;
	}
	// Landed (Mover took it out of Falling on a floor contact) or flown too long: the flight is over
	if (StartState.SyncState.MovementMode != DefaultModeNames::Falling || ElapsedFrames >= MaxFrames || !MoverComp)
	{
		DurationMs = static_cast<float>(FMath::Max(TimeStep.BaseSimTimeMs - StartSimTimeMs, 0.0));
		return false;
	}
	// Falling: the mode adds its own gravity; this adds the difference to the flight's, so the body keeps the shot's arc
	OutProposedMove.MixMode = EMoveMixMode::AdditiveVelocity;
	OutProposedMove.LinearVelocity = FGSTN_LinkThrownFlight::GravityCorrection(MoverComp->GetUpDirection(), Gravity, MoverComp->GetGravityAcceleration(), StepMs * 0.001);
	return true;
}

FLayeredMoveBase* FGSTN_LayeredMove_LinkThrownFlight::Clone() const
{
	return new FGSTN_LayeredMove_LinkThrownFlight(*this);
}

void FGSTN_LayeredMove_LinkThrownFlight::NetSerialize(FArchive& Ar)
{
	Super::NetSerialize(Ar);
	Ar << Velocity;
	Ar << Gravity;
	Ar << ElapsedFrames;
}

UScriptStruct* FGSTN_LayeredMove_LinkThrownFlight::GetScriptStruct() const
{
	return FGSTN_LayeredMove_LinkThrownFlight::StaticStruct();
}

FString FGSTN_LayeredMove_LinkThrownFlight::ToSimpleString() const
{
	return TEXT("LinkThrownFlight");
}

FEffectMoveContainer UGSTN_LinkThrownFlightMoveCreator::MakeMove_Implementation(UMoverComponent* TargetMoverComponent, UAbilitySystemComponent* TargetAbilitySystemComponent,
	const int32& EffectHandle, const FGameplayEffectSpecHandle& EffectSpec) const
{
	FGSTN_LayeredMove_LinkThrownFlight Move;
	if (EffectSpec.IsValid() && EffectSpec.Data.IsValid())
	{
		const FGameplayEffectSpec& Spec = *EffectSpec.Data.Get();
		auto Read = [&Spec](FName Name, float Default) { return static_cast<double>(Spec.GetSetByCallerMagnitude(Name, false, Default)); };
		Move.Velocity = FVector(Read(FGSTN_LinkThrownFlight::VelocityX(), 0.f), Read(FGSTN_LinkThrownFlight::VelocityY(), 0.f), Read(FGSTN_LinkThrownFlight::VelocityZ(), 0.f));
		Move.Gravity = static_cast<float>(Read(FGSTN_LinkThrownFlight::Gravity(), 980.f));
	}
	// Ends itself on the landing; the duration is only the cap
	Move.DurationMs = static_cast<float>(FGSTN_LayeredMove_LinkThrownFlight::MaxFrames) * (1000.f / 60.f);
	return FEffectMoveContainer(&Move);
}

UGSTN_GE_LinkThrownFlight::UGSTN_GE_LinkThrownFlight()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	UApplyMoveGameplayEffectComponent* ApplyMove = CreateDefaultSubobject<UApplyMoveGameplayEffectComponent>(TEXT("ApplyMove"));
	UGSTN_LinkThrownFlightMoveCreator* Creator = CreateDefaultSubobject<UGSTN_LinkThrownFlightMoveCreator>(TEXT("FlightMoveCreator"));
	Creator->LayeredMoveDefaultParams.CopyDurationFromEffect = false;
	ApplyMove->MoveProcessor = Creator;
	GEComponents.Add(ApplyMove);
}
