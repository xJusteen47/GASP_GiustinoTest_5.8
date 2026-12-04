// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "Timeline/GSTN_TimelineEditorModel.h"
#include "Timeline/GSTN_TimelineSelectionProxy.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class FPropertyEditorModule;
class IStructureDetailsView;
struct FPropertyChangedEvent;

/**
 * The Details tab of the timeline editor (combat-m5-editor 5.1, UX-2): edits the selected track via UGSTN_TimelineSelectionProxy
 * using horizontal tabs (Track / Group | Hitbox | Key) so the active section gets 100% of the vertical space with built-in search.
 */
class SGSTN_TimelineDetails : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGSTN_TimelineDetails) {}
		SLATE_ARGUMENT(TSharedPtr<FGSTN_TimelineEditorModel>, Model)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SGSTN_TimelineDetails() override;

	/** The row whose track is shown: the one track every selected item belongs to, INDEX_NONE for none or several */
	static int32 ResolveShownTrack(const TArray<FGSTN_Selection>& Selection);

	/** True when PropertyName is an attack-only Hitbox field hidden on FGSTN_TimelineTrack_Hurtbox (UX-2). */
	static bool IsAttackOnlyPropertyForHurtbox(FName PropertyName);

	/** The proxy, for tests and for the toolkit's debugging */
	UGSTN_TimelineSelectionProxy* GetProxy() const { return Proxy.Get(); }

private:
	/** Selection or data changed: bind the proxy to the right track, or refresh its copy */
	void Refresh();

	/** The details view finished a change (interactive or committed) to the copy */
	void HandleFinishedChanging(const FPropertyChangedEvent& Event);

	/** Points the views at the proxy's current copy and updates the active tab */
	void ShowProxy();

	/** The hitbox and key the selection points at inside the shown track: (spec, key in spec), INDEX_NONE for none */
	void ResolveFocus(int32 TrackIndex, int32& OutSpec, int32& OutKey) const;

	TSharedRef<IStructureDetailsView> MakeView(FPropertyEditorModule& PropertyEditor);

	TSharedPtr<FGSTN_TimelineEditorModel> Model;
	TStrongObjectPtr<UGSTN_TimelineSelectionProxy> Proxy;
	TSharedPtr<IStructureDetailsView> View;
	TSharedPtr<IStructureDetailsView> HitboxView;
	TSharedPtr<IStructureDetailsView> KeyView;
	int32 ActiveTab = 0;
	int32 LastFocusedSpec = INDEX_NONE;
	int32 LastFocusedKey = INDEX_NONE;
	FDelegateHandle DataHandle;
	FDelegateHandle SelectionHandle;
};
