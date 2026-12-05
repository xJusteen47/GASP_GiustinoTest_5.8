// Spin and drill, Network Prediction half.

#pragma once

#include "CoreMinimal.h"
#include "Data/GSTN_SpinDrillTypes.h"
#include "Simulation/GSTN_CombatTickExtension.h"

struct FGSTN_DrillFragment;
struct FGSTN_LinkFragment;
struct FGSTN_LinkState;
struct FGSTN_TimelineOutput;
class UGSTN_CombatTableSet;
class UGSTN_GA_BaseCombat;

/** The profile byte the bore's track hook stamps (FGSTN_StampedWindow::Profile): the crouch hold of the bore timeline */
namespace GSTNDrillStamps
{
	constexpr uint8 CrouchMarker = 0xD1;
	/** The crouch marker of a tick where the jump is held or was pressed inside the boost window (13b); a window holds one profile, so the jump rides on it */
	constexpr uint8 CrouchMarkerJump = 0xD2;
}

/** What asks the phase machine to change at AfterExecute (the abilities of D4-D10 will raise them; tests raise them by hand) */
enum class EGSTN_DrillRequest : uint8
{
	None,

	/** Start a ground spin in FGSTN_DrillFrameInputs::bClockwise */
	Spin,

	/** Start an air spin (refused when the air spins of the airtime are spent) */
	AirSpin,

	/** The opposite rotation during a spin, from CancelFromFrame on: the spin stops (14 SD.2) */
	Cancel,

	/** Crouch held during a spin: start the dive */
	Dive,

	/** The tip latched onto a drillable target this frame (resolved seat and max frames in the inputs) */
	Latch,

	/** The tip hit a hittable but not drillable target: the dive ends with a bounce (7.6) */
	Bounce,

	/** The dive reached plain ground: the ground lag */
	GroundLand,

	/** The tip's drill link request is awaiting its response (D9): the dive goes on, the fragment remembers the request */
	AwaitLatch,
};

/**
 * What the drill reads of the entity's Body link (GSTNLink's fragment, written by the link tick at priority 120, before this extension): only a
 * drill latch (Combat.Link.Type.Drill) in which this entity is the driller (role 1) counts. Values of the frame
 */
struct FGSTN_DrillLinkView
{
	/** The tip asked for the latch and the response is awaited */
	bool bPending = false;

	/** The latch holds and no break is decided */
	bool bActive = false;

	/** The latch is breaking because the driller was hit (the hitstun wins, 7.4) */
	bool bBrokenByHit = false;
};

/**
 * One frame of what the phase machine reads besides its own fragment. In the game these come from the input history, the combat core
 * state, the snapshot and the running timeline (D4 onward); in D3 nothing fills them (FGSTN_DrillTickExtension::GatherInputs returns
 * the defaults), and the tests fill them by hand. Values of the frame, so a re-simulation reads the same ones.
 */
struct FGSTN_DrillFrameInputs
{
	// ---- AfterClocks

	/** EGSTN_AirSpinRefresh events of the frame (landing, wall, trampoline, launch, hit) */
	int32 RefreshEvents = 0;

	/** The phase's timeline ran out with nothing after it (the combatant is actionable again): a ground spin's end opens the spin jump grace */
	bool bPhaseTimelineRanOut = false;
	/** The timeline that drives the current phase ended this frame (spin, launch, lag); for a spin jump, HasSpinJumpEnded */
	bool bPhaseTimelineEnded = false;

	// ---- AfterExecute

	EGSTN_DrillRequest Request = EGSTN_DrillRequest::None;

	/** Sense of a Spin, AirSpin or Cancel request */
	bool bClockwise = true;

	/** Length of the air spin's timeline, for the low gravity that follows it */
	int32 SpinFrames = 0;

	/** Resolved at the latch: UGSTN_DrillMath::ResolveSeatFrames / ResolveMaxBoreFrames with the target's response */
	int32 LatchSeatFrames = 0;
	int32 LatchMaxBoreFrames = 1;

	/** A drill hit landed on the latched target this frame */
	bool bHitLanded = false;

	/** A ground jump began this frame (its squat or its take-off, FGSTN_DrillTickExtension::ReadGroundJumpStart): a running ground spin becomes a spin jump */
	bool bGroundJumpStarted = false;

