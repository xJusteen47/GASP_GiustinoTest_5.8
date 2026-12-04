// Combat abilities (GAS-NPP fork).

#include "Abilities/GSTN_GA_BaseCombat.h"

#include "Abilities/GSTN_PlayCombatTimelineTask.h"
#include "Abilities/NpAbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Curves/CurveVector.h"
#include "GameplayEffect.h"
#include "GSTN_CombatTags.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "AbilitySystemComponent.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "Timeline/GSTN_ChargeHold.h"
#include "Timeline/GSTN_HitBounce.h"
#include "Timeline/GSTN_HoldUntilLanded.h"
#include "Timeline/GSTN_Landing.h"
#include "Timeline/GSTN_Ledge.h"
#include "Sim/GSTN_SimRate.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNBaseCombat, Log, All);

UGSTN_GA_BaseCombat::UGSTN_GA_BaseCombat(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilityTags.AddTag(GSTNCombatTags::Ability_Timeline);

	// The cost is committed by the combat tick, and a cancel window into the same ability starts it again
	bRetriggerInstancedAbility = true;

	// Another timeline ability that interrupts this kind (InterruptCurrent) cancels the running ones of the kind
	InterruptTags.AddTag(GSTNCombatTags::Ability_Timeline);

	bStarted.Value = false;
	StartClock.Value = INDEX_NONE;
	StartFrame.Value = INDEX_NONE;
	RunningEntry.Value = INDEX_NONE;
	ActivationMoveEntry.Value = INDEX_NONE;
	bAwaitingAdoption.Value = false;
	AwaitSinceFrame.Value = INDEX_NONE;
	bRecoilPlayed.Value = false;
	RecoilStartClock.Value = INDEX_NONE;
	RecoilLength.Value = 0;
	EvaluatedFrame.Value = INDEX_NONE;
	ReportedHitGroups.Value = 0;
	MoveEventsFrame.Value = INDEX_NONE;
	PlayTaskIndex.Value = INDEX_NONE;
	MoveIntSlot0.Value = 0;
	MoveIntSlot1.Value = 0;
	MoveIntSlot2.Value = 0;
	MoveIntSlot3.Value = 0;
	MoveBoolMask.Value = 0;
	MoveIntSlot0.Value = 0;
	MoveIntSlot1.Value = 0;
	MoveIntSlot2.Value = 0;
	MoveIntSlot3.Value = 0;
	MoveBoolMask.Value = 0;
	for (int32 Slot = 0; Slot < MaxTagWindows; ++Slot)
	{
		TagWindowTag(Slot).Value = FGameplayTag();
		TagWindowStart(Slot).Value = INDEX_NONE;
		TagWindowFrames(Slot).Value = 0;
	}
}

const FGSTN_CombatTimelineData& UGSTN_GA_BaseCombat::GetTimelineData() const
{
	if (!TimelineAsset.IsNull())
	{
		if (const UGSTN_CombatTimeline* Asset = TimelineAsset.Get())
		{
			return Asset->Data;
		}
	}
	return Timeline;
}

void UGSTN_GA_BaseCombat::LoadTimelineContent(TArray<TObjectPtr<UObject>>& OutKeep) const
{
	if (!TimelineAsset.IsNull())
	{
		OutKeep.AddUnique(TimelineAsset.LoadSynchronous());
	}
	LoadTimelineDataContent(GetTimelineData(), OutKeep);
	// The timelines the node may play: the table set registers them by object (AppendPlayableTimelines), which needs them loaded
	for (const TSoftObjectPtr<UGSTN_CombatTimeline>& Playable : PlayableTimelines)
	{
		if (UGSTN_CombatTimeline* Loaded = Playable.IsNull() ? nullptr : Playable.LoadSynchronous())
		{
			OutKeep.AddUnique(Loaded);
			LoadTimelineDataContent(Loaded->Data, OutKeep);
		}
	}
	// Inline named phases: keep all soft references alive on the CDO / instance
	for (const TPair<FName, FGSTN_CombatTimelineData>& Phase : NamedTimelines)
	{
		LoadTimelineDataContent(Phase.Value, OutKeep);
	}
}

const FGSTN_CombatTimelineData& UGSTN_GA_BaseCombat::GetRunningTimelineData() const
{
	// The entry is checked against the class: a table set of another revision may hold another move at that index
	const UGSTN_CombatSimComponent* Combat = RunningEntry.Value != INDEX_NONE ? GetCombatComponent() : nullptr;
	const UGSTN_CombatTableSet* Set = Combat ? Combat->GetActiveTableSet() : nullptr;
	if (Set && Set->TimelineRegistry.IsValidIndex(RunningEntry.Value) && Set->TimelineRegistry[RunningEntry.Value] == GetClass())
	{
		if (const FGSTN_CombatTimelineData* Data = Set->GetTimelineData(RunningEntry.Value))
		{
			return *Data;
		}
	}
	return GetTimelineData();
}

void UGSTN_GA_BaseCombat::LoadTimelineDataContent(const FGSTN_CombatTimelineData& Data, TArray<TObjectPtr<UObject>>& OutKeep)
{
	// The synced montage is played from a plain pointer: it has to be in memory before the first frame of the timeline
	if (!Data.Montage.IsNull())
	{
		OutKeep.AddUnique(Data.Montage.LoadSynchronous());
	}
	// The follow-up's class: the table set registers it by class (UGSTN_CombatTableSet::AppendFollowUps), which needs it loaded
	if (!Data.FollowUpTimeline.IsNull())
	{
		if (UClass* FollowUp = Data.FollowUpTimeline.LoadSynchronous())
		{
			OutKeep.AddUnique(FollowUp);
		}
	}
	if (const FGSTN_RicochetResponse* Recoil = Data.GetRicochetResponse())
	{
		LoadRecoilContent(*Recoil, OutKeep);
	}
	// Each hitbox group's own recoil (plan precisione-weakpoint): played from a plain pointer like the move's
	for (int32 TrackIndex = 0; TrackIndex < Data.Tracks.Num(); ++TrackIndex)
	{
		const FGSTN_TimelineTrack_Hitbox* Track = Data.GetHitboxTrack(TrackIndex);
		if (Track && Track->bHasRicochetResponse && Track->RicochetResponse.IsAuthored())
		{
			LoadRecoilContent(Track->RicochetResponse, OutKeep);
		}
		// The Hit Bounce track's bounce move: the combat model starts it by class from a plain pointer (TSoftClassPtr::Get), so it is held here
		if (const FGSTN_TimelineTrack_HitBounce* Bounce = Data.Tracks[TrackIndex].GetPtr<FGSTN_TimelineTrack_HitBounce>(); Bounce && !Bounce->BounceMove.IsNull())
		{
			if (UClass* BounceClass = Bounce->BounceMove.LoadSynchronous())
			{
				OutKeep.AddUnique(BounceClass);
			}
		}
		// The Landing and Ledge Check tracks: their lag / recoil is played from a plain pointer like the move's (GetRicochetResponse of their index
		// is their own response or null, never the move's), and their ContinueMove is registered by class (AppendFollowUps), which needs it loaded
		const TInstancedStruct<FGSTN_TimelineTrack>& Any = Data.Tracks[TrackIndex];
		const FGSTN_TimelineTrack_Landing* Landing = Any.GetPtr<FGSTN_TimelineTrack_Landing>();
		if (!Landing && !Any.GetPtr<FGSTN_TimelineTrack_LedgeCheck>())
		{
			continue;
		}
		if (const FGSTN_RicochetResponse* TrackRecoil = Data.GetRicochetResponse(TrackIndex))
		{
			LoadRecoilContent(*TrackRecoil, OutKeep);
		}
		const TSoftClassPtr<UObject>* Continue = Landing
			? (Landing->Action == EGSTN_LandingAction::ContinueWithMove ? &Landing->ContinueMove : nullptr)
			: FGSTN_LedgeRules::GetContinueMove(Data, TrackIndex);
		if (Continue && !Continue->IsNull())
		{
			if (UClass* ContinueClass = Continue->LoadSynchronous())
			{
				OutKeep.AddUnique(ContinueClass);
			}
		}
	}
}

