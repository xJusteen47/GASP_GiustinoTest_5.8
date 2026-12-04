// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Timeline/Widgets/SGSTN_MoveVariantBar.h"

#include "Containers/Ticker.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Misc/TransactionObjectEvent.h"
#include "UObject/UnrealType.h"
#include "Rendering/DrawElements.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GSTNMoveVariantBar"

namespace GSTNMoveVariantBarPrivate
{
	constexpr float LabelWidth = 64.f;
	constexpr float RowHeight = 18.f;
	constexpr float RowGap = 6.f;

	const FLinearColor StartupColor(0.25f, 0.45f, 0.75f);
	const FLinearColor ActiveColor(0.85f, 0.2f, 0.2f);
	const FLinearColor RecoveryColor(0.35f, 0.3f, 0.45f);
	const FLinearColor ActionableColor(0.2f, 0.6f, 0.3f);

	FText StateText(EGSTN_MoveVariantState State)
	{
		return UEnum::GetDisplayValueAsText(State);
	}
}

// ---------------------------------------------------------------------------------------------------------------------------------

void SGSTN_VariantCompare::Construct(const FArguments& InArgs)
{
}

void SGSTN_VariantCompare::SetRows(const FGSTN_VariantFrameData& InTop, const FGSTN_VariantFrameData& InBottom)
{
	Rows[0] = InTop;
	Rows[1] = InBottom;
	Invalidate(EInvalidateWidgetReason::Paint);
}

FText SGSTN_VariantCompare::DescribeRow(const FGSTN_VariantFrameData& Row)
{
	if (!Row.bHasTimeline)
	{
		return FText::Format(LOCTEXT("CompareNoTimeline", "{0}: nessuna timeline"), FText::FromName(Row.Label));
	}
	if (!Row.bHasActive)
	{
		return FText::Format(LOCTEXT("CompareNoHit", "{0}: nessun hitbox | FAF {1} | Tot {2}"), FText::FromName(Row.Label), FText::AsNumber(Row.FirstActionable),
			FText::AsNumber(Row.Total));
	}
	return FText::Format(LOCTEXT("CompareRow", "{0}: Startup {1} | Attivi {2} | Recovery {3} | FAF {4} | Tot {5}"), FText::FromName(Row.Label),
		FText::AsNumber(Row.Startup), FText::AsNumber(Row.Active), FText::AsNumber(Row.Recovery), FText::AsNumber(Row.FirstActionable), FText::AsNumber(Row.Total));
}

FVector2D SGSTN_VariantCompare::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	using namespace GSTNMoveVariantBarPrivate;
	return FVector2D(400.f, 2.f * (RowHeight + 14.f) + RowGap);
}

