// Held objects, the grant set of the object in hand (grant-set G2, docs/notes/plans/grant-set.md).

#include "GSTN_HeldGrant.h"

#include "Grants/GSTN_GrantSlots.h"
#include "GSTN_HeldSim.h"
#include "Sim/GSTN_LinkFragment.h"
#include "Simulation/GSTN_CombatInbox.h"
#include "Simulation/GSTN_CombatSimTypes.h"
#include "State/GSTN_LinkState.h"

FGSTN_InboxEntry FGSTN_HeldGrant::MakeEntry(uint16 SetIndex, uint8 HandSerial)
{
	FGSTN_InboxEntry Entry;
	Entry.Kind = GSTNHeldInboxKinds::Grant;
	FGSTN_HeldGrantEntry Payload;
	Payload.SetIndex = SetIndex;
	Payload.HandSerial = HandSerial;
	Entry.Payload = FInstancedStruct::Make(Payload);
	return Entry;
}

void FGSTN_HeldGrant::Handle(const FGSTN_InboxEntry& Entry, const FGSTN_InboxDispatchContext& Context)
{
	const FGSTN_HeldGrantEntry* Grant = Entry.Payload.GetPtr<FGSTN_HeldGrantEntry>();
	if (!Grant || !Context.Sync || Grant->SetIndex == 0)
	{
		return;
	}
	// The link command of the same hold drained just before (link kinds have lower ids): the Hand link already names this serial
	const FGSTN_LinkFragment* Links = FGSTN_SyncFragmentList::Find<FGSTN_LinkFragment>(Context.Sync->Fragments);
	if (!Links || !FGSTN_HeldLinkType::IsHolding(Links->Links.Hand, FGSTN_HeldLinkType::GetTypeIndex()) || Links->Links.Hand.Serial != Grant->HandSerial)
	{
		return;
	}
	FGSTN_GrantSlots::Set(Context.Sync->Fragments, GSTNGrantSources::Held, Grant->SetIndex, Grant->HandSerial);
}

void FGSTN_HeldGrant::Maintain(FGSTN_CombatSyncState& Out, const FGSTN_LinkState& Hand, uint8 HeldTypeIndex)
{
	const FGSTN_GrantSlot* Slot = FGSTN_GrantSlots::Find(Out.Fragments, GSTNGrantSources::Held);
	if (!Slot)
	{
		return;
	}
	if (!FGSTN_HeldLinkType::IsHolding(Hand, HeldTypeIndex) || Hand.Serial != Slot->Serial)
	{
		FGSTN_GrantSlots::Clear(Out.Fragments, GSTNGrantSources::Held);
	}
}

bool FGSTN_HeldGrant::Register()
{
	return FGSTN_InboxKindRegistry::Get().Register(GSTNHeldInboxKinds::Grant, TEXT("Held.Grant"), &FGSTN_HeldGrant::Handle);
}

void FGSTN_HeldGrant::Unregister()
{
	FGSTN_InboxKindRegistry::Get().Unregister(GSTNHeldInboxKinds::Grant);
}