void UGSTN_GA_BaseCombat::LoadRecoilContent(const FGSTN_RicochetResponse& Response, TArray<TObjectPtr<UObject>>& OutKeep)
{
	if (!Response.RecoilMontage.IsNull())
	{
		OutKeep.AddUnique(Response.RecoilMontage.LoadSynchronous());
	}
	if (Response.bHasMovement && !Response.Movement.VelocityCurve.IsNull())
	{
		OutKeep.AddUnique(Response.Movement.VelocityCurve.LoadSynchronous());
	}
}

bool UGSTN_GA_BaseCombat::CommitOrCancel(UAbilitySystemComponent& AbilitySystem, const FGameplayAbilitySpec& Spec)
{
	UGameplayAbility* Instance = Spec.IsActive() ? Spec.GetPrimaryInstance() : nullptr;
	if (!Instance)
	{
		return false;
	}
	if (Instance->CommitAbility(Spec.Handle, AbilitySystem.AbilityActorInfo.Get(), Instance->GetCurrentActivationInfo()))
	{
		return true;
	}
	AbilitySystem.CancelAbilityHandle(Spec.Handle);
	return false;
}

void UGSTN_GA_BaseCombat::PreloadTimelineContent()
{
	LoadedContent.Reset();
	LoadTimelineContent(LoadedContent);
}

void UGSTN_GA_BaseCombat::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	PreloadTimelineContent();
}

int32 UGSTN_GA_BaseCombat::ResolveGasEntry(const FGameplayAbilityActorInfo* ActorInfo) const
{
	// The class default object has no actor (a cost shown in a UI, an audit): it answers for the class
	if (!ActorInfo && !IsInstantiated())
	{
		return INDEX_NONE;
	}
	const UGSTN_CombatSimComponent* Combat = ActorInfo ? FindCombatComponent(ActorInfo) : GetCombatComponent();
	if (!Combat)
	{
		return INDEX_NONE;
	}
	// The activation about to be checked: the start the combat tick wrote on this frame, or the binding this frame's request names (a host)
	const int32 Starting = Combat->GetActivationMoveEntry(GetClass());
	if (Starting != INDEX_NONE)
	{
		return Starting;
	}
	// This instance's own run (a commit at the end of the override window): the running entry while the state names it, else the move of the
	// activation (a host between its phases, whose graph commits itself). A stale run never answers: the start frame says whether it is this one
	if (IsActive())
	{
		int32 StateStart = INDEX_NONE;
		int32 StateEntry = INDEX_NONE;
		if (bStarted.Value && Combat->IsTimelineRunning(GetClass(), StateStart, &StateEntry) && StartFrame.Value == StateStart)
		{
			return StateEntry;
		}
		return ActivationMoveEntry.Value;
	}
	return INDEX_NONE;
}

const UGSTN_MoveDefinition* UGSTN_GA_BaseCombat::GetEntryMoveDefinition(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const int32 Entry = ResolveGasEntry(ActorInfo);
	const UGSTN_CombatSimComponent* Combat = Entry != INDEX_NONE ? (ActorInfo ? FindCombatComponent(ActorInfo) : GetCombatComponent()) : nullptr;
	const UGSTN_CombatTableSet* Set = Combat ? Combat->GetActiveTableSet() : nullptr;
	// The entry is checked against the class, as GetRunningTimelineData does: a set of another revision may hold another move at that index
	return Set && Set->TimelineRegistry.IsValidIndex(Entry) && Set->TimelineRegistry[Entry] == GetClass() ? Set->GetMoveDefinition(Entry) : nullptr;
}

UGameplayEffect* UGSTN_GA_BaseCombat::GetCostGameplayEffect() const
{
	const UGSTN_MoveDefinition* Move = GetEntryMoveDefinition();
	return Move && Move->CostEffect ? Move->CostEffect->GetDefaultObject<UGameplayEffect>() : Super::GetCostGameplayEffect();
}

UGameplayEffect* UGSTN_GA_BaseCombat::GetCooldownGameplayEffect() const
{
	const UGSTN_MoveDefinition* Move = GetEntryMoveDefinition();
	return Move && Move->CooldownEffect ? Move->CooldownEffect->GetDefaultObject<UGameplayEffect>() : Super::GetCooldownGameplayEffect();
}

bool UGSTN_GA_BaseCombat::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const UGSTN_MoveDefinition* Move = GetEntryMoveDefinition(ActorInfo);
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!Move || !AbilitySystem)
	{
		return true;
	}
	FGameplayTagContainer Owned;
	AbilitySystem->GetOwnedGameplayTags(Owned);
	if (!Move->AreActivationTagsMet(Owned, OptionalRelevantTags))
	{
		return false;
	}
	// Another ability's Block Abilities With Tag reaches the move by its own identity tags too (its spec only carries the shared class's)
	return !AbilitySystem->AreAbilityTagsBlocked(Move->MoveTags);
}

bool UGSTN_GA_BaseCombat::IsStillTheRunningTimeline() const
{
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	int32 StateStart = INDEX_NONE;
	int32 StateEntry = INDEX_NONE;
	return Combat && Combat->IsTimelineRunning(GetClass(), StateStart, &StateEntry) && StateStart == StartFrame.Value
		&& (RunningEntry.Value == INDEX_NONE || StateEntry == RunningEntry.Value);
}

