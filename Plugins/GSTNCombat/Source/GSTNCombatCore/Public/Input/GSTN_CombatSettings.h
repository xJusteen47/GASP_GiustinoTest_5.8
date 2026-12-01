// Pure combat logic (no GAS, no Network Prediction).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "Input/GSTN_InputSettings.h"
#include "Input/GSTN_InputSlot.h"
#include "Input/GSTN_MovementSlots.h"
#include "Jump/GSTN_JumpTypes.h"
#include "Timeline/GSTN_TimelineTypes.h"
class UGSTN_CombatRules;

#include "GSTN_CombatSettings.generated.h"

/**
 * Settings of the combat plugin (Project Settings > Plugins > GSTN Combat). Today they are the combat game's input priority
 * values; they live here, in the combat plugin's own config file, and are contributed to the input plugin's settings, which
 * ships both lists empty. Nothing about the combat plugin lives in the project's DefaultGame.ini.
 *
 * The plugin ships its defaults in Config/DefaultGSTNCombat.ini; a project overrides them in its own
 * Config/DefaultGSTNCombat.ini. The values are pushed into UGSTN_InputSettings (SetContribution) when the module starts and
 * whenever they change in the editor, never during a match, so every machine of a match must run the same values like any
 * other setting the simulation reads.
 */
