// Held objects, the grant set of the object in hand (grant-set G2, docs/notes/plans/grant-set.md).

#pragma once

#include "CoreMinimal.h"
#include "Sync/GSTN_InboxEntry.h"

#include "GSTN_HeldGrant.generated.h"

struct FGSTN_CombatSyncState;
struct FGSTN_InboxDispatchContext;
struct FGSTN_LinkState;

/** Inbox kinds of GSTNHeld, inside its reserved range (GSTNInboxKinds::FirstHeld..LastHeld). Fixed once assigned */
namespace GSTNHeldInboxKinds
{
	/** The grant set of the object a hold starts with (FGSTN_HeldGrantEntry) */
	constexpr uint8 Grant = GSTNInboxKinds::FirstHeld;
}

/**
 * Payload of a Grant entry: the host posts it with the hold's Form command, same stamp and sender, so the holder consumes both in one drain
 * (the link kind first: kinds drain in id order within a sender) and the Hand link already carries HandSerial when this arrives.
 */
USTRUCT()
struct GSTNHELDRUNTIME_API FGSTN_HeldGrantEntry
{
	GENERATED_BODY()

	/** The object's set in the world grant registry (FGSTN_GrantRegistry), from 1 */
	UPROPERTY()
	uint16 SetIndex = 0;

	/** The Hand link serial of the hold it belongs to: the slot lives exactly as long as that link */
	UPROPERTY()
	uint8 HandSerial = 0;
};

/**
 * The object in hand as a grant source (GSTNGrantSources::Held). Everything the object gives (moves, abilities, effects: a quadruple jump, a
 * lower gravity, a shot) is its definition's grant set; the held plugin only writes the set's index into the holder's grant slot and empties it
 * when the hold ends, so any rule of the hold (drop, throw, hit, KO, watchdog, a corrected link) ends what the object gave, in rollback.
 */
struct GSTNHELDRUNTIME_API FGSTN_HeldGrant
{
	/** The host's entry for a hold of Serial whose object gives SetIndex. The caller stamps it like the hold */
	static FGSTN_InboxEntry MakeEntry(uint16 SetIndex, uint8 HandSerial);

	/** Drain handler: writes the Held slot when the Hand link holds an object with that serial; a stale entry (the hold already ended) is dropped */
	static void Handle(const FGSTN_InboxEntry& Entry, const FGSTN_InboxDispatchContext& Context);

	/**
	 * Every frame on every machine (the held tick extension, BeforeTagProjection): empties the Held slot when Hand is not a hold of the slot's
	 * serial any more. Pure on the state; the grant tick extension (which runs later) removes what the set gave
	 */
	static void Maintain(FGSTN_CombatSyncState& Out, const FGSTN_LinkState& Hand, uint8 HeldTypeIndex);

	static bool Register();
	static void Unregister();
};