int32 SGSTN_VariantCompare::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace GSTNMoveVariantBarPrivate;
	const FSlateBrush* White = FAppStyle::GetBrush("WhiteBrush");
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 8);
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const float BarWidth = FMath::Max(Size.X - LabelWidth - 4.f, 10.f);
	int32 Frames = 1;
	for (const FGSTN_VariantFrameData& Row : Rows)
	{
		Frames = FMath::Max(Frames, FMath::Max(Row.Total, Row.FirstActionable));
	}
	const float PerFrame = BarWidth / Frames;

	auto Box = [&](float X, float Y, float W, float H, const FLinearColor& Color, int32 Layer)
	{
		if (W <= 0.f)
		{
			return;
		}
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))), White,
			ESlateDrawEffect::None, Color);
	};
	auto Text = [&](float X, float Y, const FText& InText, const FLinearColor& Color, int32 Layer)
	{
		FSlateDrawElement::MakeText(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(Size.X - X, 14.f), FSlateLayoutTransform(FVector2f(X, Y))),
			InText, Font, ESlateDrawEffect::None, Color);
	};

	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FGSTN_VariantFrameData& Row = Rows[Index];
		const float Top = Index * (RowHeight + 14.f + RowGap);
		Text(0.f, Top + 2.f, FText::FromName(Row.Label), FGSTN_MoveVariantOps::StateColor(Row.State), LayerId + 1);
		const float X0 = LabelWidth;
		Box(X0, Top, BarWidth, RowHeight, FLinearColor(0.05f, 0.05f, 0.05f), LayerId);
		if (Row.bHasTimeline)
		{
			const int32 FirstActive = Row.ActiveRanges.IsEmpty() ? Row.FirstActionable : Row.ActiveRanges[0].X;
			Box(X0, Top, FirstActive * PerFrame, RowHeight, Row.bHasActive ? StartupColor : RecoveryColor, LayerId + 1);
			const int32 LastActiveEnd = Row.ActiveRanges.IsEmpty() ? FirstActive : Row.ActiveRanges.Last().Y;
			Box(X0 + LastActiveEnd * PerFrame, Top, FMath::Max(Row.FirstActionable - LastActiveEnd, 0) * PerFrame, RowHeight, RecoveryColor, LayerId + 1);
			for (const FIntPoint& Range : Row.ActiveRanges)
			{
				Box(X0 + Range.X * PerFrame, Top, (Range.Y - Range.X) * PerFrame, RowHeight, ActiveColor, LayerId + 2);
			}
			Box(X0 + Row.FirstActionable * PerFrame, Top, FMath::Max(Row.Total - Row.FirstActionable, 0) * PerFrame, RowHeight, ActionableColor, LayerId + 1);
			// The FAF line, the number the two rows are compared by first
			Box(X0 + Row.FirstActionable * PerFrame - 1.f, Top - 2.f, 2.f, RowHeight + 4.f, FLinearColor::White, LayerId + 3);
		}
		Text(X0, Top + RowHeight, DescribeRow(Row), FLinearColor(0.8f, 0.8f, 0.8f), LayerId + 1);
	}
	return LayerId + 4;
}

// ---------------------------------------------------------------------------------------------------------------------------------

void SGSTN_MoveVariantBar::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		.Padding(FMargin(6.f, 4.f))
		[
			SAssignNew(Root, SVerticalBox)
		]
	];
	PropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(this, &SGSTN_MoveVariantBar::HandleObjectPropertyChanged);
	TransactedHandle = FCoreUObjectDelegates::OnObjectTransacted.AddSP(this, &SGSTN_MoveVariantBar::HandleObjectTransacted);
	Rebuild();
}

SGSTN_MoveVariantBar::~SGSTN_MoveVariantBar()
{
	FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChangedHandle);
	FCoreUObjectDelegates::OnObjectTransacted.Remove(TransactedHandle);
}

void SGSTN_MoveVariantBar::HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event)
{
	HandleObjectChanged(Object);
}

void SGSTN_MoveVariantBar::HandleObjectTransacted(UObject* Object, const FTransactionObjectEvent& Event)
{
	HandleObjectChanged(Object);
}

void SGSTN_MoveVariantBar::HandleObjectChanged(UObject* Object)
{
	if (!State.IsValid() || Object == nullptr || Object != State->Move.Get() || bRebuildPending)
	{
		return;
	}
	// Next tick: the change may come from inside a details row or an undo, which still holds widgets this rebuild would drop
	bRebuildPending = true;
	const TWeakPtr<SGSTN_MoveVariantBar> WeakSelf = StaticCastSharedRef<SGSTN_MoveVariantBar>(AsShared());
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakSelf](float) -> bool
	{
		if (const TSharedPtr<SGSTN_MoveVariantBar> Pinned = WeakSelf.Pin())
		{
			Pinned->bRebuildPending = false;
			Pinned->Rebuild();
		}
		return false;
	}));
}

