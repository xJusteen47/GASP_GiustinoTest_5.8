// Network Prediction types of the input simulation (GAS-NPP fork).

#pragma once

#include "CoreMinimal.h"
#include "Input/GSTN_DirectionClassifier.h"
#include "Input/GSTN_InputHistory.h"
#include "Input/GSTN_InputScript.h"
#include "NetworkPredictionReplicationProxy.h"
#include "NetworkPredictionStateTypes.h"
#include "NetworkPredictionTrace.h"
#include "Misc/StringBuilder.h"

/**
 * Context of an input command: what the player was looking at when the command was sampled, so the authority can judge the command
 * against that view (lag compensation, jolt-piano 2026-11-28 section 13, owner decision 4A). It is NOT input from a controller or a
 * keyboard: no device produces it, the bindings, the command buffer and the input history never read it, and the input debug display does
 * not show it as a button or a stick. The input source fills it from Network Prediction's interpolation clock at sampling time; only
 * the combat model's lag compensation reads it.
 *
 * It travels inside the command, not beside it (the fork's per-RPC interpolation float), so a frame's command alone says how far back the
 * attacker saw the world: an input-only replay gives the same hit without recording roles or interpolation times.
 */
struct FGSTN_InputViewContext
{
	/**
	 * How far behind the frame of this command the world the player saw was: the sim time of the command's frame minus the interpolation
	 * time of the remote pawns on screen, in whole milliseconds (0 = the present: the host's own pawn, AI, a client with no interpolated
	 * view yet). Milliseconds because both clocks the fork keeps are integer milliseconds, so the value is exact and needs no step size to
	 * decode; 16 bits cover 65 s, far beyond any rewind cap (the authority clamps it, so a client cannot buy more than the rules allow)
	 */
	uint16 ViewDelayMs = 0;

	/** Largest delay the field holds; a larger measured delay is written as this and then clamped by the authority's cap anyway */
	static constexpr int32 MaxViewDelayMs = TNumericLimits<uint16>::Max();

	/** The context for a delay measured in milliseconds: negative reads as 0 (a view ahead of the frame is the present) */
	static FGSTN_InputViewContext FromDelayMs(int32 DelayMs)
	{
		FGSTN_InputViewContext Context;
		Context.ViewDelayMs = static_cast<uint16>(FMath::Clamp(DelayMs, 0, MaxViewDelayMs));
		return Context;
	}

	bool IsPresent() const { return ViewDelayMs == 0; }

	bool operator==(const FGSTN_InputViewContext& Other) const { return ViewDelayMs == Other.ViewDelayMs; }
	bool operator!=(const FGSTN_InputViewContext& Other) const { return !(*this == Other); }
};

/**
 * Input of a model that runs the input simulation, produced once per fixed tick by the controlling machine (local player or
 * server AI). A host model uses it directly as its Network Prediction input type.
 *
 * The fork's own ability input only carries five bools per UInputAction and no history, so the model samples its
 * logical buttons itself: bit i is button i of the owner's input config, the same index on every machine. The stick is
 * sent raw, as on the controller, together with the camera yaw: the simulation derives every direction space from them
 * (stick, character-relative, world) with the facing it knows itself, so a client and the server cannot disagree on it.
 */
struct FGSTN_InputCmd
{
	/** Buttons held when the input was sampled */
	uint32 HeldButtons = 0;

	/** Buttons pressed since the previous sample, so a tap shorter than one frame is not lost */
	uint32 PressedButtons = 0;

	/** Move stick as on the controller (+Y up), clamped to the unit circle, 127 = 1 */
	int8 StickX = 0;
	int8 StickY = 0;

	/** Control rotation yaw when sampled, 256 steps per turn */
	uint8 CameraYaw = 0;

	/** Command requested by name, 0 = none; else 1 + index in the owner's command bindings. Set by AI and scripts, no input is synthesised */
	uint16 ForcedCommand = 0;

	/**
	 * The aim the source sends when it has one (UGSTN_InputConfig::bSendCameraAim, an AI's aim target): control rotation yaw and
	 * pitch, 65536 steps per turn (FGSTN_DirectionClassifier::QuantizeAim). Without it the command costs one bit more and the
	 * aim reads as 0. Always sent in full while on: the Network Prediction input buffer gives no previous command to delta against
	 */
	bool bHasAim = false;
	uint16 AimYaw = 0;
	uint16 AimPitch = 0;

	/**
	 * Aim stick (the right stick, UGSTN_InputConfig::AimStickAction) as on the controller (+Y up), 127 = 1. Steers a move during its
	 * startup (FGSTN_StartupSteer), so the sim never reads the camera for it. Costs one bit while centred
	 */
	int8 AimStickX = 0;
	int8 AimStickY = 0;

