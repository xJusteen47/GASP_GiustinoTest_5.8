// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Timeline/Widgets/SGSTN_TimelineDetails.h"

#include "Hits/GSTN_HitboxTypes.h"
#include "IDetailsView.h"
#include "IStructureDetailsView.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Styling/AppStyle.h"
#include "Timeline/GSTN_HitboxKeyedAccess.h"
#include "Timeline/GSTN_HitboxOutline.h"
#include "Timeline/GSTN_TimelineSelectionProxy.h"
#include "Timeline/GSTN_TimelineTrackEditor.h"
#include "Timeline/GSTN_TimelineTypes.h"
#include "Timeline/Widgets/GSTN_TimelineWidgetCommon.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GSTNCombatEditor"

int32 SGSTN_TimelineDetails::ResolveShownTrack(const TArray<FGSTN_Selection>& Selection)
{
	int32 Shown = INDEX_NONE;
	for (const FGSTN_Selection& Item : Selection)
	{
		if (Shown != INDEX_NONE && Shown != Item.TrackIndex)
		{
			return INDEX_NONE;
		}
		Shown = Item.TrackIndex;
	}
	return Shown;
}

bool SGSTN_TimelineDetails::IsAttackOnlyPropertyForHurtbox(FName PropertyName)
{
	return PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, bOverrideStrike)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, StrikeKind)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, HardSurfaceBehaviour)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, SweepDeflection)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, bHasRicochetResponse)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, RicochetResponse)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, HitGroup)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, MaxTargetsPerGroup)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, RehitIntervalFrames)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, bSweepBetweenFrames)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Data)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, RelationshipVariants)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, ReachAxis)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, bScaleExtentWithReach)
		|| PropertyName == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Zone);
}