void SGSTN_MoveVariantBar::Rebuild()
{
	using namespace GSTNMoveVariantBarPrivate;
	Root->ClearChildren();
	const UGSTN_MoveDefinition* Move = State.IsValid() ? State->Move.Get() : nullptr;
	if (!Move)
	{
		return;
	}
	const int32 Index = FGSTN_MoveVariantOps::FindVariantIndex(*Move, State->Variant);
	const FGSTN_MoveVariant* Variant = Move->Variants.IsValidIndex(Index) ? &Move->Variants[Index] : nullptr;

	Root->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
		[
			SNew(SBox).WidthOverride(LabelWidth)
			[
				SNew(STextBlock).Text(LOCTEXT("Variants", "Varianti"))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			MakeVariantTabs()
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			MakeButtons()
		]
	];
	Root->AddSlot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
		[
			SNew(SBox).WidthOverride(LabelWidth)
			[
				SNew(STextBlock).Text(LOCTEXT("Phases", "Fasi"))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			MakePhaseTabs()
		]
	];

	if (Variant && FGSTN_MoveVariantOps::IsReadOnly(*Variant))
	{
		FString Hash;
		const EGSTN_ApprovalCheck Check = FGSTN_MoveVariantOps::CheckApproval(*Variant, &Hash);
		FText Line;
		FLinearColor Color = FGSTN_MoveVariantOps::StateColor(EGSTN_MoveVariantState::Approved);
		switch (Check)
		{
		case EGSTN_ApprovalCheck::Valid:
			Line = FText::Format(LOCTEXT("ApprovedValid", "Variante {0} approvata (hash {1}): sola lettura. Per lavorarci, Duplica variante."), FText::FromName(Variant->Label),
				FText::FromString(Variant->ApprovalHash));
			break;
		case EGSTN_ApprovalCheck::Mismatch:
			Line = FText::Format(LOCTEXT("ApprovedMismatch", "Variante {0} approvata, ma le sue timeline sono cambiate dopo l'approvazione (hash {1}, ora {2}): il validatore lo segnala come errore."),
				FText::FromName(Variant->Label), FText::FromString(Variant->ApprovalHash), FText::FromString(Hash));
			Color = FLinearColor(0.9f, 0.25f, 0.2f);
			break;
		case EGSTN_ApprovalCheck::NoHash:
			Line = FText::Format(LOCTEXT("ApprovedNoHash", "Variante {0} segnata Approvata a mano, senza hash: il validatore lo segnala. Duplica la variante e approva la copia."),
				FText::FromName(Variant->Label));
			Color = FLinearColor(0.9f, 0.25f, 0.2f);
			break;
		default:
			Line = FText::Format(LOCTEXT("ApprovedMissing", "Variante {0} approvata, ma una sua timeline non si carica."), FText::FromName(Variant->Label));
			Color = FLinearColor(0.9f, 0.25f, 0.2f);
			break;
		}
		Root->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(Line).ColorAndOpacity(Color).AutoWrapText(true)
		];
	}

	CompareStrip.Reset();
	if (Variant && !State->CompareWith.IsNone() && State->CompareWith != State->Variant)
	{
		const int32 OtherIndex = FGSTN_MoveVariantOps::FindVariantIndex(*Move, State->CompareWith);
		if (Move->Variants.IsValidIndex(OtherIndex))
		{
			Root->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 2.f)
			[
				SAssignNew(CompareStrip, SGSTN_VariantCompare)
			];
			CompareStrip->SetRows(FGSTN_MoveVariantOps::GetFrameData(*Variant, State->Phase), FGSTN_MoveVariantOps::GetFrameData(Move->Variants[OtherIndex], State->Phase));
		}
	}
}