void UGSTN_GA_BaseCombat::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// A retrigger of an instance that still waits: its tag goes before the variables are rewritten
	ClearAwaitingAdoption();

	// The variables of a run are rewritten before the parent runs the Blueprint's ActivateAbility: a Play Combat Timeline And Wait there starts
	// a play that must survive this function
	bStarted.Value = false;
	StartClock.Value = INDEX_NONE;
	StartFrame.Value = INDEX_NONE;
	RunningEntry.Value = INDEX_NONE;
	AwaitSinceFrame.Value = INDEX_NONE;
	bRecoilPlayed.Value = false;
	RecoilStartClock.Value = INDEX_NONE;
	RecoilLength.Value = 0;
	EvaluatedFrame.Value = INDEX_NONE;
	ReportedHitGroups.Value = 0;
	MoveEventsFrame.Value = INDEX_NONE;
	PlayTaskIndex.Value = INDEX_NONE;
	MoveIntSlot0.Value = 0;
	MoveIntSlot1.Value = 0;
	MoveIntSlot2.Value = 0;
	MoveIntSlot3.Value = 0;
	MoveBoolMask.Value = 0;

	// The move asset of this activation (phase 2): read before the graph runs (inside Super::ActivateAbility), so Play Phase, Get Move Param and the
	// variables see it from the first node. Its declared variables start from their defaults
	ActivationMoveEntry.Value = INDEX_NONE;
	if (const UGSTN_CombatSimComponent* MoveCombat = FindCombatComponent(ActorInfo))
	{
		ActivationMoveEntry.Value = MoveCombat->GetActivationMoveEntry(GetClass());
	}
	if (const UGSTN_MoveDefinition* Move = GetMoveDefinition())
	{
		for (const FGSTN_MoveVariableDecl& Variable : Move->Variables)
		{
			EGSTN_MoveVariableType Type = EGSTN_MoveVariableType::Int;
			int32 Slot = INDEX_NONE;
			if (!Move->FindVariable(Variable.Name, Type, Slot))
			{
				continue;
			}
			if (Type == EGSTN_MoveVariableType::Int)
			{
				MoveIntSlot(Slot).Value = Variable.DefaultValue;
			}
			else if (Variable.DefaultValue != 0)
			{
				MoveBoolMask.Value |= static_cast<uint8>(1u << Slot);
			}
		}
	}

	// Captures the activation context and applies the interrupt policy
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// The graph ended the ability, or played a timeline already (the play replaced this class's own one)
	if (!IsActive() || bStarted.Value)
	{
		return;
	}

	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	if (!Combat || !AbilitySystem)
	{
		UE_LOG(LogGSTNBaseCombat, Log, TEXT("%s: no combat component or ability system on the avatar: ended"), *GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// A host plays nothing on its own: its graph plays timelines with the node, and it is never adopted
	if (IsHost())
	{
		return;
	}

	// A command: the combat tick wrote this timeline's start into its state in this frame, before the ability system ticked
	int32 StateStart = INDEX_NONE;
	if (Combat->IsTimelineRunning(GetClass(), StateStart) && StateStart == Combat->GetSimulationFrame())
	{
		BeginTimeline(StateStart);
		return;
	}

	// Anything else (a trigger, an effect, another ability, AI): wait for the combat tick of the next frame to adopt this
	// activation (combat-m3 7.4). The loose tag is what lets that tick skip the scan on every frame nothing waits
	bAwaitingAdoption.Value = true;
	AwaitSinceFrame.Value = Combat->GetSimulationFrame();
	AbilitySystem->AddLooseGameplayTag(GSTNCombatTags::Ability_AwaitingAdoption);
}

void UGSTN_GA_BaseCombat::BeginTimeline(int32 StateStart)
{
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	bStarted.Value = true;
	StartFrame.Value = StateStart;
	StartClock.Value = Combat ? Combat->GetCombatClock() : INDEX_NONE;
	int32 EntryStart = INDEX_NONE;
	int32 Entry = INDEX_NONE;
	RunningEntry.Value = Combat && Combat->IsTimelineRunning(GetClass(), EntryStart, &Entry) ? Entry : INDEX_NONE;

	const FGSTN_CombatTimelineData& Data = GetRunningTimelineData();

	// Momentum slide (FGSTN_MomentumSlide): queued before the montage starts, so the slide move is ahead of this frame's root motion move
	// and wins the override mix (it adds the root motion itself). The move decides on its own first frame whether there is anything to slide
	if (Data.MomentumSlide.bEnabled)
	{
		if (UGSTN_CombatSimComponent* SlideCombat = GetCombatComponent())
		{
			SlideCombat->ExecuteMomentumSlide();
		}
	}
	// Ledge Check, Stop action (FGSTN_TimelineTrack_LedgeCheck): the guard is queued with the move and does nothing until the clock sees a ledge
	if (FGSTN_LedgeRules::HasStopTracks(Data))
	{
		if (UGSTN_CombatSimComponent* LedgeCombat = GetCombatComponent())
		{
			LedgeCombat->ExecuteLedgeGuard();
		}
	}

	UAnimMontage* Montage = Data.Montage.Get();
	TimelineMontagePlayed = Montage;
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	if (Montage && AbilitySystem)
	{
		AbilitySystem->PlaySyncedMontage(Montage, 0.f, Data.MontagePlayRate, Data.MontageSection, 1.f);
		// A move that began further on (progress carry through a cancel window, FGSTN_CombatTimelineLogic::ApplyCarry: the wave's H -> V) shows the
		// pose of the frame it begins on at once, with the mapping of UpdateHoldUntilLandedMontage (timeline frame f = f steps into the montage)
		const int32 CarriedFrame = Combat ? Combat->GetEvaluatedTimelineFrame() : INDEX_NONE;
		if (CarriedFrame > 0)
		{
			const float StepSeconds = AbilitySystem->GetFixedStepMs() / 1000.f;
			const float SecondsPerFrame = StepSeconds * Data.MontagePlayRate * AbilitySystem->GetMontagePlayRateMultiplier();
			float BaseTime = 0.f;
			if (!Data.MontageSection.IsNone())
			{
				const int32 Section = Montage->GetSectionIndex(Data.MontageSection);
				float SectionEnd = 0.f;
				if (Section != INDEX_NONE)
				{
					Montage->GetSectionStartAndEndTime(Section, BaseTime, SectionEnd);
				}
			}
			AbilitySystem->SetSyncedMontageTime(Montage, BaseTime + static_cast<float>(CarriedFrame) * SecondsPerFrame, false);
		}
	}
	OnTimelineBegan(StateStart);

	// The Blueprint move events (CP1): the start, then what this first frame already holds (a key on frame 0). The cursors start empty; a
	// new run of the same ability (a cancel window into itself) starts them again
	EvaluatedFrame.Value = INDEX_NONE;
	ReportedHitGroups.Value = 0;
	MoveEventsFrame.Value = INDEX_NONE;
	if (CanRaiseMoveEvents())
	{
		K2_OnMoveStarted(StateStart);
		if (IsActive() && bStarted.Value)
		{
			RaiseMoveEvents();
		}
	}
}

bool UGSTN_GA_BaseCombat::CanRaiseMoveEvents() const
{
	if (!CurrentActorInfo)
	{
		return false;
	}
	const UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	return AbilitySystem && !AbilitySystem->GetIsRestoringFrame();
}

void UGSTN_GA_BaseCombat::RaiseMoveEvents()
{
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	if (!Combat || !CanRaiseMoveEvents())
	{
		return;
	}
	// Once per simulation frame: the activation and the tick of the start frame both get here, and the combat tick that wrote this frame's
	// state ran before both
	const int32 SimFrame = Combat->GetSimulationFrame();
	if (MoveEventsFrame.Value == SimFrame)
	{
		return;
	}
	MoveEventsFrame.Value = SimFrame;

	// Keys crossed since the last evaluated frame. The cursor moves before the handlers run, so a handler that ends or restarts the move
	// never sees a key twice
	const int32 Current = Combat->GetEvaluatedTimelineFrame();
	if (Current != INDEX_NONE && Current > EvaluatedFrame.Value)
	{
		const int32 Last = EvaluatedFrame.Value;
		EvaluatedFrame.Value = Current;
		const FGSTN_CombatTimelineData& Data = GetRunningTimelineData();
		FGSTN_MoveEventRules::FKeyList Keys;
		FGSTN_MoveEventRules::CollectKeys(Data, Last, Current, Keys);
		UE_LOG(LogGSTNBaseCombat, Verbose, TEXT("%s: move frame %d (from %d, sim frame %d, entry %d, %d tracks): %d key(s) crossed"), *GetName(), Current, Last,
			SimFrame, RunningEntry.Value, Data.Tracks.Num(), Keys.Num());
		for (const int32 TrackIndex : Keys)
		{
			if (!IsActive() || !bStarted.Value)
			{
				return;
			}
			if (const FGSTN_TimelineTrack_Event* Key = Data.Tracks[TrackIndex].GetPtr<FGSTN_TimelineTrack_Event>())
			{
				RunKey(*Key, TrackIndex, Current);
			}
		}
	}

	// Hits the attacker side of this frame's combat tick confirmed (it runs before the ability system)
	const uint8 Groups = static_cast<uint8>(Combat->GetMoveHitConfirmGroups());
	const uint8 NewGroups = FGSTN_MoveEventRules::NewConfirmGroups(ReportedHitGroups.Value, Groups);
	ReportedHitGroups.Value = Groups;
	if (NewGroups != 0 && IsActive() && bStarted.Value)
	{
		OnMoveHitConfirmed(NewGroups, Groups);
		if (IsActive() && bStarted.Value && PredictionTasksInstances.IsValidIndex(PlayTaskIndex.Value))
		{
			UBasePredictionTask* RawTask = PredictionTasksInstances[PlayTaskIndex.Value];
			if (UGSTN_PlayCombatTimelineTask* Task = Cast<UGSTN_PlayCombatTimelineTask>(RawTask))
			{
				Task->HandleHitConfirmed(NewGroups, Groups);
			}
			else if (UGSTN_PlayNamedTimelineTask* NamedTask = Cast<UGSTN_PlayNamedTimelineTask>(RawTask))
			{
				NamedTask->HandleHitConfirmed(NewGroups, Groups);
			}
		}
	}

	if (bTickMoveInBlueprint && IsActive() && bStarted.Value)
	{
		OnMoveFrame(EvaluatedFrame.Value);
	}
}

void UGSTN_GA_BaseCombat::RunKey(const FGSTN_TimelineTrack_Event& Key, int32 TrackIndex, int32 TimelineFrame)
{
	// Until CP2 only the outbox part of a key ran (in the combat tick). The cue goes through the fork's frame-stamped cue executions (as the
	// recoil's cue), the event to this ability system as Send Move Event does; both inside the simulation, once per crossing like the event
	const auto IsRunning = [this]() { return IsActive() && bStarted.Value; };
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	if (AbilitySystem && Key.CueTag.IsValid())
	{
		AbilitySystem->ExecuteGameplayCue(Key.CueTag, AbilitySystem->MakeEffectContext());
	}
	if (Key.GameplayEventTag.IsValid())
	{
		SendMoveEvent(Key.GameplayEventTag, 0.f);
	}
	if (!IsRunning())
	{
		// The event started a move that replaced this one: its actions and its Blueprint event belong to a move that is over
		return;
	}
	UE_LOG(LogGSTNBaseCombat, Verbose, TEXT("%s: key %s on move frame %d, %d action(s)"), *GetName(), *Key.KeyTag.ToString(), TimelineFrame, Key.Actions.Num());
	FGSTN_MoveActionContext Context;
	Context.Ability = this;
	Context.KeyTag = Key.KeyTag;
	Context.TimelineFrame = TimelineFrame;
	FGSTN_MoveActionRules::RunActions(Key.Actions, Context, IsRunning);
	if (IsRunning())
	{
		OnMoveKey(Key, TrackIndex, TimelineFrame);
	}
	if (IsRunning() && PredictionTasksInstances.IsValidIndex(PlayTaskIndex.Value))
	{
		UBasePredictionTask* RawTask = PredictionTasksInstances[PlayTaskIndex.Value];
		if (UGSTN_PlayCombatTimelineTask* Task = Cast<UGSTN_PlayCombatTimelineTask>(RawTask))
		{
			Task->HandleKey(Key.KeyTag, TimelineFrame);
		}
		else if (UGSTN_PlayNamedTimelineTask* NamedTask = Cast<UGSTN_PlayNamedTimelineTask>(RawTask))
		{
			NamedTask->HandleKey(Key.KeyTag, TimelineFrame);
		}
	}
}

bool UGSTN_GA_BaseCombat::CanRunMoveActions() const
{
	return IsActive() && bStarted.Value && CanRaiseMoveEvents();
}

bool UGSTN_GA_BaseCombat::CanMutateSimState() const
{
	if (!IsActive() || !CurrentActorInfo)
	{
		return false;
	}
	const UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	return AbilitySystem && AbilitySystem->IsInSimulationTick() && !AbilitySystem->GetIsRestoringFrame();
}

FSyncInteger& UGSTN_GA_BaseCombat::MoveIntSlot(int32 Slot)
{
	switch (Slot)
	{
	case 0: return MoveIntSlot0;
	case 1: return MoveIntSlot1;
	case 2: return MoveIntSlot2;
	default: return MoveIntSlot3;
	}
}

const FSyncInteger& UGSTN_GA_BaseCombat::MoveIntSlot(int32 Slot) const
{
	switch (Slot)
	{
	case 0: return MoveIntSlot0;
	case 1: return MoveIntSlot1;
	case 2: return MoveIntSlot2;
	default: return MoveIntSlot3;
	}
}

bool UGSTN_GA_BaseCombat::SetMoveInt(int32 Slot, int32 Value)
{
	if (Slot < 0 || Slot >= MaxMoveIntSlots || !CanMutateSimState())
	{
		return false;
	}
	MoveIntSlot(Slot).Value = Value;
	return true;
}

int32 UGSTN_GA_BaseCombat::GetMoveInt(int32 Slot) const
{
	if (Slot < 0 || Slot >= MaxMoveIntSlots)
	{
		return 0;
	}
	return MoveIntSlot(Slot).Value;
}

bool UGSTN_GA_BaseCombat::SetMoveBool(int32 Slot, bool bValue)
{
	if (Slot < 0 || Slot >= MaxMoveBoolSlots || !CanMutateSimState())
	{
		return false;
	}
	const uint8 Bit = static_cast<uint8>(1u << Slot);
	if (bValue)
	{
		MoveBoolMask.Value |= Bit;
	}
	else
	{
		MoveBoolMask.Value &= ~Bit;
	}
	return true;
}

bool UGSTN_GA_BaseCombat::GetMoveBool(int32 Slot) const
{
	if (Slot < 0 || Slot >= MaxMoveBoolSlots)
	{
		return false;
	}
	const uint8 Bit = static_cast<uint8>(1u << Slot);
	return (MoveBoolMask.Value & Bit) != 0;
}

bool UGSTN_GA_BaseCombat::SendMoveEvent(FGameplayTag EventTag, float Magnitude)
{
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	if (!EventTag.IsValid() || !AbilitySystem || !CanRunMoveActions())
	{
		return false;
	}
	AActor* Avatar = GetAvatarActorFromActorInfo();
	FGameplayEventData Payload;
	Payload.EventTag = EventTag;
	Payload.Instigator = Avatar;
	Payload.Target = Avatar;
	Payload.EventMagnitude = Magnitude;
	AbilitySystem->HandleGameplayEvent(EventTag, &Payload);
	return true;
}

bool UGSTN_GA_BaseCombat::ApplyMoveEffect(TSubclassOf<UGameplayEffect> Effect, float Level)
{
	if (!Effect || !CanRunMoveActions())
	{
		return false;
	}
	// The ability's own apply path (the one the dash and the move timelines use): the effect is part of the ability system's rolled back state
	ApplyGameplayEffectToOwner(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), Effect.GetDefaultObject(), Level);
	return true;
}

