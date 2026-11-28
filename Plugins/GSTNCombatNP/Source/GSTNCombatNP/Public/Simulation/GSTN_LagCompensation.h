// Combat simulation (GAS-NPP fork): lag compensation of the attacker side (combat-m4-hits 9, M4 H10).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NetworkPredictionSimClock.h"
#include "Simulation/GSTN_InputSimTypes.h"

class UGSTN_CombatRules;
class UGSTN_CombatWorldSubsystem;
class UNetworkPredictionWorldManager;
struct FGSTN_StepSnapshot;

/**
 * Lag compensation of the hits an attacker makes on the authority. A client attacks what it sees: the other pawns are interpolated proxies,
 * shown a little in the past. The authority simulates the attacker's frame against the present, so without this the hit would land on
 * the victim where it is now, not where the attacker aimed. The authority therefore resolves such an attacker against a per-attacker view
 * of the victims rewound by the view delay the attacker's command carries (FGSTN_InputViewContext: context of the command, not device
 * input), capped at the rules' fighter cap (UGSTN_CombatRules::GetFighterRewindCapMs, 350 ms in the 1v1, owner decision 5A as raised on 2026-11-28) for registered entities
 * (fighters) and at MaxRewindMs (400 ms, PvE) for a provider's entities (minions).
 *
 * "Time of view in the input" (jolt-piano 2026-11-28 section 13, owner decision 4A): who rewinds is a flag the host decided at the input
 * profile handshake (FGSTN_LoadoutInputProfileExt::bRemoteView, copied into the revision's table set), how far is a field of the command,
 * and the rewind time is a function of the step's frame. No network role and no per-RPC float is read, so an input-only replay gives the
 * same hit.
 *
 *  - the transforms come from the fork's UNetworkPredictionLagCompensation (RewindActors / UnwindActors, kept for the instant the view is
 *    copied), or from the history ring of the world subsystem for an entity whose actor carries no such component;
 *  - the compact reaction state of the victim (damage percent, weight, hitstop, armor, intangible flags) comes from that ring, at the same time,
 *    so the hitstop the authority computes is the one the attacker's own client computed from what it showed.
 *
 * The view is an overlay: a copy of the shared step snapshot with the victims replaced, handed to this attacker alone. The shared snapshot
 * is never written, so no other attacker of the frame and no victim step sees a rewound value. The host's own pawn and AI never rewind
 * (they already hit what they show: the present; the handshake leaves their flag false and their commands carry no delay).
 *
 * TODO(lag comp 13.3 point 3): cap the delay also at the host's expected delay for the connection (RTT/2 + interpolation buffer + input
 * buffer) plus 2 frames. The fork exposes it only through the connection (UNetConnection::AvgLag), which the tick must not read (it is not
 * in the input, so a replay would differ); it belongs where the host receives the command, inside the fork's input service. Until then
 * the rules' cap is the only limit.
 *
 * TODO(lag comp 13.3 point 4): the poses still come from the fork's RewindActors (the actor transform it captured) when the victim has a
 * UNetworkPredictionLagCompensation, else from the ring. The plan is the ring only (a function of the sync state); measure first that the
 * two agree within 1 cm on the authority, then drop the provider.
 */
namespace GSTNLagComp
{
	/**
	 * True for a player the handshake marked as having a remote view (bRemoteView of the frame's table set) on rules that ask for lag compensation
	 * with a fighter cap above 0. Never reads a network role. ResolveAttackerSnapshot also needs the history ring, kept only by the machine that
	 * judges hits: the remote player's own client carries the same flag but already shows the interpolated proxies in its snapshot
	 */
	GSTNCOMBATNP_API bool ShouldRewind(bool bRemoteView, const UGSTN_CombatRules* Rules);

	/**
	 * The time to rewind the other fighters to for a command with ViewContext, simulated on a step that starts at CurrentMs (the end stamp of
	 * the previous frame, what the history holds): CurrentMs - the view delay, clamped by ClampRewindTime to CapMs. The present for a command
	 * with no delay
	 */
	GSTNCOMBATNP_API float RewindTimeOfCommand(float CurrentMs, const FGSTN_InputViewContext& ViewContext, int32 CapMs);