TSharedRef<SWidget> SGSTN_MoveVariantBar::MakeVariantTabs()
{
	const UGSTN_MoveDefinition* Move = State->Move.Get();
	const FGSTN_MoveVariant* Active = Move ? Move->ResolveVariant() : nullptr;
	TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	if (!Move)
	{
		return Box;
	}
	for (const FGSTN_MoveVariant& Variant : Move->Variants)
	{
		const bool bCurrent = Variant.Label == State->Variant;
		const bool bActive = Active && Active->Label == Variant.Label;
		const FText Label = FText::Format(LOCTEXT("VariantTab", "{0}{1}"), FText::FromName(Variant.Label), bActive ? FText::FromString(TEXT(" ★")) : FText::GetEmpty());
		const FText Tip = FText::Format(LOCTEXT("VariantTabTip", "{0}{1}{2}\n{3}"), GSTNMoveVariantBarPrivate::StateText(Variant.State),
			bActive ? LOCTEXT("ActiveTip", " - attiva: è quella che giocano i kit") : FText::GetEmpty(),
			Variant.ApprovalHash.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("HashTip", " - hash {0}"), FText::FromString(Variant.ApprovalHash)),
			FText::FromString(Variant.Note));
		const FLinearColor Color = FGSTN_MoveVariantOps::StateColor(Variant.State);
		const FName VariantLabel = Variant.Label;
		const TSharedPtr<FGSTN_MoveEditorState> Shared = State;
		Box->AddSlot().Padding(0.f, 0.f, 3.f, 2.f)
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("WhiteBrush"))
			.BorderBackgroundColor(bCurrent ? FLinearColor::White : FLinearColor(0.f, 0.f, 0.f, 0.f))
			.Padding(1.f)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(Color)
				.ToolTipText(Tip)
				.OnClicked_Lambda([Shared, VariantLabel]()
				{
					if (Shared->Select)
					{
						Shared->Select(VariantLabel, Shared->Phase);
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text(Label)
					.Font(bCurrent ? FCoreStyle::GetDefaultFontStyle("Bold", 9) : FCoreStyle::GetDefaultFontStyle("Regular", 9))
				]
			]
		];
	}
	return Box;
}

