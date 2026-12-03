// Combat simulation (GAS-NPP fork).

#include "World/GSTN_CombatWorldSubsystem.h"

#include "Algo/BinarySearch.h"
#include "Algo/StableSort.h"
#include "Components/ActorComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Hits/GSTN_HurtboxTypes.h"

const FGSTN_SnapshotEntry* FGSTN_StepSnapshot::Find(int32 EntityId) const
{
	const int32 Index = Algo::LowerBoundBy(Entries, EntityId, &FGSTN_SnapshotEntry::EntityId);
	return Entries.IsValidIndex(Index) && Entries[Index].EntityId == EntityId ? &Entries[Index] : nullptr;
}

FIntVector FGSTN_StepSnapshot::CellOf(const FVector& Point) const
{
	return FIntVector(FMath::FloorToInt32(Point.X / CellSize), FMath::FloorToInt32(Point.Y / CellSize), FMath::FloorToInt32(Point.Z / CellSize));
}

void FGSTN_StepSnapshot::BuildGrid(double DefaultCellSize)
{
	Cells.Reset();
	double LargestRadius = 0.0;
	for (const FGSTN_SnapshotEntry& Entry : Entries)
	{
		LargestRadius = FMath::Max(LargestRadius, static_cast<double>(Entry.BoundRadius));
	}
	// Twice the largest extent: no entity spans more than two cells on an axis
	CellSize = LargestRadius > 0.0 ? FMath::Max(2.0 * LargestRadius, 1.0) : DefaultCellSize;

	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FGSTN_SnapshotEntry& Entry = Entries[Index];
		const FVector Center = Entry.Transform.GetLocation() + Entry.CombatRootOffset;
		const FVector Extent(Entry.BoundRadius);
		const FIntVector Min = CellOf(Center - Extent);
		const FIntVector Max = CellOf(Center + Extent);
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
			{
				for (int32 Z = Min.Z; Z <= Max.Z; ++Z)
				{
					Cells.FindOrAdd(FIntVector(X, Y, Z)).Add(Index);
				}
			}
		}
	}
}

void FGSTN_StepSnapshot::QueryCandidates(const FBox& Box, TArray<int32>& OutEntryIndices) const
{
	OutEntryIndices.Reset();
	const FIntVector Min = CellOf(Box.Min);
	const FIntVector Max = CellOf(Box.Max);
	const int64 CellCount = static_cast<int64>(Max.X - Min.X + 1) * (Max.Y - Min.Y + 1) * (Max.Z - Min.Z + 1);

	if (CellCount > Cells.Num() * 4 + 64)
	{
		// A box much larger than the populated grid: walking its cells costs more than looking at every entry
		for (int32 Index = 0; Index < Entries.Num(); ++Index)
		{
			OutEntryIndices.Add(Index);
		}
	}
	else
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
			{
				for (int32 Z = Min.Z; Z <= Max.Z; ++Z)
				{
					if (const TArray<int32>* Cell = Cells.Find(FIntVector(X, Y, Z)))
					{
						OutEntryIndices.Append(*Cell);
					}
				}
			}
		}
		OutEntryIndices.Sort();
		for (int32 Index = OutEntryIndices.Num() - 1; Index > 0; --Index)
		{
			if (OutEntryIndices[Index] == OutEntryIndices[Index - 1])
			{
				OutEntryIndices.RemoveAt(Index, EAllowShrinking::No);
			}
		}
	}

	// The cells are a coarse filter: keep the entries whose bounding sphere touches the box
	OutEntryIndices.RemoveAll([this, &Box](int32 Index)
	{
		const FGSTN_SnapshotEntry& Entry = Entries[Index];
		const FVector Center = Entry.Transform.GetLocation() + Entry.CombatRootOffset;
		return FVector::DistSquared(Center, Box.GetClosestPointTo(Center)) > FMath::Square(static_cast<double>(Entry.BoundRadius));
	});
}

void UGSTN_CombatWorldSubsystem::RegisterKOZone(const AGSTN_KOZone* Zone, const FTransform& Transform, const FVector& HalfExtent)
{
	UnregisterKOZone(Zone);
	FKOZoneEntry& Entry = KOZones.AddDefaulted_GetRef();
	Entry.Zone = Zone;
	Entry.Bounds.Transform = Transform;
	Entry.Bounds.Transform.SetScale3D(FVector::OneVector);
	Entry.Bounds.HalfExtent = HalfExtent;
}

