// Combat abilities (GAS-NPP fork).

#include "Abilities/GSTN_PlaySyncedMontageTask.h"

#include "Abilities/NpAbilitySystemComponent.h"
#include "Abilities/NpGameplayAbility.h"
#include "Animation/AnimMontage.h"

#define LOCTEXT_NAMESPACE "GSTNPlaySyncedMontageTask"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNPlaySyncedMontage, Log, All);

namespace GSTNSyncedMontageTask
{
	bool IsNaturalCompletion(const FGSTN_PlaySyncedMontageTaskData& State)
	{
		return (State.Flags & FGSTN_PlaySyncedMontageTaskData::FlagPlaying) != 0
			&& State.EndTime > 0.f
			&& (State.LastTime + State.StepAdvance * 1.5f >= State.EndTime - 1.e-3f);
	}
}

bool FGSTN_PlaySyncedMontageTaskData::NetSerialize(const FNetSerializeParams& Params)
{
	FArchive& Ar = Params.Ar;
	Ar << StartFrame;
	Ar << EndTime;
	Ar << StepAdvance;
	Ar << LastTime;
	Ar << Flags;
	return true;
}

UScriptStruct* FGSTN_PlaySyncedMontageTaskData::GetScriptStruct() const
{
	return FGSTN_PlaySyncedMontageTaskData::StaticStruct();
}

void FGSTN_PlaySyncedMontageTaskData::ToString(FAnsiStringBuilderBase& Out) const
{
	Out.Appendf("      StartFrame : %d  LastTime : %.3f / %.3f  Flags : 0x%02x\n", StartFrame, LastTime, EndTime, Flags);
}

bool FGSTN_PlaySyncedMontageTaskData::ShouldReconcile(const FAbilityTaskDataBase& AuthorityState) const
{
	const FGSTN_PlaySyncedMontageTaskData& Auth = static_cast<const FGSTN_PlaySyncedMontageTaskData&>(AuthorityState);
	return StartFrame != Auth.StartFrame
		|| !FMath::IsNearlyEqual(EndTime, Auth.EndTime, 1.e-3f)
		|| !FMath::IsNearlyEqual(LastTime, Auth.LastTime, 1.e-3f)
		|| Flags != Auth.Flags;
}

void FGSTN_PlaySyncedMontageTaskData::Interpolate(const FAbilityTaskDataBase& From, const FAbilityTaskDataBase& To, float Pct)
{
	*this = static_cast<const FGSTN_PlaySyncedMontageTaskData&>(To);
}

UGSTN_PlaySyncedMontageTask::UGSTN_PlaySyncedMontageTask(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DataType = FGSTN_PlaySyncedMontageTaskData::StaticStruct();
	StartTaskFunctionName = GET_FUNCTION_NAME_CHECKED(UGSTN_PlaySyncedMontageTask, ExecuteTask);
	ShouldTaskTick = true;
}

void UGSTN_PlaySyncedMontageTask::ExecuteTask(UAnimMontage* Montage, FName StartSection, float PlayRate, bool bStopWhenAbilityEnds)
{
	if (!GetOwningAbility() || IsInRollback())
	{
		return;
	}

	UNpAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!Montage || !AbilitySystem || !AbilitySystem->IsInSimulationTick() || AbilitySystem->GetIsRestoringFrame())
	{
		UE_LOG(LogGSTNPlaySyncedMontage, Warning, TEXT("%s: Play Synced Montage And Wait refused (missing montage or outside simulation tick)"),
			*GetNameSafe(GetOwningAbility()));
		DeactivateTask(true);
		OnCancelled.Broadcast();
		return;
	}

	const float ClampedRate = FMath::Max(PlayRate, 0.01f);
	float SectionStart = 0.f;
	float SectionEnd = Montage->GetPlayLength();
	if (!StartSection.IsNone())
	{
		const int32 SectionIdx = Montage->GetSectionIndex(StartSection);
		if (SectionIdx != INDEX_NONE)
		{
			Montage->GetSectionStartAndEndTime(SectionIdx, SectionStart, SectionEnd);
			if (SectionEnd <= SectionStart || SectionEnd < 0.f)
			{
				SectionEnd = Montage->GetPlayLength();
			}
		}
	}

	AbilitySystem->PlaySyncedMontage(Montage, 0.f, ClampedRate, StartSection, 1.f);

	TrackedMontage = Montage;
	State = FGSTN_PlaySyncedMontageTaskData();
	State.StartFrame = 0;
	State.EndTime = SectionEnd;
	State.StepAdvance = (AbilitySystem->GetFixedStepMs() / 1000.f) * ClampedRate * AbilitySystem->GetMontagePlayRateMultiplier();
	State.LastTime = SectionStart;
	State.Flags = FGSTN_PlaySyncedMontageTaskData::FlagPlaying
		| (bStopWhenAbilityEnds ? FGSTN_PlaySyncedMontageTaskData::FlagStopOnAbilityEnd : 0);

	ActivateTask();
}

