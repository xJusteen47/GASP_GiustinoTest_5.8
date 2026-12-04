// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

struct FGSTN_AbilityBinding;
struct FGSTN_TagRequirements;
class UGSTN_PrimaryKitDefinition;

/** What a row of the kit's move map says about its binding (UX-4) */
enum class EGSTN_MoveMapStatus : uint8
{
	/** A binding with a move or an ability */
	Ok,
	/** A binding without a move and without an ability: it does nothing (or hides its parent's, for a weapon) */
	NoAbility,
	/** A command of the kit's command set that no binding answers (the missing-move fallback may still fill it) */
	Unbound,
	/** A weapon binding with the same key as a kit binding: the kit's comes first and wins */
	Shadowed,
	/** Two bindings of the same source with the same command and context: ambiguous */
	Conflict
};

/** One row of the move map: Command | Context | Move | Ability | Source */
struct FGSTN_MoveMapRow
{
	FGameplayTag Command;
	FString Context;
	/** The move asset the binding names (MD_..., with its active variant when the asset is loaded); empty for a binding that names a class */
	FString Move;
	/** The move asset itself, for the Mossa cell's link to the move editor (phase 3). Null for a binding that names a class */
	FSoftObjectPath MovePath;
	/** The class the binding starts: its own Ability, or for a move the move's Behaviour (GSTN_GA_TimelineMove for a data-only move) when loaded */
	FString Ability;
	FString Source;
	EGSTN_MoveMapStatus Status = EGSTN_MoveMapStatus::Ok;
};

/**
 * The move map of a kit (UX-4, "Mappa Mosse" at the top of the kit's Details): every binding of the kit and of its primary weapon, plus
 * the commands of the composed command set nobody binds. Pure part (Build, ContextLabel) for the tests; Read loads the weapon and the
 * base command set, so it is for the editor only.
 */
struct FGSTN_KitMoveMap
{
	/** Ground / Air / Wall / Any from the required Input.Context tags, other required tags appended, ignored ones as "not X" */
	static FString ContextLabel(const FGSTN_TagRequirements& Requirements);

	/**
	 * The rows, sorted by command then context: kit bindings, weapon bindings (Shadowed when a kit binding has the same key), and an Unbound row
	 * for each of Commands no binding answers. Bindings of one source with the same key are Conflict
	 */
	static TArray<FGSTN_MoveMapRow> Build(const TArray<FGameplayTag>& Commands, const TArray<FGSTN_AbilityBinding>& KitBindings,
		const TArray<FGSTN_AbilityBinding>& WeaponBindings, const FString& WeaponName);

	/** Build for an asset: its composed command set, its bindings and the effective bindings of its primary weapon (loaded) */
	static TArray<FGSTN_MoveMapRow> Read(const UGSTN_PrimaryKitDefinition& Kit);

	/** Short text of a status for the table */
	static FText StatusText(EGSTN_MoveMapStatus Status);
};