void UGSTN_CombatWorldSubsystem::UnregisterKOZone(const AGSTN_KOZone* Zone)
{
	KOZones.RemoveAll([Zone](const FKOZoneEntry& Entry) { return !Entry.Zone.IsValid() || Entry.Zone.Get() == Zone; });
}

bool UGSTN_CombatWorldSubsystem::IsInKOZone(const FVector& Location) const
{
	for (const FKOZoneEntry& Entry : KOZones)
	{
		if (Entry.Bounds.Contains(Location))
		{
			return true;
		}
	}
	return false;
}

UGSTN_CombatWorldSubsystem* UGSTN_CombatWorldSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UGSTN_CombatWorldSubsystem>() : nullptr;
}

bool UGSTN_CombatWorldSubsystem::RegisterEntity(int32 EntityId, IGSTN_SnapshotSource& Source, UObject* Owner, FGenericTeamId Team, const UGSTN_HurtboxSetDefinition* Hurtboxes)
{
	if (EntityId < 0)
	{
		return false;
	}
	const int32 Index = Algo::LowerBoundBy(Registry, EntityId, &FRegistryEntry::EntityId);
	if (Registry.IsValidIndex(Index) && Registry[Index].EntityId == EntityId)
	{
		return false;
	}
	FRegistryEntry Entry;
	Entry.EntityId = EntityId;
	Entry.Source = &Source;
	Entry.Owner = Owner;
	Entry.bHasOwner = Owner != nullptr;
	Entry.Team = Team;
	Entry.Hurtboxes = Hurtboxes;
	Registry.Insert(Entry, Index);
	// The new fighter's capsule and every other fighter's ignore each other (the pushboxes keep them apart)
	if (AActor* Actor = GetOwnerActorOf(Owner))
	{
		for (const FRegistryEntry& Other : Registry)
		{
			AActor* OtherActor = Other.EntityId != EntityId ? GetOwnerActorOf(Other.Owner.Get()) : nullptr;
			if (OtherActor && OtherActor != Actor)
			{
				AddMoveIgnore(Actor, OtherActor);
				AddMoveIgnore(OtherActor, Actor);
			}
		}
	}
	InvalidateSnapshot();
	return true;
}

void UGSTN_CombatWorldSubsystem::UnregisterEntity(int32 EntityId)
{
	const int32 Index = Algo::LowerBoundBy(Registry, EntityId, &FRegistryEntry::EntityId);
	if (Registry.IsValidIndex(Index) && Registry[Index].EntityId == EntityId)
	{
		if (AActor* Actor = GetOwnerActorOf(Registry[Index].Owner.Get()))
		{
			for (const FRegistryEntry& Other : Registry)
			{
				AActor* OtherActor = Other.EntityId != EntityId ? GetOwnerActorOf(Other.Owner.Get()) : nullptr;
				if (OtherActor && OtherActor != Actor)
				{
					RemoveMoveIgnore(Actor, OtherActor);
					RemoveMoveIgnore(OtherActor, Actor);
				}
			}
		}
		Registry.RemoveAt(Index);
		InvalidateSnapshot();
	}
}

AActor* UGSTN_CombatWorldSubsystem::GetOwnerActorOf(UObject* Owner)
{
	if (AActor* Actor = Cast<AActor>(Owner))
	{
		return Actor;
	}
	const UActorComponent* Component = Cast<UActorComponent>(Owner);
	return Component ? Component->GetOwner() : nullptr;
}

void UGSTN_CombatWorldSubsystem::AddMoveIgnore(AActor* Owner, AActor* Other)
{
	if (!Owner || !Other || Owner == Other)
	{
		return;
	}
	int32& Count = MoveIgnoreCounts.FindOrAdd(TPair<TObjectKey<AActor>, TObjectKey<AActor>>(Owner, Other));
	if (Count++ == 0)
	{
		if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Owner->GetRootComponent()))
		{
			Root->IgnoreActorWhenMoving(Other, true);
		}
	}
}

void UGSTN_CombatWorldSubsystem::RemoveMoveIgnore(AActor* Owner, AActor* Other)
{
	if (!Owner || !Other)
	{
		return;
	}
	const TPair<TObjectKey<AActor>, TObjectKey<AActor>> Key(Owner, Other);
	int32* Count = MoveIgnoreCounts.Find(Key);
	if (!Count)
	{
		return;
	}
	if (--(*Count) <= 0)
	{
		MoveIgnoreCounts.Remove(Key);
		if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Owner->GetRootComponent()))
		{
			Root->IgnoreActorWhenMoving(Other, false);
		}
	}
}

