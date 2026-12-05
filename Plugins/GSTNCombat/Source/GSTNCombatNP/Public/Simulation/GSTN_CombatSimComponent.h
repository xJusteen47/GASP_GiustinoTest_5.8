// Combat simulation (GAS-NPP fork).

#pragma once

#include "CoreMinimal.h"
#include "NetworkPredictionComponent.h"
#include "NetworkPredictionSimulation.h"
#include "Bindings/GSTN_CommandBindingSet.h"
#include "Events/GSTN_SimEvent.h"
#include "Input/GSTN_BufferResetRules.h"
#include "Input/GSTN_ButtonMap.h"
#include "GSTN_InputCoreTypes.h"
#include "Jump/GSTN_GravityPhases.h"
#include "Jump/GSTN_JumpLogic.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Loadout/GSTN_LoadoutData.h"
#include "Presentation/GSTN_HitPresentation.h"
#include "Presentation/GSTN_CombatStateTypes.h"
#include "Simulation/GSTN_CombatSimTypes.h"
#include "Abilities/GSTN_TimelinePlay.h"
#include "Simulation/GSTN_CombatAttacker.h"
#include "Simulation/GSTN_CombatVictim.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "Simulation/GSTN_CombatTickExtension.h"
#include "Simulation/GSTN_CommandSourceInterface.h"
#include "Simulation/GSTN_CombatInbox.h"
#include "Simulation/GSTN_HitInbox.h"
#include "Simulation/GSTN_InputSimulator.h"
#include "Simulation/GSTN_WeaponStatsSwap.h"
#include "Timeline/GSTN_StartupSteer.h"
#include "Hits/GSTN_TumbleRecovery.h"
#include "StructUtils/InstancedStruct.h"
#include "Timeline/GSTN_TimelinePlayer.h"
#include "World/GSTN_StepSnapshot.h"
#include "MoverSimulationTypes.h"
#include "MoveLibrary/MovementUtilsTypes.h"
#include "Input/GSTN_InputConfigSource.h"
#include "Sources/GSTN_InputSource.h"
#include "Timeline/GSTN_AirMomentumTrack.h"
#include "GSTN_CombatSimComponent.generated.h"

enum class EGSTN_SupportWeaponStats : uint8;
class UGSTN_CombatRules;
class UGSTN_CombatWorldSubsystem;
class UGSTN_CommandBindingSet;
class UGSTN_HurtboxSetDefinition;
class UGSTN_SurfaceImpactTable;
class UPrimitiveComponent;
class UGSTN_GA_BaseCombat;
class UGSTN_GA_PlatformJump;
class UGSTN_InputConfig;
class UGSTN_InputContextProvider;
class UGSTN_LoadoutComponent;
class UGSTN_MoverSimStateTracker;
struct FGSTN_AnalogWalkTuning;
struct FGSTN_BodyCapsuleShape;
class UAnimMontage;
class UGameplayEffect;
class UMoverComponent;
class UNpAbilitySystemComponent;
struct FAbilitySystemTimeStep;
struct FGSTN_TrackHookEnvironment;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSTN_OnCombatHitSignature, const FGSTN_CombatHitEventData&, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSTN_OnCombatKnockedOutSignature, const FGSTN_CombatKOEventData&, KnockOut);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSTN_OnCombatEventSignature, const FGSTN_SimEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSTN_OnCombatStateChangedSignature, const FGSTN_CombatStateView&, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSTN_OnRunStageChangedSignature, int32, NewStage, int32, OldStage);

/**
 * Runs the combat Network Prediction model of its actor and drives the actor's ability system from it.
 *
 * The fork's ability system sync state cannot be extended, so combat state lives in its own model, sorted just before the
 * ability system (which is before Mover) in the fixed tick. Rollback and re-simulation restore and re-tick every fixed
 * tick model together, so both stay consistent.
 *
 * The combat tick only writes its own sync state. Everything it wants from the ability system (activate an ability,
 * freeze the montage during hitstop) is a frame-stamped request in that state, executed by this component from the
 * ability system's OnSimulationPreTick, i.e. inside the ability system's own tick, where the fork has the right frame,
 * time and rollback bookkeeping. Nothing else writes into the combat state during a frame, with one exception: a timeline an ability
 * graph starts (Play Combat Timeline And Wait, Start Combat Move) is written into the frame's state from inside the ability system's
 * simulation step, after the combat tick of the same frame (StartTimelineFromAbility, FGSTN_TimelinePlayRules).
 *
 * Every tick the input simulation of GSTNInputNP (FGSTN_InputSimulator) runs on the embedded input state: the command is
 * sampled, classified against the facing the context provider knows for the end of the previous frame, appended to the
 * input history, and the command binding set decides which ability the buffered input starts. This component is the
 * simulator's host (IGSTN_InputSimHost: owner tags and ability checks from the ability system, movement context from the
 * provider) and adds what is combat's: the debug hitstop window that pauses the synced montage, until hits replace it.
 *
 * Abilities ask this component, through IGSTN_CommandSourceInterface, why they started (GetActivationContext) and whether their
 * trigger button is still held (IsCommandButtonHeld). Every command the simulation requests also leaves an
 * Input.Event.CommandExecuted entry in an outbox that FinalizeFrame publishes on the authority only (the listen-server host's
 * own pawn included), so the event stream counts each activation once, however often a client re-simulates it.
 *
 * The input command is made by an input source (the local player by default; an AI source for server-driven pawns).
 * SetScriptedButtons / TapScriptedButtons override the buttons of that command for tests.
 *
 * Add it to a pawn that also has a UNpAbilitySystemComponent. Replicated; interpolated simulated proxies do not tick it.
 */
/**
 * Puts the drawn mesh where the body capsule wants it BEFORE the mesh animates (crouch-mesh-pop-1, owner 2026-11-21: "the mesh flashes when I
 * crouch / stand with ZL"). Network Prediction places the mesh from the smoothed state before any actor ticks (OnWorldPreActorTick); the body
 * capsule's smoothing correction used to run only in TG_PostUpdateWork, so the animation of that frame (GASP's Offset Root, foot placement)
 * saw the mesh up to the whole capsule shift (~31 cm on crouch) away for the rendered frames that interpolate the shift frame, and kept
 * that error in the pose. This tick runs in TG_PrePhysics as a prerequisite of the primary visual component's tick. gstn.Mesh.CapsuleShiftBeforeAnim
 */
USTRUCT()
struct FGSTN_BodyCapsulePresentTickFunction : public FTickFunction
{
	GENERATED_BODY()

	class UGSTN_CombatSimComponent* Target = nullptr;

	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override;
	virtual FString DiagnosticMessage() override { return TEXT("GSTN body capsule presentation (before anim)"); }
};

template<>
struct TStructOpsTypeTraits<FGSTN_BodyCapsulePresentTickFunction> : public TStructOpsTypeTraitsBase2<FGSTN_BodyCapsulePresentTickFunction>
{
	enum { WithCopy = false };
};

