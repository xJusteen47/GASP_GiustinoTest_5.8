// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "Bake/GSTN_SocketBaker.h"
#include "Containers/Ticker.h"
#include "Timeline/GSTN_FindingsStore.h"
#include "Timeline/GSTN_TimelineEditContext.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "Validation/GSTN_ValidationReport.h"

class FGSTN_PreviewController;
class FGSTN_TimelineEditorModel;
class FGSTN_TimelineUndoClient;
class IDetailsView;
class SDockTab;
class SGSTN_MoveVariantBar;
class UBlueprint;
class UGSTN_CombatTimeline;
class UGSTN_MoveDefinition;
struct FGSTN_MoveEditorState;
enum class EGSTN_MoveVariantState : uint8;

/**
 * The asset editor of a timeline (combat-m5-editor 5.1): a standalone (or world-centric) window with five tabs, Viewport, Timeline,
 * Hitboxes, Details and Frame Data, over one FGSTN_TimelineEditorModel. It owns the model, the undo client that keeps the model honest after
 * an undo, and the lease that makes it the only editor of its target; the widgets of the tabs only call the model.
 *
 * What the tabs hold today: Timeline is the panel of E4 with the montage-length bar and the toolbar additions; Details edits the
 * selected track through the selection proxy; Frame Data is the summary line. Viewport is the 3D preview scene (E6) of the controller the toolkit owns.
 *
 * Save is the standard one of the asset editor: it saves the object GetObjectsCurrentlyBeingEdited returns, which is the target of the
 * context (the asset; the Blueprint in inline mode). The layout is saved by the editor under the layout name and restored when the
 * asset is opened again.
 *
 * Inline mode (E13) is the same window on the inline timeline of an ability Blueprint. The toolkit is registered with the asset editor
 * subsystem under the Blueprint but says it is not the primary editor of it, so opening the Blueprint from the Content Browser still
 * opens the Blueprint editor and does not focus this one. It listens to the compiles of the Blueprint: the default object is a new one
 * after each, the editor refreshes from it, and closes with a message when the Blueprint no longer has an inline timeline. A strip above
 * the timeline names the Blueprint and offers Extract to timeline asset.
 *
 * Move mode (move-as-asset phase 3) is the same window opened on a move asset (MD_): it edits one timeline of the move at a time, the active variant's
 * main timeline first. A bar on top (SGSTN_MoveVariantBar, its own tab) shows the variants as tabs coloured by state and the phases of the current
 * variant as a second row; a click edits that timeline in place (SwitchTimeline: the model, the preview and the tab contents are rebuilt on it, the
 * window stays). Its buttons duplicate a variant, make it active, change its state or approve it, compare it with another and open the logic. A
 * Mossa tab on the right shows the move's own details (parameters, variables, tags). The move and the timeline being edited are the toolkit's
 * editing objects, so Save saves both (and any other dirty timeline of the move), and double-clicking either brings this window to the front.
 *
 * An approved variant is read-only (owner rule 5): the model refuses every edit and the bar says why. A timeline opened on its own is read-only too
 * when an approved variant of some move uses it.
 */
class FGSTN_TimelineEditorToolkit : public FAssetEditorToolkit
{
public:
	/** The name the layout is saved under. Change the number when the tabs change, so a saved layout of the old shape is not restored over the new one */
	static const FName LayoutName;

	static const FName ViewportTabId;
	static const FName TimelineTabId;
	static const FName DetailsTabId;
	static const FName FrameDataTabId;
	/** The hitbox outliner: groups and hitboxes, selection shared with the viewport (owner 2026-11-13) */
	static const FName HitboxesTabId;
	/** Move mode: the variant and phase bar (top) and the move's details (right) */
	static const FName MoveBarTabId;
	static const FName MoveTabId;
	static const FName MoveLayoutName;

	FGSTN_TimelineEditorToolkit();
	virtual ~FGSTN_TimelineEditorToolkit() override;

