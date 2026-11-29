// Pure combat logic (no GAS, no Network Prediction).

#pragma once

#include "CoreMinimal.h"
#include "Input/GSTN_InputProfile.h"
#include "Loadout/GSTN_LoadoutExtensionData.h"
#include "GSTN_LoadoutInputProfile.generated.h"

/**
 * The player's input profile (FGSTN_InputProfile: device, button overrides of remappable functions, picked commands for virtual commands)
 * in the loadout: the handshake of the rollback plan's F1. Sent to the host once per change (UGSTN_LoadoutComponent::ServerSetInputProfile),
 * replicated, part of the revision, so every machine compiles the player's command table from it and adopts it on the same frame. The
 * per-frame input command does not change.
 *
 * Same life as FGSTN_LoadoutInputFeelExt: it belongs to the player, stays with them on a kit swap, and the host copies it into a request
 * that lacks it. No entry = a gamepad with the layout's defaults. Its own versioned payload with bounded counts, because it comes from a
 * client and is kept in saves.
 */
USTRUCT(BlueprintType)
struct GSTNCOMBATCORE_API FGSTN_LoadoutInputProfileExt : public FGSTN_LoadoutExtensionData
{
	GENERATED_BODY()

	static const FName WireId;

	/** Payload layout written by SerializePayload. 2 added bRemoteView; a version 1 payload still reads, as a local view */
	static constexpr uint8 PayloadVersion = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input Profile")
	FGSTN_InputProfile Profile;

	/**
	 * The player sees the other pawns through a remote, interpolated view, so the authority judges their attacks against that view (lag
	 * compensation, jolt-piano 2026-11-28 section 13, owner decision 4A). Decided by the host at the handshake (StampHostView), never by the
	 * client and never per frame: true for a remote client's player, false for the host's own player and AI. Kept outside FGSTN_InputProfile
	 * because the profile is what the client asks for and compares against; this is what the host concluded about the connection.
	 * The simulation reads it from the table set of the revision it runs, so no network role is read in the tick
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Input Profile")
	bool bRemoteView = false;

	virtual bool SerializePayload(FArchive& Ar) override;
	virtual bool StaysWithPlayerOnKitSwap() const override { return true; }

	/** The profile a loadout asks for, sanitized against the active button layout; the default profile when there is no entry */
	static FGSTN_InputProfile Resolve(const TArray<FInstancedStruct>& Extensions);

	/** bRemoteView of a loadout; false when there is no entry (AI, or a loadout built before the handshake) */
	static bool ResolveRemoteView(const TArray<FInstancedStruct>& Extensions);

	/**
	 * Host only: writes bRemoteView into Extensions, adding an entry with the default profile when the player is remote and has none yet (a
	 * client that never changed its options sends no profile). A local player without an entry stays without one, so nothing changes for it
	 */
	static void StampHostView(TArray<FInstancedStruct>& Extensions, bool bRemoteView);
};
