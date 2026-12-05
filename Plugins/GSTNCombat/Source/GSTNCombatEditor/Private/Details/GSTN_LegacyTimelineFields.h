// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"
#include "IPropertyTypeCustomization.h"

class UGSTN_GA_BaseCombat;
struct FGSTN_AbilityBinding;
struct FGSTN_CombatTimelineData;

/**
 * Move-as-asset phase 5: the timeline fields a move asset (MD_) replaces, hidden where they are empty. A move's timelines live in its variants
 * now, so a new ability Blueprint (the Behaviour of a move) and a new binding (that names a move) do not show the old ways to give one. The
 * fields stay in C++ (the C++ tests and the runtime read them) and stay visible wherever they still hold data, so no ability or binding of today
 * loses them: a class bound directly in a kit keeps editing its inline timeline. The project setting Show Legacy Timeline Fields shows them always.
 *
 * Fields: UGSTN_GA_BaseCombat::Timeline, TimelineAsset, NamedTimelines, PlayableTimelines; FGSTN_AbilityBinding::TimelineOverride.
 */
struct FGSTN_LegacyTimelineFields
{
	static const TArray<FName>& AbilityFields();
	static FName BindingField();

	/** A timeline with nothing in it: no frames, no track, no montage */
	static bool IsEmpty(const FGSTN_CombatTimelineData& Data);

	/** Does the ability carry a timeline of its own in any of the four fields? */
	static bool HasAbilityTimelines(const UGSTN_GA_BaseCombat& Ability);

	/** Hide the four fields for these edited objects: none of them has data there and the setting is off. bShowSetting: the setting's value */
	static bool ShouldHideAbilityFields(TConstArrayView<const UGSTN_GA_BaseCombat*> Abilities, bool bShowSetting);

	/** Hide a binding's Timeline Override: it is empty and the setting is off */
	static bool ShouldHideBindingOverride(const FGSTN_AbilityBinding& Binding, bool bShowSetting);
};

/** The class layout of the combat ability (and its Blueprint children): hides the four legacy fields when FGSTN_LegacyTimelineFields says so */
class FGSTN_BaseCombatCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();
	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;
};

/** The layout of a binding: every field as usual, Timeline Override left out when it is empty (FGSTN_LegacyTimelineFields) */
class FGSTN_AbilityBindingCustomization : public IPropertyTypeCustomization
{
public:
	static TSharedRef<IPropertyTypeCustomization> MakeInstance();
	static FName GetStructName();
	virtual void CustomizeHeader(TSharedRef<IPropertyHandle> PropertyHandle, FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& Utils) override;
	virtual void CustomizeChildren(TSharedRef<IPropertyHandle> PropertyHandle, IDetailChildrenBuilder& ChildBuilder, IPropertyTypeCustomizationUtils& Utils) override;
};
