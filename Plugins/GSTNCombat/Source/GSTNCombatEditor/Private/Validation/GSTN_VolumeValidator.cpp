// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Validation/GSTN_VolumeValidator.h"

#include "Components/CapsuleComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "GameFramework/Actor.h"
#include "Hits/GSTN_HurtboxTypes.h"
#include "Simulation/GSTN_CombatSimComponent.h"

#define LOCTEXT_NAMESPACE "GSTNVolumeValidator"

FGSTN_VolumeFindings UGSTN_CombatVolumeValidator::CheckHurtboxes(const UGSTN_HurtboxSetDefinition* Set, float CapsuleHalfHeight, float CapsuleRadius)
{
	FGSTN_VolumeFindings Out;
	if (!Set)
	{
		Out.Warnings.Add(LOCTEXT("NoSet", "Nessun HurtboxSet sul componente di combattimento: questa entità non può essere colpita."));
		return Out;
	}
	if (Set->Hurtboxes.IsEmpty())
	{
		Out.Errors.Add(FText::Format(LOCTEXT("EmptySet", "L'HurtboxSet {0} non ha hurtbox."), FText::FromString(Set->GetName())));
		return Out;
	}
	if (CapsuleHalfHeight <= 0.f)
	{
		return Out;
	}
	const double Height = 2.0 * CapsuleHalfHeight;
	for (const FGSTN_Hurtbox& Hurtbox : Set->Hurtboxes)
	{
		const double Size = 2.0 * Hurtbox.Shape.Extent.GetMax() * Hurtbox.Shape.Local.GetScale3D().GetAbsMax();
		if (Size > Height)
		{
			Out.Warnings.Add(FText::Format(LOCTEXT("TooBig", "Hurtbox {0} ({1} cm) più grande dell'intera capsula ({2} cm): set di un personaggio di scala diversa?"),
				FText::FromName(Hurtbox.Name), FText::AsNumber(FMath::RoundToInt(Size)), FText::AsNumber(FMath::RoundToInt(Height))));
		}
		const double Distance = Hurtbox.Shape.Local.GetLocation().Size();
		if (!Hurtbox.bFollowBone && Distance > 1.5 * Height + CapsuleRadius)
		{
			Out.Warnings.Add(FText::Format(LOCTEXT("TooFar", "Hurtbox {0} a {1} cm dal centro: fuori scala rispetto alla capsula ({2} cm)."),
				FText::FromName(Hurtbox.Name), FText::AsNumber(FMath::RoundToInt(Distance)), FText::AsNumber(FMath::RoundToInt(Height))));
		}
	}
	return Out;
}

TArray<FString> UGSTN_CombatVolumeValidator::FindMissingPartHurtboxes(const UObject* PartSet, const UGSTN_HurtboxSetDefinition* Set)
{
	TArray<FString> Missing;
	const FArrayProperty* PartsProperty = PartSet ? CastField<FArrayProperty>(PartSet->GetClass()->FindPropertyByName(TEXT("Parts"))) : nullptr;
	const FStructProperty* PartProperty = PartsProperty ? CastField<FStructProperty>(PartsProperty->Inner) : nullptr;
	if (!Set || !PartProperty)
	{
		return Missing;
	}
	const FArrayProperty* HurtboxesProperty = CastField<FArrayProperty>(PartProperty->Struct->FindPropertyByName(TEXT("Hurtboxes")));
	const FNameProperty* NameProperty = HurtboxesProperty ? CastField<FNameProperty>(HurtboxesProperty->Inner) : nullptr;
	const FNameProperty* PartNameProperty = CastField<FNameProperty>(PartProperty->Struct->FindPropertyByName(TEXT("Name")));
	if (!NameProperty)
	{
		return Missing;
	}
	TSet<FName> Known;
	for (const FGSTN_Hurtbox& Hurtbox : Set->Hurtboxes)
	{
		Known.Add(Hurtbox.Name);
	}
	FScriptArrayHelper Parts(PartsProperty, PartsProperty->ContainerPtrToValuePtr<void>(PartSet));
	for (int32 PartIndex = 0; PartIndex < Parts.Num(); ++PartIndex)
	{
		const uint8* Part = Parts.GetRawPtr(PartIndex);
		const FName PartName = PartNameProperty ? PartNameProperty->GetPropertyValue_InContainer(Part) : FName(*FString::FromInt(PartIndex));
		FScriptArrayHelper Names(HurtboxesProperty, HurtboxesProperty->ContainerPtrToValuePtr<void>(Part));
		for (int32 NameIndex = 0; NameIndex < Names.Num(); ++NameIndex)
		{
			const FName Name = NameProperty->GetPropertyValue(Names.GetRawPtr(NameIndex));
			if (!Known.Contains(Name))
			{
				Missing.Add(FString::Printf(TEXT("%s: %s"), *PartName.ToString(), *Name.ToString()));
			}
		}
	}
	return Missing;
}