	/**
	 * The time to rewind to: RequestedMs (the time the attacker's command saw) limited to the window [CurrentMs - MaxRewindMs, CurrentMs].
	 * A request in the future is the present; a request older than the window is the oldest the rules allow
	 */
	GSTNCOMBATNP_API float ClampRewindTime(float CurrentMs, float RequestedMs, int32 MaxRewindMs);

	/** Writes the rewound pose of an entity when something other than the ring knows it (the actor after RewindActors); false falls back to the ring */
	using FPoseProvider = TFunctionRef<bool(int32 EntityId, FTransform& OutPose)>;

	/**
	 * Fills Out with Source seen at RewindMs: every entry but the attacker's own gets the ring's reaction state, velocity and hitstop flag at that
	 * time, and the provider's pose (else the ring's blended pose). An entity with no history stays as it is in Source. Source is not modified
	 */
	GSTNCOMBATNP_API void BuildOverlay(const FGSTN_StepSnapshot& Source, int32 AttackerId, float RewindMs, const UGSTN_CombatWorldSubsystem& World, FPoseProvider Pose, FGSTN_StepSnapshot& Out);

	/** The time each victim is seen at: fighters and a provider's entities (minions) have different caps (owner decision 5A) */
	using FRewindTimeOfEntity = TFunctionRef<float(int32 EntityId)>;

	/** BuildOverlay with a rewind time per entity instead of one for all */
	GSTNCOMBATNP_API void BuildOverlay(const FGSTN_StepSnapshot& Source, int32 AttackerId, FRewindTimeOfEntity RewindMsOf, const UGSTN_CombatWorldSubsystem& World, FPoseProvider Pose, FGSTN_StepSnapshot& Out);
}

/**
 * One server frame <-> the rewind time of the fork's lag-comp history (M8 X8, spike 2). Frame F of the fixed tick ends at the fork's clock
 * stamp FrameToMS(F) (NetworkPredictionSimClock.h: floor(F * 1e6 / Hz) us, in ms; F * 16 at 62.5 Hz, 16/17 ms steps at 60 Hz), the stamp
 * CaptureStateAndAddToHistory writes and RewindActors reads, so a batch simulation that records its own history at OnPostFixedTick can be
 * rewound with the same time as the actors. Inverse rounds to the nearest frame: an interpolation time between two stamps is at most half a
 * frame from the frame it maps to. Takes the fixed tick rate in milli-Hz (FFixedTickState::FixedTickRateMilliHz), never a step in ms: a whole
 * ms step times a frame number drifts at 60 Hz. Pure integer math, identical on every machine.
 */
struct FGSTN_LagCompTime
{
	/** The history stamp of the end of server frame Frame */
	static int32 TimeOfFrame(int32 Frame, int32 RateMilliHz) { return FNetworkPredictionSimClock::FrameToMS(Frame, FMath::Max(RateMilliHz, 1)); }

	/** The server frame whose end stamp is nearest TimeMS; INDEX_NONE for a rate of 0 */
	static int32 FrameOfTime(float TimeMS, int32 RateMilliHz)
	{
		return RateMilliHz > 0 ? FNetworkPredictionSimClock::MSToNearestFrame(TimeMS, RateMilliHz) : INDEX_NONE;
	}
};

/**
 * Brackets a RewindActors / UnwindActors pair, so an early return cannot leave the pawns of other players in the past. Nothing outside the
 * scope sees a rewound actor: it exists to copy the poses into the overlay.
 */
class GSTNCOMBATNP_API FGSTN_LagCompRewindScope
{
public:
	FGSTN_LagCompRewindScope(UNetworkPredictionWorldManager* InManager, AActor* Requester, float RewindMs);
	~FGSTN_LagCompRewindScope();

	FGSTN_LagCompRewindScope(const FGSTN_LagCompRewindScope&) = delete;
	FGSTN_LagCompRewindScope& operator=(const FGSTN_LagCompRewindScope&) = delete;

	/** At least one actor was moved back */
	bool DidRewind() const { return bRewound; }

private:
	UNetworkPredictionWorldManager* Manager = nullptr;
	bool bRewound = false;
};
