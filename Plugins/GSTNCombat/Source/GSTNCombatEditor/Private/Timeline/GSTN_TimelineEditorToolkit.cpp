// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Timeline/GSTN_TimelineEditorToolkit.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/SkeletalMesh.h"
#include "Settings/GSTN_CombatEditorSettings.h"
#include "AssetToolsModule.h"
#include "Containers/Ticker.h"
#include "ContentBrowserModule.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/Notifications/NotificationManager.h"
#include "GSTNCombatEditorModule.h"
#include "FileHelpers.h"
#include "IAssetTools.h"
#include "IContentBrowserSingleton.h"
#include "IDetailsView.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Moves/GSTN_MoveVariantOps.h"
#include "PropertyEditorModule.h"
#include "Timeline/Widgets/SGSTN_MoveVariantBar.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "Timeline/GSTN_InlineTimeline.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Styling/AppStyle.h"
#include "Timeline/GSTN_TimelineEditorCommands.h"
#include "Timeline/GSTN_TimelineEditorModel.h"
#include "Timeline/GSTN_TimelineGesture.h"
#include "Timeline/GSTN_TimelineUndo.h"
#include "Timeline/Widgets/GSTN_TimelineWidgetCommon.h"
#include "Timeline/Widgets/SGSTN_FindingsList.h"
#include "Timeline/Widgets/SGSTN_FrameDataSummary.h"
#include "Timeline/Widgets/SGSTN_HitboxOutliner.h"
#include "Timeline/Widgets/SGSTN_InlineTimelineBar.h"
#include "Preview/GSTN_PreviewController.h"
#include "Preview/SGSTN_TimelineViewport.h"
#include "Timeline/Widgets/SGSTN_MontageLengthBar.h"
#include "Timeline/Widgets/SGSTN_TimelineDetails.h"
#include "Timeline/Widgets/SGSTN_TimelineLengthFields.h"
#include "Timeline/Widgets/SGSTN_TimelinePanel.h"
#include "Timeline/Widgets/SGSTN_TimelineToolbarExtra.h"
#include "UObject/Object.h"
#include "Validation/GSTN_CombatValidators.h"
#include "Validation/GSTN_ValidationMessageLog.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"


static TAutoConsoleVariable<int32> CVarTimelineOpenAtFrame(TEXT("gstn.Combat.Timeline.OpenAtFrame"), 0,
	TEXT("Editor only: a combat timeline editor opened while this is above 0 starts with the playhead on this frame (for scripted screenshots)."));

#define LOCTEXT_NAMESPACE "GSTNCombatEditor"

const FName FGSTN_TimelineEditorToolkit::LayoutName(TEXT("GSTN_TimelineEditor_Layout_v3"));
const FName FGSTN_TimelineEditorToolkit::ViewportTabId(TEXT("GSTNTimelineEditor_Viewport"));
const FName FGSTN_TimelineEditorToolkit::TimelineTabId(TEXT("GSTNTimelineEditor_Timeline"));
const FName FGSTN_TimelineEditorToolkit::DetailsTabId(TEXT("GSTNTimelineEditor_Details"));
const FName FGSTN_TimelineEditorToolkit::FrameDataTabId(TEXT("GSTNTimelineEditor_FrameData"));
const FName FGSTN_TimelineEditorToolkit::HitboxesTabId(TEXT("GSTNTimelineEditor_Hitboxes"));
const FName FGSTN_TimelineEditorToolkit::MoveBarTabId(TEXT("GSTNTimelineEditor_MoveBar"));
const FName FGSTN_TimelineEditorToolkit::MoveTabId(TEXT("GSTNTimelineEditor_Move"));
const FName FGSTN_TimelineEditorToolkit::MoveLayoutName(TEXT("GSTN_MoveEditor_Layout_v1"));

namespace
{
	/** The app identifier the asset editor subsystem files this editor under */
	const FName TimelineEditorAppIdentifier(TEXT("GSTNTimelineEditorApp"));

	/** Every toolkit that holds a target, weakly: a closed window drops out by itself */
	TArray<TWeakPtr<FGSTN_TimelineEditorToolkit>>& GetOpenToolkits()
	{
		static TArray<TWeakPtr<FGSTN_TimelineEditorToolkit>> Open;
		return Open;
	}
}

TSharedPtr<FGSTN_TimelineEditorToolkit> FGSTN_TimelineEditorToolkit::FindOpenFor(const UObject* Target)
{
	TArray<TWeakPtr<FGSTN_TimelineEditorToolkit>>& Open = GetOpenToolkits();
	Open.RemoveAll([](const TWeakPtr<FGSTN_TimelineEditorToolkit>& Toolkit) { return !Toolkit.IsValid(); });
	for (const TWeakPtr<FGSTN_TimelineEditorToolkit>& Weak : Open)
	{
		const TSharedPtr<FGSTN_TimelineEditorToolkit> Toolkit = Weak.Pin();
		if (Toolkit.IsValid() && Toolkit->Model.IsValid() && Toolkit->Context.GetTarget() == Target)
		{
			return Toolkit;
		}
	}
	return nullptr;
}

bool FGSTN_TimelineEditorToolkit::OpenFor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, const FGSTN_TimelineEditContext& InContext)
{
	if (!InContext.IsValid())
	{
		return false;
	}
	// Already open: to the front, and no toolkit is built (see the header: a refused toolkit must never be destroyed uninitialised)
	if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Open = FindOpenFor(InContext.GetTarget()))
	{
		Open->FocusWindow();
		return false;
	}
	// Held by something that is not a toolkit (a test's lease): nothing to bring forward, and nothing opens
	if (FGSTN_TimelineEditContextRegistry::IsOpen(InContext))
	{
		return false;
	}

	const TSharedRef<FGSTN_TimelineEditorToolkit> Toolkit = MakeShared<FGSTN_TimelineEditorToolkit>();
	if (Toolkit->InitEditor(Mode, InitToolkitHost, InContext))
	{
		return true;
	}
	// Not reachable after the checks above. Should it ever be, keep the uninitialised toolkit alive instead of asserting in its destructor
	ensureMsgf(false, TEXT("The timeline editor refused a target that had no editor: %s"), *InContext.GetDisplayName().ToString());
	static TArray<TSharedRef<FGSTN_TimelineEditorToolkit>> Refused;
	Refused.Add(Toolkit);
	return false;
}

FGSTN_TimelineEditorToolkit::FGSTN_TimelineEditorToolkit() = default;

FGSTN_TimelineEditorToolkit::~FGSTN_TimelineEditorToolkit()
{
	Release();
}

void FGSTN_TimelineEditorToolkit::Release()
{
	if (UBlueprint* Blueprint = ObservedBlueprint.Get())
	{
		Blueprint->OnCompiled().RemoveAll(this);
	}
	ObservedBlueprint.Reset();
	DetachContext();
}