int32 UGSTN_CombatWorldSubsystem::GetMoveIgnoreCount(const AActor* Owner, const AActor* Other) const
{
	const int32* Count = MoveIgnoreCounts.Find(TPair<TObjectKey<AActor>, TObjectKey<AActor>>(Owner, Other));
	return Count ? *Count : 0;
}

bool UGSTN_CombatWorldSubsystem::RegisterProvider(IGSTN_HittableProvider* Provider)
{
	if (!Provider)
	{
		return false;
	}
	const int32 Id = Provider->GetProviderId();
	const int32 Index = Algo::LowerBoundBy(Providers, Id, [](const IGSTN_HittableProvider* Other) { return Other->GetProviderId(); });
	if (Providers.IsValidIndex(Index) && Providers[Index]->GetProviderId() == Id)
	{
		return false;
	}
	Providers.Insert(Provider, Index);
	InvalidateSnapshot();
	return true;
}

void UGSTN_CombatWorldSubsystem::UnregisterProvider(IGSTN_HittableProvider* Provider)
{
	if (Providers.Remove(Provider) > 0)
	{
		InvalidateSnapshot();
	}
}

bool UGSTN_CombatWorldSubsystem::PostHit(int32 EntityId, const FGSTN_HitInboxEntry& Entry)
{
	return PostToInbox(EntityId, Entry.ToInboxEntry());
}

FGSTN_FoundEntity UGSTN_CombatWorldSubsystem::FindEntity(int32 EntityId) const
{
	FGSTN_FoundEntity Found;
	const uint8 Kind = GSTNEntityKinds::KindOfEntityId(EntityId);
	if (Kind == GSTNEntityKinds::Minion)
	{
		for (IGSTN_HittableProvider* Provider : Providers)
		{
			if (Provider->GetEntityKind() == GSTNEntityKinds::Minion)
			{
				Found.Kind = Kind;
				Found.Provider = Provider;
				break;
			}
		}
		return Found;
	}
	if (Kind != GSTNEntityKinds::Fighter)
	{
		return Found;
	}
	const int32 Index = Algo::LowerBoundBy(Registry, EntityId, &FRegistryEntry::EntityId);
	if (!Registry.IsValidIndex(Index) || Registry[Index].EntityId != EntityId)
	{
		return Found;
	}
	const FRegistryEntry& Registered = Registry[Index];
	if ((Registered.bHasOwner && !Registered.Owner.IsValid()) || !Registered.Source)
	{
		return Found;
	}
	Found.Kind = Kind;
	Found.Source = Registered.Source;
	return Found;
}

bool UGSTN_CombatWorldSubsystem::PostToInbox(int32 EntityId, const FGSTN_InboxEntry& Entry)
{
	uint16 Generation = 0;
	if (GSTNEntityKinds::IsMinionEntityId(EntityId))
	{
		// The sender acted on the held snapshot: its entry carries the slot generation the hit was aimed at
		if (const FGSTN_SnapshotEntry* Held = Snapshot.Find(EntityId))
		{
			Generation = Held->Generation;
		}
	}
	return PostToInbox(EntityId, Generation, Entry);
}

bool UGSTN_CombatWorldSubsystem::PostToInbox(int32 EntityId, uint16 Generation, const FGSTN_InboxEntry& Entry)
{
	const FGSTN_FoundEntity Found = FindEntity(EntityId);
	if (Found.Source)
	{
		return Found.Source->PostToInbox(Entry);
	}
	return Found.Provider && Found.Provider->PostToEntityInbox(EntityId, Generation, Entry);
}

void UGSTN_CombatWorldSubsystem::InvalidateSnapshot()
{
	bSnapshotInvalid = true;
}

double UGSTN_CombatWorldSubsystem::ComputeBoundRadius(const UGSTN_HurtboxSetDefinition* Hurtboxes)
{
	double Radius = 0.0;
	if (Hurtboxes)
	{
		for (const FGSTN_Hurtbox& Hurtbox : Hurtboxes->Hurtboxes)
		{
			const FTransform& Local = Hurtbox.Shape.Local;
			Radius = FMath::Max(Radius, Local.GetLocation().Size() + Hurtbox.Shape.Extent.GetMax() * Local.GetScale3D().GetAbsMax());
		}
	}
	return Radius;
}

