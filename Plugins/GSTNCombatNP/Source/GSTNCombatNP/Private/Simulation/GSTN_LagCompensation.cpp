// Combat simulation (GAS-NPP fork): lag compensation of the attacker side (combat-m4-hits 9, M4 H10).

#include "Simulation/GSTN_LagCompensation.h"

#include "NetworkPredictionLagCompensation.h"
#include "NetworkPredictionTickState.h"
#include "NetworkPredictionWorldManager.h"
#include "Rules/GSTN_CombatRules.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "World/GSTN_CombatWorldSubsystem.h"
#include "World/GSTN_StepSnapshot.h"

bool GSTNLagComp::ShouldRewind(bool bRemoteView, const UGSTN_CombatRules* Rules)
{
	return bRemoteView && Rules && Rules->bUseLagCompensation && Rules->GetFighterRewindCapMs() > 0;
}

float GSTNLagComp::RewindTimeOfCommand(float CurrentMs, const FGSTN_InputViewContext& ViewContext, int32 CapMs)
{
	return ClampRewindTime(CurrentMs, CurrentMs - static_cast<float>(ViewContext.ViewDelayMs), CapMs);
}

float GSTNLagComp::ClampRewindTime(float CurrentMs, float RequestedMs, int32 MaxRewindMs)
{
	const float Oldest = CurrentMs - static_cast<float>(FMath::Max(MaxRewindMs, 0));
	return FMath::Clamp(RequestedMs, FMath::Min(Oldest, CurrentMs), CurrentMs);
}

void GSTNLagComp::BuildOverlay(const FGSTN_StepSnapshot& Source, int32 AttackerId, float RewindMs, const UGSTN_CombatWorldSubsystem& World, FPoseProvider Pose, FGSTN_StepSnapshot& Out)
{
	BuildOverlay(Source, AttackerId, [RewindMs](int32) { return RewindMs; }, World, Pose, Out);
}

void GSTNLagComp::BuildOverlay(const FGSTN_StepSnapshot& Source, int32 AttackerId, FRewindTimeOfEntity RewindMsOf, const UGSTN_CombatWorldSubsystem& World, FPoseProvider Pose, FGSTN_StepSnapshot& Out)
{
	Out = Source;
	for (FGSTN_SnapshotEntry& Entry : Out.Entries)
	{
		if (Entry.EntityId == AttackerId)
		{
			continue;
		}
		FGSTN_EntityHistoryRecord Record;
		if (!World.SampleHistory(Entry.EntityId, RewindMsOf(Entry.EntityId), Record, true))
		{
			continue;
		}
		FTransform Rewound = Record.Transform;
		FTransform Provided;
		if (Pose(Entry.EntityId, Provided))
		{
			Rewound = Provided;
		}
		Rewound.SetScale3D(Entry.Transform.GetScale3D());
		Entry.Transform = Rewound;
		Entry.CombatRootOffset = Record.CombatRootOffset;
		Entry.Facing = Rewound.GetUnitAxis(EAxis::X);
		Entry.Velocity = Record.Velocity;
		Entry.Reaction = Record.Reaction;
		Entry.Extension = Record.Extension;
		Entry.ExtraHurtboxes = Record.ExtraHurtboxes;
		Entry.HurtPose = Record.HurtPose;
		if (!Entry.HurtPose.IsDefault())
		{
			// The rewound pose (a limb stretched then) can reach further than the present one; the radius only grows
			Entry.BoundRadius = FMath::Max(Entry.BoundRadius, static_cast<float>(Entry.HurtPose.ComputeBoundRadius(Entry.Hurtboxes)));
		}
		if (!Entry.ExtraHurtboxes.IsEmpty())
		{
			// The rewound bubble can be larger than the present one the entry's radius was built from; the radius never shrinks, so the broadphase stays a superset
			Entry.BoundRadius = FMath::Max(Entry.BoundRadius, static_cast<float>(GSTNExtraHurtboxes::ComputeBoundRadius(Entry.ExtraHurtboxes)));
		}
		Entry.bInHitstop = Record.Reaction.HasFlag(GSTNVictimReactionFlags::InHitstop);
	}
	Out.BuildGrid(UGSTN_CombatWorldSubsystem::DefaultCellSize);
}

