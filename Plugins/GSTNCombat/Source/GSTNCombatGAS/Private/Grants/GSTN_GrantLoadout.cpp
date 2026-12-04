// Combat vocabulary that needs the ability system (no Network Prediction, no Mover).

#include "Grants/GSTN_GrantLoadout.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "Components/ActorComponent.h"
#include "GameplayEffect.h"
#include "Grants/GSTN_GrantSet.h"
#include "Grants/GSTN_GrantSlots.h"
#include "GSTN_CombatCoreTags.h"
#include "Kits/GSTN_DesignerIdentity.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Loadout/GSTN_LoadoutExtensions.h"
#include "UObject/ObjectKey.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNGrant, Log, All);

const FName FGSTN_GrantLoadout::ExtensionId(TEXT("GSTNGrants"));

namespace
{
	TMap<FObjectKey, FGSTN_GrantAttach::FEntry>& GrantAttached()
	{
		static TMap<FObjectKey, FGSTN_GrantAttach::FEntry> Map;
		return Map;
	}

	void PruneGrants()
	{
		for (auto It = GrantAttached().CreateIterator(); It; ++It)
		{
			if (!It.Key().ResolveObjectPtr())
			{
				It.RemoveCurrent();
			}
		}
	}

	void AddAbilityPath(TArray<FSoftObjectPath>& Paths, const FSoftObjectPath& Path)
	{
		if (!Path.IsNull())
		{
			Paths.AddUnique(Path);
		}
	}

	FGSTN_ResolvedGrant ResolveSet(const UGSTN_GrantSet& Set)
	{
		FGSTN_ResolvedGrant Resolved;
		Resolved.ActiveTag = Set.GrantTag;
		Resolved.GrantedTags = Set.GrantedTags;
		for (const FGSTN_GrantEffect& Effect : Set.Effects)
		{
			if (Effect.Effect)
			{
				Resolved.Effects.Add({ Effect.Effect, Effect.SetByCaller });
			}
		}
		for (const TSoftClassPtr<UGameplayAbility>& Ability : Set.Abilities)
		{
			AddAbilityPath(Resolved.Abilities, Ability.ToSoftObjectPath());
		}
		for (const FGSTN_AbilityBinding& Binding : Set.Bindings)
		{
			AddAbilityPath(Resolved.Abilities, FGSTN_LoadoutAssembly::GetBindingAbilityPath(Binding));
		}
		Resolved.Abilities.Sort([](const FSoftObjectPath& A, const FSoftObjectPath& B) { return A.ToString() < B.ToString(); });
		return Resolved;
	}

	FGSTN_ResolvedGrant ResolveWeapon(const UGSTN_WeaponDefinition* Weapon)
	{
		FGSTN_ResolvedGrant Resolved;
		if (!Weapon)
		{
			return Resolved;
		}
		TArray<FGameplayTag> Leaves;
		FGSTN_DesignerIdentity::GetIdentityLeaves(Weapon->WeaponTags, GSTNCombatTags::Root_Weapon.GetTag(), Leaves);
		// Without exactly one identity there is no tag to gate on: the passives stay usable (IsDataValid already reports the weapon)
		if (Leaves.Num() == 1)
		{
			Resolved.ActiveTag = Leaves[0];
			for (const TSoftClassPtr<UGameplayAbility>& Passive : Weapon->PassivesWhileActive)
			{
				AddAbilityPath(Resolved.Abilities, Passive.ToSoftObjectPath());
			}
		}
		return Resolved;
	}
}

const FGSTN_GrantAttach::FEntry* FGSTN_GrantAttach::Find(const AActor* Owner)
{
	return Owner ? GrantAttached().Find(FObjectKey(Owner)) : nullptr;
}

const FGSTN_ResolvedGrant* FGSTN_GrantAttach::Resolve(const AActor* Owner, uint8 Source, uint16 SetIndex)
{
	const FEntry* Entry = Find(Owner);
	if (!Entry)
	{
		return nullptr;
	}
	if (Source == GSTNGrantSources::Weapon)
	{
		return Entry->Weapons.IsValidIndex(SetIndex) ? &Entry->Weapons[SetIndex] : nullptr;
	}
	return SetIndex > 0 && Entry->World.IsValidIndex(SetIndex - 1) ? &Entry->World[SetIndex - 1] : nullptr;
}

void FGSTN_GrantAttach::Apply(const AActor* Owner, FEntry&& Entry)
{
	if (!Owner)
	{
		return;
	}
	PruneGrants();
	// G3: the effects of always-on grants the new loadout drops (a backpack taken off) must leave; one still pending from a quicker swap stays
	if (const FEntry* Previous = GrantAttached().Find(FObjectKey(Owner)))
	{
		TArray<TSubclassOf<UGameplayEffect>> Old = Previous->Retired;
		for (const FGSTN_ResolvedGrant& Grant : Previous->Loadout)
		{
			for (const FGSTN_ResolvedGrant::FEffect& Effect : Grant.Effects)
			{
				Old.AddUnique(Effect.Class);
			}
		}
		for (const TSubclassOf<UGameplayEffect>& Class : Old)
		{
			const bool bKept = Entry.Loadout.ContainsByPredicate([&Class](const FGSTN_ResolvedGrant& Grant)
			{
				return Grant.Effects.ContainsByPredicate([&Class](const FGSTN_ResolvedGrant::FEffect& Effect) { return Effect.Class == Class; });
			});
			if (Class && !bKept)
			{
				Entry.Retired.AddUnique(Class);
			}
		}
	}
	GrantAttached().Add(FObjectKey(Owner), MoveTemp(Entry));
}

