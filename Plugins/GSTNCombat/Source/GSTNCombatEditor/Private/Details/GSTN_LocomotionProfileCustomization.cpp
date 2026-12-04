// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Details/GSTN_LocomotionProfileCustomization.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailPropertyRow.h"
#include "Kits/GSTN_LocomotionProfile.h"
#include "Movement/GSTN_RunStageTypes.h"
#include "PropertyHandle.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GSTNCombatEditor"

EGSTN_LocomotionProfileTab FGSTN_LocomotionProfileCustomization::ActiveTab = EGSTN_LocomotionProfileTab::RunStages;

namespace GSTNLocomotionProfileUi
{
	struct FTabSpec
	{
		EGSTN_LocomotionProfileTab Tab;
		const TCHAR* Label;
	};

	const FTabSpec GTabSpecs[] = {
		{ EGSTN_LocomotionProfileTab::RunStages, TEXT("Run Stages") },
		{ EGSTN_LocomotionProfileTab::WalkAndSkid, TEXT("Walk & Skid") },
		{ EGSTN_LocomotionProfileTab::JumpAndAir, TEXT("Jump & Air") },
		{ EGSTN_LocomotionProfileTab::Wall, TEXT("Wall") },
		{ EGSTN_LocomotionProfileTab::BindingsAndLegacy, TEXT("Bindings / Legacy") },
		{ EGSTN_LocomotionProfileTab::All, TEXT("All") },
	};

	FName RootCategoryOf(FName CategoryName)
	{
		FString Name = CategoryName.ToString();
		int32 PipeIndex = INDEX_NONE;
		if (Name.FindChar(TEXT('|'), PipeIndex))
		{
			Name.LeftInline(PipeIndex);
		}
		return FName(*Name.TrimStartAndEnd());
	}

	TSharedRef<SWidget> MakeHeaderCell(const FText& Text, float MinWidth = 72.f)
	{
		return SNew(SBox)
			.MinDesiredWidth(MinWidth)
			.Padding(FMargin(4.f, 2.f))
			[
				SNew(STextBlock)
				.Text(Text)
				.Font(FAppStyle::GetFontStyle("BoldFont"))
			];
	}

	void AddSummaryCell(SGridPanel& Grid, int32 Column, int32 Row, const TSharedPtr<IPropertyHandle>& StageHandle, FName ChildName, float MinWidth = 72.f)
	{
		const TSharedPtr<IPropertyHandle> Field = StageHandle.IsValid() ? StageHandle->GetChildHandle(ChildName) : nullptr;
		TSharedRef<SWidget> Widget = Field.IsValid() && Field->IsValidHandle()
			? Field->CreatePropertyValueWidget()
			: SNullWidget::NullWidget;
		Grid.AddSlot(Column, Row)
			.Padding(FMargin(3.f, 2.f))
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.MinDesiredWidth(MinWidth)
				[
					Widget
				]
			];
	}
}

TSharedRef<IDetailCustomization> FGSTN_LocomotionProfileCustomization::MakeInstance()
{
	return MakeShared<FGSTN_LocomotionProfileCustomization>();
}

bool FGSTN_LocomotionProfileCustomization::CategoryBelongsToTab(FName CategoryName, EGSTN_LocomotionProfileTab Tab)
{
	if (Tab == EGSTN_LocomotionProfileTab::All)
	{
		return true;
	}
	const FName Root = GSTNLocomotionProfileUi::RootCategoryOf(CategoryName);
	switch (Tab)
	{
	case EGSTN_LocomotionProfileTab::RunStages:
		return Root == TEXT("RunStages") || Root == TEXT("Run Stage") || Root == TEXT("Run Stages");
	case EGSTN_LocomotionProfileTab::WalkAndSkid:
		return Root == TEXT("Walk") || Root == TEXT("Skid");
	case EGSTN_LocomotionProfileTab::JumpAndAir:
		return Root == TEXT("Jump") || Root == TEXT("Air");
	case EGSTN_LocomotionProfileTab::Wall:
		return Root == TEXT("Wall");
	case EGSTN_LocomotionProfileTab::BindingsAndLegacy:
		return Root == TEXT("ModeBindings") || Root == TEXT("Legacy") || Root == TEXT("Locomotion");
	default:
		return true;
	}
}