bool UGSTN_GA_BaseCombat::OpenMoveTagWindow(FGameplayTag Tag, int32 Frames)
{
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	const int32 Clock = GetCombatClock();
	if (!Tag.IsValid() || Frames < 1 || !AbilitySystem || Clock < 0 || !CanRunMoveActions())
	{
		return false;
	}
	FGameplayTag Tags[MaxTagWindows];
	int32 Remaining[MaxTagWindows];
	for (int32 Slot = 0; Slot < MaxTagWindows; ++Slot)
	{
		Tags[Slot] = TagWindowTag(Slot).Value;
		Remaining[Slot] = TagWindowFrames(Slot).Value - FGSTN_CombatClock::Elapsed(Clock, TagWindowStart(Slot).Value);
	}
	const int32 Slot = FGSTN_MoveActionRules::PickTagWindowSlot(MakeArrayView(Tags), MakeArrayView(Remaining), Tag);
	if (Slot == INDEX_NONE)
	{
		return false;
	}
	// A re-armed window keeps its loose tag (one count); a replaced one gives its own back first
	if (TagWindowTag(Slot).Value != Tag)
	{
		CloseTagWindowSlot(Slot);
		AbilitySystem->AddLooseGameplayTag(Tag);
		TagWindowTag(Slot).Value = Tag;
	}
	TagWindowStart(Slot).Value = Clock;
	TagWindowFrames(Slot).Value = Frames;
	return true;
}

bool UGSTN_GA_BaseCombat::CloseMoveTagWindow(FGameplayTag Tag)
{
	if (!Tag.IsValid() || !CanRunMoveActions())
	{
		return false;
	}
	for (int32 Slot = 0; Slot < MaxTagWindows; ++Slot)
	{
		if (TagWindowTag(Slot).Value == Tag)
		{
			CloseTagWindowSlot(Slot);
			return true;
		}
	}
	return false;
}