void FGSTN_TimelineEditorToolkit::DetachContext()
{
	CancelFindingsRefresh();
	if (Preview.IsValid())
	{
		Preview->OnSubjectChanged.Remove(SubjectChangedHandle);
	}
	SubjectChangedHandle.Reset();
	if (Model.IsValid())
	{
		Model->OnDataChanged.RemoveAll(this);
	}

	// The client first: it points at the model. The preview before the model it follows. The lease last: the target is free for another editor
	// only when this one is gone
	UndoClient.Reset();
	Preview.Reset();
	Model.Reset();
	Lease.Reset();
}

bool FGSTN_TimelineEditorToolkit::AttachContext(const FGSTN_TimelineEditContext& InContext)
{
	if (!InContext.IsValid())
	{
		return false;
	}

	// One editor per target. When another one holds it, that editor is asked to come to the front and this one is not opened
	const TWeakPtr<FGSTN_TimelineEditorToolkit> WeakSelf = StaticCastSharedRef<FGSTN_TimelineEditorToolkit>(AsShared());
	Lease = FGSTN_TimelineEditContextRegistry::Acquire(InContext, [WeakSelf]()
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->FocusWindow();
		}
	});
	if (!Lease.IsValid())
	{
		return false;
	}

	Context = InContext;

	// An asset that was not created transactional (an old one, a script) would record nothing and undo would have nothing to restore
	if (UObject* Owner = Context.GetOwner())
	{
		Owner->SetFlags(RF_Transactional);
	}

	Model = MakeShared<FGSTN_TimelineEditorModel>(Context);
	// Scripts (screenshots, reviews) open an editor on a given frame: no Python reaches the toolkit's model
	if (const IConsoleVariable* StartFrame = IConsoleManager::Get().FindConsoleVariable(TEXT("gstn.Combat.Timeline.OpenAtFrame")); StartFrame && StartFrame->GetInt() > 0)
	{
		Model->SetPlayhead(StartFrame->GetInt());
	}
	// The preview scene follows the model's playhead and montage; its subject is stored per asset in the user's config
	Preview = FGSTN_PreviewController::Create(Model.ToSharedRef());
	// A different mesh is a different bake input: the status and the findings follow the subject
	SubjectChangedHandle = Preview->OnSubjectChanged.AddSP(this, &FGSTN_TimelineEditorToolkit::HandleSubjectChanged);
	UndoClient = MakeUnique<FGSTN_TimelineUndoClient>(*Model);
	// Findings about the timeline as it was when Validate ran are marked out of date by the next edit (the model, and its delegate, go with this toolkit)
	Model->OnDataChanged.AddSP(this, &FGSTN_TimelineEditorToolkit::HandleDataChanged);
	return true;
}

TSharedRef<FTabManager::FLayout> FGSTN_TimelineEditorToolkit::MakeDefaultLayout()
{
	// Left (68%): preview above timeline. Right (32%): full Details above stacked [Hitboxes | Frame Data] tabs (UX-2)
	return FTabManager::NewLayout(LayoutName)
		->AddArea
		(
			FTabManager::NewPrimaryArea()
			->SetOrientation(Orient_Horizontal)
			->Split
			(
				FTabManager::NewSplitter()
				->SetOrientation(Orient_Vertical)
				->SetSizeCoefficient(0.68f)
				->Split
				(
					FTabManager::NewStack()
					->SetSizeCoefficient(0.45f)
					->AddTab(ViewportTabId, ETabState::OpenedTab)
				)
				->Split
				(
					FTabManager::NewStack()
					->SetSizeCoefficient(0.55f)
					->AddTab(TimelineTabId, ETabState::OpenedTab)
				)
			)
			->Split
			(
				FTabManager::NewSplitter()
				->SetOrientation(Orient_Vertical)
				->SetSizeCoefficient(0.32f)
				->Split
				(
					FTabManager::NewStack()
					->SetSizeCoefficient(0.65f)
					->AddTab(DetailsTabId, ETabState::OpenedTab)
				)
				->Split
				(
					FTabManager::NewStack()
					->SetSizeCoefficient(0.35f)
					->AddTab(HitboxesTabId, ETabState::OpenedTab)
					->AddTab(FrameDataTabId, ETabState::OpenedTab)
					->SetForegroundTab(HitboxesTabId)
				)
			)
		);
}

TSharedRef<FTabManager::FLayout> FGSTN_TimelineEditorToolkit::MakeMoveLayout()
{
	// The default layout under a thin full-width bar of variants and phases; the move's details share the Details stack
	return FTabManager::NewLayout(MoveLayoutName)
		->AddArea
		(
			FTabManager::NewPrimaryArea()
			->SetOrientation(Orient_Vertical)
			->Split
			(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.13f)
				->SetHideTabWell(true)
				->AddTab(MoveBarTabId, ETabState::OpenedTab)
			)
			->Split
			(
				FTabManager::NewSplitter()
				->SetOrientation(Orient_Horizontal)
				->SetSizeCoefficient(0.87f)
				->Split
				(
					FTabManager::NewSplitter()
					->SetOrientation(Orient_Vertical)
					->SetSizeCoefficient(0.68f)
					->Split
					(
						FTabManager::NewStack()
						->SetSizeCoefficient(0.45f)
						->AddTab(ViewportTabId, ETabState::OpenedTab)
					)
					->Split
					(
						FTabManager::NewStack()
						->SetSizeCoefficient(0.55f)
						->AddTab(TimelineTabId, ETabState::OpenedTab)
					)
				)
				->Split
				(
					FTabManager::NewSplitter()
					->SetOrientation(Orient_Vertical)
					->SetSizeCoefficient(0.32f)
					->Split
					(
						FTabManager::NewStack()
						->SetSizeCoefficient(0.65f)
						->AddTab(DetailsTabId, ETabState::OpenedTab)
						->AddTab(MoveTabId, ETabState::OpenedTab)
						->SetForegroundTab(MoveTabId)
					)
					->Split
					(
						FTabManager::NewStack()
						->SetSizeCoefficient(0.35f)
						->AddTab(HitboxesTabId, ETabState::OpenedTab)
						->AddTab(FrameDataTabId, ETabState::OpenedTab)
						->SetForegroundTab(HitboxesTabId)
					)
				)
			)
		);
}