void UGSTN_CombatWorldSubsystem::RequestHistory(int32 InHistoryMs)
{
	HistoryMs = FMath::Max(HistoryMs, InHistoryMs);
}

FGSTN_EntityHistoryRecord& FGSTN_EntityHistoryRing::Push(int32 Capacity)
{
	Capacity = FMath::Max(Capacity, 1);
	if (Slots.Num() != Capacity)
	{
		SetCapacity(Capacity);
	}
	int32 Slot;
	if (Count == Capacity)
	{
		Slot = Head;
		Head = (Head + 1) % Capacity;
	}
	else
	{
		Slot = (Head + Count) % Capacity;
		++Count;
	}
	return Slots[Slot];
}

void FGSTN_EntityHistoryRing::SetCapacity(int32 Capacity)
{
	const int32 Keep = FMath::Min(Count, Capacity);
	TArray<FGSTN_EntityHistoryRecord> Linear;
	Linear.Reserve(Capacity);
	for (int32 Index = Count - Keep; Index < Count; ++Index)
	{
		Linear.Add(MoveTemp(Slots[(Head + Index) % Slots.Num()]));
	}
	Linear.SetNum(Capacity);
	Slots = MoveTemp(Linear);
	Head = 0;
	Count = Keep;
}

void UGSTN_CombatWorldSubsystem::RecordHistory(const FGSTN_StepSnapshot& Source, float SimTimeMs, float StepMs)
{
	// A frame at or before the newest record is a re-simulation: what the ring holds from there on was written by state that no longer exists
	const int32 MaxRecords = FMath::CeilToInt32(static_cast<float>(HistoryMs) / FMath::Max(StepMs, 1.f)) + 8;
	for (const FGSTN_SnapshotEntry& Entry : Source.Entries)
	{
		FGSTN_EntityHistoryRing& Ring = History.FindOrAdd(Entry.EntityId);
		while (!Ring.IsEmpty() && Ring.Last().Frame >= Source.Frame)
		{
			Ring.Pop();
		}
		FGSTN_EntityHistoryRecord& Record = Ring.Push(MaxRecords);
		Record.Frame = Source.Frame;
		Record.SimTimeMs = SimTimeMs;
		Record.Transform = Entry.Transform;
		Record.CombatRootOffset = Entry.CombatRootOffset;
		Record.Velocity = Entry.Velocity;
		Record.Reaction = Entry.Reaction;
		Record.Extension = Entry.Extension;
		Record.ExtraHurtboxes = Entry.ExtraHurtboxes;
		Record.HurtPose = Entry.HurtPose;
	}
	// An entity that left the registry keeps no ring
	for (auto It = History.CreateIterator(); It; ++It)
	{
		if (!Source.Find(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}

bool UGSTN_CombatWorldSubsystem::SampleHistory(int32 EntityId, float SimTimeMs, FGSTN_EntityHistoryRecord& Out, bool bInterpolateTransform) const
{
	const FGSTN_EntityHistoryRing* Ring = History.Find(EntityId);
	if (!Ring || Ring->IsEmpty())
	{
		return false;
	}
	int32 Index = 0;
	for (int32 Candidate = Ring->Num() - 1; Candidate > 0; --Candidate)
	{
		if ((*Ring)[Candidate].SimTimeMs <= SimTimeMs)
		{
			Index = Candidate;
			break;
		}
	}
	Out = (*Ring)[Index];
	if (bInterpolateTransform && Ring->IsValidIndex(Index + 1) && SimTimeMs > Out.SimTimeMs)
	{
		const FGSTN_EntityHistoryRecord& Next = (*Ring)[Index + 1];
		const float Span = Next.SimTimeMs - Out.SimTimeMs;
		const float Alpha = Span > UE_SMALL_NUMBER ? FMath::Clamp((SimTimeMs - Out.SimTimeMs) / Span, 0.f, 1.f) : 0.f;
		const FTransform From = Out.Transform;
		Out.Transform.Blend(From, Next.Transform, Alpha);
		Out.Velocity = FMath::Lerp(Out.Velocity, Next.Velocity, Alpha);
		Out.CombatRootOffset = FMath::Lerp(Out.CombatRootOffset, Next.CombatRootOffset, static_cast<double>(Alpha));
	}
	return true;
}

int32 UGSTN_CombatWorldSubsystem::GetNumHistoryRecords(int32 EntityId) const
{
	const FGSTN_EntityHistoryRing* Ring = History.Find(EntityId);
	return Ring ? Ring->Num() : 0;
}

const FGSTN_StepSnapshot& UGSTN_CombatWorldSubsystem::EnsureSnapshot(int32 Frame, float SimTimeMs, float StepMs)
{
	if (!bSnapshotInvalid && Snapshot.Frame == Frame)
	{
		return Snapshot;
	}

	// A frame behind the held one with no invalidation in between is a rollback that did not reach a RestoreFrame: some combat instance
	// would read a snapshot built from the state it no longer has. Frames only move forward otherwise
	ensureMsgf(bSnapshotInvalid || Snapshot.Frame == INDEX_NONE || Frame > Snapshot.Frame,
		TEXT("Combat snapshot asked for frame %d after one built for frame %d without an invalidation: RestoreFrame must reach every combat instance"), Frame, Snapshot.Frame);

	Snapshot.Frame = Frame;
	Snapshot.Entries.Reset();

	for (const FRegistryEntry& Registered : Registry)
	{
		if (Registered.bHasOwner && !Registered.Owner.IsValid())
		{
			continue;
		}
		const UGSTN_HurtboxSetDefinition* Hurtboxes = Registered.Hurtboxes.Get();
		FGSTN_SnapshotEntry& Entry = Snapshot.Entries.AddDefaulted_GetRef();
		Entry.EntityId = Registered.EntityId;
		Entry.Team = Registered.Team;
		Entry.Hurtboxes = Hurtboxes;
		if (!Registered.Source->ReadSnapshotEntry(Frame, Entry))
		{
			Snapshot.Entries.Pop(EAllowShrinking::No);
			continue;
		}
		// The registry owns the identity; the source only reports state
		Entry.EntityId = Registered.EntityId;
		Entry.Hurtboxes = Hurtboxes;
		if (Entry.BoundRadius <= 0.f)
		{
			Entry.BoundRadius = static_cast<float>(ComputeBoundRadius(Hurtboxes));
		}
		if (!Entry.HurtPose.IsDefault())
		{
			// A stretched limb or a move's own hurtbox reaches past the reference pose: the broadphase must still find the entity
			Entry.BoundRadius = FMath::Max(Entry.BoundRadius, static_cast<float>(Entry.HurtPose.ComputeBoundRadius(Hurtboxes)));
		}
		if (!Entry.ExtraHurtboxes.IsEmpty())
		{
			// A bubble reaches past the body: the broadphase must find the entity for a hitbox that only touches the extra
			Entry.BoundRadius = FMath::Max(Entry.BoundRadius, static_cast<float>(GSTNExtraHurtboxes::ComputeBoundRadius(Entry.ExtraHurtboxes)));
		}
	}

	for (IGSTN_HittableProvider* Provider : Providers)
	{
		Provider->AppendSnapshotEntities(Frame, Snapshot.Entries);
	}

	// Registry entries are sorted already and providers append after them: one stable sort gives every machine the same order
	Algo::StableSortBy(Snapshot.Entries, &FGSTN_SnapshotEntry::EntityId);
	// The contributors' pass over the whole snapshot (a parked entity placed from its partner's entry), before the grid reads the transforms
	FGSTN_SnapshotContributorRegistry::Get().Finalize(Frame, Snapshot.Entries);
	Snapshot.BuildGrid(DefaultCellSize);

	bSnapshotInvalid = false;
	++SnapshotBuildCount;
	if (HistoryMs > 0 && SimTimeMs >= 0.f)
	{
		RecordHistory(Snapshot, SimTimeMs, StepMs);
	}
	return Snapshot;
}

bool UGSTN_CombatWorldSubsystem::IsRegisteredEntity(int32 EntityId) const
{
	return Registry.ContainsByPredicate([EntityId](const FRegistryEntry& Entry) { return Entry.EntityId == EntityId; });
}

AActor* UGSTN_CombatWorldSubsystem::FindOwnerActor(int32 EntityId) const
{
	for (const FRegistryEntry& Entry : Registry)
	{
		if (Entry.EntityId == EntityId)
		{
			if (const UActorComponent* Component = Cast<UActorComponent>(Entry.Owner.Get()))
			{
				return Component->GetOwner();
			}
			return Cast<AActor>(Entry.Owner.Get());
		}
	}
	return nullptr;
}
