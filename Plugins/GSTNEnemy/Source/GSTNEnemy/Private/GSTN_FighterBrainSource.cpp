#include "GSTN_FighterBrainSource.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Simulation/GSTN_InputSimTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNEnemyBrain, Log, All);

namespace GSTNEnemyBrain
{
	static int32 DebugBrain = 0;
	static FAutoConsoleVariableRef CVarDebugBrain(TEXT("gstn.Enemy.Debug.Brain"), DebugBrain,
		TEXT("1 = log every action an enemy brain asks for and why it waits (authority only)"));

	static int32 DebugPassive = 0;
	static FAutoConsoleVariableRef CVarDebugPassive(TEXT("gstn.Enemy.Debug.Passive"), DebugPassive,
		TEXT("1 = enemy brains only turn to face their target: no walking, no attacks (to practise on the guard and the parts)"));

	static int32 DebugNoWalk = 0;
	static FAutoConsoleVariableRef CVarDebugNoWalk(TEXT("gstn.Enemy.Debug.NoWalk"), DebugNoWalk,
		TEXT("1 = enemy brains attack when in range but never walk toward the target"));

	/** The owner's tags, empty without an ability system */
	static FGameplayTagContainer OwnedTags(const AActor* Actor)
	{
		FGameplayTagContainer Tags;
		if (const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor))
		{
			AbilitySystem->GetOwnedGameplayTags(Tags);
		}
		return Tags;
	}

	/** A world direction on the ground plane as the AI stick (camera yaw 0: +Y = world X, +X = world Y; FGSTN_CombatVictim::StickToPlane) */
	static FVector2D DirectionToStick(const FVector& Direction, float Size)
	{
		const FVector2D Flat(Direction.Y, Direction.X);
		return Flat.IsNearlyZero() ? FVector2D::ZeroVector : Flat.GetSafeNormal() * Size;
	}
}

void UGSTN_FighterBrainSource::ProduceInput(const FGSTN_InputSourceContext& Context, int32 DeltaTimeMS, FGSTN_InputCmd& Out)
{
	if (APawn* Self = Cast<APawn>(Context.Owner))
	{
		if (BrainFrame % FMath::Max(1, Tuning.DecisionIntervalFrames) == 0)
		{
			Think(*Self);
		}
	}
	++BrainFrame;
	Super::ProduceInput(Context, DeltaTimeMS, Out);
}

