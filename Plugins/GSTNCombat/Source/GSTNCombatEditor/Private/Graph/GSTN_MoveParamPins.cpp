// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Graph/GSTN_MoveParamPins.h"

#include "Abilities/GSTN_GA_BaseCombat.h"
#include "BlueprintCompilationManager.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Engine/Blueprint.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "K2Node_CallFunction.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "KismetCompiler.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Moves/GSTN_MoveVariantOps.h"
#include "SGraphPin.h"
#include "ScopedTransaction.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GSTNMoveParamPins"

namespace GSTNMoveParamPinsPrivate
{
	TSharedPtr<FGSTN_MoveParamPinFactory> Factory;

	/** The display of a pin value: the tag's name for a parameter, the name for a variable */
	FString ShortValue(EGSTN_MoveNameKind Kind, const FString& Value)
	{
		if (Kind == EGSTN_MoveNameKind::Param)
		{
			FGameplayTag Tag;
			Tag.FromExportString(Value);
			return Tag.IsValid() ? Tag.ToString() : FString();
		}
		return Value == TEXT("None") ? FString() : Value;
	}

	FString TagValue(const FGameplayTag& Tag)
	{
		return FString::Printf(TEXT("(TagName=\"%s\")"), *Tag.ToString());
	}

	void CollectNodes(const UEdGraph* Graph, TArray<const UEdGraphNode*>& Out)
	{
		if (Graph)
		{
			for (const UEdGraphNode* Node : Graph->Nodes)
			{
				if (Node)
				{
					Out.Add(Node);
				}
			}
		}
	}
}

/** The pin: a combo button whose menu lists the declared names, the current one shown red when it is not declared */
class SGSTN_MoveNamePin : public SGraphPin
{
public:
	SLATE_BEGIN_ARGS(SGSTN_MoveNamePin) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UEdGraphPin* InPin, EGSTN_MoveNameKind InKind, TArray<FGSTN_DeclaredMoveName> InDeclared)
	{
		Kind = InKind;
		Declared = MoveTemp(InDeclared);
		SGraphPin::Construct(SGraphPin::FArguments(), InPin);
	}

protected:
	virtual TSharedRef<SWidget> GetDefaultValueWidget() override
	{
		return SNew(SComboButton)
			.Visibility(this, &SGraphPin::GetDefaultValueVisibility)
			.ToolTipText(Kind == EGSTN_MoveNameKind::Param ? LOCTEXT("ParamTip", "I parametri dichiarati sulle mosse (MD_) di questa classe")
				: LOCTEXT("VariableTip", "Le variabili dichiarate sulle mosse (MD_) di questa classe"))
			.OnGetMenuContent(this, &SGSTN_MoveNamePin::MakeMenu)
			.ButtonContent()
			[
				SNew(STextBlock)
				.Text(this, &SGSTN_MoveNamePin::GetCurrentText)
				.ColorAndOpacity(this, &SGSTN_MoveNamePin::GetCurrentColor)
			];
	}

private:
	FText GetCurrentText() const
	{
		const FString Short = GraphPinObj ? GSTNMoveParamPinsPrivate::ShortValue(Kind, GraphPinObj->GetDefaultAsString()) : FString();
		return Short.IsEmpty() ? LOCTEXT("Pick", "(scegli)") : FText::FromString(Short);
	}

	FSlateColor GetCurrentColor() const
	{
		const FString Value = GraphPinObj ? GraphPinObj->GetDefaultAsString() : FString();
		const bool bKnown = GSTNMoveParamPinsPrivate::ShortValue(Kind, Value).IsEmpty()
			|| Declared.ContainsByPredicate([&Value](const FGSTN_DeclaredMoveName& Name) { return Name.Value == Value; });
		return bKnown ? FSlateColor::UseForeground() : FSlateColor(FLinearColor(0.95f, 0.25f, 0.2f));
	}

	TSharedRef<SWidget> MakeMenu()
	{
		FMenuBuilder Menu(true, nullptr);
		for (const FGSTN_DeclaredMoveName& Name : Declared)
		{
			const FString Value = Name.Value;
			Menu.AddMenuEntry(Name.Label, Name.Tooltip, FSlateIcon(), FUIAction(FExecuteAction::CreateSP(this, &SGSTN_MoveNamePin::SetValue, Value)));
		}
		return Menu.MakeWidget();
	}

	void SetValue(FString Value)
	{
		if (!GraphPinObj || GraphPinObj->IsPendingKill() || GraphPinObj->GetDefaultAsString() == Value)
		{
			return;
		}
		const FScopedTransaction Transaction(LOCTEXT("SetMoveName", "Change Move Param / Variable"));
		GraphPinObj->Modify();
		GraphPinObj->GetSchema()->TrySetDefaultValue(*GraphPinObj, Value);
	}

	EGSTN_MoveNameKind Kind = EGSTN_MoveNameKind::None;
	TArray<FGSTN_DeclaredMoveName> Declared;
};