void FGSTN_GrantAttach::Clear(const AActor* Owner)
{
	if (Owner)
	{
		GrantAttached().Remove(FObjectKey(Owner));
	}
}

bool FGSTN_GrantAttach::IsAbilityAllowed(const AActor* Owner, const UClass* AbilityClass, const UAbilitySystemComponent& AbilitySystem)
{
	const FEntry* Entry = Find(Owner);
	if (!Entry || !AbilityClass)
	{
		return true;
	}
	const FSoftObjectPath Path(AbilityClass);
	if (Entry->Ungated.Contains(Path))
	{
		return true;
	}
	bool bListed = false;
	const auto Check = [&](const TArray<FGSTN_ResolvedGrant>& Grants)
	{
		for (const FGSTN_ResolvedGrant& Grant : Grants)
		{
			if (Grant.ActiveTag.IsValid() && Grant.Abilities.Contains(Path))
			{
				bListed = true;
				if (AbilitySystem.HasMatchingGameplayTag(Grant.ActiveTag))
				{
					return true;
				}
			}
		}
		return false;
	};
	if (Check(Entry->Weapons) || Check(Entry->World))
	{
		return true;
	}
	return !bListed;
}

void FGSTN_GrantAttach::Reset()
{
	GrantAttached().Reset();
}

void FGSTN_GrantLoadout::ContributeCompileInput(const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input)
{
	// What the loadout grants for good before this extension adds anything: the kit's, the weapons' bindings, a backpack's, a mod's
	FGSTN_GrantAttach::FEntry Entry;
	for (const FSoftObjectPath& Path : Input.Kit.Passives)
	{
		Entry.Ungated.Add(Path);
	}
	for (const FSoftObjectPath& Path : Input.Kit.TriggeredAbilities)
	{
		Entry.Ungated.Add(Path);
	}
	for (const FGSTN_BindingInput& Binding : Input.Kit.Bindings)
	{
		Entry.Ungated.Add(Binding.Ability);
	}
	for (const FGSTN_WeaponCompileInput& Weapon : Input.Weapons)
	{
		for (const FGSTN_BindingInput& Binding : Weapon.Bindings)
		{
			Entry.Ungated.Add(Binding.Ability);
		}
	}
	Entry.Ungated.Remove(FSoftObjectPath());

	// The world sets: compiled into every loadout so a source can turn one on in any frame without a recompile
	const TArray<const UGSTN_GrantSet*>& Sets = FGSTN_GrantRegistry::GetSets();
	for (const UGSTN_GrantSet* Set : Sets)
	{
		if (!Set)
		{
			// Keeps the index of the sets after it; nothing to compile
			Entry.World.AddDefaulted();
			continue;
		}
		if (!Set->GrantTag.IsValid())
		{
			UE_LOG(LogGSTNGrant, Warning, TEXT("%s has no GrantTag: its moves are not compiled (they would be on all the time)"), *Set->GetName());
			Entry.World.AddDefaulted();
			continue;
		}
		for (const FGSTN_AbilityBinding& Binding : Set->Bindings)
		{
			FGSTN_BindingInput Compiled = FGSTN_LoadoutAssembly::MakeBindingInput(Binding);
			if (Compiled.Ability.IsNull())
			{
				continue;
			}
			Compiled.Requirements.RequireTags.AddTag(Set->GrantTag);
			Compiled.PriorityOffset += Set->BindingPriorityOffset;
			Input.Kit.Bindings.Add(MoveTemp(Compiled));
		}
		for (const TSoftClassPtr<UGameplayAbility>& Ability : Set->Abilities)
		{
			if (!Ability.IsNull())
			{
				Input.Kit.Passives.AddUnique(Ability.ToSoftObjectPath());
			}
		}
		Entry.World.Add(ResolveSet(*Set));
	}

	// The weapons' passives: granted for every weapon of the loadout, usable while that weapon is the active one
	if (Context.Resolved)
	{
		for (const UGSTN_WeaponDefinition* Weapon : Context.Resolved->Weapons)
		{
			FGSTN_ResolvedGrant Resolved = ResolveWeapon(Weapon);
			if (Weapon)
			{
				for (const TSoftClassPtr<UGameplayAbility>& Passive : Weapon->PassivesWhileActive)
				{
					if (!Passive.IsNull())
					{
						Input.Kit.Passives.AddUnique(Passive.ToSoftObjectPath());
						if (!Resolved.ActiveTag.IsValid())
						{
							Entry.Ungated.Add(Passive.ToSoftObjectPath());
						}
					}
				}
			}
			Entry.Weapons.Add(MoveTemp(Resolved));
		}
	}

	// G3: what the loadout's own pieces give while it is in place (a backpack, a mod), kept applied by the grant tick extension
	FGSTN_LoadoutExtensionRegistry::RunContributeLoadoutGrants(Context, Entry.Loadout);

	const UActorComponent* Component = Cast<UActorComponent>(Context.WorldContext);
	const AActor* Owner = Component ? Component->GetOwner() : nullptr;
	if (Owner)
	{
		// A tool or a test compiles without a pawn: the table is the same, nothing to attach
		FGSTN_GrantAttach::Apply(Owner, MoveTemp(Entry));
	}
}