bool FGSTN_TimelineEditorToolkit::InitEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, const FGSTN_TimelineEditContext& InContext,
	UGSTN_MoveDefinition* InMove)
{
	if (!AttachContext(InContext))
	{
		return false;
	}
	GetOpenToolkits().Add(StaticCastSharedRef<FGSTN_TimelineEditorToolkit>(AsShared()));

	// Move mode: set before InitAssetEditor, which registers the tab spawners (the move's two tabs only exist with a move)
	Move = InMove;
	TArray<UObject*> ObjectsToEdit = { Context.GetTarget() };
	if (InMove)
	{
		InMove->SetFlags(RF_Transactional);
		MakeMoveState();
		const FGSTN_MoveVariant* Active = InMove->ResolveVariant();
		MoveState->Variant = Active ? Active->Label : NAME_None;
		// The move first: the window is the move's, and Save lists it first
		ObjectsToEdit.Insert(InMove, 0);
	}

	constexpr bool bCreateDefaultStandaloneMenu = true;
	constexpr bool bCreateDefaultToolbar = true;
	FAssetEditorToolkit::InitAssetEditor(Mode, InitToolkitHost, TimelineEditorAppIdentifier, InMove ? MakeMoveLayout() : MakeDefaultLayout(), bCreateDefaultStandaloneMenu,
		bCreateDefaultToolbar, ObjectsToEdit);
	RefreshReadOnly();

	// Inline mode: the compile of the Blueprint replaces the default object the data lives in
	if (UBlueprint* Blueprint = Context.GetBlueprint())
	{
		ObservedBlueprint = Blueprint;
		Blueprint->OnCompiled().AddSP(this, &FGSTN_TimelineEditorToolkit::HandleBlueprintCompiled);
	}

	// The first findings, so the Frame Data tab and the lane markers are not empty until someone presses Validate
	RefreshFindings();

	// The chord of Validate (F7) lives on the toolkit, not on the panel's command list: the toolbar button and the chord do the same thing
	ToolkitCommands->MapAction(FGSTN_TimelineEditorCommands::Get().ValidateNow, FExecuteAction::CreateSPLambda(this, [this]() { ValidateNow(); }));
	ToolkitCommands->MapAction(FGSTN_TimelineEditorCommands::Get().BakeSockets, FExecuteAction::CreateSPLambda(this, [this]() { BakeSockets(); }));
	return true;
}

void FGSTN_TimelineEditorToolkit::HandleBlueprintCompiled(UBlueprint* Blueprint)
{
	if (!Model.IsValid())
	{
		return;
	}
	if (GSTNInlineTimeline::DecideAfterCompile(Context) == GSTNInlineTimeline::EAfterCompile::Refresh)
	{
		// A new default object with the same values: the model resolves it on every call, the views only need to read again
		Model->HandleUndoRedo();
		return;
	}

	FNotificationInfo Info(FText::Format(LOCTEXT("InlineTimelineGone", "{0} has no inline combat timeline any more (it no longer derives from the combat ability). The timeline editor was closed."), Context.GetDisplayName()));
	Info.ExpireDuration = 8.f;
	FSlateNotificationManager::Get().AddNotification(Info);
	UE_LOG(LogGSTNCombatEditor, Warning, TEXT("The inline timeline of %s is gone after a compile; closing its timeline editor."), *Context.GetDisplayName().ToString());

	// Not from inside the compile: the Blueprint is still being reinstanced around this call
	const TWeakPtr<FGSTN_TimelineEditorToolkit> WeakSelf = StaticCastSharedRef<FGSTN_TimelineEditorToolkit>(AsShared());
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakSelf](float) -> bool
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->CloseWindow(EAssetEditorCloseReason::AssetUnloadingOrInvalid);
		}
		return false;
	}));
}

void FGSTN_TimelineEditorToolkit::ExtractToAsset()
{
	if (!Context.IsInline() || !Context.IsValid())
	{
		return;
	}

	// An ability that names a Timeline Asset plays that asset, not the inline data: extracting would switch it to the new one
	if (GSTNInlineTimeline::ExtractWouldReplaceAsset(Context))
	{
		const FText Question = FText::Format(
			LOCTEXT("ExtractReplacesAsset", "{0} already names a Timeline Asset, and that asset is what plays; this inline timeline is not used. Extracting will point the ability at the new asset instead and the current one will no longer play.\n\nExtract anyway?"),
			Context.GetDisplayName());
		if (FMessageDialog::Open(EAppMsgType::YesNo, Question) != EAppReturnType::Yes)
		{
			return;
		}
	}

	FString PackagePath;
	FString AssetName;
	GSTNInlineTimeline::GetExtractDefaults(Context, PackagePath, AssetName);
	FString UniquePackageName;
	FString UniqueAssetName;
	FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(PackagePath / AssetName, FString(), UniquePackageName, UniqueAssetName);

	FSaveAssetDialogConfig Config;
	Config.DialogTitleOverride = LOCTEXT("ExtractDialogTitle", "Extract Timeline Asset");
	Config.DefaultPath = FPackageName::GetLongPackagePath(UniquePackageName);
	Config.DefaultAssetName = UniqueAssetName;
	Config.AssetClassNames.Add(UGSTN_CombatTimeline::StaticClass()->GetClassPathName());
	Config.ExistingAssetPolicy = ESaveAssetDialogExistingAssetPolicy::Disallow;
	const FString ObjectPath = IContentBrowserSingleton::Get().CreateModalSaveAssetDialog(Config);
	if (ObjectPath.IsEmpty())
	{
		return;
	}

	const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
	UPackage* Package = CreatePackage(*PackageName);
	if (Package == nullptr)
	{
		return;
	}
	UGSTN_CombatTimeline* NewAsset = NewObject<UGSTN_CombatTimeline>(Package, FName(*FPackageName::GetLongPackageAssetName(PackageName)), RF_Public | RF_Standalone | RF_Transactional);
	// Replacing the named asset was confirmed above, before the save dialog
	if (NewAsset == nullptr || !GSTNInlineTimeline::ExtractToAsset(Context, NewAsset, [](const FSoftObjectPath&) { return true; }))
	{
		if (NewAsset != nullptr)
		{
			// Nothing refers to it and it was never announced to the asset registry: let it go
			NewAsset->ClearFlags(RF_Public | RF_Standalone);
			NewAsset->MarkAsGarbage();
		}
		return;
	}
	FAssetRegistryModule::AssetCreated(NewAsset);
	Package->MarkPackageDirty();

	// This window edits the inline data, which is empty now: the asset takes over in its own editor
	CloseWindow(EAssetEditorCloseReason::AssetEditorHostClosed);
	GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(NewAsset);
}

void FGSTN_TimelineEditorToolkit::HandleDataChanged()
{
	Findings->MarkStale();

	// Debounced: every edit of a drag restarts the wait, so the rules run once when the hand stops, not on each mouse move
	CancelFindingsRefresh();
	const TWeakPtr<FGSTN_TimelineEditorToolkit> WeakSelf = StaticCastSharedRef<FGSTN_TimelineEditorToolkit>(AsShared());
	FindingsTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakSelf](float) -> bool
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->FindingsTickerHandle.Reset();
			Pinned->RefreshFindings();
		}
		return false;
	}), FindingsDebounceSeconds);
}

