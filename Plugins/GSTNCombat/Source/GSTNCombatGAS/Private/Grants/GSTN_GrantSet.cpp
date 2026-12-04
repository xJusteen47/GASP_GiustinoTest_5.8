// Combat vocabulary that needs the ability system (no Network Prediction, no Mover).

#include "Grants/GSTN_GrantSet.h"
#include "GameplayEffect.h"
#include "Attributes/GSTN_CombatAttributeSet.h"
#include "GSTN_CombatCoreTags.h"
#include "GSTN_CombatTags.h"
#include "Misc/Crc.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FPrimaryAssetType UGSTN_GrantSet::AssetType(TEXT("GSTN_GrantSet"));

FPrimaryAssetId UGSTN_GrantSet::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(AssetType, GetFName());
}

void UGSTN_GrantSet::Validate(TArray<FText>& OutErrors, TArray<FText>& OutWarnings) const
{
	if (!GrantTag.IsValid() || !GrantTag.MatchesTag(GSTNCombatTags::Root_Grant.GetTag()) || GrantTag == GSTNCombatTags::Root_Grant.GetTag())
	{
		OutErrors.Add(FText::FromString(TEXT("GrantTag needs one leaf under Grant (it is the set's identity and the tag projected while it is on)")));
	}
	for (const FGSTN_AbilityBinding& Binding : Bindings)
	{
		if (!Binding.Command.IsValid() || (Binding.Ability.IsNull() && Binding.Move.IsNull()))
		{
			OutWarnings.Add(FText::FromString(TEXT("A binding without a command or an ability does nothing")));
		}
	}
	TSet<const UClass*> EffectClasses;
	for (const FGSTN_GrantEffect& Effect : Effects)
	{
		if (!Effect.Effect)
		{
			OutWarnings.Add(FText::FromString(TEXT("An effect entry without a class does nothing")));
			continue;
		}
		bool bAlready = false;
		EffectClasses.Add(Effect.Effect.Get(), &bAlready);
		if (bAlready)
		{
			// Removal is by class: the second entry would be removed with the first and applied over it
			OutErrors.Add(FText::Format(FText::FromString(TEXT("{0} is listed twice: one effect class per set")), FText::FromString(Effect.Effect->GetName())));
		}
		if (Effect.Effect->IsChildOf(UGSTN_GE_GrantMovement::StaticClass())
			&& (!Effect.SetByCaller.Contains(GSTNCombatTags::SetByCaller_Grant_AirJumps.GetTag()) || !Effect.SetByCaller.Contains(GSTNCombatTags::SetByCaller_Grant_GravityScale.GetTag())))
		{
			OutErrors.Add(FText::FromString(TEXT("The grant movement effect needs both Combat.SetByCaller.Grant.AirJumps and .GravityScale (a missing one reads as 0: no gravity)")));
		}
		const UGameplayEffect* Default = Effect.Effect->GetDefaultObject<UGameplayEffect>();
		if (Default && Default->DurationPolicy != EGameplayEffectDurationType::Infinite)
		{
			OutWarnings.Add(FText::Format(FText::FromString(TEXT("{0} is not infinite: it would end on its own while the set is still on")), FText::FromString(Effect.Effect->GetName())));
		}
	}
	if (Abilities.ContainsByPredicate([](const TSoftClassPtr<UGameplayAbility>& Ability) { return Ability.IsNull(); }))
	{
		OutWarnings.Add(FText::FromString(TEXT("Abilities has an empty entry")));
	}
}

#if WITH_EDITOR
EDataValidationResult UGSTN_GrantSet::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TArray<FText> Errors;
	TArray<FText> Warnings;
	Validate(Errors, Warnings);
	for (const FText& Error : Errors)
	{
		Context.AddError(Error);
	}
	for (const FText& Warning : Warnings)
	{
		Context.AddWarning(Warning);
	}
	if (!Errors.IsEmpty())
	{
		Result = EDataValidationResult::Invalid;
	}
	else if (!UGSTN_GrantSettings::Get().WorldGrantSets.ContainsByPredicate([This = FSoftObjectPath(this)](const TSoftObjectPtr<UGSTN_GrantSet>& Entry) { return Entry.ToSoftObjectPath() == This; }))
	{
		Context.AddWarning(FText::FromString(TEXT("Not listed in Project Settings > Plugins > GSTN Grant Sets: no source can turn it on")));
	}
	return Result;
}

void UGSTN_GrantSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	FGSTN_GrantRegistry::Invalidate();
}
#endif

namespace
{
	struct FGrantRegistryCache
	{
		bool bBuilt = false;
		bool bOverride = false;
		TArray<const UGSTN_GrantSet*> Sets;
		/** Keeps the loaded sets alive: the settings hold them by soft path only */
		TArray<TStrongObjectPtr<UGSTN_GrantSet>> Keep;
		uint32 Signature = 0;
	};