	/** The jump reached its apex this frame (Rising or Launched before, Falling now): a spin jump's float window opens here */
	bool bJumpApex = false;

	// ---- End conditions of a latched driller (UGSTN_DrillMath::ResolveEnd)

	bool bCrouchHeld = true;
	bool bJumpBoost = false;
	bool bDrillerInHitstun = false;
	bool bDrillerKnockedOut = false;
	bool bTargetGone = false;
	bool bTargetNotDrillable = false;
};

/** The tuning values the phase machine needs, copied from the kit's tuning (content, the same on every machine) */
struct GSTNSPINDRILLNP_API FGSTN_DrillSimTuning
{
	int32 CancelFromFrame = 6;
	int32 MinDiveFramesBeforeLatch = 2;
	int32 UsesPerAirtime = 1;
	int32 RefreshOn = 0;
	int32 LowGravityExtraFrames = 0;
	// A spin in the air (air spin or spin jump) lasts until the landing (owner 2026-11-30)
	bool bAirSpinLastsUntilLanding = true;
	bool bContinueThroughDestroyed = false;
	bool bRefreshAirSpinOnLaunch = true;

	// The latch's lengths (FGSTN_BoreTuning), resolved against the target's response at the latch
	int32 SeatFrames = 12;
	int32 MaxBoreFrames = 90;

	// The air spin's movement (D4): read by the hop creator and the low gravity effect, never by the phase machine
	float HopSpeed = 450.f;
	bool bHopCancelsFall = true;
	float SpinGravityScale = 0.25f;
	float SpinMaxFallSpeedScale = 0.4f;

	// The spin jump (owner 2026-11-28): read by the phase machine and the low gravity sync
	bool bSpinJump = true;
	int32 SpinJumpFrames = 75;
	bool bSpinJumpFloatsWhileRising = false;
	bool bSpinJumpSpendsAirSpin = false;
	int32 SpinJumpGraceFrames = 12;

	// The ground spin's state held after its timeline (owner 2026-12-01, FGSTN_GroundSpinTuning)
	int32 GroundSpinHoldFrames = 24;

	// The dive's movement (D8): read by the dive and bounce effects and the dive ability
	float PlungeSpeed = 1800.f;
	int32 GroundLagFrames = 18;
	float BounceSpeed = 700.f;

	// The end of a bore (D9 part 2): read by the launch and pop effects
	float LaunchSpeed = 1400.f;
	EGSTN_DrillLaunchDirection LaunchDirection = EGSTN_DrillLaunchDirection::SurfaceNormal;
	float DetachPopSpeed = 400.f;

	/** The defaults of the Core tuning structs */
	static FGSTN_DrillSimTuning MakeDefault();

	static FGSTN_DrillSimTuning FromTuning(const FGSTN_AirSpinTuning& AirSpin, const FGSTN_SpinCancelTuning& Cancel, const FGSTN_DiveTuning& Dive,
		const FGSTN_BoreTuning& Bore, const FGSTN_DrillLaunchTuning& Launch, const FGSTN_GroundSpinTuning& GroundSpin = FGSTN_GroundSpinTuning());
};

/**
 * The spin and drill phase machine inside the combat tick (spin-drill.md 7.2), skeleton of plan D3 with the spin of D4. It reads and writes
 * only the drill fragment; the other inputs arrive as FGSTN_DrillFrameInputs. Priority 130: after the parts (100), the defence (110) and the
 * links (120).
 *
 *  - AfterClocks: the low gravity stamp is cleared once passed; a seat that reached its length becomes the bore; the end of the timeline of
 *    a spin, launch or lag returns to None (a spin ends when the combat state no longer runs the timeline that started it). On the first
 *    latched frame the kit's bore timeline is adopted (D9 part 2, StartForcedTimeline), which the bore's track hook then holds.
 *  - BeforeCandidates: nothing yet (the bore's hit-group mask is the fallback of seam S1, D6).
 *  - AfterExecute: the refresh events of the frame give the air spins back (the jump state after this frame's jump step: grounded, or
 *    just launched), then the request of the frame (spin, air spin, cancel, dive, latch, bounce, ground), the hit count, then the end
 *    conditions of a latched driller (UGSTN_DrillMath::ResolveEnd). A spin request comes from a timeline that started this frame and
 *    carries a FGSTN_SpinTrack (its sense and air flag). Then the link side: the per-latch anchor on the first Active frame, the release of
 *    a link the drill ended itself, and the outbox events (Event.Drill.Latched, .Detached, .Launched, .GroundLag).
 *  - BeforeTagProjection: Combat.State.Spinning (+ .Clockwise / .CounterClockwise), .AirSpinSpent, .Drilling, .DrillLatched SET from the
 *    fragment, never added, so a re-simulated frame ends with the same tags; and the low gravity effect follows the fragment's window
 *    (UGSTN_GE_AirSpinLowGravity::Sync).
 *
 * Every transition returns the fragment to its defaults once nothing is live, so an entity that stopped spinning costs no payload.
 * Simulation code: deterministic, no net mode, no resimulation branch, state only in the fragment.
 */
