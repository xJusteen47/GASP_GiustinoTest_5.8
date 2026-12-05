// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Details/GSTN_KitMoveMap.h"

#include "Abilities/GameplayAbility.h"
#include "Input/GSTN_CommandBindings.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Kits/GSTN_WeaponDefinition.h"

#define LOCTEXT_NAMESPACE "GSTNKitMoveMap"

namespace GSTNKitMoveMapPrivate
{
	/** The last part of a tag (Input.Context.Airborne -> Airborne) */
	static FString Leaf(const FGameplayTag& Tag)
	{
		const FString Name = Tag.ToString();
		int32 Dot = INDEX_NONE;
		return Name.FindLastChar(TEXT('.'), Dot) ? Name.Mid(Dot + 1) : Name;
	}

	static FString AbilityName(const FGSTN_AbilityBinding& Binding)
	{
		FString Name;
		if (!Binding.Move.IsNull())
		{
			// The move's class, when the move is in memory (the table never loads it: Read does, the pure Build may not)
			if (const UGSTN_MoveDefinition* Move = Binding.Move.Get())
			{
				Name = Move->GetBehaviourPath().GetAssetName();
			}
		}
		else if (!Binding.Ability.IsNull())
		{
			Name = Binding.Ability.GetAssetName();
		}
		Name.RemoveFromEnd(TEXT("_C"));
		return Name;
	}

	static FString MoveName(const FGSTN_AbilityBinding& Binding)
	{
		if (Binding.Move.IsNull())
		{
			return FString();
		}
		FString Name = Binding.Move.GetAssetName();
		if (const UGSTN_MoveDefinition* Move = Binding.Move.Get())
		{
			if (const FGSTN_MoveVariant* Variant = Move->ResolveVariant(); Variant && !Variant->Label.IsNone())
			{
				Name += FString::Printf(TEXT(" (%s)"), *Variant->Label.ToString());
			}
		}
		return Name;
	}

	static bool SameKeyBefore(const TArray<FGSTN_AbilityBinding>& Bindings, int32 Index)
	{
		for (int32 Other = 0; Other < Bindings.Num(); ++Other)
		{
			if (Other != Index && Bindings[Other].HasSameKey(Bindings[Index]))
			{
				return true;
			}
		}
		return false;
	}
}

FString FGSTN_KitMoveMap::ContextLabel(const FGSTN_TagRequirements& Requirements)
{
	using namespace GSTNKitMoveMapPrivate;
	TArray<FString> Parts;
	FString Base;
	for (const FGameplayTag& Tag : Requirements.RequireTags)
	{
		const FString LeafName = GSTNKitMoveMapPrivate::Leaf(Tag);
		if (Tag.ToString().StartsWith(TEXT("Input.Context.")) && Base.IsEmpty())
		{
			Base = LeafName == TEXT("Grounded") ? TEXT("Ground") : LeafName == TEXT("Airborne") ? TEXT("Air") : LeafName == TEXT("OnWall") ? TEXT("Wall") : LeafName;
		}
		else
		{
			Parts.Add(LeafName);
		}
	}
	for (const FGameplayTag& Tag : Requirements.IgnoreTags)
	{
		Parts.Add(TEXT("not ") + GSTNKitMoveMapPrivate::Leaf(Tag));
	}
	Parts.Insert(Base.IsEmpty() ? FString(TEXT("Any")) : Base, 0);
	return FString::Join(Parts, TEXT(", "));
}