EGSTN_MoveNameKind FGSTN_MoveParamPins::KindOfPin(const UEdGraphPin& Pin)
{
	const UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(Pin.GetOwningNodeUnchecked());
	const UFunction* Function = Call ? Call->GetTargetFunction() : nullptr;
	if (!Function || Pin.Direction != EGPD_Input || !Function->GetOwnerClass() || !Function->GetOwnerClass()->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()))
	{
		return EGSTN_MoveNameKind::None;
	}
	const FName Name = Function->GetFName();
	if (Name == TEXT("GetMoveParam") && Pin.PinName == TEXT("Param"))
	{
		return EGSTN_MoveNameKind::Param;
	}
	if ((Name == TEXT("GetMoveVariable") || Name == TEXT("SetMoveVariable")) && Pin.PinName == TEXT("Name"))
	{
		return EGSTN_MoveNameKind::Variable;
	}
	return EGSTN_MoveNameKind::None;
}

TArray<FGSTN_DeclaredMoveName> FGSTN_MoveParamPins::CollectDeclared(EGSTN_MoveNameKind Kind, const TArray<UGSTN_MoveDefinition*>& Moves)
{
	TMap<FString, TArray<FString>> PerValue;
	TMap<FString, FString> Labels;
	for (const UGSTN_MoveDefinition* Move : Moves)
	{
		if (!Move)
		{
			continue;
		}
		if (Kind == EGSTN_MoveNameKind::Param)
		{
			TArray<FGameplayTag> Tags;
			Move->Parameters.GetKeys(Tags);
			for (const FGSTN_MoveVariant& Variant : Move->Variants)
			{
				TArray<FGameplayTag> Overrides;
				Variant.ParameterOverrides.GetKeys(Overrides);
				for (const FGameplayTag& Tag : Overrides)
				{
					Tags.AddUnique(Tag);
				}
			}
			for (const FGameplayTag& Tag : Tags)
			{
				const FString Value = GSTNMoveParamPinsPrivate::TagValue(Tag);
				Labels.Add(Value, Tag.ToString());
				PerValue.FindOrAdd(Value).Add(FString::Printf(TEXT("%s: %g"), *Move->GetName(), Move->GetParameter(Tag)));
			}
		}
		else if (Kind == EGSTN_MoveNameKind::Variable)
		{
			for (const FGSTN_MoveVariableDecl& Variable : Move->Variables)
			{
				if (!Variable.Name.IsNone())
				{
					const FString Value = Variable.Name.ToString();
					Labels.Add(Value, Value);
					PerValue.FindOrAdd(Value).Add(FString::Printf(TEXT("%s: %s"), *Move->GetName(), *UEnum::GetDisplayValueAsText(Variable.Type).ToString()));
				}
			}
		}
	}
	TArray<FGSTN_DeclaredMoveName> Out;
	for (const TPair<FString, TArray<FString>>& Pair : PerValue)
	{
		FGSTN_DeclaredMoveName& Name = Out.AddDefaulted_GetRef();
		Name.Value = Pair.Key;
		Name.Label = FText::FromString(Labels.FindChecked(Pair.Key));
		Name.Tooltip = FText::FromString(FString::Join(Pair.Value, TEXT("\n")));
	}
	Out.Sort([](const FGSTN_DeclaredMoveName& A, const FGSTN_DeclaredMoveName& B) { return A.Label.ToString() < B.Label.ToString(); });
	return Out;
}

bool FGSTN_MoveParamPins::IsDeclared(EGSTN_MoveNameKind Kind, const FString& Value, const TArray<UGSTN_MoveDefinition*>& Moves)
{
	if (GSTNMoveParamPinsPrivate::ShortValue(Kind, Value).IsEmpty())
	{
		return true;
	}
	return CollectDeclared(Kind, Moves).ContainsByPredicate([&Value](const FGSTN_DeclaredMoveName& Name) { return Name.Value == Value; });
}

TArray<UGSTN_MoveDefinition*> FGSTN_MoveParamPins::FindMovesOf(const UBlueprint* Blueprint)
{
	return Blueprint && Blueprint->GeneratedClass ? FGSTN_MoveVariantOps::FindMovesUsingBehaviour(Blueprint->GeneratedClass) : TArray<UGSTN_MoveDefinition*>();
}

