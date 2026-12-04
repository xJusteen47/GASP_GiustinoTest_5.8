// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "AssetDefinitionDefault.h"
#include "GSTN_AssetDefinition_MoveDefinition.generated.h"

/**
 * How the Content Browser treats a move asset (UGSTN_MoveDefinition, MD_): its name, colour and category, and that opening it opens the move editor
 * (the timeline editor on the active variant, with the variant and phase bars, move-as-asset phase 3). A move with no variant whose timeline loads
 * opens in the plain asset editor, where the variants are added. The engine finds it by reflection, nothing registers it.
 */
UCLASS()
class UGSTN_AssetDefinition_MoveDefinition : public UAssetDefinitionDefault
{
	GENERATED_BODY()

public:
	//~ UAssetDefinition
	virtual FText GetAssetDisplayName() const override;
	virtual FLinearColor GetAssetColor() const override;
	virtual TSoftClassPtr<UObject> GetAssetClass() const override;
	virtual TConstArrayView<FAssetCategoryPath> GetAssetCategories() const override;
	virtual EAssetCommandResult OpenAssets(const FAssetOpenArgs& OpenArgs) const override;
};