void UGSTN_GA_BaseCombat::CloseTagWindowSlot(int32 Slot)
{
	const FGameplayTag Tag = TagWindowTag(Slot).Value;
	if (Tag.IsValid())
	{
		if (UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent())
		{
			AbilitySystem->RemoveLooseGameplayTag(Tag);
		}
	}
	TagWindowTag(Slot).Value = FGameplayTag();
	TagWindowStart(Slot).Value = INDEX_NONE;
	TagWindowFrames(Slot).Value = 0;
}

void UGSTN_GA_BaseCombat::CloseTagWindows(bool bAll)
{
	const int32 Clock = GetCombatClock();
	for (int32 Slot = 0; Slot < MaxTagWindows; ++Slot)
	{
		if (TagWindowTag(Slot).Value.IsValid() && (bAll || FGSTN_MoveActionRules::IsTagWindowOver(Clock, TagWindowStart(Slot).Value, TagWindowFrames(Slot).Value)))
		{
			CloseTagWindowSlot(Slot);
		}
	}
}

bool UGSTN_GA_BaseCombat::RunMoveAction(const FInstancedStruct& Action)
{
	const UScriptStruct* Type = Action.GetScriptStruct();
	if (Type == nullptr || !Type->IsChildOf(FGSTN_MoveAction::StaticStruct()) || !CanRunMoveActions())
	{
		return false;
	}
	FGSTN_MoveActionContext Context;
	Context.Ability = this;
	Context.TimelineFrame = GetMoveTimelineFrame();
	return Action.Get<FGSTN_MoveAction>().Execute(Context);
}

float UGSTN_GA_BaseCombat::GetMoveRandomFloat(int32 Salt, float Min, float Max) const
{
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	const uint32 Seed = FGSTN_MoveActionRules::MakeSeed(Combat ? Combat->GetSimulationFrame() : 0, StartFrame.Value, Salt);
	return FGSTN_MoveActionRules::RandomFloatInRange(Seed, Min, Max);
}

int32 UGSTN_GA_BaseCombat::GetMoveRandomInteger(int32 Salt, int32 Min, int32 Max) const
{
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	const uint32 Seed = FGSTN_MoveActionRules::MakeSeed(Combat ? Combat->GetSimulationFrame() : 0, StartFrame.Value, Salt);
	return FGSTN_MoveActionRules::RandomIntInRange(Seed, Min, Max);

}

void UGSTN_GA_BaseCombat::UpdateHoldUntilLandedMontage()
{
	const FGSTN_CombatTimelineData& Data = GetRunningTimelineData();
	const FGSTN_TimelineTrack_HoldUntilLanded* Track = FGSTN_HoldUntilLanded::FindTrack(Data);
	if (!Track || bRecoilPlayed.Value)
	{
		return;
	}
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	UAnimMontage* Montage = TimelineMontagePlayed ? TimelineMontagePlayed.Get() : Data.Montage.Get();
	float MontageTime = 0.f;
	if (!AbilitySystem || !Combat || !Montage || AbilitySystem->GetPlayingSyncedMontage(MontageTime) != Montage)
	{
		return;
	}
	const int32 TimelineFrame = Combat->GetEvaluatedTimelineFrame();
	if (TimelineFrame == INDEX_NONE)
	{
		return;
	}

	// Timeline frame f is the montage f steps from the start of the move (the start tick holds the montage, so after the tick of frame f it is
	// at f steps): the same mapping the frames-based loop and land times use
	const float StepSeconds = AbilitySystem->GetFixedStepMs() / 1000.f;
	const float SecondsPerFrame = StepSeconds * Data.MontagePlayRate * AbilitySystem->GetMontagePlayRateMultiplier();
	float BaseTime = 0.f;
	if (!Data.MontageSection.IsNone())
	{
		const int32 Section = Montage->GetSectionIndex(Data.MontageSection);
		if (Section != INDEX_NONE)
		{
			float SectionEnd = 0.f;
			Montage->GetSectionStartAndEndTime(Section, BaseTime, SectionEnd);
		}
	}
	const FGSTN_HoldMontageTimes Times = FGSTN_HoldUntilLanded::ResolveMontageTimes(*Track, Montage, BaseTime, SecondsPerFrame);
	// The advance of this tick, taken as a full step even in a hitstop pause: a wrap one tick early in a cyclic loop is the same pose
	const FGSTN_HoldMontageDecision Decision = FGSTN_HoldUntilLanded::ResolveMontage(*Track, Times, TimelineFrame, MontageTime, SecondsPerFrame, SecondsPerFrame);
	if (Decision.Action == EGSTN_HoldMontageAction::Wrap)
	{
		AbilitySystem->SetSyncedMontageTime(Montage, Decision.Time, false);
	}
	else if (Decision.Action == EGSTN_HoldMontageAction::Land)
	{
		UE_LOG(LogGSTNBaseCombat, Verbose, TEXT("%s: landed on timeline frame %d, montage %.3f -> %.3f"), *GetName(), TimelineFrame, MontageTime, Decision.Time);
		AbilitySystem->SetSyncedMontageTime(Montage, Decision.Time, true);
	}
}

void UGSTN_GA_BaseCombat::UpdateChargeHoldMontage()
{
	const FGSTN_CombatTimelineData& Data = GetRunningTimelineData();
	const FGSTN_TimelineTrack_ChargeHold* Track = FGSTN_ChargeHold::FindTrack(Data);
	if (!Track || Track->LoopSection.IsNone() || bRecoilPlayed.Value)
	{
		return;
	}
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	UAnimMontage* Montage = TimelineMontagePlayed ? TimelineMontagePlayed.Get() : Data.Montage.Get();
	float MontageTime = 0.f;
	if (!AbilitySystem || !Combat || !Montage || AbilitySystem->GetPlayingSyncedMontage(MontageTime) != Montage)
	{
		return;
	}
	const bool bStalled = Combat->IsChargeHoldStalled();
	const bool bReleased = Combat->IsChargeHoldReleased();
	if (!bStalled && !bReleased)
	{
		return;
	}
	const float StepSeconds = AbilitySystem->GetFixedStepMs() / 1000.f;
	const float SecondsPerFrame = StepSeconds * Data.MontagePlayRate * AbilitySystem->GetMontagePlayRateMultiplier();
	if (bReleased)
	{
		// Back on the hold frame's pose (the mapping of UpdateHoldUntilLandedMontage: after the tick of frame f the montage is at f steps); this
		// tick's advance takes it to the frame after, the one the timeline evaluates now. A tap passes here with the montage already there
		float BaseTime = 0.f;
		if (!Data.MontageSection.IsNone())
		{
			const int32 Section = Montage->GetSectionIndex(Data.MontageSection);
			float SectionEnd = 0.f;
			if (Section != INDEX_NONE)
			{
				Montage->GetSectionStartAndEndTime(Section, BaseTime, SectionEnd);
			}
		}
		const float HoldTime = BaseTime + static_cast<float>(Track->StartFrame) * SecondsPerFrame;
		if (!FMath::IsNearlyEqual(MontageTime, HoldTime, 1.e-4f))
		{
			AbilitySystem->SetSyncedMontageTime(Montage, HoldTime, false);
		}
		return;
	}
	const int32 Loop = Montage->GetSectionIndex(Track->LoopSection);
	if (Loop == INDEX_NONE)
	{
		return;
	}
	float LoopStart = 0.f;
	float LoopEnd = 0.f;
	Montage->GetSectionStartAndEndTime(Loop, LoopStart, LoopEnd);
	if (LoopEnd <= LoopStart)
	{
		return;
	}
	// Into the loop on the first stalled tick, then wrapped one tick before its end, so this tick's advance stays inside it
	if (MontageTime < LoopStart - 1.e-4f || MontageTime >= LoopEnd)
	{
		AbilitySystem->SetSyncedMontageTime(Montage, LoopStart, false);
	}
	else if (MontageTime + SecondsPerFrame >= LoopEnd - 1.e-4f)
	{
		AbilitySystem->SetSyncedMontageTime(Montage, MontageTime - (LoopEnd - LoopStart), false);
	}
}

