// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Moves/GSTN_MoveVariantOps.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class SVerticalBox;
class SHorizontalBox;
class FTransactionObjectEvent;
struct FPropertyChangedEvent;

/**
 * What the move editor's bar shows and what its buttons do (move-as-asset phase 3). The toolkit owns it and fills the actions; the bar only reads
 * the move and calls them. The current variant and phase are the ones the timeline below edits
 */
struct FGSTN_MoveEditorState
{
	TWeakObjectPtr<UGSTN_MoveDefinition> Move;
	FName Variant;
	/** None = the variant's main timeline */
	FName Phase;
	/** The variant shown under the current one in the compare strip. None = no compare */
	FName CompareWith;

	/** Edit the timeline of (Variant, Phase) */
	TFunction<void(FName Variant, FName Phase)> Select;
	TFunction<void()> Duplicate;
	TFunction<void()> MakeActive;
	TFunction<void(EGSTN_MoveVariantState)> SetState;
	TFunction<void(FName Other)> Compare;
	TFunction<void()> OpenLogic;
};

/**
 * Two variants one above the other in frame scale (startup, active, recovery, first actionable frame), the "Confronta" of the move editor. Each row
 * is the PhaseBarData of the variant's timeline of the same phase; the scale is the longer of the two, so a frame is the same width on both rows
 */
class SGSTN_VariantCompare : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SGSTN_VariantCompare) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetRows(const FGSTN_VariantFrameData& InTop, const FGSTN_VariantFrameData& InBottom);

	/** "v2: Startup 7 | Attivi 3 | Recovery 14 | FAF 24 | Tot 30", "v2: nessuna timeline" */
	static FText DescribeRow(const FGSTN_VariantFrameData& Row);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	FGSTN_VariantFrameData Rows[2];
};

/**
 * The bar above the timeline of the move editor: the variants as tabs coloured by state (Bozza grey, In review amber, Approvata green; the active
 * one marked with a star), the phases of the current variant as a second row of tabs (Principale first), the buttons Duplica variante, Rendi attiva,
 * Stato, Confronta and Apri logica, a line that says when the variant is approved and read-only (and whether its hash still matches), and the compare
 * strip. It rebuilds when the move changes (an edit in its details, an undo)
 */
class SGSTN_MoveVariantBar : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGSTN_MoveVariantBar) {}
		SLATE_ARGUMENT(TSharedPtr<FGSTN_MoveEditorState>, State)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SGSTN_MoveVariantBar() override;

	/** Reads the move again: tabs, phases, read-only line, compare strip */
	void Rebuild();

private:
	void HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);
	void HandleObjectTransacted(UObject* Object, const FTransactionObjectEvent& Event);
	void HandleObjectChanged(UObject* Object);
	TSharedRef<SWidget> MakeVariantTabs();
	TSharedRef<SWidget> MakePhaseTabs();
	TSharedRef<SWidget> MakeButtons();
	TSharedRef<SWidget> MakeStateMenu();
	TSharedRef<SWidget> MakeCompareMenu();

	TSharedPtr<FGSTN_MoveEditorState> State;
	TSharedPtr<SVerticalBox> Root;
	TSharedPtr<SGSTN_VariantCompare> CompareStrip;
	FDelegateHandle PropertyChangedHandle;
	FDelegateHandle TransactedHandle;
	bool bRebuildPending = false;
};