UActorComponent* UGSTN_CombatVolumeValidator::FindComponentTemplate(const UBlueprint& Blueprint, const UClass* Class)
{
	if (!Class || !Blueprint.GeneratedClass)
	{
		return nullptr;
	}
	if (const AActor* Default = Cast<AActor>(Blueprint.GeneratedClass->GetDefaultObject(false)))
	{
		if (UActorComponent* Native = Default->FindComponentByClass(const_cast<UClass*>(Class)))
		{
			return Native;
		}
	}
	for (const UBlueprintGeneratedClass* Generated = Cast<UBlueprintGeneratedClass>(Blueprint.GeneratedClass); Generated;
		Generated = Cast<UBlueprintGeneratedClass>(Generated->GetSuperClass()))
	{
		if (const USimpleConstructionScript* Script = Generated->SimpleConstructionScript)
		{
			for (const USCS_Node* Node : Script->GetAllNodes())
			{
				if (Node && Node->ComponentTemplate && Node->ComponentTemplate->IsA(Class))
				{
					return Node->ComponentTemplate;
				}
			}
		}
	}
	return nullptr;
}

bool UGSTN_CombatVolumeValidator::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const
{
	const UBlueprint* Blueprint = Cast<UBlueprint>(InAsset);
	return Blueprint && Blueprint->GeneratedClass && Blueprint->GeneratedClass->IsChildOf(AActor::StaticClass())
		&& FindComponentTemplate(*Blueprint, UGSTN_CombatSimComponent::StaticClass()) != nullptr;
}

EDataValidationResult UGSTN_CombatVolumeValidator::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext)
{
	const UBlueprint& Blueprint = *CastChecked<UBlueprint>(InAsset);
	const UGSTN_CombatSimComponent* Combat = Cast<UGSTN_CombatSimComponent>(FindComponentTemplate(Blueprint, UGSTN_CombatSimComponent::StaticClass()));
	const UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(FindComponentTemplate(Blueprint, UCapsuleComponent::StaticClass()));
	const UGSTN_HurtboxSetDefinition* Set = Combat ? Combat->HurtboxSet.LoadSynchronous() : nullptr;
	const FGSTN_VolumeFindings Findings = CheckHurtboxes(Set, Capsule ? Capsule->GetUnscaledCapsuleHalfHeight() : 0.f, Capsule ? Capsule->GetUnscaledCapsuleRadius() : 0.f);
	FGSTN_VolumeFindings All = Findings;
	// Part sets named by any component of the Blueprint (GSTNParts' UGSTN_PartsAttachComponent::DefaultPartSet), read by reflection
	if (Set && Blueprint.GeneratedClass)
	{
		TArray<const UObject*> Templates;
		if (const AActor* Default = Cast<AActor>(Blueprint.GeneratedClass->GetDefaultObject(false)))
		{
			for (const UActorComponent* Component : Default->GetComponents())
			{
				Templates.Add(Component);
			}
		}
		for (const UBlueprintGeneratedClass* Generated = Cast<UBlueprintGeneratedClass>(Blueprint.GeneratedClass); Generated;
			Generated = Cast<UBlueprintGeneratedClass>(Generated->GetSuperClass()))
		{
			if (const USimpleConstructionScript* Script = Generated->SimpleConstructionScript)
			{
				for (const USCS_Node* Node : Script->GetAllNodes())
				{
					if (Node && Node->ComponentTemplate)
					{
						Templates.Add(Node->ComponentTemplate);
					}
				}
			}
		}
		for (const UObject* Template : Templates)
		{
			const FSoftObjectProperty* PartSetProperty = Template ? CastField<FSoftObjectProperty>(Template->GetClass()->FindPropertyByName(TEXT("DefaultPartSet"))) : nullptr;
			const UObject* PartSet = PartSetProperty ? PartSetProperty->GetPropertyValue_InContainer(Template).LoadSynchronous() : nullptr;
			for (const FString& Missing : FindMissingPartHurtboxes(PartSet, Set))
			{
				All.Errors.Add(FText::Format(LOCTEXT("PartMissingHurtbox", "Il PartSet {0} nomina una hurtbox che l'HurtboxSet {1} non ha ({2})."),
					FText::FromString(PartSet->GetName()), FText::FromString(Set->GetName()), FText::FromString(Missing)));
			}
		}
	}
	for (const FText& Error : All.Errors)
	{
		AssetFails(InAsset, Error);
	}
	for (const FText& Warning : All.Warnings)
	{
		AssetWarning(InAsset, Warning);
	}
	if (All.Errors.IsEmpty())
	{
		AssetPasses(InAsset);
	}
	return GetValidationResult();
}

#undef LOCTEXT_NAMESPACE