	FGrantRegistryCache& Cache()
	{
		static FGrantRegistryCache Instance;
		return Instance;
	}

	void Build()
	{
		FGrantRegistryCache& Registry = Cache();
		if (Registry.bBuilt)
		{
			return;
		}
		Registry.bBuilt = true;
		Registry.Sets.Reset();
		Registry.Keep.Reset();
		Registry.Signature = 0;

		// Sorted by path, case-insensitively, de-duplicated: the index depends on the content only, never on the order in the ini
		TArray<FSoftObjectPath> Paths;
		for (const TSoftObjectPtr<UGSTN_GrantSet>& Entry : UGSTN_GrantSettings::Get().WorldGrantSets)
		{
			if (!Entry.IsNull())
			{
				Paths.AddUnique(Entry.ToSoftObjectPath());
			}
		}
		Paths.Sort([](const FSoftObjectPath& A, const FSoftObjectPath& B) { return A.ToString().Compare(B.ToString(), ESearchCase::IgnoreCase) < 0; });
		for (const FSoftObjectPath& Path : Paths)
		{
			// A set that does not load keeps its place (null), so the sets after it keep their index on every machine
			UGSTN_GrantSet* Set = Cast<UGSTN_GrantSet>(Path.TryLoad());
			Registry.Sets.Add(Set);
			if (Set)
			{
				Registry.Keep.Emplace(Set);
			}
			const FString Text = Path.ToString().ToLower();
			Registry.Signature = FCrc::StrCrc32(*Text, Registry.Signature);
		}
		check(Registry.Sets.Num() < MAX_uint16);
	}
}

const TArray<const UGSTN_GrantSet*>& FGSTN_GrantRegistry::GetSets()
{
	Build();
	return Cache().Sets;
}

uint16 FGSTN_GrantRegistry::IndexOf(const UGSTN_GrantSet* Set)
{
	if (!Set)
	{
		return 0;
	}
	const int32 Index = GetSets().IndexOfByKey(Set);
	return Index == INDEX_NONE ? 0 : static_cast<uint16>(Index + 1);
}

const UGSTN_GrantSet* FGSTN_GrantRegistry::Find(uint16 Index)
{
	const TArray<const UGSTN_GrantSet*>& Sets = GetSets();
	return Index > 0 && Sets.IsValidIndex(Index - 1) ? Sets[Index - 1] : nullptr;
}

uint32 FGSTN_GrantRegistry::GetSignature()
{
	Build();
	return Cache().Signature;
}

void FGSTN_GrantRegistry::Invalidate()
{
	FGrantRegistryCache& Registry = Cache();
	Registry.bBuilt = false;
	Registry.bOverride = false;
	Registry.Sets.Reset();
	Registry.Keep.Reset();
	Registry.Signature = 0;
}

void FGSTN_GrantRegistry::SetOverrideForTests(const TArray<const UGSTN_GrantSet*>& Sets)
{
	FGrantRegistryCache& Registry = Cache();
	Registry.bBuilt = true;
	Registry.bOverride = true;
	Registry.Sets = Sets;
	Registry.Signature = 0;
	for (const UGSTN_GrantSet* Set : Sets)
	{
		const FString Text = GetPathNameSafe(Set).ToLower();
		Registry.Signature = FCrc::StrCrc32(*Text, Registry.Signature);
	}
}

UGSTN_GE_GrantMovement::UGSTN_GE_GrantMovement()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	const auto AddByCaller = [this](const FGameplayAttribute& Attribute, const FGameplayTag& Key, EGameplayModOp::Type Op)
	{
		FSetByCallerFloat ByCaller;
		ByCaller.DataTag = Key;
		FGameplayModifierInfo Info;
		Info.Attribute = Attribute;
		Info.ModifierOp = Op;
		Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(ByCaller);
		Modifiers.Add(Info);
	};
	// Native tags, not requests by name: a class default is built when the module loads
	AddByCaller(UGSTN_CombatAttributeSet::GetAirJumpCountAttribute(), GSTNCombatTags::SetByCaller_Grant_AirJumps, EGameplayModOp::AddBase);
	AddByCaller(UGSTN_CombatAttributeSet::GetJumpRiseGravityScaleAttribute(), GSTNCombatTags::SetByCaller_Grant_GravityScale, EGameplayModOp::MultiplyCompound);
	AddByCaller(UGSTN_CombatAttributeSet::GetJumpCutGravityScaleAttribute(), GSTNCombatTags::SetByCaller_Grant_GravityScale, EGameplayModOp::MultiplyCompound);
	AddByCaller(UGSTN_CombatAttributeSet::GetFallGravityScaleAttribute(), GSTNCombatTags::SetByCaller_Grant_GravityScale, EGameplayModOp::MultiplyCompound);
}