void FGSTN_TimelineEditorToolkit::CancelFindingsRefresh()
{
	if (FindingsTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(FindingsTickerHandle);
		FindingsTickerHandle.Reset();
	}
}

FGSTN_ValidationReport FGSTN_TimelineEditorToolkit::RefreshFindings()
{
	FGSTN_ValidationReport Report;
	const FGSTN_CombatTimelineData* Data = Model.IsValid() ? Model->GetData() : nullptr;
	if (!Data)
	{
		return Report;
	}
	FGSTN_TimelineRuleContext RuleContext = FGSTN_CombatValidators::MakeTimelineContext(*Data, Context.GetTarget(), Model->GetTickRate(), true);
	// The bake is judged against the mesh the preview shows, the one a click on Bake sockets would use
	RefreshBakeStatus();
	RuleContext.BakeStatus = BakeStatus;
	FGSTN_CombatValidators::ValidateTimeline(*Data, RuleContext, Report);
	Findings->SetReport(Report);
	// The lanes paint the markers from the store; they repaint on the model's view notification
	Model->NotifyViewChanged();
	return Report;
}

void FGSTN_TimelineEditorToolkit::HandleSubjectChanged()
{
	// The mesh is an input of the bake (and of its staleness). Re-validating now, not after the debounce: a subject change is one click, not a drag
	if (Model.IsValid())
	{
		RefreshFindings();
	}
}

FGSTN_BakeInputs FGSTN_TimelineEditorToolkit::MakeBakeInputs() const
{
	FGSTN_BakeInputs Inputs;
	const FGSTN_CombatTimelineData* Data = Model.IsValid() ? Model->GetData() : nullptr;
	Inputs.TickRateHz = Model.IsValid() ? Model->GetTickRate() : UGSTN_CombatEditorSettings::DefaultTickRateHz;
	if (Preview.IsValid())
	{
		Inputs.Montage = Preview->GetMontage();
		Inputs.Mesh = Preview->GetMainMesh();
	}
	if (Data != nullptr)
	{
		if (Inputs.Montage == nullptr && !Data->Montage.IsNull())
		{
			Inputs.Montage = Data->Montage.LoadSynchronous();
		}
		// No preview mesh: the status is that of the mesh the last bake used, which is the only one the asset can name
		if (Inputs.Mesh == nullptr && Data->BakeInfo.IsSet())
		{
			Inputs.Mesh = Cast<USkeletalMesh>(Data->BakeInfo.Mesh.TryLoad());
		}
	}
	return Inputs;
}

void FGSTN_TimelineEditorToolkit::RefreshBakeStatus()
{
	const FGSTN_CombatTimelineData* Data = Model.IsValid() ? Model->GetData() : nullptr;
	if (Data == nullptr)
	{
		return;
	}
	BakeStatus = GSTNBake::GetStatus(*Data, MakeBakeInputs());
	Model->NotifyViewChanged();
}

FGSTN_BakeResult FGSTN_TimelineEditorToolkit::BakeSockets()
{
	FGSTN_BakeResult Result;
	const FGSTN_CombatTimelineData* Data = Model.IsValid() ? Model->GetData() : nullptr;
	if (Data == nullptr || !Preview.IsValid())
	{
		return Result;
	}

	FGSTN_BakeInputs Inputs = MakeBakeInputs();
	// The preview mesh, not the recorded one: what is baked is what is shown (a missing preview mesh is the first problem the baker names)
	Inputs.Mesh = Preview->GetMainMesh();
	Result = FGSTN_SocketBaker::Bake(*Data, Preview->GetScene()->GetPose(), Inputs);
	// The baker moved the pose through the frames: put it back on the playhead
	Preview->Refresh();

	if (Result.bBaked)
	{
		Model->ApplyDataEdit([&Result](FGSTN_CombatTimelineData& Edited) { FGSTN_SocketBaker::Apply(Edited, Result); }, LOCTEXT("BakeSocketsTransaction", "Bake sockets"));
		FNotificationInfo Info(Result.Sockets.IsEmpty()
			? LOCTEXT("BakeNothing", "No hitbox uses a baked socket: nothing to bake.")
			: FText::Format(LOCTEXT("BakeDone", "Baked {0} sockets over {1} frames ({2} ms)."), FText::AsNumber(Result.Sockets.Num()), FText::AsNumber(Result.FrameCount), FText::AsNumber(FMath::RoundToInt(Result.ElapsedMs))));
		Info.ExpireDuration = 4.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		for (const FText& Warning : Result.Warnings)
		{
			UE_LOG(LogGSTNCombatEditor, Warning, TEXT("Bake sockets (%s): %s"), *Context.GetDisplayName().ToString(), *Warning.ToString());
		}
	}
	else
	{
		FGSTN_ValidationReport Report;
		for (const FGSTN_BakeProblem& Problem : Result.Problems)
		{
			Report.Add(EGSTN_Severity::Error, GSTNValidationCodes::BakedSocketMissing(), Problem.Message, Context.GetTarget(),
				Problem.TrackIndex != INDEX_NONE ? FGSTN_FindingLocation::OnTrack(Problem.TrackIndex) : FGSTN_FindingLocation());
		}
		GSTNValidationLog::WriteReport(Report, FText::Format(LOCTEXT("BakePageTitle", "Bake sockets {0}"), Context.GetDisplayName()), true, true);
		FNotificationInfo Info(LOCTEXT("BakeFailed", "The sockets were not baked and the previous bake was kept. The Message Log lists why."));
		Info.ExpireDuration = 6.f;
		FSlateNotificationManager::Get().AddNotification(Info);
	}
	RefreshFindings();
	return Result;
}

void FGSTN_TimelineEditorToolkit::SaveAsset_Execute()
{
	// Preference "Bake on save" (on by default, plugin ini): a stale bake is refreshed on the way to disk, so what is saved is current
	if (UGSTN_CombatEditorSettings::Get().bBakeOnSave && Model.IsValid() && Preview.IsValid())
	{
		RefreshBakeStatus();
		if (BakeStatus.NeedsBake() && Preview->GetMainMesh() != nullptr)
		{
			BakeSockets();
		}
	}
	FAssetEditorToolkit::SaveAsset_Execute();

	// Move mode: the timelines of the other variants and phases edited in this window (or made by Duplica variante) are no editing object any
	// more, and would stay unsaved
	if (const UGSTN_MoveDefinition* MoveAsset = Move.Get())
	{
		TArray<UPackage*> Dirty;
		for (const FGSTN_MoveVariant& Variant : MoveAsset->Variants)
		{
			TArray<TSoftObjectPtr<UGSTN_CombatTimeline>> Timelines = { Variant.Timeline };
			for (const TPair<FName, TSoftObjectPtr<UGSTN_CombatTimeline>>& Phase : Variant.Phases)
			{
				Timelines.Add(Phase.Value);
			}
			for (const TSoftObjectPtr<UGSTN_CombatTimeline>& Timeline : Timelines)
			{
				// Only what is in memory: a timeline nobody loaded has nothing unsaved
				if (const UGSTN_CombatTimeline* Loaded = Timeline.Get(); Loaded && Loaded->GetOutermost()->IsDirty())
				{
					Dirty.AddUnique(Loaded->GetOutermost());
				}
			}
		}
		if (!Dirty.IsEmpty())
		{
			UEditorLoadingAndSavingUtils::SavePackages(Dirty, true);
		}
	}
}