class GSTNSPINDRILLNP_API FGSTN_DrillTickExtension : public IGSTN_CombatTickExtension
{
public:
	/** After the parts (100), the defence (110) and the links (120) */
	static constexpr int32 ExtensionPriority = 130;

	virtual uint8 GetTypeId() const override;
	virtual int32 GetPriority() const override { return ExtensionPriority; }
	virtual void OnCombatHook(EGSTN_CombatHookPoint Point, FGSTN_CombatTickContext& Context) override;

	// ---- The phase machine, pure (tests drive it directly)

	/** AfterClocks on a fragment that exists */
	static void StepAfterClocks(FGSTN_DrillFragment& Fragment, int32 Frame, const FGSTN_DrillFrameInputs& Inputs, const FGSTN_DrillSimTuning& Tuning);

	/** AfterExecute; Fragment may be a fresh default one */
	static void StepAfterExecute(FGSTN_DrillFragment& Fragment, int32 Frame, const FGSTN_DrillFrameInputs& Inputs, const FGSTN_DrillSimTuning& Tuning);

	/** The state tags the fragment holds at Frame (null fragment: none) */
	static void GatherStateTags(const FGSTN_DrillFragment* Fragment, const FGSTN_DrillSimTuning& Tuning, FGameplayTagContainer& OutTags);

	/** Every tag this extension sets or clears */
	static const FGameplayTagContainer& GetProjectableTags();

	// ---- Reading the combat state (pure, tests drive them directly)

	/**
	 * The timeline that drives the fragment's phase is over: Spinning and Diving when the combat state no longer runs the timeline that started
	 * them, Lag when the dive's timeline (inside which it started) ended or another one began. False for the other phases
	 */
	static bool HasPhaseTimelineEnded(const FGSTN_DrillFragment& Fragment, const FGSTN_CombatSyncCore& Core);

	/** A Spinning fragment whose timeline is no longer the one the combat state runs (it ended, was cancelled or was replaced) */
	static bool HasSpinTimelineEnded(const FGSTN_DrillFragment& Fragment, const FGSTN_CombatSyncCore& Core);

	/** The request a spin track asks for on the frame its timeline starts: Spin or AirSpin, the sense, the frames of the low gravity */
	static void ReadSpinStart(const struct FGSTN_SpinTrack& Track, FGSTN_DrillFrameInputs& OutInputs);

	/** The request a spin cancel track asks for on the frame its timeline starts: Cancel with the cancelling rotation's sense (D5) */
	static void ReadCancelStart(const struct FGSTN_SpinCancelTrack& Track, FGSTN_DrillFrameInputs& OutInputs);

	/**
	 * What a diving fragment's frame asks for (D8, D9): Latch while the drill link is Active (the phase machine seats from MinDiveFramesBeforeLatch
	 * on), AwaitLatch while it is Pending, Bounce when an awaited request came back refused or a tip hit asked for no link, GroundLand on the
	 * ground after the first frame, else None
	 */
	static EGSTN_DrillRequest ReadDiveOutcome(const FGSTN_DrillFragment& Fragment, int32 Frame, bool bTipHit, bool bGrounded,
		const FGSTN_DrillLinkView& Link = FGSTN_DrillLinkView());

	/** The drill latch as the link fragment holds it; DrillTypeIndex is the registry's index of Combat.Link.Type.Drill (0 = not registered) */
	static FGSTN_DrillLinkView ReadLinkView(const FGSTN_LinkFragment* LinkFragment, int32 DrillTypeIndex);

