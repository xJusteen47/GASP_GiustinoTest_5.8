// Combat vocabulary that needs the ability system (no Network Prediction, no Mover).

#pragma once

#include "GSTN_CombatCoreTags.h"

/**
 * Native tags of the combat ability layer. The input vocabulary (Input.Button/Context/Lock.Command/BufferEvent.*, the
 * Command.* families) belongs to the input plugin and the combat core, and Combat.Mover.* to the NP module that sees
 * Mover: none of those are declared here.
 *
 * The Combat.State.* leaves and the weapon, kit, super, loadout and skin identity roots belong to the combat core and are
 * declared in GSTN_CombatCoreTags.h (same namespace, included here). Designer tags (stat and meter names) are ini content:
 * this module declares only their roots so tag pickers can filter on them, and code never names a leaf.
 */
namespace GSTNCombatTags
{
	// Ability identity

	/** Identifies an ability that plays a combat timeline. Set in the ability's AbilityTags. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Timeline);

	/** Marks a triggered ability that waits to be adopted by the timeline that spawned it. Owned by that ability while it waits. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_AwaitingAdoption);

	/**
	 * Lets an ability start while its owner is in a hit reaction (hitstun, tumble, splat): the combat gate that refuses every activation in a reaction
	 * stands aside for an ability that carries this tag in its AbilityTags, and the ability's own ActivationBlockedTags (Combat.State.Hitstun /
	 * Hitstop) then decide alone. Read on activation only: a reaction that starts after the ability began does not touch it. A KO is never bypassed.
	 */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_IgnoreHitstunOnActivation);

	// Locks

	/** Locks the combatant's movement (read by the stats movement modifier). Granted by abilities and effects that root the combatant. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Lock_Movement);

	/** Locks the movement of a combatant in a hit reaction or KO (read by the stats movement modifier). Projected from the combat state every frame, never granted */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Lock_Reaction);

	// Weapon roles

	/** Role of the weapon the combatant uses by default. Granted by the stats effect of the active weapon. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Role_Primary);

	/** Role of the weapon the combatant can switch to. Granted by the stats effect of the active weapon. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Role_Support);

	// Events (authoritative outbox, published once per occurrence)

	/** A combat timeline started. Published by the combat tick on the authority. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_TimelineStarted);

	/** A combat timeline finished or ended. Published by the combat tick on the authority. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_TimelineFinished);

	/** The active weapon changed. Published by the combat tick on the authority. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_WeaponSwitched);
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_LoadoutSwapped);

	/** A super was used. Published by the combat tick on the authority. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_SuperUsed);

	/** A hit landed. Outbox event on the attacker (CM 5.6), published once on the authority. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_HitLanded);

	/** A hit was received. Outbox event on the victim, published once on the authority. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_HitReceived);

	/** A combatant was knocked out; the KOReason tag says why. Published once by the combat tick on the authority. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_KO);

	/**
	 * The event's subject is a fighter (a combat component with a pawn), not a minion or an object: set on HitLanded, HitReceived and KO by
	 * the fighter's combat tick (M8 X11), so a listener can tell entity kinds apart without a cast. Never granted to an actor.
	 */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Entity_Fighter);

	/** Gameplay event sent to the victim's abilities when it is hit (payload: FGSTN_HitEventPayload in the event's context). Not an outbox event. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Hit_Received);

	/**
	 * Hitstop micro-advance (Sakurai #7, 2026-11-18): a move whose attacker carries this tag (a Tags track on its timeline) creeps its
	 * animation forward by a fraction of a frame during its hitstop. Read by the presentation only (FGSTN_HitstopAdvance).
	 */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Feel_HitstopAdvance);

	/** Root of the surface impact events (splat, bounce, break). */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Impact);

	/** A launched victim was pinned to a surface (outbox event on the victim; the tags carry the surface type). */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Impact_Splat);

	/** A launched victim bounced off a surface (outbox event on the victim). */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Impact_Bounce);

	/** A launched victim touched a wall or ceiling too slowly for a hard bounce and was nudged off it (the default bump, outbox event on the victim). */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Impact_Bump);

	/** A launched victim broke the surface it hit and went through (outbox event on the victim). */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Impact_Break);

	// KO reasons (named on the KO event, never granted)

	/** The combatant was knocked out by its health or damage cap. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(KOReason_Health);

	/** The combatant was knocked out by entering a KO zone. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(KOReason_Zone);

	// States (Hitstun and Hitstop belong to the combat core)

	/** The combatant was launched hard enough to tumble. Projected by the combat tick once hits exist, never granted. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Tumble);

	/**
	 * The combatant is pinned to a surface by a splat (the action state Splat; Combat.State.Hitstun is projected with it). Projected by the combat
	 * tick, never granted. Presentation reads it to pick the splat reaction over the plain hitstun one
	 */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Splat);

	/**
	 * The small wall or ceiling bump of a tumbling combatant (UGSTN_CombatRules::WallImpact / CeilingImpact) is playing: lives for the rules'
	 * BumpFrames. Projected by the combat tick, never granted; .Wall or .Ceiling says which face. A reaction anim rule on it plays the bump clip
	 */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Bump);
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Bump_Wall);
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Bump_Ceiling);

	// Cues

	/** Root of the hit cues. Leaf cues are designer content in a tag ini, code never names one. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cue_Hit);

	// Activation sources (EGSTN_ActivationSource as tags, on the events that name how a timeline started)

	/** A command started the timeline. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Source_Command);

	/** A forced command (test or scripted) started the timeline. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Source_Forced);

	/** Something other than a command (a trigger, an effect, another ability, AI) started the ability and the combat tick adopted it. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Source_Adopted);

	// Hurtbox zones (classification of a hurtbox, read by hit resolution and the editor tooling; never granted to an actor)

	/** Zone of a hurtbox on the head. Classifies a hurtbox in FGSTN_Hurtbox::Tags and in the editor's Physics Asset mapping; never granted to an actor. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hurtbox_Head);

	/** Zone of a hurtbox on the torso. Classifies a hurtbox; never granted to an actor. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hurtbox_Torso);

	/** Zone of a hurtbox on an arm (the side is the bone name, not a tag). Classifies a hurtbox; never granted to an actor. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hurtbox_Arm);

	/** Zone of a hurtbox on a leg (the side is the bone name, not a tag). Classifies a hurtbox; never granted to an actor. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hurtbox_Leg);

	/** Zone of a hurtbox on a hand. Classifies a hurtbox; never granted to an actor. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hurtbox_Hand);

	/** Zone of a hurtbox on a foot. Classifies a hurtbox; never granted to an actor. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hurtbox_Foot);

	// Set-by-caller keys (magnitudes travel in effects, not in tags)

	/** Set-by-caller key: the meter cost an effect spends. Set by the activating ability. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_MeterCost);

	/** Set-by-caller key: the damage of a hit, in the unit of the damage mode. Read by the damage execution. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Damage);

	/** Set-by-caller key: the meter a gain effect adds. Set by whoever applies the effect. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Meter);

	/** Set-by-caller key of UGSTN_GE_GrantMovement: air jumps added while a grant set is on (3 = a quadruple jump with the default one) */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Grant_AirJumps);

	/** Set-by-caller key of UGSTN_GE_GrantMovement: multiplier of the rise, cut and fall gravity scales while a grant set is on (1 = unchanged) */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Grant_GravityScale);

	// Roots of designer tags: leaves are ini content, code never names one

	/** Root of stat names. Leaves are designer content. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Root_Stat);

	/** Root of meter names. Leaves are designer content. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Root_Meter);

	/** Root of per-stat set-by-caller keys. Leaves are designer content. */
	GSTNCOMBATGAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Root_SetByCallerStat);

	/** Appends every tag this module declares, so tests and validators cannot miss one. */
	GSTNCOMBATGAS_API void GetDeclaredTags(TArray<FGameplayTag>& OutTags);
}