void UGSTN_GA_BaseCombat::OnMoveKey(const FGSTN_TimelineTrack_Event& Key, int32 TrackIndex, int32 TimelineFrame)
{
	K2_OnMoveKey(Key.KeyTag, Key, TimelineFrame);
}

void UGSTN_GA_BaseCombat::OnMoveHitConfirmed(int32 NewHitGroups, int32 AllHitGroups)
{
	K2_OnMoveHitConfirmed(NewHitGroups, AllHitGroups);
}

void UGSTN_GA_BaseCombat::OnMoveEnded(EGSTN_MoveEndReason Reason)
{
	K2_OnMoveEnded(Reason);
}

void UGSTN_GA_BaseCombat::OnMoveFrame(int32 TimelineFrame)
{
	K2_OnMoveFrame(TimelineFrame);
}

int32 UGSTN_GA_BaseCombat::GetMoveTimelineFrame() const
{
	const UGSTN_CombatSimComponent* Combat = bStarted.Value ? GetCombatComponent() : nullptr;
	return Combat && IsStillTheRunningTimeline() ? Combat->GetEvaluatedTimelineFrame() : INDEX_NONE;
}

int32 UGSTN_GA_BaseCombat::GetMoveHitConfirmGroups() const
{
	const UGSTN_CombatSimComponent* Combat = bStarted.Value ? GetCombatComponent() : nullptr;
	return Combat && IsStillTheRunningTimeline() ? Combat->GetMoveHitConfirmGroups() : 0;
}

void UGSTN_GA_BaseCombat::BeginRecoil(const FGSTN_RicochetResponse& Response, float StepMs)
{
	UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	if (!Combat || !AbilitySystem)
	{
		return;
	}
	bRecoilPlayed.Value = true;
	RecoilStartClock.Value = Combat->GetCombatClock();
	RecoilLength.Value = Response.RecoilFrames;

	// The timeline's own montage gives way to the recoil's
	UAnimMontage* TimelineMontage = TimelineMontagePlayed ? TimelineMontagePlayed.Get() : GetRunningTimelineData().Montage.Get();
	float Time = 0.f;
	if (TimelineMontage && AbilitySystem->GetPlayingSyncedMontage(Time) == TimelineMontage)
	{
		AbilitySystem->StopSyncedMontage(TimelineMontage, true);
	}
	RecoilMontagePlayed = Response.RecoilMontage.Get();
	if (RecoilMontagePlayed)
	{
		AbilitySystem->PlaySyncedMontage(RecoilMontagePlayed, 0.f, 1.f, NAME_None, 1.f);
	}
	if (Response.CueTag.IsValid())
	{
		AbilitySystem->ExecuteGameplayCue(Response.CueTag, AbilitySystem->MakeEffectContext());
	}
	if (Response.bHasMovement)
	{
		Combat->ExecuteRecoilMove(Response.Movement, Response.RecoilFrames, StepMs);
	}
}

void UGSTN_GA_BaseCombat::StopRecoilMontage(bool bWasCancelled)
{
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	float Time = 0.f;
	if (RecoilMontagePlayed && AbilitySystem && AbilitySystem->GetPlayingSyncedMontage(Time) == RecoilMontagePlayed)
	{
		AbilitySystem->StopSyncedMontage(RecoilMontagePlayed, bWasCancelled);
	}
}

void UGSTN_GA_BaseCombat::ClearAwaitingAdoption()
{
	if (bAwaitingAdoption.Value)
	{
		bAwaitingAdoption.Value = false;
		if (UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent())
		{
			AbilitySystem->RemoveLooseGameplayTag(GSTNCombatTags::Ability_AwaitingAdoption);
		}
	}
}