TArray<TPair<const UEdGraphNode*, FString>> FGSTN_MoveParamPins::FindUndeclared(const UBlueprint& Blueprint, const TArray<UGSTN_MoveDefinition*>& Moves)
{
	TArray<TPair<const UEdGraphNode*, FString>> Out;
	if (Moves.IsEmpty())
	{
		return Out;
	}
	TArray<const UEdGraphNode*> Nodes;
	for (const UEdGraph* Graph : Blueprint.UbergraphPages)
	{
		GSTNMoveParamPinsPrivate::CollectNodes(Graph, Nodes);
	}
	for (const UEdGraph* Graph : Blueprint.FunctionGraphs)
	{
		GSTNMoveParamPinsPrivate::CollectNodes(Graph, Nodes);
	}
	for (const UEdGraph* Graph : Blueprint.MacroGraphs)
	{
		GSTNMoveParamPinsPrivate::CollectNodes(Graph, Nodes);
	}
	for (const UEdGraphNode* Node : Nodes)
	{
		for (const UEdGraphPin* Pin : Node->Pins)
		{
			if (!Pin || !Pin->LinkedTo.IsEmpty())
			{
				continue;
			}
			const EGSTN_MoveNameKind Kind = KindOfPin(*Pin);
			if (Kind != EGSTN_MoveNameKind::None && !IsDeclared(Kind, Pin->GetDefaultAsString(), Moves))
			{
				Out.Emplace(Node, GSTNMoveParamPinsPrivate::ShortValue(Kind, Pin->GetDefaultAsString()));
			}
		}
	}
	return Out;
}

TSharedPtr<SGraphPin> FGSTN_MoveParamPinFactory::CreatePin(UEdGraphPin* Pin) const
{
	if (!Pin)
	{
		return nullptr;
	}
	const EGSTN_MoveNameKind Kind = FGSTN_MoveParamPins::KindOfPin(*Pin);
	if (Kind == EGSTN_MoveNameKind::None)
	{
		return nullptr;
	}
	const UBlueprint* Blueprint = FBlueprintEditorUtils::FindBlueprintForNode(Pin->GetOwningNode());
	TArray<FGSTN_DeclaredMoveName> Declared = FGSTN_MoveParamPins::CollectDeclared(Kind, FGSTN_MoveParamPins::FindMovesOf(Blueprint));
	// No move names the class yet: the usual tag picker / name box
	if (Declared.IsEmpty())
	{
		return nullptr;
	}
	return SNew(SGSTN_MoveNamePin, Pin, Kind, MoveTemp(Declared));
}

void UGSTN_MoveParamCompilerExtension::ProcessBlueprintCompiled(const FKismetCompilerContext& CompilationContext, const FBlueprintCompiledData& Data)
{
	const UBlueprint* Blueprint = CompilationContext.Blueprint;
	if (!Blueprint || !Blueprint->ParentClass || !Blueprint->ParentClass->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()))
	{
		return;
	}
	// Not while packages load (a compile on load would load the move assets from inside a load): the check is for the designer's compile, and
	// the validator's Move.ParamUndeclared / Move.VariableUndeclared cover the rest
	if (Blueprint->bIsRegeneratingOnLoad || GIsInitialLoad || IsAsyncLoading())
	{
		return;
	}
	const TArray<UGSTN_MoveDefinition*> Moves = FGSTN_MoveParamPins::FindMovesOf(Blueprint);
	for (const TPair<const UEdGraphNode*, FString>& Undeclared : FGSTN_MoveParamPins::FindUndeclared(*Blueprint, Moves))
	{
		CompilationContext.MessageLog.Error(*FText::Format(LOCTEXT("Undeclared",
			"@@ names {0}, which no move asset of this class declares (Parameters, a variant's overrides, Variables): declare it on the move, or pick one from the pin's menu."),
			FText::FromString(Undeclared.Value)).ToString(), Undeclared.Key);
	}
}

void FGSTN_MoveParamPins::Register()
{
	GSTNMoveParamPinsPrivate::Factory = MakeShared<FGSTN_MoveParamPinFactory>();
	FEdGraphUtilities::RegisterVisualPinFactory(GSTNMoveParamPinsPrivate::Factory);
	FBlueprintCompilationManager::RegisterCompilerExtension(UBlueprint::StaticClass(), GetMutableDefault<UGSTN_MoveParamCompilerExtension>());
}

void FGSTN_MoveParamPins::Unregister()
{
	if (GSTNMoveParamPinsPrivate::Factory.IsValid())
	{
		FEdGraphUtilities::UnregisterVisualPinFactory(GSTNMoveParamPinsPrivate::Factory);
		GSTNMoveParamPinsPrivate::Factory.Reset();
	}
}

#undef LOCTEXT_NAMESPACE