TArray<FGSTN_MoveMapRow> FGSTN_KitMoveMap::Build(const TArray<FGameplayTag>& Commands, const TArray<FGSTN_AbilityBinding>& KitBindings,
	const TArray<FGSTN_AbilityBinding>& WeaponBindings, const FString& WeaponName)
{
	using namespace GSTNKitMoveMapPrivate;
	TArray<FGSTN_MoveMapRow> Rows;
	TSet<FGameplayTag> Bound;
	auto AddSource = [&](const TArray<FGSTN_AbilityBinding>& Bindings, const FString& Source, bool bWeapon)
	{
		for (int32 Index = 0; Index < Bindings.Num(); ++Index)
		{
			const FGSTN_AbilityBinding& Binding = Bindings[Index];
			FGSTN_MoveMapRow& Row = Rows.AddDefaulted_GetRef();
			Row.Command = Binding.Command;
			Row.Context = ContextLabel(Binding.Requirements);
			Row.Move = MoveName(Binding);
			Row.MovePath = Binding.Move.ToSoftObjectPath();
			Row.Ability = AbilityName(Binding);
			Row.Source = Source;
			Bound.Add(Binding.Command);
			if (SameKeyBefore(Bindings, Index))
			{
				Row.Status = EGSTN_MoveMapStatus::Conflict;
			}
			else if (bWeapon && KitBindings.ContainsByPredicate([&Binding](const FGSTN_AbilityBinding& Kit) { return Kit.HasSameKey(Binding); }))
			{
				Row.Status = EGSTN_MoveMapStatus::Shadowed;
			}
			else if (Binding.Ability.IsNull() && Binding.Move.IsNull())
			{
				Row.Status = EGSTN_MoveMapStatus::NoAbility;
			}
		}
	};
	AddSource(KitBindings, TEXT("Kit"), false);
	AddSource(WeaponBindings, WeaponName.IsEmpty() ? FString(TEXT("Weapon")) : TEXT("Weapon: ") + WeaponName, true);
	for (const FGameplayTag& Command : Commands)
	{
		if (Command.IsValid() && !Bound.Contains(Command))
		{
			FGSTN_MoveMapRow& Row = Rows.AddDefaulted_GetRef();
			Row.Command = Command;
			Row.Context = TEXT("-");
			Row.Source = TEXT("-");
			Row.Status = EGSTN_MoveMapStatus::Unbound;
		}
	}
	Rows.StableSort([](const FGSTN_MoveMapRow& A, const FGSTN_MoveMapRow& B)
	{
		const FString CommandA = A.Command.ToString();
		const FString CommandB = B.Command.ToString();
		return CommandA != CommandB ? CommandA < CommandB : A.Context < B.Context;
	});
	return Rows;
}

TArray<FGSTN_MoveMapRow> FGSTN_KitMoveMap::Read(const UGSTN_PrimaryKitDefinition& Kit)
{
	TArray<FGameplayTag> Commands;
	Kit.CommandSet.GetCommands(Kit.CommandSet.ResolveBaseSet(), Commands);
	// The moves in memory, so the table shows their class and variant (editor only: the Details panel)
	for (const FGSTN_AbilityBinding& Binding : Kit.KitBindings)
	{
		Binding.Move.LoadSynchronous();
	}
	TArray<FGSTN_AbilityBinding> WeaponBindings;
	FString WeaponName;
	if (const UGSTN_WeaponDefinition* Weapon = Kit.PrimaryWeapon.LoadSynchronous())
	{
		Weapon->GetEffectiveBindings(WeaponBindings);
		WeaponName = Weapon->GetName();
	}
	return Build(Commands, Kit.KitBindings, WeaponBindings, WeaponName);
}

FText FGSTN_KitMoveMap::StatusText(EGSTN_MoveMapStatus Status)
{
	switch (Status)
	{
	case EGSTN_MoveMapStatus::NoAbility: return LOCTEXT("NoAbility", "senza mossa né abilità");
	case EGSTN_MoveMapStatus::Unbound: return LOCTEXT("Unbound", "slot vuoto");
	case EGSTN_MoveMapStatus::Shadowed: return LOCTEXT("Shadowed", "coperta dal kit");
	case EGSTN_MoveMapStatus::Conflict: return LOCTEXT("Conflict", "conflitto");
	default: return FText::GetEmpty();
	}
}

#undef LOCTEXT_NAMESPACE