void FGSTN_TimelineEditorToolkit::GoToFinding(const FGSTN_ValidationFinding& Finding)
{
	if (Model.IsValid())
	{
		FGSTN_TimelineActions::GoToFinding(*Model, Finding.Where);
	}
}

FGSTN_ValidationReport FGSTN_TimelineEditorToolkit::ValidateNow()
{
	FGSTN_ValidationReport Report;
	const FGSTN_CombatTimelineData* Data = Model.IsValid() ? Model->GetData() : nullptr;
	if (!Data)
	{
		return Report;
	}

	// The asset's own name on the page, so two validations of two timelines can be told apart in the log
	FGSTN_TimelineRuleContext RuleContext = FGSTN_CombatValidators::MakeTimelineContext(*Data, Context.GetTarget(), Model->GetTickRate(), true);
	RefreshBakeStatus();
	RuleContext.BakeStatus = BakeStatus;
	FGSTN_CombatValidators::ValidateTimeline(*Data, RuleContext, Report);
	// The log window pops up only when the Frame Data tab is closed: with it open the findings are already on screen
	const bool bFrameDataOpen = TabManager.IsValid() && TabManager->FindExistingLiveTab(FrameDataTabId).IsValid();
	GSTNValidationLog::WriteReport(Report, FText::Format(LOCTEXT("ValidatePageTitle", "Validate {0}"), Context.GetDisplayName()), true, !bFrameDataOpen);
	// The same report in the Frame Data tab: one run, two places to read it
	Findings->SetReport(Report);
	return Report;
}

void FGSTN_TimelineEditorToolkit::RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory(LOCTEXT("WorkspaceMenuTimelineEditor", "GSTN Timeline Editor"));
	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);

	InTabManager->RegisterTabSpawner(ViewportTabId, FOnSpawnTab::CreateSP(this, &FGSTN_TimelineEditorToolkit::SpawnViewportTab))
		.SetDisplayName(LOCTEXT("ViewportTab", "Viewport"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef())
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Viewports"));
	InTabManager->RegisterTabSpawner(TimelineTabId, FOnSpawnTab::CreateSP(this, &FGSTN_TimelineEditorToolkit::SpawnTimelineTab))
		.SetDisplayName(LOCTEXT("TimelineTab", "Timeline"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef())
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Event"));
	InTabManager->RegisterTabSpawner(DetailsTabId, FOnSpawnTab::CreateSP(this, &FGSTN_TimelineEditorToolkit::SpawnDetailsTab))
		.SetDisplayName(LOCTEXT("DetailsTab", "Details"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef())
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Details"));
	InTabManager->RegisterTabSpawner(FrameDataTabId, FOnSpawnTab::CreateSP(this, &FGSTN_TimelineEditorToolkit::SpawnFrameDataTab))
		.SetDisplayName(LOCTEXT("FrameDataTab", "Frame Data"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef())
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Validate"));
	InTabManager->RegisterTabSpawner(HitboxesTabId, FOnSpawnTab::CreateSP(this, &FGSTN_TimelineEditorToolkit::SpawnHitboxesTab))
		.SetDisplayName(LOCTEXT("HitboxesTab", "Hitboxes"))
		.SetTooltipText(LOCTEXT("HitboxesTabTip", "The hitbox groups of the move and their hitboxes. A click focuses one in the viewport; a click in the viewport selects it here."))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef())
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Outliner"));
	if (Move.IsValid())
	{
		InTabManager->RegisterTabSpawner(MoveBarTabId, FOnSpawnTab::CreateSP(this, &FGSTN_TimelineEditorToolkit::SpawnMoveBarTab))
			.SetDisplayName(LOCTEXT("MoveBarTab", "Varianti"))
			.SetTooltipText(LOCTEXT("MoveBarTabTip", "Le varianti della mossa (colore = stato, stella = attiva) e le fasi della variante: un clic apre quella timeline qui."))
			.SetGroup(WorkspaceMenuCategory.ToSharedRef())
			.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Layers"));
		InTabManager->RegisterTabSpawner(MoveTabId, FOnSpawnTab::CreateSP(this, &FGSTN_TimelineEditorToolkit::SpawnMoveTab))
			.SetDisplayName(LOCTEXT("MoveTab", "Mossa"))
			.SetTooltipText(LOCTEXT("MoveTabTip", "I dati della mossa: parametri, variabili, tag, costo, stance, mosse raggiungibili."))
			.SetGroup(WorkspaceMenuCategory.ToSharedRef())
			.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Details"));
	}
}

void FGSTN_TimelineEditorToolkit::UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	FAssetEditorToolkit::UnregisterTabSpawners(InTabManager);
	InTabManager->UnregisterTabSpawner(ViewportTabId);
	InTabManager->UnregisterTabSpawner(TimelineTabId);
	InTabManager->UnregisterTabSpawner(DetailsTabId);
	InTabManager->UnregisterTabSpawner(FrameDataTabId);
	InTabManager->UnregisterTabSpawner(HitboxesTabId);
	InTabManager->UnregisterTabSpawner(MoveBarTabId);
	InTabManager->UnregisterTabSpawner(MoveTabId);
}

FName FGSTN_TimelineEditorToolkit::GetToolkitFName() const
{
	return TEXT("GSTNTimelineEditor");
}

FText FGSTN_TimelineEditorToolkit::GetToolkitName() const
{
	if (const UGSTN_MoveDefinition* MoveAsset = Move.Get(); MoveAsset && MoveState.IsValid())
	{
		return FText::Format(LOCTEXT("MoveToolkitLabel", "{0} ({1}{2})"), FText::FromString(MoveAsset->GetName()), FText::FromName(MoveState->Variant),
			MoveState->Phase.IsNone() ? FText::GetEmpty() : FText::Format(LOCTEXT("MoveToolkitPhase", ", {0}"), FText::FromName(MoveState->Phase)));
	}
	// The base asks GetEditingObject(), which asserts unless the toolkit edits exactly one object: a move editor edits two (the move and a timeline)
	const TArray<UObject*>& Editing = GetEditingObjects();
	return Editing.Num() == 1 ? FAssetEditorToolkit::GetToolkitName() : GetLabelForObject(Editing[0]);
}

FText FGSTN_TimelineEditorToolkit::GetToolkitToolTipText() const
{
	// The tooltip of the editor's tab. The base's GetEditingObject() asserts with two editing objects (the move and its timeline): hovering
	// the tab of a move editor crashed the editor. The move names the window
	if (const UGSTN_MoveDefinition* MoveAsset = Move.Get())
	{
		return GetToolTipTextForObject(MoveAsset);
	}
	const TArray<UObject*>& Editing = GetEditingObjects();
	return Editing.Num() == 1 ? FAssetEditorToolkit::GetToolkitToolTipText() : GetToolTipTextForObject(Editing[0]);
}

FText FGSTN_TimelineEditorToolkit::GetBaseToolkitName() const
{
	if (Move.IsValid())
	{
		return LOCTEXT("MoveToolkitName", "Combat Move Editor");
	}
	if (Context.IsInline())
	{
		return LOCTEXT("InlineToolkitName", "Inline Combat Timeline Editor");
	}
	return LOCTEXT("ToolkitName", "Combat Timeline Editor");
}

FString FGSTN_TimelineEditorToolkit::GetWorldCentricTabPrefix() const
{
	return LOCTEXT("WorldCentricTabPrefix", "Timeline ").ToString();
}

FLinearColor FGSTN_TimelineEditorToolkit::GetWorldCentricTabColorScale() const
{
	return FLinearColor(0.9f, 0.4f, 0.15f, 0.5f);
}

void FGSTN_TimelineEditorToolkit::OnClose()
{
	FAssetEditorToolkit::OnClose();
	Release();
}

TSharedRef<SWidget> FGSTN_TimelineEditorToolkit::MakeViewportContent()
{
	return SNew(SGSTN_TimelineViewport).Controller(Preview);
}

TSharedRef<SWidget> FGSTN_TimelineEditorToolkit::MakeTimelineContent()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SGSTN_InlineTimelineBar)
			.Model(Model)
			.OnExtract(FSimpleDelegate::CreateSP(this, &FGSTN_TimelineEditorToolkit::ExtractToAsset))
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SGSTN_MontageLengthBar).Model(Model)
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		[
			SNew(SGSTN_TimelinePanel)
			.Model(Model)
			.Findings(Findings)
			.ToolbarExtra()
			[
				SNew(SGSTN_TimelineToolbarExtra)
				.Model(Model)
				.Preview(Preview)
				.OnValidate(FSimpleDelegate::CreateSPLambda(this, [this]() { ValidateNow(); }))
				.OnBake(FSimpleDelegate::CreateSPLambda(this, [this]() { BakeSockets(); }))
				.BakeStatus_Lambda([this]() { return BakeStatus.Status; })
				.BakeReason_Lambda([this]() { return BakeStatus.Reason; })
			]
		];
}