UCLASS(config = GSTNCombat, defaultconfig, meta = (DisplayName = "GSTN Combat"))
class GSTNCOMBATCORE_API UGSTN_CombatSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UGSTN_CombatSettings();

	/** The settings of the running project */
	static const UGSTN_CombatSettings& Get() { return *GetDefault<UGSTN_CombatSettings>(); }

	/** Name under which the combat plugin contributes to the input plugin's settings */
	static FName GetContributionSource();

	/** Hands the lists below to the input plugin's settings, replacing what this plugin contributed before */
	void PushToInputSettings() const;

	/** Takes back what PushToInputSettings contributed (module shutdown) */
	static void RemoveFromInputSettings();

	/**
	 * Priority tier per command tag root, see UGSTN_InputSettings::CommandTiers: a higher tier always beats a lower one
	 * whatever the pattern specificity (a special beats an attack pressed together with it). The default is attack 100, strong
	 * 200, special 300, combo 350, super 400
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Input", meta = (Categories = "Command"))
	TMap<FGameplayTag, int32> CommandTiers;

	/**
	 * Buttons whose presses compete for a single move, see UGSTN_InputSettings::ExclusiveButtons. The default is the attack,
	 * strong and special buttons
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Input", meta = (Categories = "Input.Button"))
	TArray<FGameplayTag> ExclusiveButtons;

	/**
	 * Commands that give way to others pressed together with them, see FGSTN_PressYieldRule (owner 2026-11-29). The default: attack and strong give
	 * way to the jump and keep their press, so jump + attack (or strong) pressed together is a jump with the aerial on the next frame, not the
	 * grounded attack; in the air the same press is an air jump with the aerial. Empty the list for the old behaviour (the attack wins by tier and
	 * the jump press waits in the buffer)
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Input")
	TArray<FGSTN_PressYieldRule> PressYieldRules;

	/**
	 * Frames of the startup override window (combat.md 8.3) of a timeline that asks for the default of its command tier
	 * (FGSTN_CombatTimelineData::OverrideFrames = -1), keyed by the tier value of the command tiers above. A tier without an
	 * entry uses the entry of the highest tier below it, and 0 (no window) when there is none. The default is attack 1, strong 2,
	 * special 2
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Timeline", meta = (ClampMin = "0", ForceUnits = "Frames"))
	TMap<int32, int32> OverrideFramesByTier;

	/** The override frames a timeline of a command of this tier gets by default (see OverrideFramesByTier) */
	int32 GetDefaultOverrideFrames(int32 Tier) const;

	/**
	 * Loadout table sets the combat simulation keeps besides the Blueprint's (revision 0): the newest this many. A rollback never
	 * reaches back further than a few frames, so two sets never expire inside the rollback window as long as loadout changes are
	 * spaced by MinFramesBetweenLoadoutChanges. A lookup miss is a closed gate, never a crash
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Loadout", meta = (ClampMin = "1", ClampMax = "16"))
	int32 MaxRetainedTableRevisions = 4;

	/**
	 * A loadout change within this many simulation frames of the previous one is refused (UGSTN_CombatSimComponent::ServerApplyLoadoutChange):
	 * the table swap of the first must be settled on every machine before the second starts
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Loadout", meta = (ClampMin = "0", ForceUnits = "Frames"))
	int32 MinFramesBetweenLoadoutChanges = 30;

	/**
	 * The command set a kit starts from when it names no base set of its own (FGSTN_CommandSet::BaseSet). Soft: the plugin ships
	 * it empty, a game points it at its slot set asset, and nothing is loaded until a kit's command set is composed (never
	 * inside the simulation).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Kits")
	TSoftObjectPtr<UGSTN_InputSlotSet> DefaultCommandSet;

	/**
	 * The rules of the match's combat (hit pipeline, knockback model, teams). Soft: loaded outside the simulation. Empty means the
	 * built-in standard rules, which UGSTN_CombatRules::CreateStandard builds with the same values as GSTN_CombatRules_Standard,
	 * so a project that sets nothing has working hits
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Rules")
	TSoftObjectPtr<UGSTN_CombatRules> DefaultRules;

	/**
	 * The rules of DefaultRules once loaded, or the built-in standard rules when it is empty or does not load. Call it outside the
	 * simulation (BeginPlay): it may load an asset or build the built-in copy, which is then kept
	 */
	const UGSTN_CombatRules* ResolveDefaultRules() const;

	/**
	 * Adds a UGSTN_CombatRulesComponent to the GameState of every game world through the Game Framework Component Manager (the
	 * GSTNCombatGAS rules provider), so the match has a rules component without a Blueprint edit. A GameState that already has one keeps it.
	 * Off = the project puts the component where it wants; the fallback to DefaultRules (the built-in rules when it is empty) is the same
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Rules")
	bool bAutoAddRulesComponent = true;

	/**
	 * The match modes that have the precision reticle (plan precisione-weakpoint 4, owner 2026-11-09: PvE and TDM yes, duel no). A mode not
	 * listed has none, so a new mode starts without it. The aim arrow and the startup steering exist in every mode
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Precision", meta = (Categories = "Combat.Mode"))
	FGameplayTagContainer PrecisionReticleModes;

	/** The mode a match is taken to be when its game state does not say (IGSTN_MatchModeSource): the sample levels play as PvE */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Precision", meta = (Categories = "Combat.Mode"))
	FGameplayTag FallbackMatchMode;

	/**
	 * The ground speed, in cm/s, that the speeds of the character's movement modes are authored for. The stats movement modifier
	 * scales them by the WalkSpeed stat divided by this, so a combatant whose WalkSpeed equals it moves at the authored speeds.
	 * Equal to the WalkSpeed starting value of the combat attribute defaults unless a game changes one of them.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Stats", meta = (ClampMin = "1", ForceUnits = "cm/s"))
	float StatsReferenceWalkSpeed = 600.f;

	/**
	 * The JumpVelocity a locomotion profile's jump designer is authored for (owner 2026-11-28, A: kit and weapon jump stats count on top of
	 * the profile). > 0: the designed jump speed is scaled by the JumpVelocity stat divided by this, so the kit's own value counts as well as
	 * its weapon's. 0 (default): only the share of the active effects counts (stat / its base value: a weapon, a pickup, a buff), because the
	 * test kits carry 700 against the 1350 of the presets and would jump a quarter as high
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Stats", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float StatsReferenceJumpVelocity = 0.f;

	/**
	 * How many simulation frames after a touchdown the GASP walking mode Blueprint keeps a landing "sticky" (its JustLanded variable, which
	 * raises Deceleration). The Blueprint times it with a RetriggerableDelay, i.e. on world time outside the simulation, which made the
	 * server and the owning client brake differently on the same landing; the combat pawns assign it from their sync state instead
	 * (FGSTN_LandingMover). 6 frames is about the 0.1 s the Blueprint showed on the server. 0 = never sticky
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Movement", meta = (ClampMin = "0", ClampMax = "120", ForceUnits = "Frames"))
	int32 LandingStickyFrames = 6;

	/**
	 * Names of floating point properties of the character's movement modes (any mode that has one) that hold a speed the stat scales:
	 * a Blueprint walking mode's gait speeds (walk, run, sprint, crouch) that feed MaxSpeedOverride. Each is assigned its archetype
	 * value times the stat factor on every simulated substep. Empty is valid: the modifier then scales only the plain path every
	 * stock mode reads (UCommonLegacyMovementSettings::MaxSpeed, and MaxSpeedOverride when the mode's archetype sets it). This is
	 * project content: the plugin ships it empty, the project lists the names of its Blueprint modes
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Stats")
	TArray<FName> StatsSpeedProperties;

	/**
	 * How the jump state reacts to a launch by something other than the combatant's own jump (a trampoline). The default refills the air
	 * jumps, clears the coyote window and ends the hold phase of a jump in progress. A kit's own rules replace these once the loadout
	 * carries them; every machine of a match must run the same values
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Jump")
	FGSTN_JumpResetRules JumpResetRules;

	/** Frames between a ground jump request and the take-off (the squat). 0 = the take-off is the frame of the request. A kit overrides it on its jump ability (UGSTN_GA_PlatformJump::bOverrideSquatFrames) */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Jump", meta = (ClampMin = "0", ClampMax = "60", ForceUnits = "Frames"))
	int32 JumpSquatFrames = 0;

	/**
	 * Commands held back from the ground jump request until the character is airborne (the squat, and the take-off frame Mover still reports on the
	 * ground): their press waits in the buffer and starts the aerial version, as in Smash (owner 2026-11-29: jump + attack = the aerial). The
	 * default is attack and strong; a special is not held. Empty = a press during the squat starts the grounded move, as before
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Jump", meta = (Categories = "Command"))
	FGameplayTagContainer JumpSquatHeldCommands;

	/**
	 * Mover tags that stop the air jump: while the tracked Mover state (end of the previous frame) reports one, a jump press is not an air jump,
	 * because a movement mode or move of the project takes it (the wall jump's coyote window, Mover.Wall.JumpWindow, owner 2026-12-01). Ground
	 * jumps and fast fall are not affected. Empty = the air jump is never stopped this way. Every machine of a match must run the same values
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Jump")
	FGameplayTagContainer AirJumpBlockingMoverTags;

	/** Frames of press that turn an interact tap (grab) into a hold (pick up) in the default movement slots (UGSTN_MovementSlots) */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Interact", meta = (ClampMin = "1", ClampMax = "120", ForceUnits = "Frames"))
	int32 InteractHoldFrames = 12;

	/**
	 * How the dodge is entered (owner 2026-11-25): the dodge button, crouch + stick + jump (Odyssey long jump), or both. Applied when a loadout's
	 * binding table is compiled (FGSTN_BindingTableCompiler mirrors or drops the dodge rows), so it changes nothing mid-match and every machine
	 * compiles the same table from the same config. A player option later reads and writes this value
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Dodge")
	EGSTN_DodgeInputMethod DodgeInput = EGSTN_DodgeInputMethod::Both;

	/**
	 * Last fallback of the ricochet recoil of a Swing hitbox group (plan precisione-weakpoint, owner 2026-11-09): used when neither the group, the
	 * move, the weapon nor the kit authors one. Copied into each combat table set (part of its checksum), so every machine must run the same value
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Ricochet")
	FGSTN_RicochetResponse SwingRicochetDefault;

	/** As SwingRicochetDefault, for Stab hitbox groups. Unspecified groups have no project default (the M4 behaviour) */
	UPROPERTY(Config, EditAnywhere, Category = "Combat|Ricochet")
	FGSTN_RicochetResponse StabRicochetDefault;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	virtual void PostReloadConfig(FProperty* PropertyThatWasLoaded) override;
};