	/**
	 * The one way to open a timeline editor: brings the open editor of the target to the front, or builds a new toolkit and opens it.
	 * False when nothing new opened (invalid context, or the target already had an editor, which is now in front).
	 *
	 * Checks before it builds: a toolkit that is refused would be destroyed without ever running InitAssetEditor, and destroying an
	 * FAssetEditorToolkit that was never initialised asserts in UE 5.9 (PairId.IsValidId in a map of the asset editor subsystem, the
	 * crash of a second "Open Timeline Editor" click on a Blueprint whose timeline editor was already open).
	 */
	static bool OpenFor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, const FGSTN_TimelineEditContext& InContext);

	/**
	 * Opens the editor on the context. False, with nothing opened, when the context is not valid or the target already has an editor
	 * (that editor is brought to the front: the second toolkit is refused, combat-m5-editor 4.1). Call OpenFor instead: a toolkit
	 * this refuses must not be destroyed (see OpenFor).
	 */
	bool InitEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, const FGSTN_TimelineEditContext& InContext,
		UGSTN_MoveDefinition* InMove = nullptr);

	/**
	 * Move mode: opens the move editor on the active variant's main timeline, or brings the open one to the front. A timeline editor already open on
	 * that timeline alone is closed first (its edits stay in memory). False when nothing new opened: the move has no variant with a timeline that loads
	 * (the caller then shows the plain asset editor), or another move's editor holds that timeline
	 */
	static bool OpenForMove(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UGSTN_MoveDefinition* InMove);

	/** The open move editor of a move asset, null when none */
	static TSharedPtr<FGSTN_TimelineEditorToolkit> FindOpenForMove(const UGSTN_MoveDefinition* InMove);

	/** The timeline of (Variant, Phase) of a move: the variant's main timeline for Phase None. Loads it; null when there is none */
	static UGSTN_CombatTimeline* ResolveMoveTimeline(const UGSTN_MoveDefinition& InMove, FName Variant, FName Phase);

	/**
	 * Move mode: edit the timeline of (Variant, Phase) in this window. The model, the preview, the undo client and the tab contents are rebuilt on it;
	 * the read-only state follows the variant. False, with a notification, when it has no timeline or another move's editor holds it
	 */
	bool SwitchTimeline(FName Variant, FName Phase);

	/** Move mode: the move, the variant and the phase being edited (null / None outside move mode) */
	UGSTN_MoveDefinition* GetMove() const;
	FName GetCurrentVariant() const;
	FName GetCurrentPhase() const;

	/** Move mode, the buttons of the bar (public so a test drives them): each changes the move with an undo step and refreshes the bar */
	FName DuplicateCurrentVariant();
	bool MakeCurrentVariantActive();
	bool SetCurrentVariantState(EGSTN_MoveVariantState State);
	void CompareWith(FName Other);
	bool OpenLogic();

	/** The read-only state of the model, from the variant (move mode) or from the approved variants that use the timeline (asset mode) */
	void RefreshReadOnly();

	const TSharedPtr<FGSTN_TimelineEditorModel>& GetModel() const { return Model; }

	/** The open editor of a target (the timeline asset, or the Blueprint in inline mode), null when none is open. The validation panel goes to a finding through it */
	static TSharedPtr<FGSTN_TimelineEditorToolkit> FindOpenFor(const UObject* Target);

	/** The findings of the last Validate, listed by the Frame Data tab */
	const TSharedRef<FGSTN_FindingsStore>& GetFindings() const { return Findings; }
	const FGSTN_TimelineEditContext& GetContext() const { return Context; }

	/**
	* Validate: runs the timeline rules on the data as it is now, at the model's tick rate with the montage loaded, and writes the findings
	* to the Message Log (category GSTN Combat, a page named after the asset) and to the Frame Data tab (GetFindings). The Validate button
	* and F7 call it. Returns the report so a test can read it; nothing is changed in the data.
	 */
	FGSTN_ValidationReport ValidateNow();

	/**
	 * Runs the same rules as ValidateNow, silently: the Frame Data tab and the lane markers are updated and the Message Log is left alone. The toolkit
	 * calls it 250 ms after the last edit (and once when it opens), so the tab shows the findings of the timeline as it is without a button press.
	 */
	FGSTN_ValidationReport RefreshFindings();

	/** Delay between the last edit and the silent re-validation */
	static constexpr float FindingsDebounceSeconds = 0.25f;

	/** Is a silent re-validation waiting for its 250 ms? For a test */
	bool IsFindingsRefreshPending() const { return FindingsTickerHandle.IsValid(); }

	/** The standalone default layout, apart so a test can read its shape without opening a window */
	static TSharedRef<FTabManager::FLayout> MakeDefaultLayout();

	/** Move mode: the variant bar across the top, then the default layout with the Mossa tab next to Details */
	static TSharedRef<FTabManager::FLayout> MakeMoveLayout();

	/** Inline mode: after a compile of the Blueprint. Refreshes, or closes the window (next tick) with a message when the inline timeline is gone */
	void HandleBlueprintCompiled(UBlueprint* Blueprint);

	/**
	 * Bake sockets (Ctrl+B, combat-m5-editor 7): samples the montage at every timeline frame with the preview pose and stores the root-space
	 * transform of each socket a BakedSocket hitbox uses, with the bake record, in one undo step. A bake that cannot happen (no preview mesh, a hitbox that
	 * names a socket the mesh lacks) changes nothing, lists the reasons in the Message Log and says so in a notification. Returns the result for a test.
	 */
	FGSTN_BakeResult BakeSockets();

	/** Where the bake stands against the inputs as the preview has them now. Cached: refreshed when the data, the subject or a bake changes, never on a scrub */
	const FGSTN_BakeStatusResult& GetBakeStatus() const { return BakeStatus; }

	/** Recomputes GetBakeStatus (GUIDs and paths only) and repaints the toolbar */
	void RefreshBakeStatus();

	/** What the bake reads now: the preview montage and mesh (the mesh of the last bake while no preview mesh is shown) and the model tick rate */
	FGSTN_BakeInputs MakeBakeInputs() const;

	/**
	 * Inline mode: Extract to timeline asset. Asks where to put the asset (Content Browser save dialog), creates it, moves the inline
	 * timeline into it with GSTNInlineTimeline::ExtractToAsset, closes this window and opens the asset in its own editor.
	 */
	void ExtractToAsset();

	//~ FAssetEditorToolkit
	virtual bool IsPrimaryEditor() const override { return !Context.IsInline(); }
	virtual void RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager) override;
	virtual void UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager) override;
	virtual FName GetToolkitFName() const override;
	virtual FText GetBaseToolkitName() const override;
	virtual FText GetToolkitName() const override;
	/** Never the base's: it asserts on a toolkit with two editing objects (move mode) */
	virtual FText GetToolkitToolTipText() const override;
	virtual FString GetWorldCentricTabPrefix() const override;
	virtual FLinearColor GetWorldCentricTabColorScale() const override;
	virtual void OnClose() override;
	/** Bakes first when the preference "Bake on save" is on and the bake needs it */
	virtual void SaveAsset_Execute() override;