TSharedRef<SWidget> FGSTN_TimelineEditorToolkit::MakeDetailsContent()
{
	return SNew(SGSTN_TimelineDetails).Model(Model);
}

TSharedRef<SWidget> FGSTN_TimelineEditorToolkit::MakeHitboxesContent()
{
	return SNew(SGSTN_HitboxOutliner).Model(Model);
}

TSharedRef<SWidget> FGSTN_TimelineEditorToolkit::MakeFrameDataContent()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(8.f, 8.f, 8.f, 4.f))
		[
			SNew(SGSTN_TimelineLengthFields).Model(Model)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(8.f, 4.f))
		[
			SNew(SGSTN_FrameDataSummary).Model(Model)
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		.Padding(FMargin(8.f, 4.f, 8.f, 8.f))
		[
			SNew(SGSTN_FindingsList)
			.Store(Findings)
			.OnFindingActivated(SGSTN_FindingsList::FOnFindingActivated::CreateSP(this, &FGSTN_TimelineEditorToolkit::GoToFinding))
		];
}

TSharedRef<SDockTab> FGSTN_TimelineEditorToolkit::SpawnViewportTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("ViewportTabLabel", "Viewport"))
		[
			MakeViewportContent()
		];
}

TSharedRef<SDockTab> FGSTN_TimelineEditorToolkit::SpawnTimelineTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("TimelineTabLabel", "Timeline"))
		[
			MakeTimelineContent()
		];
}

TSharedRef<SDockTab> FGSTN_TimelineEditorToolkit::SpawnDetailsTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("DetailsTabLabel", "Details"))
		[
			MakeDetailsContent()
		];
}

TSharedRef<SDockTab> FGSTN_TimelineEditorToolkit::SpawnHitboxesTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("HitboxesTabLabel", "Hitboxes"))
		[
			MakeHitboxesContent()
		];
}

TSharedRef<SDockTab> FGSTN_TimelineEditorToolkit::SpawnFrameDataTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("FrameDataTabLabel", "Frame Data"))
		[
			MakeFrameDataContent()
		];
}

TSharedRef<SDockTab> FGSTN_TimelineEditorToolkit::SpawnMoveBarTab(const FSpawnTabArgs& Args)
{
	// Built once: the bar reads the move and the state every time it rebuilds, so a timeline switch never re-parents it
	if (!MoveBar.IsValid())
	{
		SAssignNew(MoveBar, SGSTN_MoveVariantBar).State(MoveState);
	}
	return SNew(SDockTab)
		.Label(LOCTEXT("MoveBarTabLabel", "Varianti"))
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				MoveBar.ToSharedRef()
			]
		];
}

TSharedRef<SDockTab> FGSTN_TimelineEditorToolkit::SpawnMoveTab(const FSpawnTabArgs& Args)
{
	if (!MoveDetails.IsValid())
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		FDetailsViewArgs DetailsArgs;
		DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
		DetailsArgs.bHideSelectionTip = true;
		MoveDetails = PropertyEditor.CreateDetailView(DetailsArgs);
		MoveDetails->SetObject(Move.Get());
	}
	return SNew(SDockTab)
		.Label(LOCTEXT("MoveTabLabel", "Mossa"))
		[
			MoveDetails.ToSharedRef()
		];
}

