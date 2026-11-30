// Pure combat logic (no GAS, no Network Prediction).

#pragma once

#include "CoreMinimal.h"
#include "Sync/GSTN_SyncFragment.h"

#include "GSTN_GrantSlots.generated.h"

/**
 * Who turns a grant set on (docs/notes/plans/grant-set.md). A source owns exactly one slot of the grant fragment, so two sources never
 * fight over a slot and the order of the slots is the order of these values. The values go on the wire: assigned once, never renumbered.
 *
 * Weapon is never stored: the active weapon is already sync state (ActiveWeaponIndex), so its set is derived from it every frame.
 */
namespace GSTNGrantSources
{
	constexpr uint8 None = 0;
	/** The active weapon's implicit set (its PassivesWhileActive), derived from ActiveWeaponIndex; SetIndex is the loadout weapon index */
	constexpr uint8 Weapon = 1;
	/** The object in the hand (GSTNHeld) */
	constexpr uint8 Held = 2;
	/** A timed power-up taken from the ground (GSTNPickups, later) */
	constexpr uint8 Pickup = 3;
	/** A volume of the level the entity stands in (later) */
	constexpr uint8 Zone = 4;
	/** 128..239 for a game or third-party plugin */
	constexpr uint8 FirstGame = 128;
}

/** One stored slot: a set of the project's grant registry (index from 1; 0 = empty) turned on by Source */
struct FGSTN_GrantSlot
{
	/** Index in the registry of world grant sets, from 1. 0 = the slot is empty */
	uint16 SetIndex = 0;
	/**
	 * Bumped by the source each time it turns a set on, so taking the same object again (off one frame, on the next, or a rollback that
	 * replays a different hold) is seen as a new activation: the effects are applied again, never inherited
	 */
	uint8 Serial = 0;
	uint8 Source = GSTNGrantSources::None;

	bool IsEmpty() const { return SetIndex == 0; }
	bool operator==(const FGSTN_GrantSlot& Other) const { return SetIndex == Other.SetIndex && Serial == Other.Serial && Source == Other.Source; }
};

/**
 * The grant sets the entity has on, as sync state (feature GSTNFeatureIds::Grant). Written only by simulation code of a source (the held tick
 * extension from the Hand link, later a pickup or a zone); read by the grant tick extension, which applies and removes the sets' effects and
 * projects their tags. An entity that never had a set on has no fragment; a fragment whose slots are all empty is removed by the writer.
 *
 * Wire: a 4-bit mask of the used slots, then per used slot 16 bits set, 8 serial, 8 source. An idle entity pays nothing.
 */
USTRUCT()
struct GSTNCOMBATCORE_API FGSTN_GrantFragment : public FGSTN_SyncFragment
{
	GENERATED_BODY()

	static constexpr int32 MaxSlots = 4;

	FGSTN_GrantSlot Slots[MaxSlots];

	bool IsEmpty() const;
	bool operator==(const FGSTN_GrantFragment& Other) const;

	virtual void NetSerialize(FArchive& Ar) override;
	virtual bool ShouldReconcile(const FGSTN_SyncFragment& Authority) const override;
	virtual void ToString(FAnsiStringBuilderBase& Out) const override;
};

/**
 * One set that is on in a frame, as the diff and the tick extension see it. Source Weapon carries the loadout weapon index in SetIndex; every
 * other source carries the registry index. Serial tells two activations of the same set apart
 */
struct FGSTN_ActiveGrant
{
	uint8 Source = GSTNGrantSources::None;
	uint16 SetIndex = 0;
	uint8 Serial = 0;

	bool operator==(const FGSTN_ActiveGrant& Other) const { return Source == Other.Source && SetIndex == Other.SetIndex && Serial == Other.Serial; }
};

using FGSTN_ActiveGrantList = TArray<FGSTN_ActiveGrant, TInlineAllocator<FGSTN_GrantFragment::MaxSlots + 1>>;

/** The operations on the grant fragment and the diff between two frames. Pure and deterministic: tested without GAS or Network Prediction */
struct GSTNCOMBATCORE_API FGSTN_GrantSlots
{
	/**
	 * Turns SetIndex on for Source: the source's slot when it has one, else the first empty slot. Serial is the source's own counter (a hold
	 * serial), so a re-simulation writes the same value. SetIndex 0 clears instead. False when every slot is taken by another source
	 */
	static bool Set(FGSTN_SyncFragmentArray& Fragments, uint8 Source, uint16 SetIndex, uint8 Serial);

	/** Empties the source's slot; the fragment is removed when no slot is left, so an idle entity carries no bytes */
	static void Clear(FGSTN_SyncFragmentArray& Fragments, uint8 Source);

	/** The slot of Source, or null */
	static const FGSTN_GrantSlot* Find(const FGSTN_SyncFragmentArray& Fragments, uint8 Source);

	/**
	 * Every set that is on: the active weapon first (WeaponIndex, INDEX_NONE = none), then the stored slots in source order. The order is the
	 * apply order and the tie order of the tick extension, the same on every machine
	 */
	static void GatherActive(const FGSTN_GrantFragment* Fragment, int32 WeaponIndex, FGSTN_ActiveGrantList& Out);

	/** What changed from In to Out: OutRemoved are on in In and not in Out, OutAdded the reverse. Each keeps the order of its list */
	static void Diff(const FGSTN_ActiveGrantList& In, const FGSTN_ActiveGrantList& Out, FGSTN_ActiveGrantList& OutRemoved, FGSTN_ActiveGrantList& OutAdded);
};

/** Registers the fragment under GSTNFeatureIds::Grant (GSTNCombatNP's module, which runs it) */
struct GSTNCOMBATCORE_API FGSTN_GrantFragmentRegistration
{
	static bool Register();
	static void Unregister();
};