private:
	TSharedRef<SDockTab> SpawnViewportTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTimelineTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnDetailsTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnFrameDataTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnHitboxesTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnMoveBarTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnMoveTab(const FSpawnTabArgs& Args);

	/** The contents of the tabs that edit the timeline: built at spawn, built again by SwitchTimeline on the new model */
	TSharedRef<SWidget> MakeViewportContent();
	TSharedRef<SWidget> MakeTimelineContent();
	TSharedRef<SWidget> MakeDetailsContent();
	TSharedRef<SWidget> MakeFrameDataContent();
	TSharedRef<SWidget> MakeHitboxesContent();
	void RebuildTabContents();

	/** Claims the context and builds the model, the preview and the undo client on it. False when another editor holds it */
	bool AttachContext(const FGSTN_TimelineEditContext& InContext);

	/** Lets go of the context: findings refresh, preview, undo client, model, lease. Safe to call twice */
	void DetachContext();

	/** Move mode: the state the bar reads and its actions */
	void MakeMoveState();

	static void Notify(const FText& Message, bool bSuccess);

	/** The data changed: the findings describe the timeline as it was, and a refresh is scheduled for after the edits settle */
	void HandleDataChanged();

	void CancelFindingsRefresh();

	/** The preview subject changed: re-check the bake and the findings now */
	void HandleSubjectChanged();

	/** A finding of the Frame Data tab was double-clicked: select its track, put the playhead on its frame */
	void GoToFinding(const FGSTN_ValidationFinding& Finding);

	/** Lets go of the target and the undo client. Safe to call twice */
	void Release();

	FGSTN_TimelineEditContext Context;

	/** Inline mode: the Blueprint whose compiles this toolkit listens to */
	TWeakObjectPtr<UBlueprint> ObservedBlueprint;

	TSharedPtr<FGSTN_TimelineEditorModel> Model;

	/** The preview scene and its subject. Declared after the model it listens to, so it is destroyed first */
	TSharedPtr<FGSTN_PreviewController> Preview;

	/** The pending debounced refresh, invalid when there is none */
	FTSTicker::FDelegateHandle FindingsTickerHandle;

	/** What the last Validate found, for the Frame Data tab. Marked stale when the data changes, and refreshed 250 ms later */
	TSharedRef<FGSTN_FindingsStore> Findings = MakeShared<FGSTN_FindingsStore>();

	/** The status of the bake as of the last refresh */
	FGSTN_BakeStatusResult BakeStatus;

	FDelegateHandle SubjectChangedHandle;

	/** Declared after the model it points at, so it is destroyed first */
	TUniquePtr<FGSTN_TimelineUndoClient> UndoClient;

	/** Held while the toolkit is open: the one editor of the target */
	TSharedPtr<FGSTN_TimelineContextLease> Lease;

	/** Move mode: the move asset, the bar's state, the bar and the move's details */
	TWeakObjectPtr<UGSTN_MoveDefinition> Move;
	TSharedPtr<FGSTN_MoveEditorState> MoveState;
	TSharedPtr<SGSTN_MoveVariantBar> MoveBar;
	TSharedPtr<IDetailsView> MoveDetails;
};
