// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

/** Tabs shown at the top of UGSTN_LocomotionProfile Details Panel (UX-1). */
enum class EGSTN_LocomotionProfileTab : uint8
{
	RunStages = 0,
	WalkAndSkid,
	JumpAndAir,
	Wall,
	BindingsAndLegacy,
	All
};

/**
 * Customizes UGSTN_LocomotionProfile (`BP_Locomotion_*`, `DA_Locomotion_*`):
 * - Top tab bar to filter categories and avoid endless vertical scrolling;
 * - Compact summary table for active run stages (1..StageCount);
 * - Hides unused `Stages[i >= StageCount]` slots while keeping active slots as native IPropertyHandles (preserves BP inheritance & reset).
 */
class FGSTN_LocomotionProfileCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	/** Maps a top-level category name on UGSTN_LocomotionProfile to a tab; used by tests and UI. */
	static bool CategoryBelongsToTab(FName CategoryName, EGSTN_LocomotionProfileTab Tab);

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;

private:
	static EGSTN_LocomotionProfileTab ActiveTab;
};
