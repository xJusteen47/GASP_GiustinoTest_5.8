// Pure combat logic (no GAS, no Network Prediction).

#include "Grants/GSTN_GrantSlots.h"

bool FGSTN_GrantFragment::IsEmpty() const
{
	for (const FGSTN_GrantSlot& Slot : Slots)
	{
		if (!Slot.IsEmpty())
		{
			return false;
		}
	}
	return true;
}

bool FGSTN_GrantFragment::operator==(const FGSTN_GrantFragment& Other) const
{
	for (int32 Index = 0; Index < MaxSlots; ++Index)
	{
		if (!(Slots[Index] == Other.Slots[Index]))
		{
			return false;
		}
	}
	return true;
}

void FGSTN_GrantFragment::NetSerialize(FArchive& Ar)
{
	uint8 Mask = 0;
	if (!Ar.IsLoading())
	{
		for (int32 Index = 0; Index < MaxSlots; ++Index)
		{
			Mask |= Slots[Index].IsEmpty() ? 0 : (1 << Index);
		}
	}
	Ar.SerializeBits(&Mask, MaxSlots);
	if (Ar.IsLoading())
	{
		*this = FGSTN_GrantFragment();
	}
	for (int32 Index = 0; Index < MaxSlots; ++Index)
	{
		if ((Mask & (1 << Index)) == 0)
		{
			continue;
		}
		FGSTN_GrantSlot& Slot = Slots[Index];
		Ar << Slot.SetIndex;
		Ar << Slot.Serial;
		Ar << Slot.Source;
	}
}

bool FGSTN_GrantFragment::ShouldReconcile(const FGSTN_SyncFragment& Authority) const
{
	// Integers only: exact equality. The registry hands over a fragment of the same type
	return !(*this == static_cast<const FGSTN_GrantFragment&>(Authority));
}

void FGSTN_GrantFragment::ToString(FAnsiStringBuilderBase& Out) const
{
	Out.Append("Grant");
	for (int32 Index = 0; Index < MaxSlots; ++Index)
	{
		const FGSTN_GrantSlot& Slot = Slots[Index];
		if (!Slot.IsEmpty())
		{
			Out.Appendf(" s%d src%d set%d #%d", Index, static_cast<int32>(Slot.Source), static_cast<int32>(Slot.SetIndex), static_cast<int32>(Slot.Serial));
		}
	}
}

bool FGSTN_GrantSlots::Set(FGSTN_SyncFragmentArray& Fragments, uint8 Source, uint16 SetIndex, uint8 Serial)
{
	if (Source == GSTNGrantSources::None || Source == GSTNGrantSources::Weapon)
	{
		// None has no meaning, Weapon is derived from the active weapon and never stored
		return false;
	}
	if (SetIndex == 0)
	{
		Clear(Fragments, Source);
		return true;
	}
	FGSTN_GrantFragment& Fragment = FGSTN_SyncFragmentList::FindOrAdd<FGSTN_GrantFragment>(Fragments);
	FGSTN_GrantSlot* Target = nullptr;
	for (FGSTN_GrantSlot& Slot : Fragment.Slots)
	{
		if (!Slot.IsEmpty() && Slot.Source == Source)
		{
			Target = &Slot;
			break;
		}
	}
	if (!Target)
	{
		for (FGSTN_GrantSlot& Slot : Fragment.Slots)
		{
			if (Slot.IsEmpty())
			{
				Target = &Slot;
				break;
			}
		}
	}
	if (!Target)
	{
		return false;
	}
	Target->SetIndex = SetIndex;
	Target->Serial = Serial;
	Target->Source = Source;
	return true;
}

void FGSTN_GrantSlots::Clear(FGSTN_SyncFragmentArray& Fragments, uint8 Source)
{
	FGSTN_GrantFragment* Fragment = FGSTN_SyncFragmentList::Find<FGSTN_GrantFragment>(Fragments);
	if (!Fragment)
	{
		return;
	}
	for (FGSTN_GrantSlot& Slot : Fragment->Slots)
	{
		if (!Slot.IsEmpty() && Slot.Source == Source)
		{
			Slot = FGSTN_GrantSlot();
		}
	}
	if (Fragment->IsEmpty())
	{
		Fragments.RemoveAll([](const TInstancedStruct<FGSTN_SyncFragment>& Entry)
		{
			return Entry.GetPtr<FGSTN_GrantFragment>() != nullptr;
		});
	}
}

const FGSTN_GrantSlot* FGSTN_GrantSlots::Find(const FGSTN_SyncFragmentArray& Fragments, uint8 Source)
{
	if (const FGSTN_GrantFragment* Fragment = FGSTN_SyncFragmentList::Find<FGSTN_GrantFragment>(Fragments))
	{
		for (const FGSTN_GrantSlot& Slot : Fragment->Slots)
		{
			if (!Slot.IsEmpty() && Slot.Source == Source)
			{
				return &Slot;
			}
		}
	}
	return nullptr;
}

void FGSTN_GrantSlots::GatherActive(const FGSTN_GrantFragment* Fragment, int32 WeaponIndex, FGSTN_ActiveGrantList& Out)
{
	Out.Reset();
	if (WeaponIndex >= 0 && WeaponIndex <= MAX_uint16)
	{
		Out.Add({ GSTNGrantSources::Weapon, static_cast<uint16>(WeaponIndex), 0 });
	}
	if (!Fragment)
	{
		return;
	}
	// Source order, not slot order: which slot a source landed in depends on what was free, its rank must not
	TArray<FGSTN_ActiveGrant, TInlineAllocator<FGSTN_GrantFragment::MaxSlots>> Stored;
	for (const FGSTN_GrantSlot& Slot : Fragment->Slots)
	{
		if (!Slot.IsEmpty())
		{
			Stored.Add({ Slot.Source, Slot.SetIndex, Slot.Serial });
		}
	}
	Stored.Sort([](const FGSTN_ActiveGrant& A, const FGSTN_ActiveGrant& B) { return A.Source < B.Source; });
	Out.Append(Stored);
}

void FGSTN_GrantSlots::Diff(const FGSTN_ActiveGrantList& In, const FGSTN_ActiveGrantList& Out, FGSTN_ActiveGrantList& OutRemoved, FGSTN_ActiveGrantList& OutAdded)
{
	OutRemoved.Reset();
	OutAdded.Reset();
	for (const FGSTN_ActiveGrant& Grant : In)
	{
		if (!Out.Contains(Grant))
		{
			OutRemoved.Add(Grant);
		}
	}
	for (const FGSTN_ActiveGrant& Grant : Out)
	{
		if (!In.Contains(Grant))
		{
			OutAdded.Add(Grant);
		}
	}
}

bool FGSTN_GrantFragmentRegistration::Register()
{
	return FGSTN_SyncFragmentRegistry::Register<FGSTN_GrantFragment>(GSTNFeatureIds::Grant);
}

void FGSTN_GrantFragmentRegistration::Unregister()
{
	FGSTN_SyncFragmentRegistry::Unregister(GSTNFeatureIds::Grant);
}
