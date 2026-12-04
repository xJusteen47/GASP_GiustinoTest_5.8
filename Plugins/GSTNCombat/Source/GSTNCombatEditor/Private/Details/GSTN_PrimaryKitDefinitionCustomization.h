// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

class IDetailLayoutBuilder;

/**
 * UX-4: "Mappa Mosse" at the top of a kit's Details (UGSTN_PrimaryKitDefinition): one row per binding of the kit and of its primary weapon,
 * Command | Ground/Air | Ability | Source, with empty slots, abilities missing, weapon bindings the kit covers and conflicts marked
 * (FGSTN_KitMoveMap). Read only: the bindings are still edited in their own categories below; the table rebuilds when they change.
 */
class FGSTN_PrimaryKitDefinitionCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;
	virtual void CustomizeDetails(const TSharedPtr<IDetailLayoutBuilder>& DetailBuilder) override;

private:
	TWeakPtr<IDetailLayoutBuilder> WeakBuilder;
};
