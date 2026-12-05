// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "Moves/GSTN_CombatMoveAuthoring.h"
#include "GSTN_CombatMoveFactory.generated.h"

/**
 * Content Browser > Add > Gameplay > Combat > Combat Move. Since move-as-asset phase 3 it makes a move asset (MD_), not a Blueprint: a dialog asks
 * the template (Colpo, Azione, Vuota: data only; Con grafo, A fasi, Stance: with a class, made as GA_<name> or an existing one reused), the frames,
 * the montage and optionally the kit or weapon and the command to bind it to; then UGSTN_CombatMoveAuthoring::CreateMoveAssetIn makes the move with
 * variant v1 (Bozza) and its TL_ timelines. The move opens in the move editor (the timeline editor with the variant and phase bars).
 *
 * A move ability Blueprint bound by class is still a full road: UGSTN_CombatMoveAuthoring::CreateCombatMove makes one for a script, and "Add to Kit or
 * Weapon..." binds one. Scripts set Options and call AssetTools.create_asset (no dialog), or call CreateMoveAsset directly.
 */
UCLASS(HideCategories = Object)
class UGSTN_CombatMoveFactory : public UFactory
{
	GENERATED_BODY()

public:
	UGSTN_CombatMoveFactory();

	UPROPERTY(EditAnywhere, Category = "Combat Move")
	FGSTN_NewMoveAssetOptions Options;

	virtual bool ConfigureProperties() override;
	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
	virtual FText GetDisplayName() const override;
	virtual FText GetToolTip() const override;
	virtual uint32 GetMenuCategories() const override;
	virtual const TArray<FText>& GetMenuCategorySubMenus() const override;
	virtual FString GetDefaultNewAssetName() const override;
};

namespace GSTNCombatMoveMenu
{
	/** Adds "Add to Kit or Weapon..." to the asset context menu of a move Blueprint. From the module's startup, through the tool menus startup callback */
	void Register();
	void Unregister();
}