	/**
	 * The end inputs of a latched fragment (D9, before the bore ability): crouch counts as held while the dive's timeline, which ends on the
	 * release (bEndOnTriggerRelease), is still the one running; a latch link no longer Active is the driller hit (broken by a hit) or the target
	 * gone (any other break: death, distance, a forced exit)
	 */
	static void ReadLatchEnd(const FGSTN_DrillFragment& Fragment, const FGSTN_CombatSyncCore& Core, const FGSTN_DrillLinkView& Link, FGSTN_DrillFrameInputs& InOutInputs);

	/**
	 * The drill's own end of a latch (pop, launch, keep plunging) while its link is still Active: asks GSTNLink for the Release break through its
	 * public MarkPendingBreak (the watchdog places the exit). True when it marked. Not needed when the link ended first (it is no longer Active)
	 */
	static bool ReleaseLinkOnUnlatch(bool bWasLatched, const FGSTN_DrillFragment& Fragment, const FGSTN_DrillLinkView& Link, FGSTN_LinkFragment* LinkFragment);

	/**
	 * SD-12: the link exit that follows a pop or a launch (GSTNDrillFlags::ExitImpulse) teleported the driller beside the target at rest, a few
	 * frames after the bore's effect had set the pop's or the launch's velocity. On the exit's frame (AfterExecute, before GSTNLink applies it
	 * at BeforeTagProjection) this rewrites the record: the driller's own spot (SelfRoot, may be null: then the placer's spot is kept) and the
	 * pop's or the launch's velocity. Clears the flag on that frame, or when the link ends without an exit. True when it rewrote the exit.
	 * Pure: the record is sync state and every machine rewrites it the same way
	 */
	static bool StampExitImpulse(FGSTN_DrillFragment& Fragment, int32 Frame, const FTransform* SelfRoot, const FVector& Up, const FGSTN_DrillSimTuning& Tuning,
		FGSTN_LinkFragment* LinkFragment);

	/**
	 * The crouch of a running bore as its track hook stamped it this tick: true held, false released; unset (no stamp: the bore timeline is not
	 * the running one, or a test) leaves bOutHeld unchanged and returns false
	 */
	static bool ReadCrouchStamp(const FGSTN_TimelineOutput* Timeline, bool& bOutHeld, bool* bOutJumpBoost = nullptr);

	/**
	 * The latched fragment still has to adopt its bore: it is latched from this frame on (the seat starts at LatchFrame) and the running timeline
	 * started before the latch (the dive). The extension then starts the kit's bore at AfterClocks
	 */
	static bool WantsBoreAdoption(const FGSTN_DrillFragment& Fragment, int32 Frame, const FGSTN_CombatSyncCore& Core);

	/** The first ability of the table set's timeline registry whose timeline carries a FGSTN_BoreTrack (content), null when the kit has none */
	static const UClass* FindBoreAbility(const UGSTN_CombatTableSet* Set);

	/**
	 * The per-latch anchor (M7 G6 seam of GSTNLink): the driller's root where the latch took it, in the partner's root space (the drill type
	 * names no socket), written once on the driller's Active drill link that carries no anchor yet. SelfRoot is the driller's snapshot entry (end
	 * of the previous frame), PartnerRoot the partner in the driller's view snapshot. True when it wrote
	 */
	static bool WriteLatchAnchor(FGSTN_LinkState& Body, int32 DrillTypeIndex, const FTransform& SelfRoot, const FTransform& PartnerRoot);

	/** The registry's index of Combat.Link.Type.Drill, 0 when the type is not registered (content: the same on every machine) */
	static int32 GetDrillTypeIndex();

	/** The dive's gravity (none) holds: what UGSTN_GE_DrillDiveGravity::Sync is asked to match */
	static bool WantsDiveGravity(const FGSTN_DrillFragment* Fragment);

	/**
	 * The low gravity window of the air spin holds at Frame: what UGSTN_GE_AirSpinLowGravity::Sync is asked to match. A spin jump's window
	 * floats only once the jump stops rising (bJumpRising: the combat state's jump phase is Rising or Launched), unless the tuning floats the rise too
	 */
	static bool WantsLowGravity(const FGSTN_DrillFragment* Fragment, int32 Frame, bool bJumpRising = false, const FGSTN_DrillSimTuning* Tuning = nullptr);