void UGSTN_GA_BaseCombat::OnSimulationTick(const FAbilitySystemTimeStep& TimeStep)
{
	Super::OnSimulationTick(TimeStep);

	if (!IsActive())
	{
		return;
	}
	UE_LOG(LogGSTNBaseCombat, VeryVerbose, TEXT("%s: sim tick, step frame %d, started %d, awaiting %d, running %d"), *GetName(), TimeStep.ServerFrame,
		bStarted.Value, bAwaitingAdoption.Value, IsStillTheRunningTimeline());

	if (bAwaitingAdoption.Value)
	{
		const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
		const int32 Frame = Combat ? Combat->GetSimulationFrame() : INDEX_NONE;
		int32 StateStart = INDEX_NONE;
		if (Combat && Combat->IsTimelineRunning(GetClass(), StateStart) && StateStart == Frame)
		{
			// The combat tick adopted this activation in this frame: from here it is a timeline like any other
			ClearAwaitingAdoption();
			SetActivationSource(EGSTN_ActivationSource::Adopted);
			BeginTimeline(StateStart);
		}
		else if (Frame - AwaitSinceFrame.Value > MaxAdoptionWaitFrames)
		{
			// Another ability was adopted in its place, or the combat model does not know this class
			UE_LOG(LogGSTNBaseCombat, Log, TEXT("%s: not adopted within %d frames (waiting since %d, frame %d): cancelled"), *GetName(), MaxAdoptionWaitFrames, AwaitSinceFrame.Value, Frame);
			EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
		}
		return;
	}

	if (!bStarted.Value)
	{
		return;
	}

	// A ricochet: the combat state ended the timeline into its recoil, which this ability plays from the frame the state says it begins on
	if (!bRecoilPlayed.Value)
	{
		UGSTN_CombatSimComponent* Combat = GetCombatComponent();
		int32 RecoilStart = INDEX_NONE;
		const FGSTN_RicochetResponse* Response = nullptr;
		if (Combat && IsStillTheRunningTimeline() && Combat->GetRecoil(RecoilStart, Response) && Combat->GetSimulationFrame() >= RecoilStart)
		{
			BeginRecoil(*Response, static_cast<float>(TimeStep.StepMs));
		}
	}

	// The move events of the frame (CP1), while the combat state still names this timeline; the tag windows that are over close first (CP2)
	if (IsStillTheRunningTimeline())
	{
		if (CanRaiseMoveEvents())
		{
			CloseTagWindows(false);
		}
		UpdateHoldUntilLandedMontage();
		UpdateChargeHoldMontage();
		RaiseMoveEvents();
		return;
	}

	// The combat state no longer names this timeline: it ended, was replaced or was cancelled
	if (IsActive())
	{
		const UGSTN_CombatSimComponent* CombatNow = GetCombatComponent();
		int32 StateStartNow = INDEX_NONE;
		const bool bRunningNow = CombatNow && CombatNow->IsTimelineRunning(GetClass(), StateStartNow);
		UE_LOG(LogGSTNBaseCombat, Log, TEXT("%s: the combat state no longer names this timeline: ended (running %d, state start %d, own start %d, frame %d, step frame %d)"),
			*GetName(), bRunningNow, StateStartNow, StartFrame.Value, CombatNow ? CombatNow->GetSimulationFrame() : INDEX_NONE, TimeStep.ServerFrame);
		if (IsHost())
		{
			// A host outlives its timelines: the play ends (its pin runs, and may play the next one in this same frame), the ability stays unless
			// the play was interrupted and the host ends on that
			EGSTN_TimelinePlayResult Result = EGSTN_TimelinePlayResult::Completed;
			if (FinishTimelinePlay(false, false, Result) && IsActive() && !bStarted.Value
				&& FGSTN_TimelinePlayRules::ShouldHostEndAfterPlay(Result, bEndWhenTimelineInterrupted))
			{
				EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
			}
			return;
		}
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UGSTN_GA_BaseCombat::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ClearAwaitingAdoption();
	// The play under way ends with the ability (On Move Ended, then the node's pin, while the ability is still active)
	EGSTN_TimelinePlayResult Result = EGSTN_TimelinePlayResult::Cancelled;
	FinishTimelinePlay(bWasCancelled, true, Result);
	CloseTagWindows(true);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UGSTN_GA_BaseCombat::FinishTimelinePlay(bool bWasCancelled, bool bAbilityEnding, EGSTN_TimelinePlayResult& OutResult)
{
	OutResult = EGSTN_TimelinePlayResult::Cancelled;
	if (!bStarted.Value)
	{
		return false;
	}
	bool bRaiseEnded = false;
	EGSTN_MoveEndReason EndReason = EGSTN_MoveEndReason::Interrupted;
	{
		// Why it ends, read before the cleanup below resets the recoil and the entry
		{
			const FGSTN_CombatTimelineData& Data = GetRunningTimelineData();
			EndReason = FGSTN_MoveEventRules::ResolveEndReason(bWasCancelled, bRecoilPlayed.Value,
				FGSTN_MoveEventRules::EndReasonFrame(bWasCancelled, EvaluatedFrame.Value, GetEndRuleFrame(Data)), Data.TotalFrames, Data.GetTailStartFrame());
			bRaiseEnded = CanRaiseMoveEvents() && IsActive();
		}

		// Stop the montage only if it is still this ability's: another timeline may have started its own in the same frame
		// The montage BeginTimeline played; after a rollback that restored a started state without it, the one of the running data
		UAnimMontage* Montage = TimelineMontagePlayed ? TimelineMontagePlayed.Get() : GetRunningTimelineData().Montage.Get();
		UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
		float Time = 0.f;
		const bool bOnSlot = Montage && AbilitySystem && AbilitySystem->GetPlayingSyncedMontage(Time) == Montage;
		if (bOnSlot && ShouldReleaseMontageOnEnd(bWasCancelled))
		{
			// Owner rule (2026-11-15): the end of the timeline is not the end of its animation. The montage plays on to its own end and
			// blend-out; the next action stops it (StopReleasedMontages) or replaces it with its own
			bMontageReleased.Value = true;
			ReleasedMontage = Montage;
		}
		else if (bOnSlot)
		{
			// The data's blend-out on an end or a tail cancel (a recoil already took the slot, so it never gets here with the timeline's montage)
			float BlendOutSeconds = -1.f;
			bool bHoldPose = false;
			ResolveMontageStop(BlendOutSeconds, bHoldPose);
			AbilitySystem->StopSyncedMontageWithBlend(Montage, bWasCancelled, BlendOutSeconds, bHoldPose);
		}
		if (bRecoilPlayed.Value)
		{
			// The locked frames of the recoil are over when the clock moved that far: the montage then plays on as the cancellable tail. An
			// end before that (a hit, another ability) cuts the recoil short, and its montage with it
			const bool bLockedOver = !bWasCancelled && FGSTN_CombatClock::Elapsed(GetCombatClock(), RecoilStartClock.Value) >= RecoilLength.Value;
			if (!bLockedOver)
			{
				StopRecoilMontage(bWasCancelled);
			}
			bRecoilPlayed.Value = false;
		}
		bStarted.Value = false;
		RunningEntry.Value = INDEX_NONE;
		TimelineMontagePlayed = nullptr;
		EvaluatedFrame.Value = INDEX_NONE;
		ReportedHitGroups.Value = 0;
	}
	// The tag windows of Open Move Tag Window last at most as long as the move (CP2)
	CloseTagWindows(true);
	const int32 TaskIndex = PlayTaskIndex.Value;
	PlayTaskIndex.Value = INDEX_NONE;
	OutResult = FGSTN_TimelinePlayRules::ResolveResult(EndReason, bAbilityEnding);
	// After the cleanup (bStarted is false, so a handler that ends the ability again does not raise it twice), before the ability system's own
	// end: the ability is still active, so the handler may still apply an effect, send an event, or play the next timeline
	if (bRaiseEnded)
	{
		OnMoveEnded(EndReason);
		if (PredictionTasksInstances.IsValidIndex(TaskIndex))
		{
			UBasePredictionTask* RawTask = PredictionTasksInstances[TaskIndex];
			if (UGSTN_PlayCombatTimelineTask* Task = Cast<UGSTN_PlayCombatTimelineTask>(RawTask))
			{
				Task->HandleEnded(OutResult, EndReason);
			}
			else if (UGSTN_PlayNamedTimelineTask* NamedTask = Cast<UGSTN_PlayNamedTimelineTask>(RawTask))
			{
				NamedTask->HandleEnded(OutResult, EndReason);
			}
		}
	}
	return true;
}

UGSTN_PlayCombatTimelineTask* UGSTN_GA_BaseCombat::GetPlayTask() const
{
	return PredictionTasksInstances.IsValidIndex(PlayTaskIndex.Value) ? Cast<UGSTN_PlayCombatTimelineTask>(PredictionTasksInstances[PlayTaskIndex.Value]) : nullptr;
}

EGSTN_TimelineStartRefusal UGSTN_GA_BaseCombat::PlayTimeline(const UGSTN_CombatTimeline* PlayedTimeline, int32 TaskIndex)
{
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	const UGSTN_CombatTableSet* Set = Combat ? Combat->GetActiveTableSet() : nullptr;
	const int32 Entry = Set ? Set->FindPlayEntry(GetClass(), PlayedTimeline) : INDEX_NONE;
	return StartPlayEntry(Entry, TaskIndex, GetNameSafe(PlayedTimeline), TEXT("add it to Playable Timelines"));
}

EGSTN_TimelineStartRefusal UGSTN_GA_BaseCombat::PlayPhase(FName PhaseName, int32 TaskIndex)
{
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	const UGSTN_CombatTableSet* Set = Combat ? Combat->GetActiveTableSet() : nullptr;
	const UGSTN_MoveDefinition* Move = GetMoveDefinition();
	const int32 Entry = Set && Move ? Set->FindPhaseEntry(GetClass(), Move, PhaseName) : INDEX_NONE;
	return StartPlayEntry(Entry, TaskIndex, FString::Printf(TEXT("phase %s of %s"), *PhaseName.ToString(), *GetNameSafe(Move)),
		Move ? TEXT("add the phase to the active variant of the move asset") : TEXT("Play Phase needs a move asset: bind the ability through a Move Definition"));
}

UGSTN_MoveDefinition* UGSTN_GA_BaseCombat::GetMoveDefinition() const
{
	if (ActivationMoveEntry.Value == INDEX_NONE || !IsInstantiated())
	{
		return nullptr;
	}
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	const UGSTN_CombatTableSet* Set = Combat ? Combat->GetActiveTableSet() : nullptr;
	// Checked against the class, as GetRunningTimelineData does: a set of another revision may hold another move at that index
	return Set && Set->TimelineRegistry.IsValidIndex(ActivationMoveEntry.Value) && Set->TimelineRegistry[ActivationMoveEntry.Value] == GetClass()
		? const_cast<UGSTN_MoveDefinition*>(Set->GetMoveDefinition(ActivationMoveEntry.Value)) : nullptr;
}

float UGSTN_GA_BaseCombat::GetMoveParam(FGameplayTag Param, float DefaultValue) const
{
	const UGSTN_MoveDefinition* Move = GetMoveDefinition();
	return Move ? Move->GetParameter(Param, NAME_None, DefaultValue) : DefaultValue;
}

int32 UGSTN_GA_BaseCombat::GetMoveVariable(FName Name) const
{
	const UGSTN_MoveDefinition* Move = GetMoveDefinition();
	EGSTN_MoveVariableType Type = EGSTN_MoveVariableType::Int;
	int32 Slot = INDEX_NONE;
	if (!Move || !Move->FindVariable(Name, Type, Slot))
	{
		return 0;
	}
	return Type == EGSTN_MoveVariableType::Int ? GetMoveInt(Slot) : (GetMoveBool(Slot) ? 1 : 0);
}

bool UGSTN_GA_BaseCombat::SetMoveVariable(FName Name, int32 Value)
{
	const UGSTN_MoveDefinition* Move = GetMoveDefinition();
	EGSTN_MoveVariableType Type = EGSTN_MoveVariableType::Int;
	int32 Slot = INDEX_NONE;
	if (!Move || !Move->FindVariable(Name, Type, Slot))
	{
		UE_LOG(LogGSTNBaseCombat, Warning, TEXT("%s: Set Move Variable %s refused: %s"), *GetName(), *Name.ToString(),
			Move ? TEXT("the move asset does not declare it (Variables)") : TEXT("no move asset started this ability"));
		return false;
	}
	return Type == EGSTN_MoveVariableType::Int ? SetMoveInt(Slot, Value) : SetMoveBool(Slot, Value != 0);
}

EGSTN_TimelineStartRefusal UGSTN_GA_BaseCombat::PlayNamedTimeline(FName PhaseName, int32 TaskIndex)
{
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	const UGSTN_CombatTableSet* Set = Combat ? Combat->GetActiveTableSet() : nullptr;
	const int32 Entry = Set ? Set->FindNamedPlayEntry(GetClass(), PhaseName) : INDEX_NONE;
	return StartPlayEntry(Entry, TaskIndex, PhaseName.ToString(), TEXT("add the phase to NamedTimelines"));
}

EGSTN_TimelineStartRefusal UGSTN_GA_BaseCombat::StartPlayEntry(int32 Entry, int32 TaskIndex, const FString& TargetLabel, const TCHAR* MissingHint)
{
	UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	// Checked before the running play is touched, so a refused Play changes nothing
	EGSTN_TimelineStartRefusal Refusal = FGSTN_TimelinePlayRules::CheckStart(IsActive() && AbilitySystem && AbilitySystem->IsInSimulationTick(),
		AbilitySystem && AbilitySystem->GetIsRestoringFrame(), false, Entry != INDEX_NONE);
	if (Refusal != EGSTN_TimelineStartRefusal::None)
	{
		UE_LOG(LogGSTNBaseCombat, Warning, TEXT("%s: Play timeline %s refused (%d): %s"), *GetName(), *TargetLabel, static_cast<int32>(Refusal),
			Refusal == EGSTN_TimelineStartRefusal::NotRegistered ? MissingHint : TEXT("call it from the ability's simulation (its events, a pin of a task)"));
		return Refusal;
	}

	// The play under way gives way: its pin says Interrupted and its montage is stopped (the new one takes the slot in this frame)
	EGSTN_TimelinePlayResult Previous = EGSTN_TimelinePlayResult::Interrupted;
	FinishTimelinePlay(true, false, Previous);
	if (bStarted.Value)
	{
		// The pin of the previous play played another one: that one gives way too, once (a pin that keeps replaying is refused below)
		FinishTimelinePlay(true, false, Previous);
	}
	if (!IsActive() || bStarted.Value)
	{
		// The pin of the previous play ended the ability
		return EGSTN_TimelineStartRefusal::OutsideSimulation;
	}

	bool bCommitDue = false;
	Refusal = Combat->StartTimelineFromAbility(Entry, bCommitDue);
	if (Refusal != EGSTN_TimelineStartRefusal::None)
	{
		return Refusal;
	}
	// The commit of a played timeline is the ability's own business (Commit Ability): bCommitDue is not acted on here

	PlayTaskIndex.Value = TaskIndex;
	if (PredictionTasksInstances.IsValidIndex(PlayTaskIndex.Value))
	{
		if (UBasePredictionTask* Task = PredictionTasksInstances[PlayTaskIndex.Value])
		{
			Task->ActivateTask();
		}
	}
	BeginTimeline(Combat->GetSimulationFrame());
	return EGSTN_TimelineStartRefusal::None;
}

bool UGSTN_GA_BaseCombat::ShouldReleaseMontageOnEnd(bool bWasCancelled) const
{
	const FGSTN_CombatTimelineData& Data = GetRunningTimelineData();
	// Same "ended by itself" test as ResolveMontageStop: the ability sees the end on the timeline's last frame or the one after
	return !bWasCancelled && Data.TotalFrames > 0 && GetEndRuleFrame(Data) >= Data.TotalFrames - 1 && Data.EndBlendOutFrames < 0;
}

void UGSTN_GA_BaseCombat::StopReleasedMontages(UAbilitySystemComponent& AbilitySystem)
{
	UNpAbilitySystemComponent* NpAbilitySystem = Cast<UNpAbilitySystemComponent>(&AbilitySystem);
	if (!NpAbilitySystem)
	{
		return;
	}
	float Time = 0.f;
	UAnimMontage* Playing = NpAbilitySystem->GetPlayingSyncedMontage(Time);
	for (const FGameplayAbilitySpec& Spec : AbilitySystem.GetActivatableAbilities())
	{
		for (UGameplayAbility* Instance : Spec.GetAbilityInstances())
		{
			UGSTN_GA_BaseCombat* Combat = Cast<UGSTN_GA_BaseCombat>(Instance);
			if (!Combat || !Combat->bMontageReleased.Value)
			{
				continue;
			}
			Combat->bMontageReleased.Value = false;
			// Only while it is still that montage on the slot: one that ended or was replaced since is left alone. Interrupted, so the
			// montage's end notifies say it did not finish; the presentation leaves with the montage's own blend-out
			if (Playing && Combat->ReleasedMontage == Playing)
			{
				NpAbilitySystem->StopSyncedMontage(Playing, true);
				Playing = nullptr;
			}
		}
	}
}

void UGSTN_GA_BaseCombat::ResolveMontageStop(float& OutBlendOutSeconds, bool& bOutHoldPose) const
{
	OutBlendOutSeconds = -1.f;
	bOutHoldPose = false;
	const FGSTN_CombatTimelineData& Data = GetRunningTimelineData();
	const int32 Frame = GetEndRuleFrame(Data);
	const int32 Total = Data.TotalFrames;
	int32 BlendFrames = INDEX_NONE;
	// The ability sees the end on the frame the combat state cleared the timeline: its last frame or the one after
	if (Total > 0 && Frame >= Total - 1)
	{
		BlendFrames = Data.EndBlendOutFrames;
	}
	else
	{
		const int32 TailStart = Data.Tail.ResolveStartFrame(Total, Data.FirstActionableFrame);
		if (TailStart != INDEX_NONE && Frame >= TailStart)
		{
			// The tail was cancelled (a stick move, a jump, a command): the blend its data names, until now not applied anywhere
			BlendFrames = Data.Tail.ResolveBlendOutFrames(Total, Data.FirstActionableFrame);
		}
	}
	if (BlendFrames < 0)
	{
		return;
	}
	// The fixed step of the simulation turns the data's frames into the blend's seconds
	const UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	const float StepMs = AbilitySystem != nullptr ? AbilitySystem->GetFixedStepMs() : static_cast<float>(FGSTN_SimRate::StepMs);
	OutBlendOutSeconds = static_cast<float>(BlendFrames) * StepMs / 1000.f;
	bOutHoldPose = Data.bHoldPoseOnEnd;
}

int32 UGSTN_GA_BaseCombat::GetEndRuleFrame(const FGSTN_CombatTimelineData& Data) const
{
	// A Hold Until Landed move stands on a frame for the whole fall and skips frames on the touchdown: the combat clock (which runs through a
	// stall) says nothing about where its timeline is. The frame the clock last evaluated does. Every other move keeps the combat clock
	// A Charge Hold stands on its hold frame as long as the button is held: the same
	if (EvaluatedFrame.Value != INDEX_NONE && (FGSTN_HoldUntilLanded::FindTrack(Data) || FGSTN_ChargeHold::FindTrack(Data)))
	{
		return EvaluatedFrame.Value;
	}
	return GetTimelineFrame();
}

int32 UGSTN_GA_BaseCombat::GetTimelineFrame() const
{
	return bStarted.Value ? FGSTN_CombatClock::Elapsed(GetCombatClock(), StartClock.Value) : 0;
}