void FGSTN_TimelineEditorToolkit::RebuildTabContents()
{
	if (!TabManager.IsValid())
	{
		return;
	}
	const TPair<FName, TFunction<TSharedRef<SWidget>()>> Tabs[] = {
		{ ViewportTabId, [this]() { return MakeViewportContent(); } },
		{ TimelineTabId, [this]() { return MakeTimelineContent(); } },
		{ DetailsTabId, [this]() { return MakeDetailsContent(); } },
		{ HitboxesTabId, [this]() { return MakeHitboxesContent(); } },
		{ FrameDataTabId, [this]() { return MakeFrameDataContent(); } },
	};
	for (const TPair<FName, TFunction<TSharedRef<SWidget>()>>& Tab : Tabs)
	{
		if (const TSharedPtr<SDockTab> Live = TabManager->FindExistingLiveTab(FTabId(Tab.Key)))
		{
			Live->SetContent(Tab.Value());
		}
	}
}

// Move mode -----------------------------------------------------------------------------------------------------------------------

void FGSTN_TimelineEditorToolkit::Notify(const FText& Message, bool bSuccess)
{
	UE_LOG(LogGSTNCombatEditor, Display, TEXT("Move editor: %s"), *Message.ToString());
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	FNotificationInfo Info(Message);
	Info.ExpireDuration = bSuccess ? 4.f : 8.f;
	Info.bUseSuccessFailIcons = true;
	if (const TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
}

UGSTN_CombatTimeline* FGSTN_TimelineEditorToolkit::ResolveMoveTimeline(const UGSTN_MoveDefinition& InMove, FName Variant, FName Phase)
{
	const int32 Index = FGSTN_MoveVariantOps::FindVariantIndex(InMove, Variant);
	if (!InMove.Variants.IsValidIndex(Index))
	{
		return nullptr;
	}
	const FGSTN_MoveVariant& Found = InMove.Variants[Index];
	const TSoftObjectPtr<UGSTN_CombatTimeline>* Path = Phase.IsNone() ? &Found.Timeline : Found.Phases.Find(Phase);
	return (Path && !Path->IsNull()) ? Path->LoadSynchronous() : nullptr;
}

TSharedPtr<FGSTN_TimelineEditorToolkit> FGSTN_TimelineEditorToolkit::FindOpenForMove(const UGSTN_MoveDefinition* InMove)
{
	TArray<TWeakPtr<FGSTN_TimelineEditorToolkit>>& Open = GetOpenToolkits();
	Open.RemoveAll([](const TWeakPtr<FGSTN_TimelineEditorToolkit>& Toolkit) { return !Toolkit.IsValid(); });
	for (const TWeakPtr<FGSTN_TimelineEditorToolkit>& Weak : Open)
	{
		const TSharedPtr<FGSTN_TimelineEditorToolkit> Toolkit = Weak.Pin();
		if (Toolkit.IsValid() && Toolkit->Model.IsValid() && InMove && Toolkit->Move.Get() == InMove)
		{
			return Toolkit;
		}
	}
	return nullptr;
}

bool FGSTN_TimelineEditorToolkit::OpenForMove(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UGSTN_MoveDefinition* InMove)
{
	if (!InMove)
	{
		return false;
	}
	if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Open = FindOpenForMove(InMove))
	{
		Open->FocusWindow();
		return false;
	}
	const FGSTN_MoveVariant* Active = InMove->ResolveVariant();
	UGSTN_CombatTimeline* Timeline = Active ? ResolveMoveTimeline(*InMove, Active->Label, NAME_None) : nullptr;
	if (!Timeline)
	{
		return false;
	}
	const FGSTN_TimelineEditContext NewContext = FGSTN_TimelineEditContext::ForAsset(Timeline);
	if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Other = FindOpenFor(Timeline))
	{
		if (Other->Move.IsValid())
		{
			// Two moves sharing one timeline: the other move's editor has it
			Other->FocusWindow();
			Notify(FText::Format(LOCTEXT("TimelineHeldByMove", "{0} is open in the editor of {1}."), FText::FromString(Timeline->GetName()),
				FText::FromString(Other->Move->GetName())), false);
			return false;
		}
		// The same timeline alone: the move editor takes over (the edits are in memory and stay)
		Other->CloseWindow(EAssetEditorCloseReason::AssetEditorHostClosed);
	}
	if (FGSTN_TimelineEditContextRegistry::IsOpen(NewContext))
	{
		return false;
	}
	const TSharedRef<FGSTN_TimelineEditorToolkit> Toolkit = MakeShared<FGSTN_TimelineEditorToolkit>();
	if (Toolkit->InitEditor(Mode, InitToolkitHost, NewContext, InMove))
	{
		return true;
	}
	ensureMsgf(false, TEXT("The move editor refused %s"), *InMove->GetName());
	static TArray<TSharedRef<FGSTN_TimelineEditorToolkit>> Refused;
	Refused.Add(Toolkit);
	return false;
}

UGSTN_MoveDefinition* FGSTN_TimelineEditorToolkit::GetMove() const
{
	return Move.Get();
}

FName FGSTN_TimelineEditorToolkit::GetCurrentVariant() const
{
	return MoveState.IsValid() ? MoveState->Variant : NAME_None;
}

FName FGSTN_TimelineEditorToolkit::GetCurrentPhase() const
{
	return MoveState.IsValid() ? MoveState->Phase : NAME_None;
}

void FGSTN_TimelineEditorToolkit::MakeMoveState()
{
	MoveState = MakeShared<FGSTN_MoveEditorState>();
	MoveState->Move = Move;
	const TWeakPtr<FGSTN_TimelineEditorToolkit> WeakSelf = StaticCastSharedRef<FGSTN_TimelineEditorToolkit>(AsShared());
	MoveState->Select = [WeakSelf](FName Variant, FName Phase)
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->SwitchTimeline(Variant, Phase);
		}
	};
	MoveState->Duplicate = [WeakSelf]()
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->DuplicateCurrentVariant();
		}
	};
	MoveState->MakeActive = [WeakSelf]()
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->MakeCurrentVariantActive();
		}
	};
	MoveState->SetState = [WeakSelf](EGSTN_MoveVariantState State)
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->SetCurrentVariantState(State);
		}
	};
	MoveState->Compare = [WeakSelf](FName Other)
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->CompareWith(Other);
		}
	};
	MoveState->OpenLogic = [WeakSelf]()
	{
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Pinned = WeakSelf.Pin())
		{
			Pinned->OpenLogic();
		}
	};
}