	/**
	 * A ground jump began on this frame: its squat started (the jump state counts it down on the ground), it took off without a squat or a
	 * coyote jump, or the jump ability's own take-off left the ground (the jump logic reads it as None -> Launched, not a knockback). In is the jump state of the end of the previous frame, Out the one after this frame's jump step and request. An air jump
	 * is not one: an air spin covers it
	 */
	static bool ReadGroundJumpStart(const struct FGSTN_JumpState& In, const struct FGSTN_JumpState& Out, int32 Frame);

	/**
	 * A spin jump is over at Frame: the combatant is back on the ground (no jump phase and no squat), its float window has passed (only
	 * counted once the jump stops rising: the window opens at the apex; the squat before the take-off is neither a landing nor a closed window), or another timeline runs (the spin's own one was cancelled by the jump, so any running timeline is a new move). False for anything else
	 */
	static bool HasSpinJumpEnded(const FGSTN_DrillFragment& Fragment, int32 Frame, const FGSTN_CombatSyncCore& Core);

	/**
	 * The ground spin's hold (FGSTN_GroundSpinTuning::HoldFrames, owner 2026-12-01) is over: its end frame came, or the entity is no longer
	 * actionable (a hit, an attack, any timeline). Only for a fragment that holds a ground spin; a new spin re-enters the phase instead
	 */
	static bool HasGroundSpinHoldEnded(const FGSTN_DrillFragment& Fragment, int32 Frame, const FGSTN_CombatSyncCore& Core);

	/**
	 * The spin jump grace (SpinJumpGraceFrames): a ground spin that ran out leaves no phase but keeps its sense and, as PhaseStartFrame, the
	 * frame it ended on; a ground jump that starts up to SpinJumpGraceFrames later turns it back into a spin jump. Nothing else reads a phase
	 * start under no phase
	 */
	static bool IsInSpinJumpGrace(const FGSTN_DrillFragment& Fragment, int32 Frame, const FGSTN_DrillSimTuning& Tuning);

	/**
	 * The spin outlives its timeline in the air: a spin jump, or an air spin when the tuning keeps it until the landing (bAirSpinLastsUntilLanding).
	 * Its end is then HasAirHeldSpinEnded, not the timeline's
	 */
	static bool IsAirHeldSpin(const FGSTN_DrillFragment& Fragment, const FGSTN_DrillSimTuning& Tuning);

	/**
	 * A spin held in the air is over at Frame. A spin jump: HasSpinJumpEnded. An air spin: while its own timeline runs, nothing ends it here (the
	 * timeline's own end, a landing that cancels it, or a new move does, as for any spin); once the timeline is gone, the landing or another move
	 */
	static bool HasAirHeldSpinEnded(const FGSTN_DrillFragment& Fragment, int32 Frame, const FGSTN_CombatSyncCore& Core);

protected:
	/**
	 * The frame's inputs at a hook point: at AfterClocks the end of a spin's timeline; at AfterExecute the refresh events of the jump state
	 * and the spin request of a timeline that started this frame. The dive, latch and bore inputs come with D8 to D10
	 */
	virtual FGSTN_DrillFrameInputs GatherInputs(EGSTN_CombatHookPoint Point, const FGSTN_CombatTickContext& Context) const;

	/** The entity's tuning: the attached kit tuning (FGSTN_SpinDrillAttach), else the defaults */
	virtual FGSTN_DrillSimTuning GetTuning(const FGSTN_CombatTickContext& Context) const;

	/**
	 * The frame data of a timeline that started on this frame (the combat state's TimelineStartFrame is the frame), null otherwise. Content:
	 * the class default of the registry entry in the table set of the state's revision, the same on every machine. The context's
	 * RunningTimeline cannot serve, it is taken before a command starts its timeline
	 */
	virtual const FGSTN_CombatTimelineData* ResolveStartedTimeline(const FGSTN_CombatTickContext& Context) const;

private:
	void ProjectTags(FGSTN_CombatTickContext& Context, const FGSTN_DrillSimTuning& Tuning) const;
};
