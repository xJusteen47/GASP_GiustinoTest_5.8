#include "GSTN_TagVisibilityComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"

UGSTN_TagVisibilityComponent::UGSTN_TagVisibilityComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

USceneComponent* UGSTN_TagVisibilityComponent::FindNamed(FName Name)
{
	if (const TWeakObjectPtr<USceneComponent>* Found = Cache.Find(Name); Found && Found->IsValid())
	{
		return Found->Get();
	}
	USceneComponent* Result = nullptr;
	if (const AActor* Owner = GetOwner())
	{
		TInlineComponentArray<USceneComponent*> Components(Owner);
		for (USceneComponent* Component : Components)
		{
			if (Component && Component->GetFName() == Name)
			{
				Result = Component;
				break;
			}
		}
	}
	Cache.Add(Name, Result);
	return Result;
}

void UGSTN_TagVisibilityComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	FGameplayTagContainer Tags;
	if (const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		AbilitySystem->GetOwnedGameplayTags(Tags);
	}
	TMap<FName, bool> Visible;
	for (const FGSTN_TagVisibilityRule& Rule : Rules)
	{
		const bool bHolds = Tags.HasAll(Rule.RequireAll) && !Tags.HasAny(Rule.BlockAny);
		for (const FName Name : Rule.Components)
		{
			bool& bState = Visible.FindOrAdd(Name, true);
			bState = bState && bHolds;
		}
	}
	for (const TPair<FName, bool>& Pair : Visible)
	{
		if (USceneComponent* Component = FindNamed(Pair.Key); Component && Component->IsVisible() != Pair.Value)
		{
			Component->SetVisibility(Pair.Value, true);
		}
	}
}