void SGSTN_TimelineDetails::Construct(const FArguments& InArgs)
{
	Model = InArgs._Model;
	check(Model.IsValid());

	Proxy.Reset(NewObject<UGSTN_TimelineSelectionProxy>(GetTransientPackage()));

	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	View = MakeView(PropertyEditor);
	HitboxView = MakeView(PropertyEditor);
	KeyView = MakeView(PropertyEditor);

	// The group's view hides its Hitboxes array while one hitbox has views of its own, and Hurtbox tracks hide attack-only fields
	View->GetDetailsView()->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([this](const FPropertyAndParent& PropertyAndParent)
	{
		if (!PropertyAndParent.ParentProperties.IsEmpty())
		{
			return true;
		}
		const FName Name = PropertyAndParent.Property.GetFName();
		if (Proxy->GetFocusedSpec() != nullptr && Name == GET_MEMBER_NAME_CHECKED(FGSTN_TimelineTrack_Hitbox, Hitboxes))
		{
			return false;
		}
		if (Proxy->GetTrackStruct() == FGSTN_TimelineTrack_Hurtbox::StaticStruct() && IsAttackOnlyPropertyForHurtbox(Name))
		{
			return false;
		}
		return true;
	}));
	HitboxView->GetDetailsView()->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([this](const FPropertyAndParent& PropertyAndParent)
	{
		if (!PropertyAndParent.ParentProperties.IsEmpty())
		{
			return true;
		}
		const FName Name = PropertyAndParent.Property.GetFName();
		if (Name == GET_MEMBER_NAME_CHECKED(FGSTN_HitboxSpec, Keys))
		{
			return false;
		}
		if (Proxy->GetTrackStruct() == FGSTN_TimelineTrack_Hurtbox::StaticStruct() && IsAttackOnlyPropertyForHurtbox(Name))
		{
			return false;
		}
		return true;
	}));

	const auto HitboxAvailable = [this]() { return Proxy->GetFocusedSpec() != nullptr; };
	const auto KeyAvailable = [this]()
	{
		const FGSTN_HitboxSpec* Spec = Proxy->GetFocusedSpec();
		return Spec != nullptr && Spec->Keys.IsValidIndex(Proxy->GetFocusKey());
	};
	const auto MakeTabButton = [this](int32 TabIndex, FText Label, FName Icon, TFunction<bool()> IsTabEnabled)
	{
		return SNew(SCheckBox)
			.Style(FAppStyle::Get(), "DetailsView.SectionButton")
			.IsEnabled_Lambda([IsTabEnabled]() { return IsTabEnabled(); })
			.IsChecked_Lambda([this, TabIndex]() { return ActiveTab == TabIndex ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this, TabIndex](ECheckBoxState NewState)
			{
				if (NewState == ECheckBoxState::Checked)
				{
					ActiveTab = TabIndex;
				}
			})
			.Padding(FMargin(8.f, 4.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 4.f, 0.f))
				[
					SNew(SImage).Image(FAppStyle::Get().GetBrush(Icon)).ColorAndOpacity(FSlateColor::UseForeground())
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(FAppStyle::GetFontStyle("SmallFont")).Text(MoveTemp(Label))
				]
			];
	};

	ChildSlot
	[
		SNew(SVerticalBox)

		// Which track this is, and what it says (the same words as its bar)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::Get().GetBrush("Brushes.Panel"))
			.Padding(FMargin(8.f, 4.f))
			.Visibility_Lambda([this]() { return Proxy->IsBound() ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				SNew(STextBlock)
				.Text_Lambda([this]() -> FText
				{
					const UScriptStruct* Struct = Proxy->GetTrackStruct();
					const FGSTN_TimelineTrack* Track = Proxy->GetTrackCopy();
					if (Struct == nullptr || Track == nullptr)
					{
						return FText::GetEmpty();
					}
					const TSharedRef<const IGSTN_TrackEditor> Editor = FGSTN_TrackEditorRegistry::Get().FindOrGeneric(Struct);
					return FText::Format(LOCTEXT("DetailsHeader", "{0}: {1}"), Editor->GetDisplayName(), Editor->GetRowLabel(*Track));
				})
			]
		]

		// Horizontal tab bar for Track / Group | Hitbox | Key
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::Get().GetBrush("DetailsView.CategoryTop"))
			.Padding(FMargin(4.f, 2.f))
			.Visibility_Lambda([this]() { return Proxy->IsBound() ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.f, 0.f))
				[
					MakeTabButton(0, LOCTEXT("DetailsTabGroup", "Track / Group"), "Icons.FolderOpen", []() { return true; })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.f, 0.f))
				[
					MakeTabButton(1, LOCTEXT("DetailsTabHitbox", "Hitbox"), "Icons.Target", HitboxAvailable)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.f, 0.f))
				[
					MakeTabButton(2, LOCTEXT("DetailsTabKey", "Key"), "Icons.Edit", KeyAvailable)
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).HAlign(HAlign_Right).Padding(FMargin(6.f, 0.f))
				[
					SNew(STextBlock)
					.Font(FAppStyle::GetFontStyle("SmallFont"))
					.ColorAndOpacity(FSlateColor(GSTNTimelineWidgets::TextColorDim()))
					.Text_Lambda([this]() -> FText
					{
						const FGSTN_CombatTimelineData* Data = Model.IsValid() ? Model->GetData() : nullptr;
						const FGSTN_HitboxSpec* Spec = Proxy->GetFocusedSpec();
						const FGSTN_TimelineTrack* Track = Proxy->GetTrackCopy();
						if (ActiveTab == 2 && Spec != nullptr && Track != nullptr && Spec->Keys.IsValidIndex(Proxy->GetFocusKey()))
						{
							const int32 Relative = Spec->Keys[Proxy->GetFocusKey()].Frame;
							return FText::Format(LOCTEXT("DetailsKeySummary", "Key {0}/{1} · F{2}"),
								FText::AsNumber(Proxy->GetFocusKey() + 1), FText::AsNumber(Spec->Keys.Num()), FText::AsNumber(Track->StartFrame + Relative));
						}
						if (ActiveTab == 1 && Data != nullptr && Spec != nullptr)
						{
							return GSTNHitboxOutline::GetName(*Data, FGSTN_HitboxOutlineItem(Proxy->GetTrackIndex(), Proxy->GetFocusSpec()));
						}
						return FText::GetEmpty();
					})
				]
			]
		]

		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(FMargin(8.f, 8.f))
			[
				SNew(STextBlock)
				.Visibility_Lambda([this]() { return Proxy->IsBound() ? EVisibility::Collapsed : EVisibility::Visible; })
				.ColorAndOpacity(FSlateColor(GSTNTimelineWidgets::TextColorDim()))
				.AutoWrapText(true)
				.Text_Lambda([this]() -> FText
				{
					return Model->GetSelection().IsEmpty()
						? LOCTEXT("DetailsNothingSelected", "Select a track to edit its properties.")
						: LOCTEXT("DetailsSeveralSelected", "Select a single track to edit its properties.");
				})
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.f)
			[
				SNew(SWidgetSwitcher)
				.Visibility_Lambda([this]() { return Proxy->IsBound() ? EVisibility::Visible : EVisibility::Collapsed; })
				.WidgetIndex_Lambda([this]() { return FMath::Clamp(ActiveTab, 0, 2); })
				+ SWidgetSwitcher::Slot()
				[
					View->GetWidget().ToSharedRef()
				]
				+ SWidgetSwitcher::Slot()
				[
					HitboxView->GetWidget().ToSharedRef()
				]
				+ SWidgetSwitcher::Slot()
				[
					KeyView->GetWidget().ToSharedRef()
				]
			]
		]
	];

	DataHandle = Model->OnDataChanged.AddSP(this, &SGSTN_TimelineDetails::Refresh);
	SelectionHandle = Model->OnSelectionChanged.AddSP(this, &SGSTN_TimelineDetails::Refresh);
	Refresh();
}