bool FGSTN_TimelineEditorToolkit::SwitchTimeline(FName Variant, FName Phase)
{
	UGSTN_MoveDefinition* MoveAsset = Move.Get();
	if (!MoveAsset || !MoveState.IsValid())
	{
		return false;
	}
	UGSTN_CombatTimeline* Timeline = ResolveMoveTimeline(*MoveAsset, Variant, Phase);
	if (!Timeline)
	{
		Notify(FText::Format(LOCTEXT("SwitchNoTimeline", "The variant {0} has no timeline for {1}."), FText::FromName(Variant),
			Phase.IsNone() ? LOCTEXT("SwitchMain", "the main phase") : FText::FromName(Phase)), false);
		return false;
	}
	if (Timeline != Context.GetTarget())
	{
		const FGSTN_TimelineEditContext NewContext = FGSTN_TimelineEditContext::ForAsset(Timeline);
		if (const TSharedPtr<FGSTN_TimelineEditorToolkit> Other = FindOpenFor(Timeline); Other.IsValid() && Other.Get() != this)
		{
			if (Other->Move.IsValid())
			{
				Other->FocusWindow();
				Notify(FText::Format(LOCTEXT("SwitchHeldByMove", "{0} is open in the editor of {1}."), FText::FromString(Timeline->GetName()),
					FText::FromString(Other->Move->GetName())), false);
				return false;
			}
			Other->CloseWindow(EAssetEditorCloseReason::AssetEditorHostClosed);
		}
		if (FGSTN_TimelineEditContextRegistry::IsOpen(NewContext))
		{
			Notify(FText::Format(LOCTEXT("SwitchHeld", "{0} is held by another editor."), FText::FromString(Timeline->GetName())), false);
			return false;
		}
		UObject* OldTarget = Context.GetTarget();
		DetachContext();
		if (OldTarget)
		{
			RemoveEditingObject(OldTarget);
		}
		if (!AttachContext(NewContext))
		{
			return false;
		}
		AddEditingObject(Timeline);
		RebuildTabContents();
	}
	MoveState->Variant = Variant;
	MoveState->Phase = Phase;
	RefreshReadOnly();
	RefreshFindings();
	if (MoveBar.IsValid())
	{
		MoveBar->Rebuild();
	}
	return true;
}

void FGSTN_TimelineEditorToolkit::RefreshReadOnly()
{
	if (!Model.IsValid())
	{
		return;
	}
	bool bReadOnly = false;
	FText Reason;
	if (const UGSTN_MoveDefinition* MoveAsset = Move.Get())
	{
		const int32 Index = FGSTN_MoveVariantOps::FindVariantIndex(*MoveAsset, MoveState.IsValid() ? MoveState->Variant : NAME_None);
		if (MoveAsset->Variants.IsValidIndex(Index) && FGSTN_MoveVariantOps::IsReadOnly(MoveAsset->Variants[Index]))
		{
			bReadOnly = true;
			Reason = FText::Format(LOCTEXT("ReadOnlyVariant", "La variante {0} è approvata: sola lettura. Duplica variante per lavorarci."), FText::FromName(MoveAsset->Variants[Index].Label));
		}
	}
	else if (!Context.IsInline())
	{
		UGSTN_MoveDefinition* Owner = nullptr;
		FName Label;
		if (FGSTN_MoveVariantOps::IsTimelineApproved(Cast<UGSTN_CombatTimeline>(Context.GetTarget()), &Owner, &Label))
		{
			bReadOnly = true;
			Reason = FText::Format(LOCTEXT("ReadOnlyTimeline", "Questa timeline è della variante approvata {1} di {0}: sola lettura. Apri la mossa e duplica la variante per lavorarci."),
				FText::FromString(Owner ? Owner->GetName() : FString()), FText::FromName(Label));
		}
	}
	const bool bWasReadOnly = Model->IsReadOnly();
	Model->SetReadOnly(bReadOnly, Reason);
	if (bReadOnly && !bWasReadOnly && !Move.IsValid())
	{
		Notify(Reason, false);
	}
}

FName FGSTN_TimelineEditorToolkit::DuplicateCurrentVariant()
{
	UGSTN_MoveDefinition* MoveAsset = Move.Get();
	if (!MoveAsset || !MoveState.IsValid())
	{
		return NAME_None;
	}
	FText Error;
	const FName Label = FGSTN_MoveVariantOps::DuplicateVariant(*MoveAsset, MoveState->Variant, Error);
	if (Label.IsNone())
	{
		Notify(Error, false);
		return NAME_None;
	}
	Notify(FText::Format(LOCTEXT("Duplicated", "Variante {0} creata da {1} (Bozza): le sue timeline sono copie nuove."), FText::FromName(Label), FText::FromName(MoveState->Variant)), true);
	// The new variant's phase of the same name, else its main timeline
	const FName Phase = ResolveMoveTimeline(*MoveAsset, Label, MoveState->Phase) ? MoveState->Phase : NAME_None;
	SwitchTimeline(Label, Phase);
	return Label;
}

bool FGSTN_TimelineEditorToolkit::MakeCurrentVariantActive()
{
	UGSTN_MoveDefinition* MoveAsset = Move.Get();
	if (!MoveAsset || !MoveState.IsValid())
	{
		return false;
	}
	const bool bChanged = FGSTN_MoveVariantOps::MakeActive(*MoveAsset, MoveState->Variant);
	Notify(bChanged ? FText::Format(LOCTEXT("MadeActive", "{0} è la variante attiva: i kit giocano questa."), FText::FromName(MoveState->Variant))
		: FText::Format(LOCTEXT("AlreadyActive", "{0} è già la variante attiva."), FText::FromName(MoveState->Variant)), bChanged);
	if (MoveBar.IsValid())
	{
		MoveBar->Rebuild();
	}
	return bChanged;
}

bool FGSTN_TimelineEditorToolkit::SetCurrentVariantState(EGSTN_MoveVariantState State)
{
	UGSTN_MoveDefinition* MoveAsset = Move.Get();
	if (!MoveAsset || !MoveState.IsValid())
	{
		return false;
	}
	FText Error;
	const bool bChanged = FGSTN_MoveVariantOps::SetState(*MoveAsset, MoveState->Variant, State, Error);
	if (!bChanged && !Error.IsEmpty())
	{
		Notify(Error, false);
	}
	else if (bChanged)
	{
		Notify(FText::Format(LOCTEXT("StateChanged", "{0}: {1}."), FText::FromName(MoveState->Variant), UEnum::GetDisplayValueAsText(State)), true);
	}
	RefreshReadOnly();
	if (MoveBar.IsValid())
	{
		MoveBar->Rebuild();
	}
	return bChanged;
}

void FGSTN_TimelineEditorToolkit::CompareWith(FName Other)
{
	if (!MoveState.IsValid())
	{
		return;
	}
	MoveState->CompareWith = Other;
	if (MoveBar.IsValid())
	{
		MoveBar->Rebuild();
	}
}

bool FGSTN_TimelineEditorToolkit::OpenLogic()
{
	const UGSTN_MoveDefinition* MoveAsset = Move.Get();
	if (!MoveAsset)
	{
		return false;
	}
	FText Message;
	const bool bOpened = FGSTN_MoveVariantOps::OpenLogic(*MoveAsset, Message);
	if (!bOpened)
	{
		Notify(Message, false);
	}
	return bOpened;
}

#undef LOCTEXT_NAMESPACE
