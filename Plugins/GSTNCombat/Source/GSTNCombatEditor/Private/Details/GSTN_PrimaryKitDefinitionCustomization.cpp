// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Details/GSTN_PrimaryKitDefinitionCustomization.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Editor.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Input/SHyperlink.h"
#include "Details/GSTN_KitMoveMap.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "PropertyHandle.h"
#include "Styling/AppStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GSTNKitMoveMap"

namespace GSTNKitMoveMapUI
{
	static FSlateColor StatusColor(EGSTN_MoveMapStatus Status)
	{
		switch (Status)
		{
		case EGSTN_MoveMapStatus::Conflict: return FSlateColor(FLinearColor(0.95f, 0.30f, 0.25f));
		case EGSTN_MoveMapStatus::NoAbility:
		case EGSTN_MoveMapStatus::Unbound: return FSlateColor(FLinearColor(0.95f, 0.75f, 0.25f));
		case EGSTN_MoveMapStatus::Shadowed: return FSlateColor(FLinearColor(0.55f, 0.55f, 0.55f));
		default: return FSlateColor::UseForeground();
		}
	}

	static void AddCell(SGridPanel& Grid, int32 Column, int32 Row, const FText& Text, const FSlateColor& Color, bool bHeader = false)
	{
		Grid.AddSlot(Column, Row)
		.Padding(FMargin(4.f, 1.f))
		[
			SNew(STextBlock)
			.Text(Text)
			.ColorAndOpacity(Color)
			.Font(bHeader ? IDetailLayoutBuilder::GetDetailFontBold() : IDetailLayoutBuilder::GetDetailFont())
		];
	}

	/** The Mossa cell of a binding that names a move asset: a link that opens the move editor (move-as-asset phase 3) */
	static void AddMoveLink(SGridPanel& Grid, int32 Column, int32 Row, const FText& Text, const FSoftObjectPath& Move)
	{
		Grid.AddSlot(Column, Row)
		.Padding(FMargin(4.f, 1.f))
		[
			SNew(SHyperlink)
			.Text(Text)
			.ToolTipText(LOCTEXT("OpenMoveTip", "Apre la mossa nel suo editor (varianti, fasi, timeline)"))
			.OnNavigate_Lambda([Move]()
			{
				if (GEditor)
				{
					GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Move);
				}
			})
		];
	}
}

TSharedRef<IDetailCustomization> FGSTN_PrimaryKitDefinitionCustomization::MakeInstance()
{
	return MakeShared<FGSTN_PrimaryKitDefinitionCustomization>();
}

void FGSTN_PrimaryKitDefinitionCustomization::CustomizeDetails(const TSharedPtr<IDetailLayoutBuilder>& DetailBuilder)
{
	WeakBuilder = DetailBuilder;
	CustomizeDetails(*DetailBuilder);
}

void FGSTN_PrimaryKitDefinitionCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	using namespace GSTNKitMoveMapUI;
	TArray<TWeakObjectPtr<UObject>> Objects;
	DetailBuilder.GetObjectsBeingCustomized(Objects);
	const UGSTN_PrimaryKitDefinition* Kit = Objects.Num() == 1 ? Cast<UGSTN_PrimaryKitDefinition>(Objects[0].Get()) : nullptr;
	if (!Kit)
	{
		return;
	}

	// The table follows the data it shows
	const FSimpleDelegate Refresh = FSimpleDelegate::CreateLambda([Weak = WeakBuilder]()
	{
		if (const TSharedPtr<IDetailLayoutBuilder> Builder = Weak.Pin())
		{
			Builder->ForceRefreshDetails();
		}
	});
	for (const FName Name : { GET_MEMBER_NAME_CHECKED(UGSTN_PrimaryKitDefinition, KitBindings), GET_MEMBER_NAME_CHECKED(UGSTN_PrimaryKitDefinition, PrimaryWeapon),
		GET_MEMBER_NAME_CHECKED(UGSTN_PrimaryKitDefinition, CommandSet) })
	{
		const TSharedRef<IPropertyHandle> Handle = DetailBuilder.GetProperty(Name);
		Handle->SetOnPropertyValueChanged(Refresh);
		Handle->SetOnChildPropertyValueChanged(Refresh);
	}

	const TArray<FGSTN_MoveMapRow> Rows = FGSTN_KitMoveMap::Read(*Kit);
	TSharedRef<SGridPanel> Grid = SNew(SGridPanel);
	const FSlateColor Header = FSlateColor::UseSubduedForeground();
	AddCell(*Grid, 0, 0, LOCTEXT("ColCommand", "Comando"), Header, true);
	AddCell(*Grid, 1, 0, LOCTEXT("ColContext", "Ground/Air"), Header, true);
	AddCell(*Grid, 2, 0, LOCTEXT("ColMove", "Mossa"), Header, true);
	AddCell(*Grid, 3, 0, LOCTEXT("ColAbility", "Ability"), Header, true);
	AddCell(*Grid, 4, 0, LOCTEXT("ColSource", "Sorgente"), Header, true);
	AddCell(*Grid, 5, 0, LOCTEXT("ColStatus", "Note"), Header, true);
	int32 Problems = 0;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FGSTN_MoveMapRow& Row = Rows[Index];
		const FSlateColor Color = StatusColor(Row.Status);
		const int32 Line = Index + 1;
		AddCell(*Grid, 0, Line, FText::FromString(Row.Command.ToString().Replace(TEXT("Command."), TEXT(""))), Color);
		AddCell(*Grid, 1, Line, FText::FromString(Row.Context), Color);
		if (Row.MovePath.IsValid())
		{
			AddMoveLink(*Grid, 2, Line, FText::FromString(Row.Move), Row.MovePath);
		}
		else
		{
			AddCell(*Grid, 2, Line, FText::FromString(Row.Move.IsEmpty() ? FString(TEXT("-")) : Row.Move), Color);
		}
		AddCell(*Grid, 3, Line, FText::FromString(Row.Ability.IsEmpty() ? FString(TEXT("-")) : Row.Ability), Color);
		AddCell(*Grid, 4, Line, FText::FromString(Row.Source), Color);
		AddCell(*Grid, 5, Line, FGSTN_KitMoveMap::StatusText(Row.Status), Color);
		Problems += Row.Status == EGSTN_MoveMapStatus::Conflict || Row.Status == EGSTN_MoveMapStatus::NoAbility ? 1 : 0;
	}

	IDetailCategoryBuilder& Category = DetailBuilder.EditCategory(TEXT("MoveMap"), LOCTEXT("MoveMapCategory", "Mappa Mosse"), ECategoryPriority::Important);
	Category.AddCustomRow(LOCTEXT("MoveMapRow", "Mappa Mosse"))
	.WholeRowContent()
	[
		SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		.Padding(4.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(4.f, 2.f)
			[
				SNew(STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.Text(FText::Format(LOCTEXT("MoveMapSummary", "{0} righe, {1} da sistemare (rosso = conflitto, giallo = slot vuoto o senza abilità, grigio = coperta dal kit)"),
					FText::AsNumber(Rows.Num()), FText::AsNumber(Problems)))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				Grid
			]
		]
	];
}

#undef LOCTEXT_NAMESPACE
