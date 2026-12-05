// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPath.h"

class UBlueprint;
class UClass;
class UGSTN_MoveDefinition;
class UGSTN_PrimaryKitDefinition;
struct FGSTN_ValidationReport;

/** What a Behaviour graph asks of the move asset that starts it, read from the literal pins of its nodes (a pin fed by a wire is not known) */
struct FGSTN_MoveGraphRefs
{
	/** Play Phase And Wait: PhaseName */
	TArray<FName> Phases;
	/** Get Move Param: Param */
	TArray<FGameplayTag> Params;
	/** Get / Set Move Variable: Name */
	TArray<FName> Variables;
	/** Start Combat Move (Move Asset): Move */
	TArray<FSoftObjectPath> StartedMoves;

	bool IsEmpty() const { return Phases.IsEmpty() && Params.IsEmpty() && Variables.IsEmpty() && StartedMoves.IsEmpty(); }
};

/**
 * The rules of a move asset against the graph of its Behaviour (move-as-asset phase 2). One class serves many moves, so a graph is checked against
 * each move that names it:
 * - Move.PhaseMissing (error): the graph plays a phase the move's active variant does not have.
 * - Move.ParamUndeclared (warning): the graph reads a parameter the move does not declare (it gets the node's default).
 * - Move.VariableUndeclared (error): the graph reads or writes a variable the move does not declare (Set refuses, Get reads 0).
 * - Move.NotReachable (error): the graph starts a move that is neither in the move's Reachable Moves nor one of its stance moves.
 * - Move.StartOfBoundMove (warning, on a kit): the graph starts a move that the same kit also binds to a command: usually a cancel to write as a
 *   cancel window of the timeline.
 * - Move.Asset (error / warning): what UGSTN_MoveDefinition::Validate says (no variant, a stance with no way out, the variable cap...).
 * Phase 3 (CheckKindAndApprovals, CheckDraftMoves):
 * - Move.KindDataWithBehaviour (warning): Kind Data with a Behaviour of its own (the class runs; the editor and the kit map call it data only).
 * - Move.StanceWithoutStanceBase (error): Kind Stance and the Behaviour is not a child of GSTN_GA_StanceBase (nothing answers the stance's commands).
 * - Move.ApprovalHash (error): an approved variant whose timelines changed since it was approved, with no hash, or with a timeline that does not load.
 * - Move.DraftInGameKit (warning, on a kit): a kit outside a _Test folder binds a move whose active variant is still in Bozza.
 */
struct FGSTN_MoveGraphRules
{
	/** The references of every graph of Blueprint (literal pins only) */
	static void Collect(const UBlueprint& Blueprint, FGSTN_MoveGraphRefs& Out);

	/** The Blueprint of a Behaviour class, null for a C++ class (no graph to read) */
	static const UBlueprint* FindBehaviourBlueprint(const UClass* Behaviour);

	/** The move against what its graph asks (Refs), and the move's own validation. Pure: the tests pass Refs by hand */
	static void CheckMove(const UGSTN_MoveDefinition& Move, const FGSTN_MoveGraphRefs& Refs, FGSTN_ValidationReport& Report, UObject* Asset = nullptr);

	/**
	 * A kit's moves whose graphs start a move the kit also binds. StartedByMove: for each move the kit binds, the moves its graph starts (the
	 * validator fills it from the Behaviour Blueprints; a test by hand)
	 */
	static void CheckKitStarts(const TArray<FSoftObjectPath>& BoundMoves, const TMap<FSoftObjectPath, TArray<FSoftObjectPath>>& StartedByMove,
		FGSTN_ValidationReport& Report, UObject* Asset = nullptr);

	/** CheckKitStarts for a kit asset: its own and its primary weapon's bindings, the graphs of their moves' Behaviours (loads them). Also CheckDraftMoves */
	static void CheckKit(const UGSTN_PrimaryKitDefinition& Kit, FGSTN_ValidationReport& Report);

	/** The Kind rules and the approvals of the variants (loads their timelines). Behaviour: the move's own Behaviour, loaded (null when unset) */
	static void CheckKindAndApprovals(const UGSTN_MoveDefinition& Move, const UClass* Behaviour, FGSTN_ValidationReport& Report, UObject* Asset = nullptr);

	/** Move.DraftInGameKit for the moves a kit binds, unless the kit's package is in a _Test folder (test content may run drafts). Pure */
	static void CheckDraftMoves(const FString& KitPackageName, const TArray<const UGSTN_MoveDefinition*>& Moves, FGSTN_ValidationReport& Report, UObject* Asset = nullptr);

	/** Is the package in a _Test folder (/Game/GSTN/_Test/...)? */
	static bool IsTestPackage(const FString& PackageName);
};