void UGSTN_PlaySyncedMontageTask::OnSimulationTick(const FAbilitySystemTimeStep& TimeStep)
{
	if (!IsActive())
	{
		return;
	}
	UNpAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!AbilitySystem)
	{
		return;
	}

	float CurrentTime = 0.f;
	UAnimMontage* Playing = AbilitySystem->GetPlayingSyncedMontage(CurrentTime);
	if (Playing != nullptr && (TrackedMontage == nullptr || Playing == TrackedMontage))
	{
		TrackedMontage = Playing;
		State.LastTime = CurrentTime;
		return;
	}

	const bool bCompleted = GSTNSyncedMontageTask::IsNaturalCompletion(State);
	State.Flags &= ~FGSTN_PlaySyncedMontageTaskData::FlagPlaying;
	TrackedMontage = nullptr;
	DeactivateTask(false);
	if (ShouldTriggerCallbacks())
	{
		if (bCompleted)
		{
			OnCompleted.Broadcast();
		}
		else
		{
			OnInterrupted.Broadcast();
		}
	}
}

void UGSTN_PlaySyncedMontageTask::OnOwningAbilityEnded(const bool& bWasCanceled)
{
	if (!IsActive())
	{
		return;
	}
	if ((State.Flags & FGSTN_PlaySyncedMontageTaskData::FlagStopOnAbilityEnd) != 0 && TrackedMontage != nullptr)
	{
		if (UNpAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent())
		{
			float CurrentTime = 0.f;
			if (AbilitySystem->GetPlayingSyncedMontage(CurrentTime) == TrackedMontage)
			{
				AbilitySystem->StopSyncedMontage(TrackedMontage, bWasCanceled);
			}
		}
	}
	State.Flags &= ~FGSTN_PlaySyncedMontageTaskData::FlagPlaying;
	TrackedMontage = nullptr;
	DeactivateTask(true);
	if (ShouldTriggerCallbacks())
	{
		OnCancelled.Broadcast();
	}
}

void UGSTN_PlaySyncedMontageTask::WriteToSyncedData(TSharedPtr<FAbilityTaskDataBase> DataToWrite)
{
	*static_cast<FGSTN_PlaySyncedMontageTaskData*>(DataToWrite.Get()) = State;
}

void UGSTN_PlaySyncedMontageTask::ReadFromSyncedData(TSharedPtr<const FAbilityTaskDataBase> DataToRead)
{
	State = *static_cast<const FGSTN_PlaySyncedMontageTaskData*>(DataToRead.Get());
}

FText UGSTN_PlaySyncedMontageTask::GetNodeTitle() const
{
	return LOCTEXT("PlaySyncedMontageAndWait", "Play Synced Montage And Wait");
}

FLinearColor UGSTN_PlaySyncedMontageTask::GetNodeTitleColor() const
{
	return FLinearColor(0.15f, 0.42f, 0.70f, 1.f);
}

#undef LOCTEXT_NAMESPACE
