// Combat simulation (GAS-NPP fork).

#include "Simulation/GSTN_GrantTickExtension.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Grants/GSTN_GrantLoadout.h"

namespace
{
	void RemoveEffects(UAbilitySystemComponent& AbilitySystem, const FGSTN_ResolvedGrant& Grant)
	{
		for (const FGSTN_ResolvedGrant::FEffect& Effect : Grant.Effects)
		{
			AbilitySystem.RemoveActiveGameplayEffectBySourceEffect(Effect.Class, nullptr);
		}
	}

	void ApplyEffects(UAbilitySystemComponent& AbilitySystem, const FGSTN_ResolvedGrant& Grant)
	{
		for (const FGSTN_ResolvedGrant::FEffect& Effect : Grant.Effects)
		{
			AbilitySystem.RemoveActiveGameplayEffectBySourceEffect(Effect.Class, nullptr);
			const FGameplayEffectSpecHandle Spec = AbilitySystem.MakeOutgoingSpec(Effect.Class, 1.f, AbilitySystem.MakeEffectContext());
			if (!Spec.IsValid())
			{
				continue;
			}
			for (const TPair<FGameplayTag, float>& Magnitude : Effect.SetByCaller)
			{
				Spec.Data->SetSetByCallerMagnitude(Magnitude.Key, Magnitude.Value);
			}
			AbilitySystem.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
	}

	/** Is the set at SetIndex on in Active, from any source? Every stored source resolves through the registry index; the weapon has its own table */
	bool IsOn(const FGSTN_ActiveGrantList& Active, bool bWeapon, uint16 SetIndex)
	{
		return Active.ContainsByPredicate([bWeapon, SetIndex](const FGSTN_ActiveGrant& Grant)
		{
			return Grant.SetIndex == SetIndex && ((Grant.Source == GSTNGrantSources::Weapon) == bWeapon);
		});
	}
}

void FGSTN_GrantTickExtension::OnCombatHook(EGSTN_CombatHookPoint Point, FGSTN_CombatTickContext& Context)
{
	if (Point != EGSTN_CombatHookPoint::BeforeTagProjection || !Context.AbilitySystem || !Context.Owner)
	{
		return;
	}
	if (!FGSTN_GrantAttach::Find(Context.Owner))
	{
		// Compiled without the grant extension (a test pawn, a tool): nothing to run
		return;
	}
	FGSTN_ActiveGrantList In;
	FGSTN_ActiveGrantList Out;
	FGSTN_GrantSlots::GatherActive(FGSTN_SyncFragmentList::Find<FGSTN_GrantFragment>(Context.In.Fragments), Context.In.Core.ActiveWeaponIndex, In);
	FGSTN_GrantSlots::GatherActive(FGSTN_SyncFragmentList::Find<FGSTN_GrantFragment>(Context.Out.Fragments), Context.Out.Core.ActiveWeaponIndex, Out);
	Step(Context.Owner, *Context.AbilitySystem, In, Out);
}

void FGSTN_GrantTickExtension::Step(const AActor* Owner, UAbilitySystemComponent& AbilitySystem, const FGSTN_ActiveGrantList& In, const FGSTN_ActiveGrantList& Out)
{
	const FGSTN_GrantAttach::FEntry* Entry = FGSTN_GrantAttach::Find(Owner);
	if (!Entry)
	{
		return;
	}

	// Removals first, so a set that goes off and another that comes on with the same effect class (or the same set taken again with a new
	// serial) ends with the new one applied
	FGSTN_ActiveGrantList Removed;
	FGSTN_ActiveGrantList Added;
	FGSTN_GrantSlots::Diff(In, Out, Removed, Added);
	for (const FGSTN_ActiveGrant& Grant : Removed)
	{
		// The same set still on from another source (or taken again with a new serial, which the apply below resets): keep its effects
		if (IsOn(Out, Grant.Source == GSTNGrantSources::Weapon, Grant.SetIndex))
		{
			continue;
		}
		if (const FGSTN_ResolvedGrant* Resolved = FGSTN_GrantAttach::Resolve(Owner, Grant.Source, Grant.SetIndex))
		{
			RemoveEffects(AbilitySystem, *Resolved);
		}
	}
	for (const FGSTN_ActiveGrant& Grant : Added)
	{
		if (const FGSTN_ResolvedGrant* Resolved = FGSTN_GrantAttach::Resolve(Owner, Grant.Source, Grant.SetIndex))
		{
			ApplyEffects(AbilitySystem, *Resolved);
		}
	}

	// Tags of every set the loadout knows, on or off: set, never added
	TMap<FGameplayTag, int32> Counts;
	const auto Project = [&](const FGSTN_ResolvedGrant& Grant, bool bOn)
	{
		if (Grant.ActiveTag.IsValid())
		{
			Counts.FindOrAdd(Grant.ActiveTag) += bOn ? 1 : 0;
		}
		for (const FGameplayTag& Tag : Grant.GrantedTags)
		{
			Counts.FindOrAdd(Tag) += bOn ? 1 : 0;
		}
	};
	for (int32 Index = 0; Index < Entry->Weapons.Num(); ++Index)
	{
		Project(Entry->Weapons[Index], IsOn(Out, true, static_cast<uint16>(Index)));
	}
	for (int32 Index = 0; Index < Entry->World.Num(); ++Index)
	{
		Project(Entry->World[Index], IsOn(Out, false, static_cast<uint16>(Index + 1)));
	}
	for (const TPair<FGameplayTag, int32>& Count : Counts)
	{
		AbilitySystem.SetLooseGameplayTagCount(Count.Key, FMath::Min(Count.Value, 1));
	}
}