APawn* UGSTN_FighterBrainSource::ChooseTarget_Implementation(APawn* Self) const
{
	if (!Self || !Self->GetWorld())
	{
		return nullptr;
	}
	APawn* Best = nullptr;
	double BestDistSq = FMath::Square(static_cast<double>(Tuning.SightRangeCm));
	for (TActorIterator<APawn> It(Self->GetWorld()); It; ++It)
	{
		APawn* Candidate = *It;
		if (Candidate == Self || !Candidate->IsPlayerControlled())
		{
			continue;
		}
		const double DistSq = FVector::DistSquared(Candidate->GetActorLocation(), Self->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return Best;
}

int32 UGSTN_FighterBrainSource::ChooseAction_Implementation(APawn* Self, APawn* Target, float DistanceCm, const TArray<int32>& Candidates)
{
	if (!bRandomSeeded)
	{
		Random.Initialize(Tuning.RandomSeed);
		bRandomSeeded = true;
	}
	float Total = 0.f;
	for (const int32 Index : Candidates)
	{
		Total += FMath::Max(0.f, Actions[Index].Weight);
	}
	if (Total <= 0.f)
	{
		return INDEX_NONE;
	}
	float Pick = Random.FRandRange(0.f, Total);
	for (const int32 Index : Candidates)
	{
		Pick -= FMath::Max(0.f, Actions[Index].Weight);
		if (Pick <= 0.f)
		{
			return Index;
		}
	}
	return Candidates.Last();
}

bool UGSTN_FighterBrainSource::Passes(const FGSTN_FighterBrainAction& Action, int32 Index, const FGameplayTagContainer& OwnTags,
	const FGameplayTagContainer& TargetTags, float DistanceCm, float FacingErrorDeg) const
{
	return Action.Command.IsValid()
		&& DistanceCm >= Action.MinRangeCm && DistanceCm <= Action.MaxRangeCm
		&& FacingErrorDeg <= Action.MaxFacingErrorDeg
		&& OwnTags.HasAll(Action.RequiredTags)
		&& !OwnTags.HasAny(Action.BlockedTags)
		&& !TargetTags.HasAny(Action.TargetBlockedTags);
}

void UGSTN_FighterBrainSource::Think(APawn& Self)
{
	if (ReadyFrame.Num() != Actions.Num())
	{
		ReadyFrame.Init(0, Actions.Num());
		PassingSince.Init(INDEX_NONE, Actions.Num());
	}

	const FGameplayTagContainer OwnTags = GSTNEnemyBrain::OwnedTags(&Self);
	if (OwnTags.HasAny(Tuning.BusyTags))
	{
		// Hit, held or in a move: the stick would only queue a turn for the end of it
		SetStick(FVector2D::ZeroVector);
		PassingSince.Init(INDEX_NONE, Actions.Num());
		return;
	}

	APawn* Target = ChooseTarget(&Self);
	if (!Target)
	{
		SetStick(FVector2D::ZeroVector);
		return;
	}

	const FVector Up = Self.GetActorUpVector();
	const FVector ToTarget = FVector::VectorPlaneProject(Target->GetActorLocation() - Self.GetActorLocation(), Up);
	const float Distance = static_cast<float>(ToTarget.Size());
	const FVector Forward = FVector::VectorPlaneProject(Self.GetActorForwardVector(), Up).GetSafeNormal();
	const FVector Direction = ToTarget.GetSafeNormal();
	const float FacingError = Direction.IsNearlyZero() ? 0.f
		: FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(Forward, Direction)), -1.f, 1.f)));

	// Movement: walk in until StopDistance, then only turn (a slow turner is outflanked: that is the design)
	const bool bPassive = GSTNEnemyBrain::DebugPassive != 0;
	if (!bPassive && GSTNEnemyBrain::DebugNoWalk == 0 && Distance > Tuning.StopDistanceCm)
	{
		SetStick(GSTNEnemyBrain::DirectionToStick(Direction, Tuning.ApproachStick));
	}
	else if (FacingError > 10.f)
	{
		SetStick(GSTNEnemyBrain::DirectionToStick(Direction, Tuning.TurnStick));
	}
	else
	{
		SetStick(FVector2D::ZeroVector);
	}

	if (bPassive)
	{
		return;
	}

	const FGameplayTagContainer TargetTags = GSTNEnemyBrain::OwnedTags(Target);
	TArray<int32> Candidates;
	for (int32 Index = 0; Index < Actions.Num(); ++Index)
	{
		if (!Passes(Actions[Index], Index, OwnTags, TargetTags, Distance, FacingError))
		{
			PassingSince[Index] = INDEX_NONE;
			continue;
		}
		if (PassingSince[Index] == INDEX_NONE)
		{
			PassingSince[Index] = BrainFrame;
		}
		if (BrainFrame >= ReadyFrame[Index] && BrainFrame - PassingSince[Index] >= Tuning.ReactionFrames)
		{
			Candidates.Add(Index);
		}
	}
	if (Candidates.IsEmpty() || BrainFrame - LastActionFrame < Tuning.MinFramesBetweenActions)
	{
		return;
	}

	const int32 Chosen = ChooseAction(&Self, Target, Distance, Candidates);
	if (!Actions.IsValidIndex(Chosen))
	{
		return;
	}
	const FGSTN_FighterBrainAction& Action = Actions[Chosen];
	RequestCommand(Action.Command);
	// The move turns the body where it aims: let go of the stick so the walk does not fight the move's start
	SetStick(FVector2D::ZeroVector);
	LastActionFrame = BrainFrame;
	ReadyFrame[Chosen] = BrainFrame + Action.CooldownFrames;
	PassingSince.Init(INDEX_NONE, Actions.Num());
	if (GSTNEnemyBrain::DebugBrain != 0)
	{
		UE_LOG(LogGSTNEnemyBrain, Log, TEXT("%s frame %d: %s (%s) at %.0f cm, facing error %.0f deg, target %s"), *Self.GetName(), BrainFrame,
			*Action.Name.ToString(), *Action.Command.ToString(), Distance, FacingError, *Target->GetName());
	}
}