void FGSTN_LocomotionProfileCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	using namespace GSTNLocomotionProfileUi;

	// Build tab bar at the very top (highest sort order so it sits above every category)
	IDetailCategoryBuilder& HeaderCategory = DetailBuilder.EditCategory(TEXT("LocomotionTabs"), LOCTEXT("LocomotionTabsCat", "Profile Sections"), ECategoryPriority::Important);
	HeaderCategory.SetSortOrder(-100);

	TSharedRef<SHorizontalBox> TabBar = SNew(SHorizontalBox);
	IDetailLayoutBuilder* RawBuilder = &DetailBuilder;
	for (const FTabSpec& Spec : GTabSpecs)
	{
		const EGSTN_LocomotionProfileTab TabValue = Spec.Tab;
		TabBar->AddSlot()
			.AutoWidth()
			.Padding(FMargin(2.f, 2.f))
			[
				SNew(SCheckBox)
				.Style(FAppStyle::Get(), "DetailsView.SectionButton")
				.IsChecked_Lambda([TabValue]() { return ActiveTab == TabValue ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([RawBuilder, TabValue](ECheckBoxState NewState)
				{
					if (NewState == ECheckBoxState::Checked && ActiveTab != TabValue)
					{
						ActiveTab = TabValue;
						RawBuilder->ForceRefreshDetails();
					}
				})
				.Padding(FMargin(8.f, 4.f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(Spec.Label))
					.Font(FAppStyle::GetFontStyle("SmallFont"))
				]
			];
	}

	HeaderCategory.AddCustomRow(LOCTEXT("LocomotionTabsRow", "Sections"))
		.WholeRowContent()
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
			.Padding(FMargin(4.f, 2.f))
			[
				TabBar
			]
		];

	// Hide categories outside the active tab
	TArray<FName> AllCategories;
	DetailBuilder.GetCategoryNames(AllCategories);
	for (const FName Cat : AllCategories)
	{
		if (Cat == TEXT("LocomotionTabs"))
		{
			continue;
		}
		if (!CategoryBelongsToTab(Cat, ActiveTab))
		{
			DetailBuilder.HideCategory(Cat);
		}
	}

	if (!CategoryBelongsToTab(TEXT("RunStages"), ActiveTab))
	{
		return;
	}

	// StageCount & Stages[6] cleanup + compact summary table
	const TSharedRef<IPropertyHandle> StageCountHandle = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UGSTN_LocomotionProfile, StageCount));
	const TSharedRef<IPropertyHandle> StagesHandle = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UGSTN_LocomotionProfile, Stages));

	int32 StageCount = 0;
	if (StageCountHandle->IsValidHandle())
	{
		StageCountHandle->GetValue(StageCount);
		StageCountHandle->SetOnPropertyValueChanged(FSimpleDelegate::CreateLambda([RawBuilder]()
		{
			RawBuilder->ForceRefreshDetails();
		}));
	}
	StageCount = FMath::Clamp(StageCount, 0, UGSTN_LocomotionProfile::MaxRunStages);

	IDetailCategoryBuilder& RunStagesCat = DetailBuilder.EditCategory(TEXT("RunStages"));

	// Compact summary grid for active stages (1..StageCount)
	if (StageCount > 0 && StagesHandle->IsValidHandle())
	{
		TSharedRef<SGridPanel> Grid = SNew(SGridPanel);
		Grid->AddSlot(0, 0).Padding(FMargin(4.f, 2.f))[MakeHeaderCell(LOCTEXT("StageCol", "Stage"), 48.f)];
		Grid->AddSlot(1, 0)[MakeHeaderCell(LOCTEXT("SpeedCol", "MaxSpeed"))];
		Grid->AddSlot(2, 0)[MakeHeaderCell(LOCTEXT("AccelCol", "Accel"))];
		Grid->AddSlot(3, 0)[MakeHeaderCell(LOCTEXT("TurnCol", "Turn"))];
		Grid->AddSlot(4, 0)[MakeHeaderCell(LOCTEXT("BrakeCol", "Brake"))];
		Grid->AddSlot(5, 0)[MakeHeaderCell(LOCTEXT("FramesCol", "Frames->Next"))];
		Grid->AddSlot(6, 0)[MakeHeaderCell(LOCTEXT("AirScaleCol", "AirScale"))];

		for (int32 Index = 0; Index < StageCount; ++Index)
		{
			const TSharedPtr<IPropertyHandle> StageElem = StagesHandle->GetChildHandle(Index);
			const int32 Row = Index + 1;
			Grid->AddSlot(0, Row)
				.Padding(FMargin(4.f, 2.f))
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("StageNumLabel", "Stage {0}"), FText::AsNumber(Index + 1)))
					.Font(FAppStyle::GetFontStyle("SmallFont"))
				];
			AddSummaryCell(*Grid, 1, Row, StageElem, GET_MEMBER_NAME_CHECKED(FGSTN_RunStage, MaxSpeed));
			AddSummaryCell(*Grid, 2, Row, StageElem, GET_MEMBER_NAME_CHECKED(FGSTN_RunStage, Acceleration));
			AddSummaryCell(*Grid, 3, Row, StageElem, GET_MEMBER_NAME_CHECKED(FGSTN_RunStage, TurningStrength));
			AddSummaryCell(*Grid, 4, Row, StageElem, GET_MEMBER_NAME_CHECKED(FGSTN_RunStage, ReleaseBrake));
			AddSummaryCell(*Grid, 5, Row, StageElem, GET_MEMBER_NAME_CHECKED(FGSTN_RunStage, FramesToNextStage));
			AddSummaryCell(*Grid, 6, Row, StageElem, GET_MEMBER_NAME_CHECKED(FGSTN_RunStage, AirControlScale));
		}

		RunStagesCat.AddCustomRow(LOCTEXT("StagesSummaryRow", "Stages Summary"))
			.WholeRowContent()
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("DetailsView.CategoryTop"))
				.Padding(FMargin(6.f, 4.f))
				[
					Grid
				]
			];
	}

	// Hide unused Stages[i >= StageCount] slots while preserving native property handles on Stages[0..StageCount-1]
	if (StagesHandle->IsValidHandle())
	{
		DetailBuilder.HideProperty(StagesHandle);
		uint32 NumSlots = 0;
		StagesHandle->GetNumChildren(NumSlots);
		const int32 ClampedSlots = FMath::Min<int32>(static_cast<int32>(NumSlots), StageCount);
		for (int32 Index = 0; Index < ClampedSlots; ++Index)
		{
			if (const TSharedPtr<IPropertyHandle> Elem = StagesHandle->GetChildHandle(Index))
			{
				IDetailPropertyRow& PropRow = RunStagesCat.AddProperty(Elem);
				PropRow.DisplayName(FText::Format(LOCTEXT("StageSlotName", "Stage {0}"), FText::AsNumber(Index + 1)));
				PropRow.ShouldAutoExpand(false);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