	/**
	 * The source's precision aim mode (the reticle of the combat layer) is on. One bit. Predicted input, so the simulation can gate on it:
	 * the aim stick steers a move only while it is set (owner decision 2026-11-10), and moves that will aim with the reticle read it too
	 */
	bool bPrecisionAim = false;

	/**
	 * Context of the command, not device input (FGSTN_InputViewContext): the view the player had when it was sampled. Costs one bit while
	 * the view is the present (host pawn, AI); a remote client's command carries 16 bits more, every frame, because the input buffer
	 * gives no previous command to delta against (same reason as the aim)
	 */
	FGSTN_InputViewContext ViewContext;

	void NetSerialize(const FNetSerializeParams& P)
	{
		P.Ar.SerializeIntPacked(HeldButtons);
		P.Ar.SerializeIntPacked(PressedButtons);
		P.Ar << StickX;
		P.Ar << StickY;
		P.Ar << CameraYaw;

		uint8 bAim = bHasAim ? 1 : 0;
		P.Ar.SerializeBits(&bAim, 1);
		if (bAim)
		{
			P.Ar << AimYaw;
			P.Ar << AimPitch;
		}
		else
		{
			AimYaw = 0;
			AimPitch = 0;
		}
		bHasAim = bAim != 0;

		uint8 bHasForcedCommand = ForcedCommand != 0 ? 1 : 0;
		P.Ar.SerializeBits(&bHasForcedCommand, 1);
		if (bHasForcedCommand)
		{
			P.Ar << ForcedCommand;
		}
		else
		{
			ForcedCommand = 0;
		}

		uint8 bAimStick = (AimStickX != 0 || AimStickY != 0) ? 1 : 0;
		P.Ar.SerializeBits(&bAimStick, 1);
		if (bAimStick)
		{
			P.Ar << AimStickX;
			P.Ar << AimStickY;
		}
		else
		{
			AimStickX = 0;
			AimStickY = 0;
		}

		uint8 bPrecision = bPrecisionAim ? 1 : 0;
		P.Ar.SerializeBits(&bPrecision, 1);
		bPrecisionAim = bPrecision != 0;

		uint8 bHasViewDelay = ViewContext.IsPresent() ? 0 : 1;
		P.Ar.SerializeBits(&bHasViewDelay, 1);
		if (bHasViewDelay)
		{
			P.Ar << ViewContext.ViewDelayMs;
		}
		else
		{
			ViewContext.ViewDelayMs = 0;
		}
	}

	void ToString(FAnsiStringBuilderBase& Out) const
	{
		Out.Appendf("Held: 0x%08x Pressed: 0x%08x Stick: (%d, %d) CameraYaw: %d Forced: %d", HeldButtons, PressedButtons,
			static_cast<int32>(StickX), static_cast<int32>(StickY), static_cast<int32>(CameraYaw), static_cast<int32>(ForcedCommand));
		if (bHasAim)
		{
			Out.Appendf(" Aim: (%d, %d)", static_cast<int32>(AimYaw), static_cast<int32>(AimPitch));
		}
		if (bPrecisionAim)
		{
			Out.Append(" Precision");
		}
		if (!ViewContext.IsPresent())
		{
			// Set apart from the device input on purpose: it is the context the command was sampled in
			Out.Appendf(" | Context: ViewDelay %dms", static_cast<int32>(ViewContext.ViewDelayMs));
		}
		Out.Append("\n");
	}

	/**
	 * Network Prediction hook: the server reuses this input for a frame the client's input did not reach it in time for
	 * (gas-npp.md rule 9). The taps and the forced command already acted on the frame they came from; the held buttons,
	 * stick, camera and aim are state and carry over, and a held button repeated does not press again (the press is the edge
	 * against the history's held mask). The view context carries over too: a repeated command was given looking at the world
	 * with the same delay, and clearing it would make the authority hit the present for that one frame.
	 */
	void PrepareRepeatedInput()
	{
		PressedButtons = 0;
		ForcedCommand = 0;
	}
};

/**
 * The part of a model's sync state that belongs to the input simulation; a host model embeds it as a member of its own
 * sync state (see FGSTN_CombatSyncState). It is not a sync state by itself: the host's NetSerialize, ShouldReconcile and
 * ToString call the helpers below for it.
 *
 * Requests to the ability system are stamped with the frame that made them: the ability system (which ticks right after,
 * in the same frame) executes a request only on that frame, so a re-simulation executes it again exactly once and a
 * restored older state never re-triggers it.
 *
 * Frames in here are Network Prediction frames ("server frames", the same number on every machine). The input history
 * is part of the state because it cannot be rebuilt from the commands: the server fills in missing inputs and the facing
 * comes from corrected state (combat.md section 6.4).
 */