SGSTN_TimelineDetails::~SGSTN_TimelineDetails()
{
	if (Model.IsValid())
	{
		Model->OnDataChanged.Remove(DataHandle);
		Model->OnSelectionChanged.Remove(SelectionHandle);
	}
	if (Proxy.IsValid())
	{
		// Closes a drag an interactive edit left open
		Proxy->Unbind();
	}
}

TSharedRef<IStructureDetailsView> SGSTN_TimelineDetails::MakeView(FPropertyEditorModule& PropertyEditor)
{
	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bAllowSearch = true;
	DetailsArgs.bHideSelectionTip = true;
	DetailsArgs.bUpdatesFromSelection = false;
	DetailsArgs.bLockable = false;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	TSharedRef<IStructureDetailsView> NewView = PropertyEditor.CreateStructureDetailView(DetailsArgs, FStructureDetailsViewArgs(), nullptr);
	NewView->GetOnFinishedChangingPropertiesDelegate().AddSP(this, &SGSTN_TimelineDetails::HandleFinishedChanging);
	return NewView;
}

void SGSTN_TimelineDetails::ResolveFocus(int32 TrackIndex, int32& OutSpec, int32& OutKey) const
{
	OutSpec = INDEX_NONE;
	OutKey = INDEX_NONE;
	const FGSTN_CombatTimelineData* Data = Model->GetData();
	const FGSTN_TimelineTrack_Hitbox* Hitbox = Data != nullptr ? Data->GetHitboxTrack(TrackIndex) : nullptr;
	if (Hitbox == nullptr)
	{
		return;
	}
	for (const FGSTN_Selection& Item : Model->GetSelection())
	{
		if (Item.TrackIndex == TrackIndex && Item.IsKey() && FGSTN_HitboxKeyedAccess::Locate(*Hitbox, Item.KeyIndex, OutSpec, OutKey))
		{
			return;
		}
	}
}

void SGSTN_TimelineDetails::Refresh()
{
	const int32 Wanted = ResolveShownTrack(Model->GetSelection());
	if (Wanted == INDEX_NONE)
	{
		if (Proxy->IsBound())
		{
			Proxy->Unbind();
			ShowProxy();
		}
		return;
	}

	int32 WantedSpec = INDEX_NONE;
	int32 WantedKey = INDEX_NONE;
	ResolveFocus(Wanted, WantedSpec, WantedKey);

	if (!Proxy->IsBound() || Proxy->GetTrackIndex() != Wanted)
	{
		Proxy->Bind(Model, Wanted);
		Proxy->SetFocus(WantedSpec, WantedKey);
		ShowProxy();
	}
	else if (Proxy->Pull() || Proxy->GetFocusSpec() != WantedSpec || Proxy->GetFocusKey() != WantedKey)
	{
		Proxy->SetFocus(WantedSpec, WantedKey);
		ShowProxy();
	}
}

void SGSTN_TimelineDetails::HandleFinishedChanging(const FPropertyChangedEvent& Event)
{
	// The change is written to the track by the model; the data-changed broadcast that follows finds the copy equal and leaves the view alone
	Proxy->Commit(Event.ChangeType);
}

void SGSTN_TimelineDetails::ShowProxy()
{
	const int32 Spec = Proxy->GetFocusSpec();
	const int32 Key = Proxy->GetFocusKey();
	if (!Proxy->IsBound() || Spec == INDEX_NONE)
	{
		ActiveTab = 0;
	}
	else if (Spec != LastFocusedSpec && ActiveTab == 0)
	{
		ActiveTab = 1;
	}
	else if (ActiveTab == 2 && Key == INDEX_NONE)
	{
		ActiveTab = 1;
	}
	LastFocusedSpec = Spec;
	LastFocusedKey = Key;

	// The hitbox and key views point into the copy, so they are re-pointed whenever the copy is
	View->SetStructureData(Proxy->MakeStructData());
	HitboxView->SetStructureData(Proxy->MakeSpecStructData());
	KeyView->SetStructureData(Proxy->MakeKeyStructData());
	// The group's view hides or shows its Hitboxes array with the focus and hides attack-only fields on Hurtbox tracks
	View->GetDetailsView()->ForceRefresh();
	HitboxView->GetDetailsView()->ForceRefresh();
}

#undef LOCTEXT_NAMESPACE