UCLASS(ClassGroup = (Combat), Blueprintable, meta = (BlueprintSpawnableComponent))
class GSTNCOMBATNP_API UGSTN_CombatSimComponent : public UNetworkPredictionComponent, public IGSTN_InputSimHost, public IGSTN_CommandSourceInterface, public IGSTN_SnapshotSource, public IGSTN_CombatTickServices,
	public IMoverInputProducerInterface, public IGSTN_InputConfigSource, public IGSTN_AIInputSourceProvider
{
	GENERATED_BODY()

public:
	UGSTN_CombatSimComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void RegisterComponentTickFunctions(bool bRegister) override;

	/**
	 * Presentation: puts the drawn mesh where the body capsule of the presented Mover state wants it (FGSTN_BodyCapsuleModifier::ApplyPresentation).
	 * The tick does it in TG_PostUpdateWork; a reader that runs earlier in the frame (the camera anchor, before the camera managers evaluate the
	 * view) calls it first so it reads the same mesh the frame will draw. Idempotent within a frame: the second call changes nothing
	 */
	void ApplyBodyCapsulePresentation();

	// Network Prediction driver and simulation
	void InitializeSimulationState(FGSTN_CombatSyncState* Sync, FGSTN_CombatAuxState* Aux);
	void ProduceInput(const int32 DeltaTimeMS, FGSTN_InputCmd* Cmd);
	void SimulationTick(const FNetSimTimeStep& TimeStep, const TNetSimInput<FGSTN_CombatStateTypes>& Input, const TNetSimOutput<FGSTN_CombatStateTypes>& Output);
	void FinalizeFrame(const FGSTN_CombatSyncState* Sync, const FGSTN_CombatAuxState* Aux);

	/**
	 * Mover input producer (slice 3b, owner decision 2026-11-10): while the precision aim (reticle) is on and a move is in its startup,
	 * the right stick has precedence over the left. Mover asks the actor's own producer first and the components after it, so this
	 * replaces the orientation intent the pawn wrote from the left stick with the facing the move holds (ResolveSteerHoldYaw); the move
	 * input itself is kept. With the reticle off it changes nothing. It writes input, never state: the intent travels in the Mover command
	 * like any other input, and the combat tick's SetFacing request stays the authority on the steered yaw
	 */
	virtual void ProduceInput_Implementation(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult) override;

	/** Replaces the orientation intent of the command's character inputs with YawDeg (world). False when there are none or they are base-relative */
	static bool HoldOrientationIntent(FMoverInputCmdContext& InputCmd, float YawDeg, const FVector& Up = FVector::UpVector);

	/**
	 * Analog walk (owner playtest 2026-11-16, FGSTN_AnalogWalkTuning of the kit's locomotion profile): sets the length of the command's
	 * directional move intent from the stick tilt (curve of the profile), keeping the direction the pawn wrote, or the stick's own
	 * camera-relative direction when the pawn wrote none (GASP drops a light tilt). Input only. False when nothing was changed
	 */
	static bool ApplyAnalogMoveIntent(FMoverInputCmdContext& InputCmd, const FGSTN_AnalogWalkTuning& Tuning, const FVector2D& Stick, float CameraYawDeg, const FVector& Up,
		bool bPlayerStick = false);

	/**
	 * True while the latest command this pawn produced had the precision aim (reticle) on. Local and presentation side; the simulation
	 * reads FGSTN_InputCmd::bPrecisionAim of the frame instead. Kept for moves that will opt into reticle aiming (ranged strong attacks)
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Precision")
	bool IsPrecisionAimInput() const { return bLastPrecisionAim; }

	/** What the steering arrows draw (presentation, local): the running move's steering as of the latest simulated frame */
	struct FSteerView
	{
		EGSTN_SteerPhase Phase = EGSTN_SteerPhase::None;
		/** Move origin yaw and the cap around it (the allowed arc) */
		float StartYawDeg = 0.f;
		float MaxSteerDegrees = 0.f;
		/** World yaw the picked stick points at, when it is out of the dead zone */
		bool bStickActive = false;
		float StickYawDeg = 0.f;
		/** The move's own data toggle (FGSTN_SteerWindow::bShowIndicator) */
		bool bShow = false;
	};

	/** The steering of the running move from the last command this pawn produced. False (and Phase None) when nothing steers or holds */
	bool GetSteerView(FSteerView& Out) const;

	/**
	 * Network Prediction calls it on every instance of the model, whenever the simulation rolls back to a state. Drops the hits that
	 * were written for frames the re-simulation will run again (their attackers write them again)
	 */
	void RestoreFrame(const FGSTN_CombatSyncState* Sync, const FGSTN_CombatAuxState* Aux);

	/**
	 * Whether this instance runs the combat tick on this machine: the authority and the locally controlled pawn do, an interpolated
	 * simulated proxy never does. This is where hits are delivered, not a branch of the simulation: nothing a tick computes depends on it
	 */
	bool TicksOnThisMachine() const;

	/**
	 * Delivers a message to THIS entity's inbox (combat-m4-hits 7, open kinds M6 F1). Written only where the instance ticks, so a client never
	 * queues an entry for a remote entity it only interpolates. @return false when nothing was queued (the instance does not tick, or the inbox is full)
	 */
	virtual bool PostToInbox(const FGSTN_InboxEntry& Entry) override;

	/**
	 * Posts Entry to the inbox of another combat entity from this entity's tick (the sender side of any inbox kind). The target's own
	 * PostToInbox decides, so the refusal rule is the one the hits always had. @return false when the target is unknown, gone or does not tick on this machine
	 */
	bool PostToInbox(int32 TargetId, const FGSTN_InboxEntry& Entry);

	/** Delivers a hit: PostToInbox of the hit wrapped as an entry of kind Hit */
	bool PostHit(const FGSTN_HitInboxEntry& Entry);

	/**
	 * The rules the attacker side runs the hit pipeline of, to predict the attacker's own hitstop and meter (combat-m4-hits 6). Resolved at
	 * BeginPlay from the combat settings (the standard rules when none is set); a test or a game replaces them here, outside the simulation
	 */
	void SetCombatRules(UGSTN_CombatRules* Rules);
	const UGSTN_CombatRules* GetCombatRules() const { return CombatRules; }

	/** The hurtbox set this entity is hit through (content, resolved at setup; null without one) */
	const UGSTN_HurtboxSetDefinition* GetHurtboxSet() const { return ActiveHurtboxSet; }

	/**
	 * Presentation (greybox readability, #141): the combat root the hitboxes are placed on (the pose the attacker step reads plus the per-move
	 * capsule's root offset), moved onto the drawn body when Mover smooths the mesh (VisualComponentOffset), so shapes drawn on it ride the
	 * mesh like the debug draw does. Never read by the simulation. False without an owner
	 */
	bool GetPresentedCombatRoot(FTransform& OutRoot);

	/**
	 * Presentation: the running move's timeline data and the timeline frame the latest presented state shows (INDEX_NONE outside a timeline and
	 * during a ricochet recoil), with its registry entry. Null when nothing runs. Reads the latest state, never inside the simulation
	 */
	const FGSTN_CombatTimelineData* GetPresentedTimeline(int32& OutTimelineFrame, int32& OutEntry) const;

	/**
	 * The surface layer of the impact rules this victim decides with (combat-m4-hits 7b). Resolved from the rules' soft SurfaceImpactTable when the
	 * rules are set; a test or a game replaces it here, outside the simulation, and every machine must run the same table. None: no impacts
	 */
	void SetImpactTable(UGSTN_SurfaceImpactTable* Table) { ImpactTable = Table; }
	const UGSTN_SurfaceImpactTable* GetImpactTable() const { return ImpactTable; }

	/**
	 * The probe of a tumbling victim's knockback move found a face on this frame: remembers the collider, for the break request that
	 * executes outside the simulation. Local data: no decision reads it, a resimulated frame writes it again
	 */
	void NoteContactSurface(int32 Frame, UPrimitiveComponent* Component);

	/** "frame,outcome,surfaceTypeIndex,speed,damage" of the latest impact the victim step resolved on this machine, for the harness. Not state */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetImpactInfo() const;

	/**
	 * "count,frame,vx,vy,vz,typeIndex,incoming" of the launches the surface probe queued on this machine: the count and the latest one, for
	 * the harness (counts re-simulated frames too). Not state
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetSurfaceLaunchInfo() const;

	/** Count of impacts resolved by outcome since the component began, "splat,bounce,break". Counts re-simulated frames too. Not state */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetImpactCounts() const;

	/** "table,notes,tumbleFrames,contactFrames,lastContact" for diagnosing the impact path. Not state */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetImpactDebug() const;

	/** The rules asset the component runs, for the harness to tune between scenarios (never while hits are in flight: the machines would run different numbers) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Spike")
	UGSTN_CombatRules* GetCombatRulesForTest() const { return CombatRules; }

	/**
	 * The command and the move of a hit's attacker as tags (the command tag, the timeline ability's asset tags), for the outbox events of
	 * the victim side. Timeline and Binding are the indices the hit inbox entry carries; an invalid index adds nothing
	 */
	void AppendMoveTags(int32 Timeline, int32 Binding, FGameplayTagContainer& OutTags) const;

	/**
	 * Server only, from outside the simulation (like the loadout revision write): a knocked out combatant is Actionable again. The
	 * respawn of a game replaces it; the harness uses it to reuse a pawn after a KO
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|KO")
	bool ServerRespawn();

	/** "frame,action,hitstopStart,hitstopEnd,hitstunEnd,pendingReaction" of the pending simulation state, for the harness. Not state */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetVictimInfo() const;

	/** "frame,action,activeTimeline,timelineStart,recoilStart" of the pending simulation state (recoilStart -1 = no recoil), for the harness. Not state */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetRecoilInfo() const;

	/**
	 * "frame:victim:group:hitbox:hurtbox:ricochet:attackerHitstop;..." of the hits the attacker side made, the last 512 frames. Written
	 * while gstn.Combat.Debug.HitLog is 1. A re-simulated frame replaces its entry, so an owner's log after a reconcile compares with the
	 * authority's frame by frame. Debug only: never read by the simulation
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetHitLog() const;

	/**
	 * Harness knobs (a live component must not be edited with set_editor_property): the team the snapshot and the attacker side see for this
	 * entity (-1 = the owner's own, none for a player pawn), and the rules' friendly fire switch. Set on every machine while nothing is hitting,
	 * not from inside the simulation: a team that differs between two machines is a different simulation. The rules object is shared by the process
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Spike")
	void SetTestTeam(int32 TeamId) { TestTeam = TeamId; }
	UFUNCTION(BlueprintCallable, Category = "Combat|Spike")
	void SetTestFriendlyFire(bool bEnabled);

	/**
	 * "rewinds,requestedMs,appliedMs,currentMs" of the last rewound attacker step of this pawn on the authority (M4 H10), for the harness.
	 * The rewinds counter counts the steps that built an overlay. Not state
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetLagCompInfo() const;

	/** What the inbox of this victim received, one entry per drained hit, the last 512 frames. Under the same switch as the hit log */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetInboxLog() const;

	/**
	 * "frame:hitbox:space:x,y,z;..." of the world centre of every open hitbox, the last 512 frames, written under the same switch as the hit
	 * log. The harness checks the frame of a hit against the geometry with it
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetHitboxTrace() const;

	/**
	 * JSON array of the hitbox shapes gstn.Combat.Debug.Hitboxes draws on this frame, in world space on the presented mesh (the same
	 * offset as the draw): [{"i": hitbox, "s": space, "t": 0 sphere / 1 capsule / 2 box, "c": [x,y,z], "q": [x,y,z,w], "e": [radius or
	 * half extents, scaled], "f": 1 when it is the faded linger of a closed window}]. The scene captures of the review harness do not render
	 * debug lines, so the harness logs this every frame and draws the shapes into the captured pictures. "[]" while the switch is off.
	 * Debug only: never read by the simulation
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetDebugHitboxShapes() const;

	/** The receiver side's drain at the start of its combat tick of Frame: the entries of every kind stamped before it, in (SenderId, kind, the kind's key) order, appended to Out */
	void DrainInbox(int32 Frame, TArray<FGSTN_InboxEntry>& Out) { Inbox.Drain(Frame, Out); }

	const FGSTN_CombatInbox& GetInbox() const { return Inbox; }

	// IGSTN_SnapshotSource. The entry of this entity for the step snapshot: the state at the end of the previous frame (the sync state and the
	// Mover sim state tracker), or the presentation state of an interpolated proxy
	virtual bool ReadSnapshotEntry(int32 Frame, FGSTN_SnapshotEntry& Out) override;

	/** The world subsystem this component registers with and invalidates on RestoreFrame. Bound at BeginPlay; a test binds one by hand */
	void SetCombatWorldSubsystem(UGSTN_CombatWorldSubsystem* Subsystem);

	/** Registers with the world subsystem once the NP proxy has its id (a client gets it from the replication of the proxy, after BeginPlay). Called until it has */
	void TryRegisterWithWorld();

	// IGSTN_InputSimHost
	virtual float GetFacingYaw() const override;
	virtual void GetOwnerTags(FGameplayTagContainer& OutTags) const override;
	virtual void AppendContextTags(FGameplayTagContainer& OutTags) const override;
	virtual uint8 GetContextFingerprint() const override;
	virtual void AppendFrameEvents(uint8 PreviousFingerprint, uint8 CurrentFingerprint, FGSTN_BufferFrameEvents& Events) const override;
	virtual bool CanExecuteBinding(int32 BindingIndex) const override;
	virtual bool IsCommandAllowed(int32 CommandIndex) const override;

	// IGSTN_CommandSourceInterface. Read the sync state the simulation is on, so call them from ActivateAbility or an ability's tick
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	virtual FGSTN_ActivationContext GetActivationContext() const override;

	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	virtual bool IsCommandButtonHeld(int32 Button) const override;

	/**
	 * Replaces the sampled buttons with Mask (bit i = button i held) until ClearScriptedButtons. For tests and AI; only
	 * has an effect on the machine that produces the input (owning client, or server for AI)
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Input")
	void SetScriptedButtons(int32 Mask);

	UFUNCTION(BlueprintCallable, Category = "Combat|Input")
	void ClearScriptedButtons();

	/** Sends a press of Mask in the next input only, even if the buttons are never seen held (a tap shorter than a frame) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Input")
	void TapScriptedButtons(int32 Mask);

	/**
	 * Debug (gstn.Wall.Jump / gstn.Wall.Detach): adds FGSTN_MoverButtonInputs flags to the Mover command this machine produces. Pressed flags
	 * go into the next command only, held flags stay until changed. They travel in the command, so the server and the replays see them:
	 * never a global read inside the simulation
	 */
	void AddDebugMoverButtons(uint8 PressedFlags, uint8 HeldFlags);

	/**
	 * The combat clock of the frame being simulated: the Network Prediction frame minus every hitstop frame so far
	 * (Core.PausedFramesTotal), so it stands still while the combatant is in hitstop and a wait counted on it does not elapse then.
	 * Same contract as GetActivationContext: call it from inside the simulation (an ability's activation or tick), where it is
	 * deterministic and the same on every machine and in every re-simulation. INDEX_NONE before the first simulated frame
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Clock")
	int32 GetCombatClock() const;

	/** Whether the combat state of the frame being simulated says a timeline is running (EGSTN_ActionState::InTimeline). Simulation read, like GetCombatClock */
	UFUNCTION(BlueprintPure, Category = "Combat|Clock")
	bool IsInTimeline() const;

	/** The simulation frame the combat state is on (the latest frame of the input history), INDEX_NONE before the first. Simulation read, like GetCombatClock */
	int32 GetSimulationFrame() const;

	/**
	 * Whether the combat state of the frame being simulated says a timeline of exactly this ability class is running, and the
	 * frame it started on (the ability compares it with the one it started on to notice a replacement by the same class). OutEntry,
	 * when given, receives the timeline registry entry the state runs (two entries of one class are two moves: a base and a modded one)
	 */
	bool IsTimelineRunning(const UClass* AbilityClass, int32& OutStartFrame, int32* OutEntry = nullptr) const;

	/**
	 * Starts registry entry Entry in the frame being simulated, for an ability graph (move-timeline-decoupling 1A and 1B): what the combat tick
	 * does for a command (state, move origin, evaluation of frame 0), source Forced, written into this frame's combat state from inside the
	 * ability system's simulation step, plus the difference of the Tags tracks the tick already projected. A running timeline of another
	 * class is replaced and its ability cancelled here (the pre-tick that executes a CancelTimeline request ran already). Refused (and nothing
	 * written) outside the simulation step, while a frame is restored, with the gate closed or for an entry that is not one.
	 * bOutCommitDue: the timeline commits on frame 0, and the pre-tick that commits a command's timeline ran already, so the caller commits
	 */
	EGSTN_TimelineStartRefusal StartTimelineFromAbility(int32 Entry, bool& bOutCommitDue);

	// ---- Wait Command (move-timeline-decoupling 2A, UGSTN_WaitCommandTask). Simulation reads and writes for the task, called from the ability
	// system's simulation step; the buffer they read is the frame's combat state, the one the ability reads in that step

	/** Index of Command in the command table the simulated frame is on, INDEX_NONE if the table has none */
	int32 FindCommandIndex(const FGameplayTag& Command) const;

	/**
	 * Whether a wait may take the command now: inside the simulation step, not restoring, the loadout gate open, not a hitstop frame (the press
	 * waits in the buffer, which does not age it), not in a hit reaction, the command not locked by the owner's tags, Condition held
	 */
	bool CanTakeCommandForWait(int32 CommandIndex, EGSTN_CancelCondition Condition) const;

	/**
	 * Whether the command's input was completed by presses no command used, none older than BufferFrames (-1 = the command's own buffer).
	 * OutTerminalFrame, when given, receives the frame of the input's last step (its terminal anchor)
	 */
	bool IsCommandEnteredForWait(int32 CommandIndex, int32 BufferFrames, int32* OutTerminalFrame = nullptr) const;

	/**
	 * Consumes the presses (and the terminal stick anchor) that complete the command, in this frame's combat state, as the combat tick does for
	 * a command it executes. Returns false (nothing written) outside the simulation step or when the input is not there
	 */
	bool ConsumeCommandForWait(int32 CommandIndex, int32 BufferFrames);

	/** The table set the simulated frame is on (Tables()): what a running ability resolves its registry entry against. Null before BeginPlay */
	const UGSTN_CombatTableSet* GetActiveTableSet() const;

	/**
	 * Whether the combat state of the frame being simulated says the running timeline ended into a ricochet recoil (M4 H12), the frame the
	 * recoil's frame 0 is on (it moves later by the hitstop frames) and the response it plays: the attack's own, else the active weapon's,
	 * else the kit's. The ability that owns the timeline plays the montage, the cue and the push back from it. Simulation read
	 */
	bool GetRecoil(int32& OutStartFrame, const FGSTN_RicochetResponse*& OutResponse) const;

	/** The push back of a recoil (see GSTN_GA_BaseCombat): queued on Mover through the push back effect. Called by the ability, inside the simulation */
	void ExecuteRecoilMove(const FGSTN_TimelineTrack_Movement& Track, int32 RecoilFrames, float StepMs);

	/**
	 * Momentum slide (owner 2026-11-13, FGSTN_MomentumSlide): queues the slide move of a timeline that just started, through MomentumSlideEffect.
	 * Called by the ability when its timeline begins, inside the simulation; the move decides everything else on its own first frame
	 */
	void ExecuteMomentumSlide();

	/**
	 * Ledge Check, Stop action (owner 2026-11-16, FGSTN_TimelineTrack_LedgeCheck): queues the ledge guard move of a timeline that just started,
	 * through LedgeGuardEffect. Called by the ability when its timeline begins and it has a Stop ledge window, inside the simulation
	 */
	void ExecuteLedgeGuard();

	/**
	 * For the ledge guard move, from Mover's tick: the start frame of the timeline the combat state of the frame being simulated runs, and whether
	 * its clock saw a ledge in a Stop window this frame (FGSTN_CombatSyncCore::bLedgeStop). False outside a timeline and in a recoil
	 */
	bool ReadLedgeStop(int32& OutStartFrame, bool& bOutStop) const;

	/**
	 * The momentum slide data of the move the combat state of the frame being simulated runs, and the frame that move started on. False
	 * outside a timeline and once the timeline ended into a recoil. Read by the slide move from Mover's tick (the combat model ticked before
	 * it in the same frame), like ReadJumpState
	 */
	bool ReadRunningSlide(int32& OutStartFrame, const FGSTN_MomentumSlide*& OutSlide) const;

	/**
	 * The dodge landing (owner 2026-11-17, FGSTN_DodgeLandingState): called by a dodge's ability on the frame it sees the ground again, inside the
	 * ability system's simulation step (after the combat tick of the frame, like StartTimelineFromAbility). Writes the ending lag (the kit's,
	 * else MoveLandingLagFrames) and the kit's re-dodge lock into this frame's combat state, projects the lag tag and queues the kit's belly slide.
	 * Returns the ending lag the ability holds its timeline for. Nothing is written outside the simulation step or while a frame is restored
	 */
	int32 OpenDodgeLanding(int32 LandedFrame, int32 MoveLandingLagFrames);

	/**
	 * The belly slide of the dodge landing the frame being simulated is in: the landing frame and the kit's slide data, false outside the ending
	 * lag. Read by the slide move (FGSTN_LayeredMove_MomentumSlide::bLandingSlide) from Mover's tick, like ReadRunningSlide
	 */
	bool ReadLandingSlide(int32& OutLandedFrame, const FGSTN_MomentumSlide*& OutSlide) const;

	/**
	 * True while the combat state of the frame being simulated leaves the locomotion to the player (Actionable: no timeline, no hit
	 * reaction, no link). Read by the run skid move from Mover's tick (the combat model ticked before it in the same frame)
	 */
	bool IsFreeToMove() const;

	/**
	 * Run skid (Mario-style run P2, FGSTN_LayeredMove_RunSkid): starts one this frame when the kit's locomotion profile says so
	 * (FGSTN_RunSkidMath::ShouldStart) from the tracked Mover state of the end of the previous frame and this frame's stick. Called from the
	 * ability system's pre-tick, before Mover ticks; nothing here is kept outside the sync states
	 */
	void StepRunSkid(const FGSTN_CombatSyncCore& Core);

	/**
	 * The camera aim of the command of the frame being simulated (UGSTN_InputConfig::bSendCameraAim, combat-m3 7.10): control
	 * rotation pitch and yaw, roll 0. The simulation keeps it on its way past the ability system's tick of the same frame, rewritten
	 * every simulated frame, so a re-simulation reads the command it replays. Zero when the command carries no aim (HasAim)
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	FRotator GetAimRotation() const;

	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	bool HasAim() const { return FrameAim.bHasAim; }

	/**
	 * The move stick of the command of the frame being simulated (x right, y forward, -1..1, camera relative) and that command's camera yaw in
	 * degrees: the same values the combat tick reads, kept like GetAimRotation for the ability system's tick that follows (a throw toward the
	 * stick, M10). Turn it onto a plane with FGSTN_CombatVictim::StickToPlane
	 */
	void GetFrameStick(FVector2D& OutStick, float& OutCameraYawDegrees) const;

	/** FGSTN_InputCmd::bPrecisionAim of the frame's command (the reticle was on), for the abilities that aim with it */
	bool IsPrecisionAimFrame() const { return FrameAim.bPrecisionAim; }

	/**
	 * The jump state of the frame being simulated (combat-m3 7.9): phase, air jumps used, fast fall. Same contract as GetActivationContext:
	 * a simulation read, called from an ability's activation or tick. False before the first simulated frame
	 */
	bool ReadJumpState(FGSTN_JumpState& OutState) const;

	// ---- Blueprint seams, CP1: input and move questions a move's graph asks. Simulation reads like GetActivationContext (call them from an
	// ability's activation, its tick or its move events, never from presentation code): they read the combat state of the frame being
	// simulated, so the answer is the same on every machine and in every re-simulation. Buttons and commands are named by tag (the input
	// config and the command table resolve them), never by key. Ages count combat frames like the input buffer: hitstop frames do not count

	/**
	 * Whether Button (an Input.Button.* tag of the input config) was pressed in the last Frames frames (0 = on this frame). bIncludeUsed: a
	 * press a command already used counts too (the press that started the move does); false = only presses still waiting in the buffer
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	bool WasButtonPressedWithin(UPARAM(meta = (Categories = "Input.Button")) const FGameplayTag& Button, int32 Frames, bool bIncludeUsed = true) const;

	/** Frames since the newest press of Button (0 = this frame), -1 when the recent history holds none. bIncludeUsed as WasButtonPressedWithin */
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	int32 GetFramesSinceButtonPressed(UPARAM(meta = (Categories = "Input.Button")) const FGameplayTag& Button, bool bIncludeUsed = true) const;

	/** How many presses of Button the last Frames frames hold (a double press is 2) */
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	int32 CountButtonPressesWithin(UPARAM(meta = (Categories = "Input.Button")) const FGameplayTag& Button, int32 Frames, bool bIncludeUsed = true) const;

	/** Frames Button has been held (0 on the press frame), -1 when it is up */
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	int32 GetButtonHeldFrames(UPARAM(meta = (Categories = "Input.Button")) const FGameplayTag& Button) const;

	/**
	 * Whether the input of Command (a Command.* tag of the command table: its whole pattern, a motion, a chord, a double tap) was completed in
	 * the last Frames frames by presses no command used yet. The press that started the running move is used, so it never answers: this is
	 * "was it entered again". The answer does not use the press either: a binding of the command can still fire on it
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	bool WasCommandEnteredWithin(UPARAM(meta = (Categories = "Command")) const FGameplayTag& Command, int32 Frames) const;

	/** The move stick of the frame's command (x right, y forward, -1..1, camera relative); GetFrameStick for Blueprint */
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	FVector2D GetMoveStick() const;

	/** The stick direction of the frame being simulated in Space (stick, facing relative or camera relative), as the patterns read it */
	UFUNCTION(BlueprintPure, Category = "Combat|Input")
	EGSTN_StickDirection GetStickDirection(EGSTN_DirectionSpace Space) const;

	/**
	 * The hit groups of the running timeline that confirmed a hit so far (bit i = the hit group i, groups past 7 share bits; a blocked hit
	 * confirms, a parried or ricocheted one does not), 0 outside a timeline. The flags behind the OnHit cancel windows
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Hits")
	int32 GetMoveHitConfirmGroups() const;

	/**
	 * The timeline frame the combat tick evaluated for the frame being simulated (F - start - paused frames: it stands still in hitstop and
	 * in a hold), INDEX_NONE outside a timeline and while a ricochet recoil plays. The frame the Event keys are crossed on
	 */
	int32 GetEvaluatedTimelineFrame() const;

	/**
	 * The timeline data of the move the frame being simulated runs and its evaluated frame (GetEvaluatedTimelineFrame), null (OutFrame INDEX_NONE)
	 * outside a timeline and during a recoil. Read by the body capsule modifier from Mover's tick (the combat model ticked before it), like ReadRunningSlide
	 */
	const FGSTN_CombatTimelineData* ReadEvaluatedTimeline(int32& OutFrame) const;

	/**
	 * This frame's Charge Hold (FGSTN_TimelineTrack_ChargeHold, owner 2026-11-25) as the combat tick decided it: the timeline stands on its hold frame,
	 * or this is the tick after the hold frame. Read by the timeline ability (its charge loop) and the presentation, after the combat tick of the frame
	 */
	bool IsChargeHoldStalled() const { return TimelineOutput.bChargeHoldStall; }
	bool IsChargeHoldReleased() const { return TimelineOutput.bChargeHoldRelease; }

	/** The ticks the running move stood on its Charge Hold frame so far (the charge), 0 outside a move or without one */
	UFUNCTION(BlueprintPure, Category = "Combat|Timeline")
	int32 GetChargeFrames() const;

	/**
	 * This frame's pushbox move (FGSTN_Pushbox): the world-space horizontal shift the fighter's pushbox overlaps ask for, computed by this frame's
	 * combat tick from the step snapshot. Zero when the combat tick of the frame being simulated did not compute one. Read by the body capsule
	 * modifier from Mover's tick (the combat model ticked before it), like ReadEvaluatedTimeline
	 */
	FVector ReadFramePush() const;

	/**
	 * The ground crouch of the frame being simulated (FGSTN_GroundCrouchKitExtension, owner 2026-11-16), decided by this frame's combat tick
	 * (ProjectStateTags) before Mover's tick reads it. False when the combat tick of the frame did not decide one (the caller keeps its own state).
	 * bOutCrouch: the stance; OutHalfHeight / OutRadius: the kit's crouch capsule (FGSTN_GroundCrouchKitExtension::MakeCapsule). Read by the body
	 * capsule modifier, like ReadFramePush
	 */
	bool ReadFrameGroundCrouch(bool& bOutCrouch, float& OutHalfHeight, float& OutRadius) const;

	/**
	 * On (default) = this component owns the ground crouch: Mover's own stance handling (UCharacterMoverComponent, fed by GASP's crouch input) is
	 * switched off so the two never fight over the capsule. Off = the ground crouch never happens (the kit data is ignored) and Mover's is left alone
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GSTN Combat|Crouch")
	bool bNativeGroundCrouch = true;

	/**
	 * P4 approach clamp + rigid core (FGSTN_Pushbox::ConstrainMove): this frame's own move of the fighter, ActorEnd - its location at the start of the
	 * frame, corrected against the other bodies of the step snapshot. Returns the correction to add to ActorEnd (zero when there is nothing to do or
	 * the combat tick of the frame did not compute the bodies); InOutVelocity loses the inward part. Read by the body capsule modifier after the move
	 */
	FVector ConstrainFrameMove(const FVector& ActorEnd, FVector& InOutVelocity) const;

	/**
	 * Tumble air recovery for this combatant over the rules' (owner 2026-11-16): e.g. players AfterHitstun and training dummies or AI
	 * UntilGround. Constant data of the actor (the same on every machine), never changed while the simulation runs
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Hit Reactions")
	EGSTN_TumbleRecoveryOverride TumbleRecoveryOverride = EGSTN_TumbleRecoveryOverride::UseRules;

	/** Rules and TumbleRecoveryOverride: a tumble may act in the air once its hitstun ends */
	bool IsTumbleAirRecoveryOn() const;

	/**
	 * The air control the running move asks for (its movement track's AirControlOverride, 0..1), or below 0 when no move runs or it asks for none.
	 * The latest simulated state's move, the same on every machine (read by the run stage air values before the Mover tick)
	 */
	float GetRunningMoveAirControl() const;

	/**
	 * The running move's Air Momentum tracks (FGSTN_TimelineTrack_AirMomentum, owner 2026-12-04) live on the frame being simulated: their combined
	 * scales (neutral outside a move or without tracks), from the timeline frame the combat tick evaluated and the synced charge counter, so the
	 * same on every machine. OutTimelineStart: the move's start frame (INDEX_NONE outside a move), the key of the entry bits in the run state.
	 * OutData: the running timeline (for the entry scales), null outside a move. Read from Mover's tick (the combat model ticked before it)
	 */
	FGSTN_AirMoveModifier ReadRunningAirModifier(int32* OutTimelineStart = nullptr, const FGSTN_CombatTimelineData** OutData = nullptr) const;

	/**
	 * The external air channel the air momentum model computed in the substep that started at StepBaseTimeMs (FGSTN_RunStageMover::
	 * ApplyAirMomentum, from Mover's ProcessGeneratedMovement), handed to the same substep's PostMovement, which stores it in the run state.
	 * False when the model did not run in that substep. Not state: written and read inside one substep, so every simulation and
	 * resimulation of the step writes it again before reading it
	 */
	bool ConsumeAirMomentumExternal(double StepBaseTimeMs, FVector& OutExternal, FVector& OutProposedHorizontal);

	/** The commands a recovered tumble may start: the kit's FGSTN_TumbleRecoveryExtension, else the rules'. Empty = every command */
	const FGameplayTagContainer& GetTumbleRecoveryCommands() const;

	/** How this character type meets other fighters (pushbox P4): soft pushbox + rigid core, pushbox only, or none. Per Blueprint / character type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Body Collision")
	FGSTN_BodyCollisionProfile BodyCollision;

	/** The pushbox of this fighter in the world for its snapshot entry, from the end of the previous frame. False = none */
	bool ResolveSnapshotPushbox(int32 Frame, const FGSTN_CombatSyncCore& Core, const FTransform& CapsuleTransform, TConstArrayView<FName> StateTags, FGSTN_PushboxCylinder& Out);

private:
	/** The bit of a button tag in the active input config (the same asset on every machine), INDEX_NONE if it has none */
	int32 FindQueryButton(const FGameplayTag& Button) const;

public:

	/** The tracker of the owner's Mover component (the movement facts of the end of the previous frame: up direction, velocity, ground tag), null without a Mover component. The movement abilities read the local gravity frame from it */
	UGSTN_MoverSimStateTracker* GetMoverTracker() { return GetJumpTracker(); }

	/**
	 * The entity's own gravity without the jump phases' scaling (fast fall, hold): the authored base the phases track, else Mover's current
	 * gravity, else earth gravity. For data written against 980 (a throw's arc, a bounce's flight): gravity audit 2026-11-16
	 */
	FVector GetBaseGravity() const;

	/**
	 * Rewrites Mover's gravity override to the authored gravity scaled by the gravity phase of the jump state of the frame being
	 * simulated (hold, cut, fall, fast fall), along the local gravity whatever its direction. Called by the stats movement modifier
	 * from OnPreMovement, i.e. on every simulated substep. A pawn without the combat stats, or that never leaves scale 1, is left alone
	 */
	void ApplyJumpGravity(UMoverComponent& MoverComp, double DeltaSeconds);

	/** Latest simulated (or interpolated) combat state */
	const FGSTN_CombatSyncState* GetSyncState() const;

	/**
	 * The compiled commands and bindings the combat state is on: the meaning of the indices in the sync state and in the commands. Inside the
	 * simulation (an ability's activation or tick) it is the table of the frame being simulated; elsewhere the one of the latest state
	 */
	const FGSTN_CommandTable& GetCommandTable() const;

	/** The table set of exactly this loadout revision (0 = the Blueprint's), null if this machine does not have it (never built, or expired) */
	const UGSTN_CombatTableSet* FindTableSet(int32 Revision) const;

	/**
	 * Adds a table set built for a loadout revision (game thread, outside the simulation: the loadout component's apply, on every machine).
	 * A set of the same revision is replaced. Keeps the Blueprint's set and the newest MaxRetainedTableRevisions others; a tick that finds
	 * no set for the revision it demands runs closed (no commands) until it exists
	 */
	void RegisterTableSet(UGSTN_CombatTableSet* Set);

	/** Frames the combat tick ran with the gate closed (the demanded table was missing). Diagnostic, not state: it also counts re-simulated frames */
	int32 GetGateClosedFrames() const { return GateClosedFrames; }

	/**
	 * The input history in the notation of FGSTN_InputScript (oldest first, newest at the end), the held buttons and the
	 * last ability request. For the debug display, logs and the network test harness
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetDebugString(int32 MaxEvents = 8) const;

	/**
	 * The input history of the latest simulated (or interpolated) combat state, null before the proxy has one. Read-only and for
	 * debug tools (the input display of GSTNCombatDebug): never call it from inside the simulation, which reads the history it is
	 * given. The pointer is valid until the next simulation step, so copy what must outlive the frame
	 */
	const FGSTN_InputHistory* GetInputHistoryView() const
	{
		const FGSTN_CombatSyncState* Sync = GetSyncState();
		return Sync ? &Sync->Core.Input.History : nullptr;
	}

	/**
	 * Buttons (bit i = Buttons[i]) and the move action. Every machine of a match must use the same asset. Soft: loaded once at
	 * BeginPlay (CompileInput), together with its input actions, never while simulating
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Input")
	TSoftObjectPtr<UGSTN_InputConfig> InputConfig;

	/**
	 * Commands, their bindings to abilities and reset rules. Fixed for the lifetime of the component (the indices go into the
	 * sync state). Soft: loaded once at BeginPlay, with the slot sets and abilities it names
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Input")
	TSoftObjectPtr<UGSTN_CommandBindingSet> SlotBindings;

	/** Reset rules of the character, applied before the binding set's own */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Input")
	TArray<TInstancedStruct<FGSTN_BufferResetRule>> ResetRules;

	/** Makes the input command; must implement IGSTN_InputSource. Default: the local player (UGSTN_PlayerInputSource), use UGSTN_AIInputSource for pawns the server drives */
	UPROPERTY(EditDefaultsOnly, Instanced, Category = "Combat|Input", meta = (MustImplement = "/Script/GSTNInputNP.GSTN_InputSource"))
	TObjectPtr<UObject> InputSource;

	virtual UGSTN_AIInputSource* GetAIInputSource() const override { return Cast<UGSTN_AIInputSource>(InputSource.Get()); }
	virtual void SetAIInputSource(UGSTN_AIInputSource* NewSource) override { InputSource = NewSource; }

	/** Facing, context tags and landing events of the owner's movement. Default: Mover */
	UPROPERTY(EditDefaultsOnly, Instanced, Category = "Combat|Input")
	TObjectPtr<UGSTN_InputContextProvider> ContextProvider;

	/**
	 * Timeline abilities that no command binds but something else starts (a gameplay event or tag trigger, an effect, another
	 * ability, AI) and that the combat tick adopts (combat-m3 7.4). They join the timeline registry after the bound ones, in
	 * this order, so the list is part of the sync contract like the bindings: the same on every machine, fixed after BeginPlay
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timeline")
	TArray<TSubclassOf<UGSTN_GA_BaseCombat>> AdoptableTimelines;

	/**
	 * Queues the permanent stats movement modifier (FGSTN_StatsMovementModifier) on the owner's Mover component once its
	 * simulation exists, on the authority and the owning client. It makes the character's speeds follow its WalkSpeed stat
	 * and stops them under Combat.Lock.Movement; it does nothing for an ability system without the combat attribute set.
	 * Turn it off for a pawn whose speeds the combat stats must not touch. The body capsule modifier (FGSTN_BodyCapsuleModifier, per-move
	 * movement capsule) is queued with it and goes with it
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Stats")
	bool bQueueStatsModifier = true;

	/**
	 * Adds a UGSTN_PrecisionAimComponent (the precision reticle and the aim arrow, local presentation) to the owner at BeginPlay, except on a
	 * dedicated server or when the owner has one already. Off for a pawn no player ever controls
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Precision")
	bool bAddPrecisionAim = true;

	/**
	 * Adds a UGSTN_SteerIndicatorComponent (the steering arrows and the allowed arc on the ground, local presentation) to the owner at BeginPlay,
	 * except on a dedicated server or when the owner has one already. Each move says whether it shows them (FGSTN_SteerWindow::bShowIndicator)
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Precision")
	bool bAddSteerIndicator = true;

	/** The input config resolved at setup (InputConfig), null before BeginPlay or without one. For presentation that reads the same actions */
	const UGSTN_InputConfig* GetActiveInputConfig() const { return ActiveInputConfig; }

	/** IGSTN_InputConfigSource: the active config, for local presentation outside the simulation (the loadout screen) */
	virtual const UGSTN_InputConfig* GetPlayerInputConfig() const override { return ActiveInputConfig; }

	/**
	 * The stats effect of each weapon the combatant can switch to, in loadout order (0 = primary). A weapon switch track of a
	 * running timeline picks the next index from this list's length and the combat tick requests SwapWeaponStats; the ability
	 * system's pre-tick then removes the old weapon's effect and applies the new one (FGSTN_WeaponStatsSwap). The primary weapon
	 * does not change during a match, so the switch is primary <-> support. An entry may leave Effect empty: a support weapon
	 * inherits the kit's stats by default. The loadout fills it; fixed after BeginPlay like the bindings, the same on every machine
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Stats")
	TArray<FGSTN_WeaponStatsEntry> WeaponStats;

	/** The hurtboxes this entity is hit through (combat-m4-hits 3). Soft: loaded once at BeginPlay. None = the entity cannot be hit */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hits")
	TSoftObjectPtr<UGSTN_HurtboxSetDefinition> HurtboxSet;

	/** Button whose press opens a hitstop window. -1 = none */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Spike", meta = (ClampMin = "-1", ClampMax = "31"))
	int32 HitstopTestButton = INDEX_NONE;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Spike", meta = (ClampMin = "1"))
	int32 HitstopTestFrames = 8;

	/** Setter for the harness (see HitstopTestMontage): the length of the window the debug button opens */
	UFUNCTION(BlueprintCallable, Category = "Combat|Spike")
	void SetHitstopTestFrames(int32 Frames) { HitstopTestFrames = FMath::Max(Frames, 1); }

	/**
	 * Montage the debug hitstop button starts on the same frame as the window (a synced montage, so it holds through the window like an
	 * attack's). None = no montage. The harness sets it from Python through SetHitstopTestMontage (a live component must not be edited
	 * with set_editor_property)
	 */
	UPROPERTY(EditAnywhere, Category = "Combat|Spike")
	TObjectPtr<UAnimMontage> HitstopTestMontage = nullptr;

	UFUNCTION(BlueprintCallable, Category = "Combat|Spike")
	void SetHitstopTestMontage(UAnimMontage* Montage) { HitstopTestMontage = Montage; }

	/** "playing,time,latestFrame,hitstopStart,hitstopEnd" of the synced montage and the window, for the harness: the same on the authority and the owner while the window is open */
	UFUNCTION(BlueprintCallable, Category = "Combat|Spike")
	FString GetHitstopMontageInfo() const;

	/**
	 * "frame:time;frame:time;..." of the synced montage after each simulated frame (the last 256), written while HitstopTestMontage is set. A
	 * re-simulated frame overwrites its entry, so the owner's trace after a reconcile is comparable with the authority's frame by frame, however
	 * rarely the editor ticks
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Spike")
	FString GetHitstopMontageTrace() const;

	/**
	 * Instant effect a Freeze request applies to this entity (combat-m4-hits 8): holds its Mover still for the window and restores the
	 * velocity afterwards. Replace it with UGSTN_GE_FreezeZeroVelocity for a victim that leaves the freeze at rest. The duration travels
	 * as the SetByCaller Combat.SetByCaller.FreezeSeconds
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hits")
	TSubclassOf<UGameplayEffect> FreezeEffect;

	/**
	 * Server only, from outside the simulation (a plain game thread call, like the loadout component's apply): writes the revision
	 * of the loadout the tables were built from into the pending sync state (combat-m3 7.8). It travels to the clients with the next
	 * correction, and the combat tick compares it with the revision of its local table (FGSTN_CombatSyncCore::IsLoadoutCurrent).
	 * Returns false on a machine without authority or before the proxy has a pending state.
	 */
	bool ServerWriteLoadoutRevision(uint16 Revision);

	/** Server: ServerWriteLoadoutRevision(Revision) unless the sync state already demands it. Called once a revision's table set is registered */
	void DemandAppliedRevision(int32 Revision);

	/**
	 * Server only, from outside the simulation: a kit change by pickup (combat-m3 direction of 2026-10-23). Judges the loadout first
	 * (a refused one changes nothing, the running timeline included), then ends the running timeline (its ability and the action
	 * state), applies the loadout on the loadout component (the re-grant and the stats effects of the new kit) and writes the new
	 * revision into the sync state through ServerWriteLoadoutRevision. Returns false with the findings in OutErrors when refused.
	 * The grants reach the owning client through the simulation's sync state: one reconcile per change, like any grant.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Loadout")
	bool ServerApplyLoadoutChange(UGSTN_LoadoutComponent* Loadout, const FGSTN_LoadoutData& Requested, TArray<FString>& OutErrors);

	/**
	 * Feeds the loadout's compiled table to the simulation: on every machine, when the loadout component applies a loadout (the server
	 * directly, a client from the OnRep), the table is converted into a table set and registered under the loadout's revision. The set
	 * takes over at the revision boundary of the combat tick. The component finds a loadout component by itself (on the owner, else on the
	 * pawn's PlayerState) and binds it; call this to bind one explicitly. Binding the same component twice does nothing
	 */
	void BindLoadoutComponent(UGSTN_LoadoutComponent* Loadout);

	/** The stats effect entries of a resolved loadout's weapons, in loadout order (a weapon without a stats effect leaves its Effect empty) */
	static TArray<FGSTN_WeaponStatsEntry> BuildWeaponStats(const FGSTN_ResolvedLoadout& Resolved);

	/**
	 * The same with the support weapon rule given (M11 L3): KitOnly leaves every weapon after the primary without an effect. The one-argument
	 * form reads it from the active game rules; a rules change re-applies the loadout, so the list is rebuilt at a revision boundary
	 */
	static TArray<FGSTN_WeaponStatsEntry> BuildWeaponStats(const FGSTN_ResolvedLoadout& Resolved, EGSTN_SupportWeaponStats SupportStats);

	/** The ricochet fallbacks of a resolved loadout (M4 H12): one per weapon in loadout order, and the kit's. An entry with no recoil frames is not authored */
	static void BuildRicochetFallbacks(const FGSTN_ResolvedLoadout& Resolved, TArray<FGSTN_RicochetResponse>& OutWeapons, FGSTN_RicochetResponse& OutKit);

	// ---- Blueprint state and events (bp-exposure P1, owner 1A 2A 2026-11-16). Design: docs/architecture/combat-bp-state-events.md
	//
	// Two kinds of events, never mixed:
	//  - CONFIRMED (On Hit Received, On Hit Landed, On Knocked Out, On Combat Event): what the authority's simulation decided. The server fires
	//    them once, from FinalizeFrame, and sends them to every client with a reliable multicast, so each fires exactly ONCE on EVERY machine,
	//    re-simulations or not, a round trip late on a client. Use them for game flow, score, UI, kill feeds, sounds that must match the result.
	//  - STATE (On Move Started/Ended, On Hitstun Started/Ended, On Tumble Started/Ended, On Landed, On Left Ground, On Run Stage Changed): a change
	//    of the state this machine PRESENTS, found by comparing one finalized frame with the previous one (never from inside the simulation, so a
	//    re-simulation that ends in the same state fires nothing). Immediate on the owning client (predicted), interpolated elsewhere; a rare
	//    correction can show as a change and its undo. Use them for animation, camera and cosmetics.
	// The predicted hit of the attacker's own machine (no round trip, may be cancelled) stays on UGSTN_HitPresentationComponent (On Hit Predicted).
	// Every event runs outside the simulation: a listener must not write simulation state (start abilities through commands, not from here).

	/** The latest combat state this machine presents. See FGSTN_CombatStateView (presentation read: UI, animation, cosmetics) */
	UFUNCTION(BlueprintPure, Category = "Combat|State", meta = (DisplayName = "Get Combat State"))
	FGSTN_CombatStateView GetCombatStateView() const;

	/** Simulation frames since the presented state last landed, -1 while airborne (presentation memory, see On Landed) */
	UFUNCTION(BlueprintPure, Category = "Combat|State")
	int32 GetFramesSinceLanded() const;

	/**
	 * The identity tags of the running move (what a move is called to a designer: Move.Attack.Jab...): its ability's asset tags plus, for a move
	 * asset, its MoveTags. Empty outside a move
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|State")
	FGameplayTagContainer GetCurrentMoveTags() const;

	/**
	 * Cancels the running move when it is a move asset whose MoveTags match any of Tags (its spec only carries the shared class's tags, which the
	 * ability system already matched). Ignore is never cancelled (the ability that asks). Called inside the ability system's simulation step, on
	 * the state of the frame. True when it cancelled
	 */
	bool CancelRunningMoveWithTags(const FGameplayTagContainer& Tags, const UGameplayAbility* Ignore);

	/**
	 * The registry entry whose move asset starts AbilityClass on the frame being simulated (move-as-asset phase 2): the timeline the combat state
	 * started for that class on this frame (a command, a forced start, Start Combat Move), else the move of the binding this frame's request names
	 * when it binds that class (a host: it plays nothing on activation). INDEX_NONE when neither (a trigger, an adoption). Read in the ability's
	 * activation, inside the simulation step
	 */
	int32 GetActivationMoveEntry(const UClass* AbilityClass) const;

	/** The last hit this combatant received, as its confirmed event reported it on this machine. False before the first */
	UFUNCTION(BlueprintPure, Category = "Combat|State")
	bool GetLastHitReceived(FGSTN_CombatHitEventData& OutHit) const;

	/** The last hit this combatant landed, as its confirmed event reported it on this machine. False before the first */
	UFUNCTION(BlueprintPure, Category = "Combat|State")
	bool GetLastHitLanded(FGSTN_CombatHitEventData& OutHit) const;

	/** CONFIRMED: this combatant was hit (not for a ricochet). Fires once on every machine */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FGSTN_OnCombatHitSignature OnHitReceived;

	/** CONFIRMED: this combatant's attack hit someone (a ricochet too, with bRicochet). Fires once on every machine */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FGSTN_OnCombatHitSignature OnHitLanded;

	/** CONFIRMED: this combatant was knocked out (by a hit or a zone). Fires once on every machine */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FGSTN_OnCombatKnockedOutSignature OnKnockedOut;

	/**
	 * CONFIRMED: every Combat.Event.* the simulation of this combatant published (hits, KO, timeline started/finished, impacts, and the events of
	 * the optional plugins: knocked down, teched, shield broken, parts...). Filter on Event Type / Tags. Fires once on every machine
	 */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FGSTN_OnCombatEventSignature OnCombatEvent;

	/** STATE: a move (combat timeline) started; State says which (Move Ability, Move Start Frame) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnCombatStateChangedSignature OnMoveStarted;

	/** STATE: the move ended or was replaced (State is the state after it) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnCombatStateChangedSignature OnMoveEnded;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnCombatStateChangedSignature OnHitstunStarted;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnCombatStateChangedSignature OnHitstunEnded;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnCombatStateChangedSignature OnTumbleStarted;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnCombatStateChangedSignature OnTumbleEnded;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnCombatStateChangedSignature OnLanded;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnCombatStateChangedSignature OnLeftGround;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events|State")
	FGSTN_OnRunStageChangedSignature OnRunStageChanged;

	/**
	 * Send the confirmed events to the clients (one reliable multicast per event). Off: they fire on the server only (a server-only game mode,
	 * or a game that replicates its own results). Same value on every machine
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Events")
	bool bSendConfirmedEventsToClients = true;

protected:
	virtual void InitializeNetworkPredictionProxy() override;

private:
	/** Builds the command table and the button map from the assets (BeginPlay, before any simulation tick) */
	void CompileInput();

	void BindAbilitySystem();

	UFUNCTION()
	void HandleLoadoutApplied(UGSTN_LoadoutComponent* Component, int32 Revision);

	/** Binds HandleProcessGeneratedMovement to the owner's Mover (BeginPlay; skipped with a warning when the hook is someone else's) */
	void BindAirTurn();

	/** Mover's ProcessGeneratedMovement: the air turn at the kit profile's rate over GASP's fixed 300 deg/s (FGSTN_AirTurn::Apply) */
	UFUNCTION()
	void HandleProcessGeneratedMovement(const FMoverTickStartData& StartState, const FMoverTimeStep& TimeStep, FProposedMove& OutProposedMove);

	/** The Mover whose hook this component holds (unbound in EndPlay) */
	TWeakObjectPtr<UMoverComponent> AirTurnMover;

	/** The air momentum hand-off of one substep (ConsumeAirMomentumExternal) */
	double AirMomentumStepMs = -1.0;
	FVector AirMomentumExternal = FVector::ZeroVector;
	FVector AirMomentumProposed = FVector::ZeroVector;

	/** Looks for the loadout component to bind, a few times a second, until one is bound (the PlayerState and its component arrive after BeginPlay on a client) */
	void PollLoadoutComponent();

	TWeakObjectPtr<UGSTN_LoadoutComponent> BoundLoadout;
	int32 LoadoutPollTicks = 0;

	/** Server: the simulation frame of the last accepted loadout change, INDEX_NONE before the first (MinFramesBetweenLoadoutChanges) */
	int32 LastLoadoutChangeFrame = INDEX_NONE;

	/** The tracker of the owner's Mover component, bound on first use; null without a Mover component */
	UGSTN_MoverSimStateTracker* GetJumpTracker();

	/** The stats and settings the jump state machine reads, from the ability system of the frame being simulated. False without the combat attribute set */
	bool BuildJumpParams(FGSTN_JumpParams& OutParams) const;

	/** Step 5a of the combat tick: the jump bookkeeping of the frame from the Mover state of the end of the previous one. HeldButtons are the buttons of this frame's command */
	void StepJump(int32 Frame, uint32 HeldButtons, FGSTN_CombatSyncCore& Core);

	/** Step 5b: a request of this frame that is a jump or a fast fall turns into the state change (take-off, fast fall) */
	void ApplyJumpRequest(int32 Frame, int32 BindingIndex, FGSTN_CombatSyncCore& Core);

	/** Whether a jump or fast fall binding may be requested now, from the jump state this frame is writing. Other bindings are never refused here */
	bool IsJumpBindingAllowed(int32 BindingIndex) const;

	/** The movement facts and stats of the frame the tick is on, read once per tick for the gate and the take-off. Rewritten every tick, never state */
	FGSTN_JumpMoverSample FrameJumpSample;
	FGSTN_JumpParams FrameJumpParams;
	bool bFrameJumpValid = false;

	/** In the air inside the coyote window this frame (StepJump), read by AppendContextTags for Input.Context.Coyote. Frame scratch, never across frames */
	bool bFrameInCoyote = false;

	/** The authored gravity next to what the phases wrote over it; configuration mirrored from outside the simulation, see FGSTN_GravityBase */
	FGSTN_GravityBase GravityBase;

	TWeakObjectPtr<UGSTN_MoverSimStateTracker> JumpTracker;

	/** Queues the stats modifier on Mover once (see bQueueStatsModifier); called from the component tick until it has */
	void TryQueueStatsModifier();
	bool bStatsModifierQueued = false;

	void HandleAbilitySimulationPreTick(const FAbilitySystemTimeStep& TimeStep);

	/** Applies the freeze effect for Frames frames of StepMs each. Only from the ability system's pre-tick (rule 2: Mover is moved through a queued move) */
	void ExecuteFreeze(TSubclassOf<UGameplayEffect> Effect, int32 Frames, float StepMs);

	/** Applies SetFacingEffect with the request's yaw (FGSTN_StartupSteer::QuantizeYaw). Only from the ability system's pre-tick, like the freeze */
	void ExecuteSetFacing(int16 YawArg, bool bTurnMomentum = false);

	/**
	 * Start aim and reverse of the frame (owner 2026-11-16, FGSTN_StartupSteer::ResolveOriginAim): rewrites the move origin's yaw and adds a SetFacing
	 * (or SetFacingTurnMomentum) request. True when it turned the move: the steering skips that frame
	 */
	bool StepOriginAim(int32 Frame, const FGSTN_InputCmd& Cmd, const FVector2D& MoveStick, const FVector2D& AimStick, FGSTN_CombatSyncCore& Core);

	/** Montage time per frame, see GetHitstopMontageTrace. Debug only: never read by the simulation */
	TMap<int32, float> HitstopMontageTrace;

	UPROPERTY(Transient)
	TObjectPtr<UNpAbilitySystemComponent> AbilitySystem;

	// Compiled from the assets once: read-only while simulating, so not rolled back
	FGSTN_ButtonMap ButtonMap;

	/**
	 * Everything the loadout decides (command table, timeline registry, tiers, jump roles, weapon stats) lives in table sets, one per
	 * loadout revision (combat-m3 9, loadout-table-swap-design). The active table is a pure function of the rolled-back state: the set of
	 * FGSTN_CombatSyncCore::TableRevision, never "the current table" of this component, so a re-simulated frame meets the table it had
	 * the first time. Revision 0 is the Blueprint's binding set and is pinned; the others are the newest MaxRetainedTableRevisions
	 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UGSTN_CombatTableSet>> TableSets;

	/** A set with no commands: the table of a closed frame and the answer before any set exists. Never null after BeginPlay */
	UPROPERTY(Transient)
	TObjectPtr<UGSTN_CombatTableSet> EmptyTableSet;

	/** Registers a set without the retention rules of RegisterTableSet's caller side (BeginPlay's revision 0) and loads what the registry classes need */
	void AdoptTableSet(UGSTN_CombatTableSet* Set);

	/** The tables of the frame being simulated, set at the top of every combat tick and read by everything that frame (the ability system's pre-tick included). Rewritten every tick, never state */
	const UGSTN_CombatTableSet* FrameTables = nullptr;

	/** The set of the previous frame's TableRevision: the registry a CancelTimeline request of a swap frame refers to. Same lifetime as FrameTables */
	const UGSTN_CombatTableSet* FramePrevTables = nullptr;

	/** Whether the frame ran with the gate closed. Same lifetime as FrameTables */
	bool bFrameGateClosed = false;

	/**
	 * The frame whose move clock stood still (a hitstop frame by the window of the previous state, AdvanceHitstopClock), INDEX_NONE when
	 * the last simulated frame ran. The ability system's pre-tick pauses the synced montage on exactly these frames, so the montage shows
	 * the timeline frame: the hit frame itself runs on. Same lifetime as FrameTables
	 */
	int32 FrameClockStill = INDEX_NONE;

	/** An extension's BlocksActions closed the can-act rule for this frame (a held shield): IsCommandAllowed refuses every command. Rewritten every tick, never state */
	bool bFrameActionsBlocked = false;

	/** The cancel conditions the extensions hold this frame (IGSTN_CombatTickExtension::HeldCancelConditions), read by the gate with the cancel windows. Rewritten every tick, never state */
	uint32 FrameCancelConditions = 0;

	/**
	 * FrameCancelConditions as the combat tick of the frame left it, kept past the tick for the ability system's step of the same frame (Wait
	 * Command's Condition), like FrameAim. Rewritten every simulated frame before the step reads it, never state
	 */
	uint32 AbilityStepCancelConditions = 0;

	/** The tag an extension admits only the bindings requiring (IGSTN_CombatTickExtension::AdmitsOnlyBindingsRequiring, M6 F8): the gate passes no other binding. Rewritten every tick, never state */
	FGameplayTag FrameAdmitTag;

	/** Whether the binding requires FrameAdmitTag (always true while no tag is set) */
	bool IsBindingAdmitted(const FGSTN_CommandTable& Table, int32 BindingIndex) const;

	/**
	 * What StartForcedTimeline works on: the state, frame and hook environment of the combat tick under way, set before the extension hooks and
	 * cleared at the end of the tick. Valid only inside it, never state
	 */
	FGSTN_CombatSyncState* ServiceSync = nullptr;
	int32 ServiceFrame = INDEX_NONE;
	const FGSTN_TrackHookEnvironment* ServiceHookEnvironment = nullptr;

	/**
	 * What GetViewSnapshot resolves from: the time step and the step snapshot of the tick under way, and the view once built (M7 G6). Set with
	 * ServiceSync, cleared at the end of the tick; never state
	 */
	const FNetSimTimeStep* ServiceTimeStep = nullptr;
	const FGSTN_StepSnapshot* ServiceStepSnapshot = nullptr;
	const FGSTN_StepSnapshot* ServiceView = nullptr;
	bool bServiceViewResolved = false;

	/**
	 * Starts registry entry Entry of Set on Frame as a forced timeline (source Forced): the state, the move origin, the evaluation of its first
	 * frame and the ActivateEntry request the ability system's pre-tick turns into the activation. Shared by StartForcedTimeline and the
	 * follow-up of a move that ended by itself (FGSTN_CombatTimelineData::FollowUpTimeline)
	 */
	void StartTimelineEntry(FGSTN_CombatSyncCore& Core, int32 Frame, const UGSTN_CombatTableSet& Set, int32 Entry, const FGSTN_TrackHookEnvironment* Environment);

	// IGSTN_CombatTickServices
	virtual bool StartForcedTimeline(const UClass* AbilityClass) override;
	virtual const FGSTN_StepSnapshot* GetViewSnapshot() override;
	virtual bool CancelRunningTimeline() override;

	/** ResolveAttackerSnapshot at most once per tick for the frame's step snapshot (the attacker step and the extensions share it) */
	const FGSTN_StepSnapshot* ResolveViewOnce(const FNetSimTimeStep& TimeStep, const FGSTN_StepSnapshot* Shared);

	/** Fills what an extension hook of this tick reads besides the states: owner, ability system, outbox, the stick on the plane, up, the button map */
	void FillHookContext(FGSTN_CombatTickContext& Context, const FGSTN_InputCmd& Cmd, const FVector& Up);

	int32 GateClosedFrames = 0;

	/** The set the frame is on, else the one of the latest state, else the empty one. Never null after BeginPlay */
	const UGSTN_CombatTableSet& Tables() const;

	/** The frame data registry entry Index of the set runs (UGSTN_CombatTableSet::GetTimelineData: its override, else its class default's), null if the index is not one */
	static const FGSTN_CombatTimelineData* GetRegistryTimeline(const UGSTN_CombatTableSet& Set, int32 Index);

	/** Scratch of the combat tick, reused every frame (no allocation); the evaluation of the frame the gate and the commit read */
	FGSTN_TimelineOutput TimelineOutput;

	/** Scratch of StartTimelineFromAbility: the frame-0 evaluation of a start made after the tick, kept apart so the tick's own evaluation stays as it was */
	FGSTN_TimelineOutput AbilityStartOutput;

	/** The state the gate (IsCommandAllowed) reads: set at the top of the combat tick, valid only inside it */
	const FGSTN_CombatSyncCore* GateCore = nullptr;

	/** The frame the gate is asked for (the dodge landing's windows are frame ranges): set with GateCore */
	int32 GateFrame = INDEX_NONE;

	// The assets InputConfig / SlotBindings resolved to at setup, strongly held because the table points into them and the
	// input source reads the config every frame. Never resolved in a tick
	UPROPERTY(Transient)
	TObjectPtr<UGSTN_InputConfig> ActiveInputConfig;

	UPROPERTY(Transient)
	TObjectPtr<UGSTN_CommandBindingSet> ActiveSlotBindings;

	FDelegateHandle PreTickHandle;

	// Written by the simulation tick on every machine, published and emptied in FinalizeFrame (authority only); not sync state
	FGSTN_SimEventOutbox EventOutbox;

	/**
	 * The aim of the command of the frame the simulation is on (a copy of three fields, not a pointer: the input buffer's memory
	 * is not ours). Written at the top of every combat tick, read by the ability system's tick of the same frame; never a
	 * source of state, so it needs no rollback
	 */
	struct FFrameAim
	{
		bool bHasAim = false;
		uint16 Yaw = 0;
		uint16 Pitch = 0;
		/** The move stick and camera yaw of the same command (GetFrameStick), and its precision bit (IsPrecisionAimFrame) */
		int8 StickX = 0;
		int8 StickY = 0;
		uint8 CameraYaw = 0;
		bool bPrecisionAim = false;
	};
	FFrameAim FrameAim;

	/**
	 * The view context of the frame's command (FGSTN_InputViewContext: context, not device input), for the lag compensation of the same
	 * frame (ResolveAttackerSnapshot). Written at the top of every combat tick like FrameAim; never a source of state
	 */
	FGSTN_InputViewContext FrameViewContext;

	/**
	 * The pushbox move of the frame the simulation is on (ReadFramePush). Written by every combat tick before Mover's tick of the same frame
	 * reads it, a resimulated frame included; never a source of state, so it needs no rollback (as FrameAim)
	 */
	struct FFramePush
	{
		int32 Frame = INDEX_NONE;
		FVector Move = FVector::ZeroVector;
		/** The bodies for ConstrainFrameMove: this one at the start of the frame and every other with a pushbox. bHasBodies false = none */
		bool bHasBodies = false;
		FVector ActorStart = FVector::ZeroVector;
		FVector Up = FVector::UpVector;
		FGSTN_PushboxBody Self;
		TArray<FGSTN_PushboxBody, TInlineAllocator<8>> Others;
	};
	FFramePush FramePush;

	/** Fills FramePush for Frame from the snapshot (this entity's entry against every other) */
	void ComputeFramePush(int32 Frame, const FGSTN_StepSnapshot* Snapshot);

	/** The team of the owner or of its controller, NoTeam without one (read when registering and at every snapshot) */
	FGenericTeamId ResolveTeam() const;
	int32 TestTeam = INDEX_NONE;

	TWeakObjectPtr<UGSTN_CombatWorldSubsystem> WorldSubsystem;
	int32 RegisteredEntityId = INDEX_NONE;

#if !UE_BUILD_SHIPPING
	/** E17, trace only (never read by the simulation): the last frame this component simulated, so a restore can report the range it throws away */
	int32 TraceLastFrame = INDEX_NONE;
#endif

	UPROPERTY(Transient)
	TObjectPtr<UGSTN_HurtboxSetDefinition> ActiveHurtboxSet;

	/**
	 * The victim side of the combat tick for the frame being simulated (GSTN_CombatSimVictim.cpp): drains the inbox, resolves it, writes the
	 * sync state and the requests the ability system's pre-tick executes. Under gstn.Combat.Debug.HitLog the drain is logged as
	 * "frame:attacker:hitbox:hurtbox:hurtState:ricochet:relationship:damage;..." (GetInboxLog)
	 */
	void RunVictimStep(const FNetSimTimeStep& TimeStep, const FGSTN_CombatSyncState& InSync, FGSTN_CombatSyncState& Sync, const FGSTN_StepSnapshot* Snapshot, const FGSTN_InputCmd& Cmd);
	TArray<FGSTN_HitInboxEntry> InboxScratch;
	TArray<FGSTN_InboxEntry> InboxEntryScratch;
	TMap<int32, FString> InboxLogByFrame;

	/**
	 * What the victim step of the latest simulated frame decided that the ability system executes in the pre-tick of the same frame (damage,
	 * effects, cue, event, freeze, the reaction move). Local data rewritten by every tick, never read across frames: a re-simulated frame
	 * writes it again before its pre-tick runs. VictimFrame says which frame it belongs to
	 */
	FGSTN_VictimResult VictimResult;
	FGSTN_ReactionMove ReactionMove;
	int32 VictimFrame = INDEX_NONE;

	/** The surface impact the victim step decided this frame (same lifetime and rules as VictimResult) */
	FGSTN_ImpactStepResult ImpactResult;

	/** The latest contact record in the knockback moves of Mover's tracked state (the end of the previous frame) */
	FGSTN_TumbleContactSyncState ReadTumbleContact();

	void AppendImpactEvent(int32 Frame);
	void ExecuteImpactDamage(float Damage);
	void ExecuteSurfaceBreaks();

	UPROPERTY(Transient)
	TObjectPtr<UGSTN_SurfaceImpactTable> ImpactTable;

	/** The victim layer of the kit (FGSTN_ImpactResponseExtension), when it has one; the rules' otherwise */
	TOptional<FGSTN_ImpactResponse> KitImpactResponse;

	/** The kit's tumble recovery commands (FGSTN_TumbleRecoveryExtension), when it has one; the rules' otherwise */
	TOptional<FGSTN_TumbleRecoveryExtension> KitTumbleRecovery;

	/** Colliders the probe touched by contact frame, and the breaks the victim step requested by frame. Local data, see NoteContactSurface */
	TMap<int32, TWeakObjectPtr<UPrimitiveComponent>> ContactSurfaces;
	TMap<int32, TWeakObjectPtr<UPrimitiveComponent>> BreakRequests;

	FString LastImpactInfo = TEXT("-1,0,0,0,0");

	/** Debug counters of the impact path: probe notes, tumble frames, frames with a record seen, the latest record. Not state */
	int32 DebugNotes = 0;
	int32 DebugTumbleFrames = 0;
	int32 DebugContactFrames = 0;
	FString DebugLastContact = TEXT("none");
	FString DebugBreaks;
	int32 ImpactCounts[3] = { 0, 0, 0 };

	/** The victim step took a hit this frame: the buffer event Input.BufferEvent.Interrupted of the frame (AppendFrameEvents) */
	bool bFrameInterrupted = false;

	/** Projects Combat.State.{Hitstun,Tumble,Hitstop} and the movement lock from the sync state of the frame (the ability system's pre-tick). Idempotent: a function of the state only */
	void ProjectStateTags(const FGSTN_CombatSyncCore& Core, int32 Frame);

	/** Projects Combat.State.AirCrouch (the kit's FGSTN_AirCrouchKitExtension) from the state of the frame, the Mover tracker and the held buttons. Part of ProjectStateTags */
	void ProjectAirCrouchTag(const FGSTN_CombatSyncCore& Core);

	/**
	 * Decides the ground crouch of the frame (the kit's FGSTN_GroundCrouchKitExtension: Mover's ground and the previous frame's crouch from the
	 * tracker, the held buttons, the state) and projects Combat.State.Crouch. Stores the stance in FrameCrouch for the body capsule modifier. Part
	 * of ProjectStateTags
	 */
	void ProjectGroundCrouch(const FGSTN_CombatSyncCore& Core);

	/** The ground crouch of the frame the simulation is on (ReadFrameGroundCrouch). Written before Mover's tick reads it, never a source of state */
	struct FFrameCrouch
	{
		int32 Frame = INDEX_NONE;
		bool bCrouch = false;
		float HalfHeight = 0.f;
		float Radius = 0.f;
	};
	FFrameCrouch FrameCrouch;

	/** The tags of the Tags tracks (FGSTN_TimelineTrack_Tags) open on the timeline the state runs at Frame. A function of the state only */
	void CollectTimelineTags(const FGSTN_CombatSyncCore& Core, int32 Frame, FGameplayTagContainer& OutTags) const;

	/** The Tags tracks' consumer: grants the open windows' tags to the ability system as loose tags, as the difference between the input state
	 *  (Frame - 1) and the output state (Frame). Runs at the end of the combat tick, before the ability system's tick of the same frame */
	void ProjectTimelineTags(const FGSTN_CombatSyncCore& InCore, const FGSTN_CombatSyncCore& OutCore, int32 Frame);

	/** The KO events and the hit events of the victim step, appended to the outbox (every machine writes them, the authority publishes them) */
	void AppendVictimEvents(int32 Frame);

	void ExecuteVictimHits(int32 Frame);
	void ExecuteVictimEffects(int32 Frame);
	void ExecuteVictimCues(int32 Frame);
	void ExecuteReactionMove(float StepMs);
	void ExecuteMeterGain(int32 Amount);

	/** Spec of an effect class from the attacker (when it is found) onto this entity: the damage execution captures the attacker's multipliers */
	bool ApplyHitEffect(const TSoftClassPtr<UObject>& Effect, const FGSTN_VictimHit& Hit, float DamageMagnitude);
	FGameplayEffectContextHandle MakeHitContext(const FGSTN_VictimHit& Hit) const;
	AActor* FindAttackerActor(const FGSTN_VictimHit& Hit) const;

	/** The actor of the hit's credit partner (M7 G3), or null when the hit names none or it is not on this machine */
	AActor* FindCreditPartnerActor(const FGSTN_VictimHit& Hit) const;

	/**
	 * The surface launch of a combatant that is not tumbling (GSTN_CombatSimSurfaceLaunch.cpp), decided in the ability system's pre-tick from the
	 * tracked Mover state, so it needs no sync state of its own: the queued layered move is what Mover keeps and rolls back
	 */
	void StepSurfaceLaunch(const FAbilitySystemTimeStep& TimeStep, const FGSTN_CombatSyncCore& Core);

	/** Instant effect of the surface launch; replace for a game with its own */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hits")
	TSubclassOf<UGameplayEffect> SurfaceLaunchEffect;

	int32 SurfaceLaunchCount = 0;
	FString LastSurfaceLaunchInfo = TEXT("0,-1,0,0,0,0,0");

	/** Tag the latest launching surface named, for kits that react. Local data, never state */
	FGameplayTag LastSurfaceLaunchTag;

	/** Instant effects of the reaction moves; replace for a game with its own */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hits")
	TSubclassOf<UGameplayEffect> KnockbackEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hits")
	TSubclassOf<UGameplayEffect> PushBackEffect;

	/** The freeze of a victim that stays in place: leaves the freeze at rest */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hits")
	TSubclassOf<UGameplayEffect> FreezeAtRestEffect;

	/** Instant effect that queues the momentum slide of a ground move (FGSTN_LayeredMove_MomentumSlide); replace for a game with its own */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timeline")
	TSubclassOf<UGameplayEffect> MomentumSlideEffect;

	/** Instant effect that queues the belly slide of a dodge landing (FGSTN_LayeredMove_MomentumSlide, bLandingSlide); replace for a game with its own */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timeline")
	TSubclassOf<UGameplayEffect> DodgeLandingSlideEffect;

	/** Instant effect that queues a run skid (FGSTN_LayeredMove_RunSkid); replace for a game with its own */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Locomotion")
	TSubclassOf<UGameplayEffect> RunSkidEffect;

	/** Instant effect that queues the ledge guard of a move with a Stop ledge window (FGSTN_LayeredMove_LedgeGuard); replace for a game with its own */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timeline")
	TSubclassOf<UGameplayEffect> LedgeGuardEffect;

	/** Instant effect of a SetFacing request (startup steering, plan precisione-weakpoint 5): turns Mover to Combat.SetByCaller.FacingYaw */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timeline")
	TSubclassOf<UGameplayEffect> SetFacingEffect;

	/** Startup steering of the frame: a SetFacing request when the aim stick turns the running move (FGSTN_CombatTimelineLogic::ComputeStartupSteer) */
	void StepStartupSteer(int32 Frame, const FGSTN_InputCmd& Cmd, FGSTN_CombatSyncCore& Core, float StepSeconds);

	// Last command this pawn produced (local only): the Mover input producer reads the aim of it, it never feeds the simulation
	TWeakObjectPtr<class UGSTN_PrecisionAimComponent> CachedPrecisionAim;
	bool bLastPrecisionAim = false;
	int8 LastAimStickX = 0;
	int8 LastAimStickY = 0;
	int8 LastMoveStickX = 0;
	int8 LastMoveStickY = 0;
	/** FGSTN_MoverButtonInputs flags of the last command, copied into the Mover command (wall jump and detach read them there) */
	uint8 LastMoverButtonFlags = 0;
	/** Debug requests (gstn.Wall.Jump / Detach) put into the next produced command, so they are predicted and replayed like a real press */
	uint8 DebugMoverPress = 0;
	uint8 DebugMoverHeld = 0;

	/**
	 * Input side only (shapes the produced command, never read by the sim): a reaction or a get-up held the facing, and the stick has not
	 * been pushed since. While set, a neutral stick keeps holding the facing, so the movement mode does not turn the pawn back to the
	 * orientation of the walk before the hit (react-hook-4 review: a victim turned by a hit from behind turned its back again after the get-up)
	 */
	bool bHoldFacingAfterReaction = false;
	uint16 LastCameraYaw = 0;

	/** The attacker side of the combat tick for the frame being simulated (GSTN_CombatSimAttacker.cpp). Writes Core and the victims' inboxes */
	void RunAttackerStep(const FNetSimTimeStep& TimeStep, FGSTN_CombatSyncCore& Core, const FGSTN_StepSnapshot* Snapshot, const FGSTN_HitGroupMask& GroupMask);

	/**
	 * The snapshot this attacker hits against: the shared one, or for a player the handshake marked as remote (FGSTN_LoadoutInputProfileExt::
	 * bRemoteView, read from the frame's table set) on rules with lag compensation an overlay of it rewound by the view delay of the command
	 * being simulated (FrameViewContext, GSTN_LagCompensation.cpp). Never writes the shared snapshot
	 */
	const FGSTN_StepSnapshot* ResolveAttackerSnapshot(const FNetSimTimeStep& TimeStep, const FGSTN_StepSnapshot* Shared);

	/** The attacker's pose at the end of the previous frame from the Mover tracker (the actor's own without one). False without an owner */
	bool ReadOwnPose(FTransform& OutTransform, FVector& OutUp);

	/**
	 * Combat root (owner 2026-11-30): the world vector from the capsule centre at CapsuleTransform (ReadOwnPose's pose) to the standing root,
	 * where every hitbox and hurtbox is placed (FGSTN_BodyCapsule::StandingRootDelta). Zero while the capsule is the pawn's own, so the root is
	 * then today's actor bit for bit. Same capsule source as the pushbox: the tracked Mover state's modifier, the presented one on a proxy.
	 * Rollback-safe: Applied is Mover sync state
	 */
	FVector ReadCombatRootOffset(const FTransform& CapsuleTransform, const FVector& Up);

	/** The Mover, the pawn's own capsule and the capsule now (HalfHeight 0 = the pawn's own) for the snapshot and the combat root. False without a capsule Mover */
	bool ReadBodyCapsule(const UMoverComponent*& OutMover, FGSTN_BodyCapsuleShape& OutStanding, FGSTN_BodyCapsuleShape& OutApplied);

	/**
	 * The Ledge Check probe (FGSTN_LedgeRules, owner 2026-11-16): true when there is floor AheadCm in front of the pose of ReadOwnPose (along its
	 * flat facing) within DepthCm under the feet, traced on the root body's own channel. True (no ledge) without a body. Called by the clock only
	 */
	bool ProbeFloorAhead(float AheadCm, float DepthCm);

	/**
	 * Touchdown anticipation (UGSTN_CombatRules::bAnticipateTouchdown, 2026-11-17): true when the fighter, airborne at the end of the previous
	 * frame and falling, reaches a walkable floor during this frame's fall: a sweep of the capsule it had at the end of the previous frame (the
	 * tracker's state, the body capsule modifier's shape) along gravity by FGSTN_LandingRules::FallThisFrame + the rules' margin. Reads only the
	 * restored simulation state and static world geometry, so a resimulation gives the same answer. Stamps FrameTouchdown for Mover's tick
	 */
	bool ProbeTouchdownThisFrame(int32 Frame, float StepSeconds);

public:
	/**
	 * The touchdown this frame's combat tick anticipated (ProbeTouchdownThisFrame), for the body capsule modifier: the standing capsule that comes
	 * back on that frame grows from the floor (GroundedRestore) as it would a frame later on Mover's own ground. False when none was
	 */
	bool ReadFrameTouchdown() const;

private:
	/** The frame ProbeTouchdownThisFrame last answered true for (INDEX_NONE: none). Never a source of state, like FramePush */
	int32 FrameTouchdown = INDEX_NONE;

	/** The mesh location the body capsule's smoothing correction wrote last (FGSTN_BodyCapsuleModifier::ApplyPresentation). Presentation only */
	FVector BodyCapsuleCorrectedAt = FVector(TNumericLimits<float>::Max());

	/** The before-anim presentation tick (FGSTN_BodyCapsulePresentTickFunction) and the mesh it was made a prerequisite of */
	FGSTN_BodyCapsulePresentTickFunction BodyCapsulePresentTick;
	TWeakObjectPtr<USceneComponent> BodyCapsulePresentTickVisual;

	/** Makes the primary visual component's tick wait for BodyCapsulePresentTick (Mover may set its visual component after BeginPlay) */
	void LinkBodyCapsulePresentTick();

	friend struct FGSTN_BodyCapsulePresentTickFunction;

	/**
	 * What the attacker side predicted about each hit of the last frames, for the presentation component of this pawn (M4 H10). Local data
	 * rewritten by every tick and re-simulation; the simulation never reads it
	 */
	TArray<FGSTN_PredictedHitView> PredictedHits;
	TWeakObjectPtr<class UGSTN_HitPresentationComponent> HitPresentation;
	bool bHitPresentationSearched = false;
	float LastStepMs = 1000.f / 60.f;

	/** The per-attacker rewound view, reused every frame it is needed. Local data, not state */
	FGSTN_StepSnapshot LagCompOverlay;
	int32 LagCompRewinds = 0;
	float LagCompLastRequestedMs = 0.f;
	float LagCompLastAppliedMs = 0.f;
	float LagCompLastCurrentMs = 0.f;

	/** A timeline that began this frame: its move origin is the pose the attacker is in now */
	void StampMoveOrigin(FGSTN_CombatSyncCore& Core, int32 Frame);

	UPROPERTY(Transient)
	TObjectPtr<UGSTN_CombatRules> CombatRules;

	/** Scratch of the attacker step, reused every frame */
	FGSTN_TimelineFrameResult AttackerScratch;
	TArray<FGSTN_AttackerHit> AttackerHits;
	TArray<FGSTN_AttackerDebugShape> AttackerDebugShapes;
	/** Debug only, not state: the last non-empty hitbox shapes and when they were seen, so gstn.Combat.Debug.Hitboxes keeps a 2-3 frame
	 *  active window on screen for gstn.Combat.Debug.HitboxLinger seconds (a one-frame draw is missed by the eye and by captures) */
	TArray<FGSTN_AttackerDebugShape> LingerDebugShapes;
	double LingerDebugShapesTime = -1.0;
	bool bLoggedTargetOverflow = false;

	/** Debug mirrors of the attacker step, see GetHitLog / GetHitboxTrace. Not state */
	TMap<int32, FString> HitLogByFrame;
	TMap<int32, FString> HitboxTraceByFrame;

	/** Messages (hits and entries of the other kinds) waiting for this entity's next tick. Local data, not sync state: the senders' re-simulation rebuilds it after a rollback */
	FGSTN_CombatInbox Inbox;

	// Input production only (owning machine), not simulation state
	uint32 ScriptedButtons = 0;
	uint32 PendingTaps = 0;
	bool bUseScriptedButtons = false;

	// ---- Blueprint state and events (GSTN_CombatSimState.cpp)

	/** The typed hits the victim step of this entity made, like EventOutbox: written by every tick, sent from FinalizeFrame on the authority only */
	TArray<FGSTN_CombatHitEventData> HitEventOutbox;

	/** Server side of the confirmed events: called from FinalizeFrame before the outbox is published */
	void SendConfirmedEvents();

	/** Every machine: finds the changes of the presented state and fires the state events */
	void UpdateStateEvents(const FGSTN_CombatSyncState& Sync);

	/** FGSTN_CombatStateView::FromCore plus what needs the tables and the movement component */
	FGSTN_CombatStateView BuildStateView(const FGSTN_CombatSyncCore& Core) const;

	void DispatchHit(const FGSTN_CombatHitEventData& Hit, bool bReceived);
	void DispatchKnockOut(const FGSTN_CombatKOEventData& KnockOut);
	void DispatchCombatEvent(const FGSTN_SimEvent& Event);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastConfirmedHit(const FGSTN_CombatHitEventData& Hit, bool bReceived);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastConfirmedKnockOut(const FGSTN_CombatKOEventData& KnockOut);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastConfirmedEvent(const FGSTN_SimEvent& Event);

	void HandleConfirmedHit(const FGSTN_CombatHitEventData& Hit, bool bReceived);

	FGSTN_CombatStateWatcher StateWatcher;

	UPROPERTY(Transient)
	FGSTN_CombatHitEventData LastHitReceived;

	UPROPERTY(Transient)
	FGSTN_CombatHitEventData LastHitLanded;

	bool bHasLastHitReceived = false;
	bool bHasLastHitLanded = false;
	mutable TWeakObjectPtr<UMoverComponent> CachedMover;
};
