// Backpacks, ability layer: what the backpack does to a loadout and to the pawn's look.

#include "GSTN_BackpackLoadout.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayEffect.h"
#include "GSTN_BackpackDefinition.h"
#include "GSTN_BackpackTypes.h"
#include "Attributes/GSTN_CombatAttributeSet.h"
#include "Cosmetics/GSTN_EquipmentVisual.h"
#include "Loadout/GSTN_CompiledBindingTable.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Grants/GSTN_GrantLoadout.h"
#include "Loadout/GSTN_LoadoutExtensions.h"
#include "Loadout/GSTN_LoadoutRules.h"

const FName FGSTN_BackpackLoadout::ExtensionId(TEXT("GSTN.Backpack"));
const FName FGSTN_BackpackLoadout::AttachmentProviderId(TEXT("GSTN.Backpack"));
const FName FGSTN_BackpackLoadout::ExtraAirJumpsName(TEXT("GSTN.Backpack.ExtraAirJumps"));
const FName FGSTN_BackpackLoadout::GlideGravityScaleName(TEXT("GSTN.Backpack.GlideGravityScale"));
const FName FGSTN_BackpackLoadout::GlideMaxFallSpeedName(TEXT("GSTN.Backpack.GlideMaxFallSpeed"));

UGSTN_GE_BackpackMovement::UGSTN_GE_BackpackMovement()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	const auto AddByCaller = [this](const FGameplayAttribute& Attribute, FName Name)
	{
		FSetByCallerFloat ByCaller;
		ByCaller.DataName = Name;
		FGameplayModifierInfo Info;
		Info.Attribute = Attribute;
		Info.ModifierOp = EGameplayModOp::AddBase;
		Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(ByCaller);
		Modifiers.Add(Info);
	};
	AddByCaller(UGSTN_CombatAttributeSet::GetAirJumpCountAttribute(), FGSTN_BackpackLoadout::ExtraAirJumpsName);
	AddByCaller(UGSTN_CombatAttributeSet::GetGlideGravityScaleAttribute(), FGSTN_BackpackLoadout::GlideGravityScaleName);
	AddByCaller(UGSTN_CombatAttributeSet::GetGlideMaxFallSpeedAttribute(), FGSTN_BackpackLoadout::GlideMaxFallSpeedName);
}

const UGSTN_BackpackDefinition* FGSTN_BackpackLoadout::ResolveBackpack(const FGSTN_LoadoutData& Loadout, TArray<FString>* OutWarnings)
{
	const FSoftObjectPath Path = FGSTN_BackpackLoadoutRules::GetBackpack(Loadout);
	if (!Path.IsValid())
	{
		return nullptr;
	}
	const UGSTN_BackpackDefinition* Backpack = Cast<UGSTN_BackpackDefinition>(Path.TryLoad());
	if (!Backpack && OutWarnings)
	{
		OutWarnings->Add(FString::Printf(TEXT("Backpack: %s is not a backpack asset; carried as nothing"), *Path.ToString()));
	}
	return Backpack;
}

void FGSTN_BackpackLoadout::ContributeCompileInput(const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input)
{
	const UGSTN_BackpackDefinition* Backpack = Context.Resolved ? ResolveBackpack(Context.Resolved->Loadout) : nullptr;
	if (!Backpack)
	{
		return;
	}
	for (const FGSTN_AbilityBinding& Binding : Backpack->Abilities)
	{
		Input.Kit.Bindings.Add(FGSTN_LoadoutAssembly::MakeBindingInput(Binding));
	}
	for (const TSoftClassPtr<UGameplayAbility>& Passive : Backpack->Passives)
	{
		if (!Passive.IsNull())
		{
			Input.Kit.Passives.AddUnique(Passive.ToSoftObjectPath());
		}
	}
}

void FGSTN_BackpackLoadout::ContributeRulesView(const FGSTN_LoadoutExtensionContext& Context, FGSTN_LoadoutRulesView& View)
{
	const UGSTN_BackpackDefinition* Backpack = ResolveBackpack(View.Loadout, &View.Table.Warnings);
	if (!Backpack || Backpack->CompatibleSupportWeapons.IsEmpty())
	{
		return;
	}
	// A feeding backpack without the weapon it feeds is allowed (the player may pick one up later): a note, never an error
	bool bFeedsOne = false;
	for (int32 Index = 1; Index < View.Weapons.Num() && !bFeedsOne; ++Index)
	{
		bFeedsOne = Backpack->CompatibleSupportWeapons.Matches(View.Weapons[Index].Tags);
	}
	if (!bFeedsOne)
	{
		View.Table.Warnings.Add(FString::Printf(TEXT("Backpack: %s feeds no carried support weapon"), *Backpack->GetName()));
	}
}

void FGSTN_BackpackLoadout::ContributeLoadoutGrants(const FGSTN_LoadoutExtensionContext& Context, TArray<FGSTN_ResolvedGrant>& OutGrants)
{
	const UGSTN_BackpackDefinition* Backpack = Context.Resolved ? ResolveBackpack(Context.Resolved->Loadout) : nullptr;
	if (!Backpack)
	{
		return;
	}
	FGSTN_ResolvedGrant Grant;
	if (!Backpack->Movement.IsNone())
	{
		FGSTN_ResolvedGrant::FEffect& Movement = Grant.Effects.AddDefaulted_GetRef();
		Movement.Class = UGSTN_GE_BackpackMovement::StaticClass();
		Movement.SetByCallerNames.Add(ExtraAirJumpsName, static_cast<float>(Backpack->Movement.ExtraAirJumps));
		Movement.SetByCallerNames.Add(GlideGravityScaleName, Backpack->Movement.GlideGravityScale);
		Movement.SetByCallerNames.Add(GlideMaxFallSpeedName, Backpack->Movement.GlideMaxFallSpeed);
	}
	for (const TSubclassOf<UGameplayEffect>& Effect : Backpack->Effects)
	{
		if (Effect && !Grant.Effects.ContainsByPredicate([&Effect](const FGSTN_ResolvedGrant::FEffect& Each) { return Each.Class == Effect; }))
		{
			Grant.Effects.AddDefaulted_GetRef().Class = Effect;
		}
	}
	if (Grant.Effects.Num() > 0)
	{
		OutGrants.Add(MoveTemp(Grant));
	}
}

void FGSTN_BackpackLoadout::GatherVisual(const UGSTN_BackpackDefinition& Backpack, TArray<FGSTN_AttachmentRequest>& OutRequests)
{
	for (const FGSTN_AttachmentRequest& Part : Backpack.Visual.Parts)
	{
		FGSTN_AttachmentRequest& Request = OutRequests.Add_GetRef(Part);
		if (Request.Socket.IsNone() && Request.ParentSlot.IsNone())
		{
			Request.ParentSlot = GSTNEquipment::Slot_ImplantBack;
			Request.Socket = GSTNEquipment::Socket_ConnectorBackpack;
		}
	}
}

void FGSTN_BackpackAttachmentProvider::GatherAttachments(const FGSTN_AttachmentContext& Context, TArray<FGSTN_AttachmentRequest>& OutRequests) const
{
	if (!Context.Resolved)
	{
		return;
	}
	if (const UGSTN_BackpackDefinition* Backpack = FGSTN_BackpackLoadout::ResolveBackpack(Context.Resolved->Loadout))
	{
		FGSTN_BackpackLoadout::GatherVisual(*Backpack, OutRequests);
	}
}
