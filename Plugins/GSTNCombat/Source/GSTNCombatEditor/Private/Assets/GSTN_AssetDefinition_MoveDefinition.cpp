// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Assets/GSTN_AssetDefinition_MoveDefinition.h"

#include "Kits/GSTN_MoveDefinition.h"
#include "Timeline/GSTN_TimelineEditorToolkit.h"

#define LOCTEXT_NAMESPACE "GSTNCombatEditor"

FText UGSTN_AssetDefinition_MoveDefinition::GetAssetDisplayName() const
{
	return LOCTEXT("MoveDefinitionAssetName", "Combat Move");
}

FLinearColor UGSTN_AssetDefinition_MoveDefinition::GetAssetColor() const
{
	// A warmer orange than the timeline's: the move holds timelines
	return FLinearColor(0.95f, 0.55f, 0.1f);
}

TSoftClassPtr<UObject> UGSTN_AssetDefinition_MoveDefinition::GetAssetClass() const
{
	return UGSTN_MoveDefinition::StaticClass();
}

TConstArrayView<FAssetCategoryPath> UGSTN_AssetDefinition_MoveDefinition::GetAssetCategories() const
{
	static const FAssetCategoryPath Categories[] = { FAssetCategoryPath(EAssetCategoryPaths::Gameplay, LOCTEXT("CombatCategory", "Combat"), ECategoryMenuType::Section) };
	return Categories;
}

EAssetCommandResult UGSTN_AssetDefinition_MoveDefinition::OpenAssets(const FAssetOpenArgs& OpenArgs) const
{
	for (UGSTN_MoveDefinition* Move : OpenArgs.LoadObjects<UGSTN_MoveDefinition>())
	{
		// An open one comes to the front (OpenForMove focuses it)
		const bool bWasOpen = FGSTN_TimelineEditorToolkit::FindOpenForMove(Move).IsValid();
		if (FGSTN_TimelineEditorToolkit::OpenForMove(OpenArgs.GetToolkitMode(), OpenArgs.ToolkitHost, Move) || bWasOpen
			|| FGSTN_TimelineEditorToolkit::FindOpenForMove(Move).IsValid())
		{
			continue;
		}
		// No variant with a timeline that loads (or another move's editor has it): the plain asset editor, where variants are added
		const TArray<FAssetData> One = { FAssetData(Move) };
		FAssetOpenArgs Single = OpenArgs;
		Single.Assets = One;
		Super::OpenAssets(Single);
	}
	return EAssetCommandResult::Handled;
}

#undef LOCTEXT_NAMESPACE