TSharedRef<SWidget> SGSTN_MoveVariantBar::MakePhaseTabs()
{
	const UGSTN_MoveDefinition* Move = State->Move.Get();
	TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	const int32 Index = Move ? FGSTN_MoveVariantOps::FindVariantIndex(*Move, State->Variant) : INDEX_NONE;
	if (!Move || !Move->Variants.IsValidIndex(Index))
	{
		return Box;
	}
	TArray<FName> Phases = { NAME_None };
	TArray<FName> Names;
	Move->Variants[Index].Phases.GetKeys(Names);
	Phases.Append(Names);
	const TSharedPtr<FGSTN_MoveEditorState> Shared = State;
	for (const FName Phase : Phases)
	{
		const bool bCurrent = Phase == State->Phase;
		const FText Label = Phase.IsNone() ? LOCTEXT("MainPhase", "Principale") : FText::FromName(Phase);
		Box->AddSlot().Padding(0.f, 0.f, 3.f, 0.f)
		[
			SNew(SButton)
			.ButtonStyle(&FAppStyle::Get(), bCurrent ? "PrimaryButton" : "Button")
			.ToolTipText(Phase.IsNone() ? LOCTEXT("MainPhaseTip", "La timeline che la mossa suona quando parte") : FText::Format(LOCTEXT("PhaseTip", "La fase {0}, suonata dal grafo con Play Phase"), Label))
			.OnClicked_Lambda([Shared, Phase]()
			{
				if (Shared->Select)
				{
					Shared->Select(Shared->Variant, Phase);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(Label)
			]
		];
	}
	return Box;
}

TSharedRef<SWidget> SGSTN_MoveVariantBar::MakeButtons()
{
	const TSharedPtr<FGSTN_MoveEditorState> Shared = State;
	auto Button = [Shared](const FText& Label, const FText& Tip, TFunction<void(FGSTN_MoveEditorState&)> Action) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.Text(Label)
			.ToolTipText(Tip)
			.OnClicked_Lambda([Shared, Action]()
			{
				Action(*Shared);
				return FReply::Handled();
			});
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)
		[
			Button(LOCTEXT("Duplicate", "Duplica variante"), LOCTEXT("DuplicateTip", "Copia la variante corrente: le sue timeline in nuovi TL_ accanto, una nuova variante in Bozza"),
				[](FGSTN_MoveEditorState& S) { if (S.Duplicate) { S.Duplicate(); } })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)
		[
			Button(LOCTEXT("MakeActive", "Rendi attiva"), LOCTEXT("MakeActiveTip", "I kit giocano questa variante"),
				[](FGSTN_MoveEditorState& S) { if (S.MakeActive) { S.MakeActive(); } })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)
		[
			SNew(SComboButton)
			.ButtonContent()[ SNew(STextBlock).Text(LOCTEXT("StateMenu", "Stato")) ]
			.ToolTipText(LOCTEXT("StateMenuTip", "Bozza, In review, Approva (salva l'hash delle timeline; da lì la variante è in sola lettura)"))
			.OnGetMenuContent(this, &SGSTN_MoveVariantBar::MakeStateMenu)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)
		[
			SNew(SComboButton)
			.ButtonContent()[ SNew(STextBlock).Text(LOCTEXT("CompareMenu", "Confronta")) ]
			.ToolTipText(LOCTEXT("CompareMenuTip", "Mette un'altra variante sotto questa nella barra dei frame: startup, attivi, FAF"))
			.OnGetMenuContent(this, &SGSTN_MoveVariantBar::MakeCompareMenu)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)
		[
			Button(LOCTEXT("OpenLogic", "Apri logica"), LOCTEXT("OpenLogicTip", "Apre la classe Behaviour della mossa (il Blueprint, o il C++ nell'IDE)"),
				[](FGSTN_MoveEditorState& S) { if (S.OpenLogic) { S.OpenLogic(); } })
		];
}

TSharedRef<SWidget> SGSTN_MoveVariantBar::MakeStateMenu()
{
	FMenuBuilder Menu(true, nullptr);
	const TSharedPtr<FGSTN_MoveEditorState> Shared = State;
	const TPair<EGSTN_MoveVariantState, FText> Entries[] = {
		{ EGSTN_MoveVariantState::Draft, LOCTEXT("StateDraft", "Bozza") },
		{ EGSTN_MoveVariantState::InReview, LOCTEXT("StateReview", "In review") },
		{ EGSTN_MoveVariantState::Approved, LOCTEXT("StateApprove", "Approva (salva l'hash, poi sola lettura)") },
	};
	for (const TPair<EGSTN_MoveVariantState, FText>& Entry : Entries)
	{
		const EGSTN_MoveVariantState Target = Entry.Key;
		Menu.AddMenuEntry(Entry.Value, FText::GetEmpty(), FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([Shared, Target]()
		{
			if (Shared->SetState)
			{
				Shared->SetState(Target);
			}
		})));
	}
	return Menu.MakeWidget();
}

TSharedRef<SWidget> SGSTN_MoveVariantBar::MakeCompareMenu()
{
	FMenuBuilder Menu(true, nullptr);
	const TSharedPtr<FGSTN_MoveEditorState> Shared = State;
	Menu.AddMenuEntry(LOCTEXT("CompareOff", "Nessun confronto"), FText::GetEmpty(), FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([Shared]()
	{
		if (Shared->Compare)
		{
			Shared->Compare(NAME_None);
		}
	})));
	if (const UGSTN_MoveDefinition* Move = State->Move.Get())
	{
		for (const FGSTN_MoveVariant& Variant : Move->Variants)
		{
			if (Variant.Label == State->Variant)
			{
				continue;
			}
			const FName Other = Variant.Label;
			Menu.AddMenuEntry(FText::Format(LOCTEXT("CompareWith", "Con {0} ({1})"), FText::FromName(Other), GSTNMoveVariantBarPrivate::StateText(Variant.State)),
				FText::GetEmpty(), FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([Shared, Other]()
			{
				if (Shared->Compare)
				{
					Shared->Compare(Other);
				}
			})));
		}
	}
	return Menu.MakeWidget();
}

#undef LOCTEXT_NAMESPACE
