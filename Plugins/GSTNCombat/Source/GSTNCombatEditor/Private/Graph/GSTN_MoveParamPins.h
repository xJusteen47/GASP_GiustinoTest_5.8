// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "BlueprintCompilerExtension.h"
#include "EdGraphUtilities.h"
#include "GameplayTagContainer.h"
#include "GSTN_MoveParamPins.generated.h"

class UBlueprint;
class UEdGraphNode;
class UEdGraphPin;
class UGSTN_MoveDefinition;

/** What a move graph node names by a literal pin: a parameter (Get Move Param) or a variable (Get / Set Move Variable) */
enum class EGSTN_MoveNameKind : uint8
{
	None,
	Param,
	Variable
};

/** One name the move assets of a class declare, for the pin's menu: the name, its type or value per move ("MD_Charge 30") */
struct FGSTN_DeclaredMoveName
{
	FString Value;
	FText Label;
	FText Tooltip;
};

/**
 * The names the move assets of a Behaviour class declare, which a graph of that class may read (move-as-asset phase 3: "Get Move Param offers the
 * parameters declared on the asset in a menu, so a wrong name does not compile"). One class serves many moves: a name is declared when one of them
 * declares it (a parameter in Parameters or a variant's overrides, a variable in Variables). Pure helpers, the tests call them with moves in hand
 */
struct FGSTN_MoveParamPins
{
	/** Which kind of name the pin is: the Param pin of Get Move Param, the Name pin of Get / Set Move Variable. None for any other pin */
	static EGSTN_MoveNameKind KindOfPin(const UEdGraphPin& Pin);

	/** The value strings a pin of Kind accepts from Moves: a tag's export text "(TagName=\"Move.Param.X\")" for Param, the name for Variable */
	static TArray<FGSTN_DeclaredMoveName> CollectDeclared(EGSTN_MoveNameKind Kind, const TArray<UGSTN_MoveDefinition*>& Moves);

	/** Is the literal Value of a pin of Kind declared by one of Moves? An empty value (not set yet) is */
	static bool IsDeclared(EGSTN_MoveNameKind Kind, const FString& Value, const TArray<UGSTN_MoveDefinition*>& Moves);

	/** The moves whose Behaviour is the Blueprint's class */
	static TArray<UGSTN_MoveDefinition*> FindMovesOf(const UBlueprint* Blueprint);

	/**
	 * Every literal Param / Name pin of the Blueprint's move graph nodes that no move of the class declares, with the node. Empty when no move names the
	 * class (a class made before its moves): nothing to check against
	 */
	static TArray<TPair<const UEdGraphNode*, FString>> FindUndeclared(const UBlueprint& Blueprint, const TArray<UGSTN_MoveDefinition*>& Moves);

	/** Registers the pin factory (the menus) and the compiler extension (the errors). From the module's startup; Unregister from its shutdown */
	static void Register();
	static void Unregister();
};

/** The pin factory: a menu of the declared names in place of the tag picker / the name box, when the Blueprint's class has move assets */
class FGSTN_MoveParamPinFactory : public FGraphPanelPinFactory
{
public:
	virtual TSharedPtr<class SGraphPin> CreatePin(UEdGraphPin* Pin) const override;
};

/**
 * The compile check: a Get Move Param, Get Move Variable or Set Move Variable whose literal name no move asset of the class declares is a compile
 * error on that node, so a wrong name does not compile (a name fed by a wire is not known at compile time and is left to the validator's rules)
 */
UCLASS()
class UGSTN_MoveParamCompilerExtension : public UBlueprintCompilerExtension
{
	GENERATED_BODY()

protected:
	virtual void ProcessBlueprintCompiled(const FKismetCompilerContext& CompilationContext, const FBlueprintCompiledData& Data) override;
};