FGSTN_LagCompRewindScope::FGSTN_LagCompRewindScope(UNetworkPredictionWorldManager* InManager, AActor* Requester, float RewindMs)
	: Manager(InManager)
{
	if (Manager && Requester)
	{
		bRewound = Manager->RewindActors(Requester, RewindMs);
	}
}

FGSTN_LagCompRewindScope::~FGSTN_LagCompRewindScope()
{
	if (Manager && bRewound)
	{
		Manager->UnwindActors();
	}
}

const FGSTN_StepSnapshot* UGSTN_CombatSimComponent::ResolveAttackerSnapshot(const FNetSimTimeStep& TimeStep, const FGSTN_StepSnapshot* Shared)
{
	AActor* Owner = GetOwner();
	UGSTN_CombatWorldSubsystem* World = WorldSubsystem.Get();
	// A player the handshake did not mark as remote (the host's own, AI) hits the present, which is what it shows. A command at the present
	// (no interpolated view yet, the first frames of a connection) does too. The flag comes from the frame's table set, never from a role.
	// The remote player's own client has the same flag (the loadout replicates) but keeps no ring: its step snapshot already holds the
	// interpolated proxies it shows, so only the machine that records the history (the one that judges hits) rewinds
	if (!Shared || !Owner || !World || !World->IsRecordingHistory() || !GSTNLagComp::ShouldRewind(Tables().bRemoteView, CombatRules)
		|| FrameViewContext.IsPresent())
	{
		return Shared;
	}
	UNetworkPredictionWorldManager* Manager = Owner->GetWorld() ? Owner->GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>() : nullptr;
	if (!Manager)
	{
		return Shared;
	}

	// The step starts at the end stamp of the previous frame, which is what the history holds as the newest and what the fork's
	// GetCurrentLagCompensationTimeMS gives on the authority during the tick: taken from the step, so it is a function of the frame only
	const float Current = static_cast<float>(TimeStep.TotalSimulationTime);
	// Fighters (registered entities, the 1v1) are rewound at most the PvP cap; a provider's entities (minions, PvE) up to the ring, MaxRewindMs
	// (owner decision 5A). One command, two caps: a minion hit at the edge of a slow view is not denied by the fighters' tighter cap
	const float Applied = GSTNLagComp::RewindTimeOfCommand(Current, FrameViewContext, CombatRules->GetFighterRewindCapMs());
	const float AppliedProvider = GSTNLagComp::RewindTimeOfCommand(Current, FrameViewContext, CombatRules->MaxRewindMs);
	{
		// The actors are back in the present when the scope ends, before the overlay is used
		FGSTN_LagCompRewindScope Scope(Manager, Owner, Applied);
		GSTNLagComp::BuildOverlay(*Shared, RegisteredEntityId,
			[World, Applied, AppliedProvider](int32 EntityId) { return World->IsRegisteredEntity(EntityId) ? Applied : AppliedProvider; }, *World,
			[World](int32 EntityId, FTransform& OutPose)
			{
				const AActor* Victim = World->FindOwnerActor(EntityId);
				if (!Victim || !Victim->FindComponentByClass<UNetworkPredictionLagCompensation>())
				{
					return false;
				}
				OutPose = Victim->GetActorTransform();
				return true;
			}, LagCompOverlay);
	}
	++LagCompRewinds;
	LagCompLastRequestedMs = Current - static_cast<float>(FrameViewContext.ViewDelayMs);
	LagCompLastAppliedMs = Applied;
	LagCompLastCurrentMs = Current;
	return &LagCompOverlay;
}

FString UGSTN_CombatSimComponent::GetLagCompInfo() const
{
	return FString::Printf(TEXT("%d,%.1f,%.1f,%.1f"), LagCompRewinds, LagCompLastRequestedMs, LagCompLastAppliedMs, LagCompLastCurrentMs);
}