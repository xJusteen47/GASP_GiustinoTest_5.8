// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Details/GSTN_LegacyTimelineFields.h"

#include "Abilities/GSTN_GA_BaseCombat.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailChildrenBuilder.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "PropertyHandle.h"
#include "Settings/GSTN_CombatEditorSettings.h"
#include "Timeline/GSTN_CombatTimeline.h"

const TArray<FName>& FGSTN_LegacyTimelineFields::AbilityFields()
{
	static const TArray<FName> Fields = { TEXT("Timeline"), TEXT("TimelineAsset"), TEXT("NamedTimelines"), TEXT("PlayableTimelines") };
	return Fields;
}

FName FGSTN_LegacyTimelineFields::BindingField()
{
	return GET_MEMBER_NAME_CHECKED(FGSTN_AbilityBinding, TimelineOverride);
}

bool FGSTN_LegacyTimelineFields::IsEmpty(const FGSTN_CombatTimelineData& Data)
{
	return Data.TotalFrames <= 0 && Data.Tracks.IsEmpty() && Data.Montage.IsNull();
}

bool FGSTN_LegacyTimelineFields::HasAbilityTimelines(const UGSTN_GA_BaseCombat& Ability)
{
	return !IsEmpty(Ability.Timeline) || !Ability.TimelineAsset.IsNull() || !Ability.NamedTimelines.IsEmpty() || !Ability.PlayableTimelines.IsEmpty();
}

bool FGSTN_LegacyTimelineFields::ShouldHideAbilityFields(TConstArrayView<const UGSTN_GA_BaseCombat*> Abilities, bool bShowSetting)
{
	if (bShowSetting || Abilities.IsEmpty())
	{
		return false;
	}
	for (const UGSTN_GA_BaseCombat* Ability : Abilities)
	{
		if (!Ability || HasAbilityTimelines(*Ability))
		{
			return false;
		}
	}
	return true;
}

bool FGSTN_LegacyTimelineFields::ShouldHideBindingOverride(const FGSTN_AbilityBinding& Binding, bool bShowSetting)
{
	return !bShowSetting && Binding.TimelineOverride.IsNull();
}

// ---------------------------------------------------------------------------------------------------------------------------------

TSharedRef<IDetailCustomization> FGSTN_BaseCombatCustomization::MakeInstance()
{
	return MakeShared<FGSTN_BaseCombatCustomization>();
}

void FGSTN_BaseCombatCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	TArray<TWeakObjectPtr<UObject>> Objects;
	DetailBuilder.GetObjectsBeingCustomized(Objects);
	TArray<const UGSTN_GA_BaseCombat*> Abilities;
	for (const TWeakObjectPtr<UObject>& Object : Objects)
	{
		Abilities.Add(Cast<UGSTN_GA_BaseCombat>(Object.Get()));
	}
	if (!FGSTN_LegacyTimelineFields::ShouldHideAbilityFields(Abilities, UGSTN_CombatEditorSettings::Get().bShowLegacyTimelineFields))
	{
		return;
	}
	for (const FName Field : FGSTN_LegacyTimelineFields::AbilityFields())
	{
		const TSharedRef<IPropertyHandle> Handle = DetailBuilder.GetProperty(Field, UGSTN_GA_BaseCombat::StaticClass());
		if (Handle->IsValidHandle())
		{
			DetailBuilder.HideProperty(Handle);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------------------

TSharedRef<IPropertyTypeCustomization> FGSTN_AbilityBindingCustomization::MakeInstance()
{
	return MakeShared<FGSTN_AbilityBindingCustomization>();
}

FName FGSTN_AbilityBindingCustomization::GetStructName()
{
	return FGSTN_AbilityBinding::StaticStruct()->GetFName();
}

void FGSTN_AbilityBindingCustomization::CustomizeHeader(TSharedRef<IPropertyHandle> PropertyHandle, FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& Utils)
{
	// The usual header: the element's name (with its array title) and the struct's value area
	HeaderRow.NameContent()[PropertyHandle->CreatePropertyNameWidget()].ValueContent()[PropertyHandle->CreatePropertyValueWidget()];
}

void FGSTN_AbilityBindingCustomization::CustomizeChildren(TSharedRef<IPropertyHandle> PropertyHandle, IDetailChildrenBuilder& ChildBuilder, IPropertyTypeCustomizationUtils& Utils)
{
	// Hidden only when every edited binding has no override: a multi-selection that has one keeps the field
	bool bHideOverride = true;
	const bool bShowSetting = UGSTN_CombatEditorSettings::Get().bShowLegacyTimelineFields;
	TArray<void*> RawData;
	PropertyHandle->AccessRawData(RawData);
	for (const void* Raw : RawData)
	{
		bHideOverride &= Raw && FGSTN_LegacyTimelineFields::ShouldHideBindingOverride(*static_cast<const FGSTN_AbilityBinding*>(Raw), bShowSetting);
	}
	bHideOverride &= !RawData.IsEmpty();

	uint32 NumChildren = 0;
	PropertyHandle->GetNumChildren(NumChildren);
	for (uint32 Index = 0; Index < NumChildren; ++Index)
	{
		const TSharedPtr<IPropertyHandle> Child = PropertyHandle->GetChildHandle(Index);
		if (!Child.IsValid())
		{
			continue;
		}
		if (bHideOverride && Child->GetProperty() && Child->GetProperty()->GetFName() == FGSTN_LegacyTimelineFields::BindingField())
		{
			continue;
		}
		ChildBuilder.AddProperty(Child.ToSharedRef());
	}
}