struct FGSTN_InputSimState
{
	/** Recent button and stick events, the held mask, the stick of the latest frame */
	FGSTN_InputHistory History;

	/** What the direction classifier needs from the previous frame (zone, to detect flicks) */
	FGSTN_ClassifierState Classifier;

	/** Bit i = watched tag i was on the owner at the end of the previous frame (to detect tags added this frame) */
	uint64 WatchedTagMask = 0;

	/**
	 * Fingerprint of the movement context at the end of the previous frame, as the host's context provider defines it (0 =
	 * unknown). The tracker only knows the latest frame, so the transitions that produce frame events ("landed") are
	 * found by comparing it with the fingerprint now. A small number, not a name: names hash differently per machine
	 */
	uint8 PrevContext = 0;

	/** Ability request for the ability system: 1-based index in the compiled binding table, 0 = none (a binding, not a command: the context already chose it) */
	uint8 RequestedBinding = 0;

	/** RequestButton of a command whose match has no terminal press (a pattern made of holds or directions only): a command, but no trigger button */
	static constexpr uint8 CommandWithoutButton = 255;

	/**
	 * Activation context of the request: 1 + the button of the winning command's terminal press, 0 for a forced command,
	 * CommandWithoutButton for a command that has no press. Abilities read it through the host's activation context
	 * (IGSTN_CommandSourceInterface) to end when the trigger button is released
	 */
	uint8 RequestButton = 0;

	/** True when RequestButton names a trigger button (neither forced nor CommandWithoutButton): read this instead of comparing the raw byte */
	bool HasRequestButton() const
	{
		return RequestButton != 0 && RequestButton != CommandWithoutButton;
	}

	/** Frame that made RequestedBinding */
	int32 RequestFrame = INDEX_NONE;

	/** Frame of the last request made by a command, for the reset rule event "move activated" */
	int32 LastActivatedFrame = INDEX_NONE;

	void NetSerialize(FArchive& Ar)
	{
		// The history writes its frames relative to the frame it was last appended at; that frame goes first
		uint32 HistoryFrame = static_cast<uint32>(History.GetLatestFrame() + 1);
		Ar.SerializeIntPacked(HistoryFrame);
		History.NetSerialize(Ar, static_cast<int32>(HistoryFrame) - 1);

		uint8 Zone = static_cast<uint8>(Classifier.Zone);
		Ar << Zone;
		Classifier.Zone = static_cast<EGSTN_StickZone>(FMath::Min<uint8>(Zone, static_cast<uint8>(EGSTN_StickZone::Tilt)));
		Ar << Classifier.LastNeutralFrame;

		Ar << WatchedTagMask;
		Ar << PrevContext;
		Ar << RequestedBinding;
		Ar << RequestButton;
		Ar << RequestFrame;
		Ar << LastActivatedFrame;
	}

	/** True on the first mismatch (the trace macros name the field in np.PrintReconciles). The input state is authoritative like any other sync state: the host's ShouldReconcile must return this result */
	bool ShouldReconcile(const FGSTN_InputSimState& AuthorityState) const
	{
		UE_NP_TRACE_RECONCILE(!(History == AuthorityState.History), "History:");
		UE_NP_TRACE_RECONCILE(!(Classifier == AuthorityState.Classifier), "Classifier:");
		UE_NP_TRACE_RECONCILE(WatchedTagMask != AuthorityState.WatchedTagMask, "WatchedTagMask:");
		UE_NP_TRACE_RECONCILE(PrevContext != AuthorityState.PrevContext, "PrevContext:");
		UE_NP_TRACE_RECONCILE(RequestedBinding != AuthorityState.RequestedBinding, "RequestedBinding:");
		UE_NP_TRACE_RECONCILE(RequestButton != AuthorityState.RequestButton, "RequestButton:");
		UE_NP_TRACE_RECONCILE(RequestFrame != AuthorityState.RequestFrame, "RequestFrame:");
		UE_NP_TRACE_RECONCILE(LastActivatedFrame != AuthorityState.LastActivatedFrame, "LastActivatedFrame:");
		return false;
	}

	/** The history in the input notation: this is what np.PrintReconciles shows, which is how mismatches get diagnosed. No line break at the end */
	void ToString(FAnsiStringBuilderBase& Out) const
	{
		Out.Appendf("History: %s Held: 0x%08x Request: %d@%d Button: %d Activated: %d Watched: 0x%llx", TCHAR_TO_ANSI(*FGSTN_InputScript::Describe(History)),
			History.GetHeldButtons(), RequestedBinding, RequestFrame, RequestButton, LastActivatedFrame, WatchedTagMask);
	}
};
