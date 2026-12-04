// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "Kits/GSTN_MoveDefinition.h"

class UClass;
class UGSTN_CombatTimeline;
struct FGSTN_CombatTimelineData;

/** Where an approved variant stands against its timelines as they are now */
enum class EGSTN_ApprovalCheck : uint8
{
	/** Not approved: nothing to check */
	NotApproved,
	/** Approved and its timelines hash to the stored value */
	Valid,
	/** Approved, but no hash was stored (the state was set by hand, not with Approve) */
	NoHash,
	/** Approved, and a timeline changed since (the hash does not match) */
	Mismatch,
	/** Approved, and a timeline it names does not load */
	MissingTimeline
};

/** The frame data of one timeline of a variant, as the compare strip shows it (FGSTN_PhaseBarData in short) */
struct GSTNCOMBATEDITOR_API FGSTN_VariantFrameData
{
	FName Label;
	EGSTN_MoveVariantState State = EGSTN_MoveVariantState::Draft;
	/** False when the variant (or the phase) names no timeline that loads: the rest is zero */
	bool bHasTimeline = false;
	bool bHasActive = false;
	int32 Startup = 0;
	int32 Active = 0;
	int32 Recovery = 0;
	int32 FirstActionable = 0;
	int32 Total = 0;
	/** Merged active ranges [Start, End), for the bar */
	TArray<FIntPoint> ActiveRanges;
};

/**
 * What the move editor does to a move asset's variants (move-as-asset phase 3), apart from the widgets so a test drives it without a window:
 * duplicate a variant (its timelines copied into new TL_ assets next to the old ones), make one active, change its state, approve it (the hash of its
 * timelines is stored and the variant becomes read-only), check an approval, read a variant's frame data for the compare strip, find the moves of a
 * timeline or of a Behaviour class, and open the logic.
 *
 * Owner rule 5: an approved variant is never edited; work goes on in a new variant. So every change to an approved variant is refused here, and the
 * timeline editor opens its timelines read-only.
 */
struct GSTNCOMBATEDITOR_API FGSTN_MoveVariantOps
{
	/**
	 * The text the approval hash is made of: the bake's own description of the inputs (GSTNBake::DescribeInputs: montage, section, play rate, the
	 * animation data of every segment, the baked sockets) with the montage loaded and no mesh, then the whole timeline data as text (tracks, frames,
	 * windows, baked frames). Deterministic for the same data
	 */
	static FString DescribeTimeline(const FGSTN_CombatTimelineData& Data);

	/** CRC32 of DescribeTimeline, as 8 hex digits (the calculation of the bake hash) */
	static FString HashTimeline(const FGSTN_CombatTimelineData& Data);

	/**
	 * The hash of a variant: its main timeline and each of its phases (by name, in name order). False, with OutError, when a timeline it names does not
	 * load or it names none. Loads the timelines
	 */
	static bool ComputeVariantHash(const FGSTN_MoveVariant& Variant, FString& OutHash, FText* OutError = nullptr);

	/** The approval of a variant against its timelines as they are now. OutCurrentHash: the hash now, when it could be made */
	static EGSTN_ApprovalCheck CheckApproval(const FGSTN_MoveVariant& Variant, FString* OutCurrentHash = nullptr);

	/** An approved variant is read-only */
	static bool IsReadOnly(const FGSTN_MoveVariant& Variant) { return Variant.State == EGSTN_MoveVariantState::Approved; }

	static int32 FindVariantIndex(const UGSTN_MoveDefinition& Move, FName Label);

	/** "v<N>" with N one more than the highest number among the labels "v<number>" (v1 when there is none), never a label the move already has */
	static FName MakeNewLabel(const UGSTN_MoveDefinition& Move);

	/**
	 * Name of the copy of a timeline for a new variant: the source name without the source label's suffix ("_v1"), then "_" and the new label.
	 * TL_Jab -> TL_Jab_v2, TL_Jab_v1 -> TL_Jab_v2. Pure
	 */
	static FString MakeTimelineCopyName(const FString& SourceName, FName SourceLabel, FName NewLabel);

	/**
	 * Duplica variante: a new Draft variant after the last, a copy of SourceLabel (None = the active variant) with a new label (MakeNewLabel), its
	 * main timeline and each phase timeline copied into a new TL_ asset in the source timeline's folder (a timeline used twice is copied once), its
	 * parameter overrides and note. The approval is not copied. Returns the new label, None with OutError when the source does not exist or names
	 * a timeline that does not load. The new assets are dirty, not saved (OutCreated lists them)
	 */
	static FName DuplicateVariant(UGSTN_MoveDefinition& Move, FName SourceLabel, FText& OutError, TArray<UGSTN_CombatTimeline*>* OutCreated = nullptr);

	/** Rendi attiva: the kits run this variant. False when the move has no such variant or it is already the active one */
	static bool MakeActive(UGSTN_MoveDefinition& Move, FName Label);

	/**
	 * A new state for a variant: Draft <-> In review freely; Approved only through Approve (it stores the hash). An approved variant keeps its state:
	 * refused with OutError (a new variant is made instead)
	 */
	static bool SetState(UGSTN_MoveDefinition& Move, FName Label, EGSTN_MoveVariantState State, FText& OutError);

	/**
	 * Approva: stores the hash of the variant's timelines (ComputeVariantHash) and sets it Approved. Refused, with OutError, when the variant is already
	 * approved, does not exist, or a timeline does not load
	 */
	static bool Approve(UGSTN_MoveDefinition& Move, FName Label, FText& OutError);

	/** The frame data of the variant's main timeline (Phase None) or of one of its phases. Loads the timeline */
	static FGSTN_VariantFrameData GetFrameData(const FGSTN_MoveVariant& Variant, FName Phase = NAME_None);

	/** The colour of a state on the variant tabs: grey Draft, amber In review, green Approved */
	static FLinearColor StateColor(EGSTN_MoveVariantState State);

	/** The variants of Move that use Timeline (as main or as a phase), approved ones first */
	static TArray<const FGSTN_MoveVariant*> FindVariantsUsingTimeline(const UGSTN_MoveDefinition& Move, const UGSTN_CombatTimeline* Timeline);

	/** The move assets that name Timeline (asset registry referencers of its package, loaded) */
	static TArray<UGSTN_MoveDefinition*> FindMovesUsingTimeline(const UGSTN_CombatTimeline* Timeline);

	/** True when an approved variant of some move uses Timeline: the timeline editor then opens it read-only. OutMove / OutLabel: the first one found */
	static bool IsTimelineApproved(const UGSTN_CombatTimeline* Timeline, UGSTN_MoveDefinition** OutMove = nullptr, FName* OutLabel = nullptr);

	/** The move assets whose Behaviour is Class (all GSTN_Move assets of the asset registry, loaded) */
	static TArray<UGSTN_MoveDefinition*> FindMovesUsingBehaviour(const UClass* Class);

	/**
	 * Apri logica: opens the Behaviour Blueprint in its editor, or the C++ class in the IDE. A move with no Behaviour runs on UGSTN_GA_TimelineMove:
	 * nothing opens and OutMessage says so. False when nothing opened
	 */
	static bool OpenLogic(const UGSTN_MoveDefinition& Move, FText& OutMessage);
};
