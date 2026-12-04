// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Moves/GSTN_CombatMoveAuthoring.h"

#include "Abilities/GSTN_GA_BaseCombat.h"
#include "Abilities/GSTN_GA_StanceBase.h"
#include "Animation/AnimMontage.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "GameplayAbilityBlueprint.h"
#include "Graph/GSTN_MoveGraphAuthoring.h"
#include "Hits/GSTN_HitboxTypes.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kits/GSTN_AbilityBinding.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "Misc/PackageName.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "UObject/Package.h"

namespace GSTNMoveAuthoring
{
	// The starter strike: the defaults of the examples' light attack, a starting point to retune, not a balance pass
	constexpr float StrikeRadius = 50.f;
	constexpr float StrikeReachFrom = 80.f;
	constexpr float StrikeReachTo = 160.f;
	constexpr float StrikeDamage = 6.f;
	constexpr float StrikeBaseKnockback = 500.f;
	constexpr float StrikeAngleDeg = 30.f;

	/** The move events a graph move starts with, laid out in a column (name, y). On Move Frame is left out: it is opt-in (bTickMoveInBlueprint) */
	const TPair<const TCHAR*, int32> MoveEvents[] = {
		{ TEXT("K2_OnMoveStarted"), 0 },
		{ TEXT("K2_OnMoveKey"), 200 },
		{ TEXT("K2_OnMoveHitConfirmed"), 400 },
		{ TEXT("K2_OnMoveEnded"), 600 },
	};

	FString ClassName(const UClass* Class)
	{
		return Class ? Class->GetName() : FString(TEXT("(none)"));
	}

	/** A new TL_ asset Folder/Name (made unique) holding Data, dirty and announced to the asset registry */
	UGSTN_CombatTimeline* NewTimelineAsset(const FString& Folder, const FString& Name, const FGSTN_CombatTimelineData& Data, TArray<FString>& Report)
	{
		FString PackageName;
		FString AssetName;
		FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().CreateUniqueAssetName(Folder / Name, FString(), PackageName, AssetName);
		UPackage* Package = CreatePackage(*PackageName);
		UGSTN_CombatTimeline* Timeline = NewObject<UGSTN_CombatTimeline>(Package, FName(*AssetName), RF_Public | RF_Standalone | RF_Transactional);
		Timeline->Data = Data;
		FAssetRegistryModule::AssetCreated(Timeline);
		Timeline->MarkPackageDirty();
		Report.Add(FString::Printf(TEXT("timeline %s"), *PackageName));
		return Timeline;
	}

	/**
	 * A new Behaviour Blueprint Folder/Name (made unique), child of Parent, compiled. A host (bHost) plays no timeline on activation: its graph plays
	 * the phases. bEvents lays the move events in its graph. Null with OutError when it cannot be made or does not compile
	 */
	UClass* NewBehaviour(const FString& Folder, const FString& Name, UClass* Parent, bool bHost, bool bEvents, TArray<FString>& Report, FString& OutError)
	{
		if (!Parent || !FKismetEditorUtilities::CanCreateBlueprintOfClass(Parent))
		{
			OutError = FString::Printf(TEXT("cannot make a Blueprint of %s"), *ClassName(Parent));
			return nullptr;
		}
		FString PackageName;
		FString AssetName;
		FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().CreateUniqueAssetName(Folder / Name, FString(), PackageName, AssetName);
		UPackage* Package = CreatePackage(*PackageName);
		UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(Parent, Package, FName(*AssetName), BPTYPE_Normal, UGameplayAbilityBlueprint::StaticClass(),
			UBlueprintGeneratedClass::StaticClass(), FName(TEXT("GSTNCombatMoveFactory")));
		if (!Blueprint)
		{
			OutError = FString::Printf(TEXT("could not make the Blueprint %s"), *AssetName);
			return nullptr;
		}
		Blueprint->SetFlags(RF_Public | RF_Standalone | RF_Transactional);
		if (bEvents)
		{
			FString Error;
			for (const TPair<const TCHAR*, int32>& Event : MoveEvents)
			{
				if (UGSTN_MoveGraphAuthoring::AddEventNode(Blueprint, Event.Key, 0, Event.Value, Error).IsEmpty())
				{
					Report.Add(FString::Printf(TEXT("event %s not added: %s"), Event.Key, *Error));
				}
			}
		}
		TArray<FString> Messages;
		if (UGSTN_MoveGraphAuthoring::CompileAndReport(Blueprint, Messages) > 0)
		{
			OutError = FString::Printf(TEXT("%s does not compile: %s"), *AssetName, *FString::Join(Messages, TEXT(" | ")));
			return nullptr;
		}
		UObject* Defaults = Blueprint->GeneratedClass ? Blueprint->GeneratedClass->GetDefaultObject() : nullptr;
		if (bHost && Defaults)
		{
			// After the compile, so nothing regenerates the default object over it. By name: the flag is the ability's own setting
			if (FBoolProperty* Host = FindFProperty<FBoolProperty>(Blueprint->GeneratedClass, TEXT("bPlayTimelineOnActivation")))
			{
				Defaults->Modify();
				Host->SetPropertyValue_InContainer(Defaults, false);
			}
		}
		FAssetRegistryModule::AssetCreated(Blueprint);
		Blueprint->MarkPackageDirty();
		Report.Add(FString::Printf(TEXT("class %s (child of %s%s)"), *PackageName, *ClassName(Parent), bHost ? TEXT(", host") : TEXT("")));
		return Blueprint->GeneratedClass.Get();
	}
}

EGSTN_MoveKind FGSTN_NewMoveAssetOptions::KindOf(EGSTN_MoveAssetTemplate Template)
{
	switch (Template)
	{
	case EGSTN_MoveAssetTemplate::WithGraph:
		return EGSTN_MoveKind::WithGraph;
	case EGSTN_MoveAssetTemplate::Phased:
		return EGSTN_MoveKind::Phased;
	case EGSTN_MoveAssetTemplate::Stance:
		return EGSTN_MoveKind::Stance;
	default:
		return EGSTN_MoveKind::Data;
	}
}

FGSTN_NewCombatMoveOptions FGSTN_NewMoveAssetOptions::ToTimelineOptions(EGSTN_CombatMoveTemplate TimelineTemplate) const
{
	FGSTN_NewCombatMoveOptions Out;
	Out.Template = TimelineTemplate;
	Out.TotalFrames = TotalFrames;
	Out.ActiveStart = ActiveStart;
	Out.ActiveEnd = ActiveEnd;
	Out.FirstActionableFrame = FirstActionableFrame;
	Out.Montage = Montage;
	Out.MontagePlayRate = MontagePlayRate;
	Out.KeyTag = KeyTag;
	return Out;
}

FGSTN_NewCombatMoveOptions::FGSTN_NewCombatMoveOptions()
	: ParentClass(UGSTN_GA_BaseCombat::StaticClass())
{
}

TArray<FString> UGSTN_CombatMoveAuthoring::SanitizeOptions(FGSTN_NewCombatMoveOptions& Options)
{
	TArray<FString> Changes;
	auto Fix = [&Changes](int32& Value, int32 Min, int32 Max, const TCHAR* What)
	{
		const int32 Fixed = FMath::Clamp(Value, Min, FMath::Max(Min, Max));
		if (Fixed != Value)
		{
			Changes.Add(FString::Printf(TEXT("%s %d -> %d"), What, Value, Fixed));
			Value = Fixed;
		}
	};
	Fix(Options.TotalFrames, 1, MAX_int32, TEXT("total frames"));
	Fix(Options.ActiveStart, 0, Options.TotalFrames - 1, TEXT("active start"));
	Fix(Options.ActiveEnd, Options.ActiveStart, Options.TotalFrames - 1, TEXT("active end"));
	Fix(Options.FirstActionableFrame, Options.ActiveEnd + 1, Options.TotalFrames, TEXT("first actionable frame"));
	if (Options.MontagePlayRate < 0.01f)
	{
		Changes.Add(FString::Printf(TEXT("montage play rate %.3f -> 1"), Options.MontagePlayRate));
		Options.MontagePlayRate = 1.f;
	}
	if (!Options.ParentClass)
	{
		Changes.Add(TEXT("parent class (none) -> GSTN_GA_BaseCombat"));
		Options.ParentClass = UGSTN_GA_BaseCombat::StaticClass();
	}
	return Changes;
}

FGSTN_CombatTimelineData UGSTN_CombatMoveAuthoring::MakeStarterTimeline(const FGSTN_NewCombatMoveOptions& InOptions)
{
	using namespace GSTNMoveAuthoring;
	FGSTN_NewCombatMoveOptions Options = InOptions;
	SanitizeOptions(Options);

	FGSTN_CombatTimelineData Data;
	Data.TotalFrames = Options.TotalFrames;
	Data.FirstActionableFrame = Options.FirstActionableFrame;
	Data.Montage = Options.Montage;
	Data.MontagePlayRate = Options.MontagePlayRate;

	switch (Options.Template)
	{
	case EGSTN_CombatMoveTemplate::Strike:
	{
		FGSTN_HitboxSpec Box;
		Box.Shape.Type = EGSTN_ShapeType::Sphere;
		Box.Shape.Extent = FVector(StrikeRadius);
		Box.Space = EGSTN_HitboxSpace::Root;
		Box.HitGroup = 0;
		// Keys are relative to the track start: from close to far over the active frames, swept so a thin hurtbox is not skipped
		FGSTN_HitboxKey From;
		From.Frame = 0;
		From.Offset = FVector(StrikeReachFrom, 0.0, 0.0);
		FGSTN_HitboxKey To;
		To.Frame = Options.ActiveEnd - Options.ActiveStart;
		To.Offset = FVector(StrikeReachTo, 0.0, 0.0);
		Box.Keys = { From, To };
		Box.bSweepBetweenFrames = true;
		Box.Data.Damage = StrikeDamage;
		Box.Data.BaseKnockback = StrikeBaseKnockback;
		Box.Data.AngleDeg = StrikeAngleDeg;

		FGSTN_TimelineTrack_Hitbox Track;
		Track.StartFrame = Options.ActiveStart;
		Track.EndFrame = Options.ActiveEnd + 1;
		Track.Hitboxes.Add(Box);
		Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_Hitbox>(Track));
		break;
	}
	case EGSTN_CombatMoveTemplate::Action:
	{
		FGSTN_TimelineTrack_Event Key;
		Key.StartFrame = Options.ActiveStart;
		Key.EndFrame = Options.ActiveStart + 1;
		Key.KeyTag = Options.KeyTag;
		Data.Tracks.Add(TInstancedStruct<FGSTN_TimelineTrack>::Make<FGSTN_TimelineTrack_Event>(Key));
		break;
	}
	case EGSTN_CombatMoveTemplate::Empty:
		break;
	}
	return Data;
}

bool UGSTN_CombatMoveAuthoring::IsCombatMoveBlueprint(const UBlueprint* Blueprint)
{
	return Blueprint && Blueprint->ParentClass && Blueprint->ParentClass->IsChildOf(UGSTN_GA_BaseCombat::StaticClass());
}

FString UGSTN_CombatMoveAuthoring::TimelineAssetNameFor(const FString& MoveName)
{
	FString Base = MoveName;
	Base.RemoveFromStart(TEXT("GA_"), ESearchCase::CaseSensitive);
	return TEXT("TL_") + (Base.IsEmpty() ? FString(TEXT("Move")) : Base);
}

UBlueprint* UGSTN_CombatMoveAuthoring::CreateCombatMove(const FString& FolderPath, const FString& AssetName, FGSTN_NewCombatMoveOptions Options,
	FString& OutReport, FString& OutError)
{
	OutReport.Reset();
	OutError.Reset();
	const FString PackageName = FolderPath / AssetName;
	if (AssetName.IsEmpty() || !FPackageName::IsValidLongPackageName(PackageName))
	{
		OutError = FString::Printf(TEXT("%s is not a valid asset path (a mounted root such as /Game/Moves, then a name)"), *PackageName);
		return nullptr;
	}
	if (FPackageName::DoesPackageExist(PackageName) || FindPackage(nullptr, *PackageName))
	{
		OutError = FString::Printf(TEXT("%s already exists"), *PackageName);
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackageName);
	UBlueprint* Blueprint = CreateCombatMoveIn(Package, FName(*AssetName), RF_Public | RF_Standalone | RF_Transactional, MoveTemp(Options), OutReport, OutError);
	if (Blueprint)
	{
		FAssetRegistryModule::AssetCreated(Blueprint);
	}
	return Blueprint;
}

UBlueprint* UGSTN_CombatMoveAuthoring::CreateCombatMoveIn(UObject* Outer, FName Name, EObjectFlags Flags, FGSTN_NewCombatMoveOptions Options,
	FString& OutReport, FString& OutError)
{
	using namespace GSTNMoveAuthoring;
	OutReport.Reset();
	OutError.Reset();
	TArray<FString> Report = SanitizeOptions(Options);
	UClass* Parent = Options.ParentClass.Get();
	if (!Outer || Name.IsNone() || !Parent->IsChildOf(UGSTN_GA_BaseCombat::StaticClass()) || !FKismetEditorUtilities::CanCreateBlueprintOfClass(Parent))
	{
		OutError = FString::Printf(TEXT("cannot make a combat move of class %s"), *ClassName(Parent));
		return nullptr;
	}

	// The asset is a Gameplay Ability Blueprint (the engine shows it as one), with a plain K2 event graph: the move events are Blueprint
	// events of the parent class, which any K2 graph can override, and the graph authoring library finds that graph by its standard name
	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(Parent, Outer, Name, BPTYPE_Normal, UGameplayAbilityBlueprint::StaticClass(),
		UBlueprintGeneratedClass::StaticClass(), FName(TEXT("GSTNCombatMoveFactory")));
	if (!Blueprint)
	{
		OutError = FString::Printf(TEXT("could not make the Blueprint %s"), *Name.ToString());
		return nullptr;
	}
	Blueprint->SetFlags(Flags);

	if (Options.bAddMoveEvents)
	{
		FString Error;
		for (const TPair<const TCHAR*, int32>& Event : MoveEvents)
		{
			if (UGSTN_MoveGraphAuthoring::AddEventNode(Blueprint, Event.Key, 0, Event.Value, Error).IsEmpty())
			{
				Report.Add(FString::Printf(TEXT("event %s not added: %s"), Event.Key, *Error));
			}
		}
	}
	TArray<FString> Messages;
	if (UGSTN_MoveGraphAuthoring::CompileAndReport(Blueprint, Messages) > 0)
	{
		OutError = FString::Printf(TEXT("%s does not compile: %s"), *Name.ToString(), *FString::Join(Messages, TEXT(" | ")));
		return Blueprint;
	}

	// The class defaults last: after the compile, so nothing regenerates the default object over them
	UGSTN_GA_BaseCombat* Defaults = Blueprint->GeneratedClass ? Cast<UGSTN_GA_BaseCombat>(Blueprint->GeneratedClass->GetDefaultObject()) : nullptr;
	if (!Defaults)
	{
		OutError = FString::Printf(TEXT("%s has no class default object"), *Name.ToString());
		return Blueprint;
	}
	const FGSTN_CombatTimelineData Starter = MakeStarterTimeline(Options);
	Defaults->Modify();
	if (Options.bTimelineAsAsset)
	{
		const FString Folder = FPackageName::GetLongPackagePath(Outer->GetOutermost()->GetName());
		FString TimelinePackageName;
		FString TimelineName;
		FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().CreateUniqueAssetName(Folder / TimelineAssetNameFor(Name.ToString()),
			FString(), TimelinePackageName, TimelineName);
		UPackage* TimelinePackage = CreatePackage(*TimelinePackageName);
		UGSTN_CombatTimeline* Timeline = NewObject<UGSTN_CombatTimeline>(TimelinePackage, FName(*TimelineName), RF_Public | RF_Standalone | RF_Transactional);
		Timeline->Data = Starter;
		FAssetRegistryModule::AssetCreated(Timeline);
		Timeline->MarkPackageDirty();
		Defaults->TimelineAsset = Timeline;
		Report.Add(FString::Printf(TEXT("timeline asset %s"), *TimelinePackageName));
	}
	else
	{
		Defaults->Timeline = Starter;
	}
	Blueprint->MarkPackageDirty();
	Report.Add(FString::Printf(TEXT("%s: %s, %d frames, active %d-%d, actionable %d"), *Name.ToString(), *UEnum::GetDisplayValueAsText(Options.Template).ToString(),
		Options.TotalFrames, Options.ActiveStart, Options.ActiveEnd, Options.FirstActionableFrame));

	if (Options.Hookup.WantsBinding())
	{
		FString BindReport;
		AddMoveToKit(Blueprint->GeneratedClass.Get(), Options.Hookup, BindReport);
		Report.Add(BindReport);
	}
	OutReport = FString::Join(Report, TEXT("\n"));
	return Blueprint;
}

FString UGSTN_CombatMoveAuthoring::MoveBaseName(const FString& MoveName)
{
	FString Base = MoveName;
	Base.RemoveFromStart(TEXT("MD_"), ESearchCase::CaseSensitive);
	return Base.IsEmpty() ? FString(TEXT("Move")) : Base;
}

UGSTN_MoveDefinition* UGSTN_CombatMoveAuthoring::CreateMoveAsset(const FString& FolderPath, const FString& AssetName, FGSTN_NewMoveAssetOptions Options,
	FString& OutReport, FString& OutError)
{
	OutReport.Reset();
	OutError.Reset();
	const FString PackageName = FolderPath / AssetName;
	if (AssetName.IsEmpty() || !FPackageName::IsValidLongPackageName(PackageName))
	{
		OutError = FString::Printf(TEXT("%s is not a valid asset path (a mounted root such as /Game/Moves, then a name)"), *PackageName);
		return nullptr;
	}
	if (FPackageName::DoesPackageExist(PackageName) || FindPackage(nullptr, *PackageName))
	{
		OutError = FString::Printf(TEXT("%s already exists"), *PackageName);
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackageName);
	UGSTN_MoveDefinition* Move = CreateMoveAssetIn(Package, FName(*AssetName), RF_Public | RF_Standalone | RF_Transactional, MoveTemp(Options), OutReport, OutError);
	if (Move)
	{
		FAssetRegistryModule::AssetCreated(Move);
	}
	return Move;
}

UGSTN_MoveDefinition* UGSTN_CombatMoveAuthoring::CreateMoveAssetIn(UObject* Outer, FName Name, EObjectFlags Flags, FGSTN_NewMoveAssetOptions Options,
	FString& OutReport, FString& OutError)
{
	using namespace GSTNMoveAuthoring;
	OutReport.Reset();
	OutError.Reset();
	if (!Outer || Name.IsNone())
	{
		OutError = TEXT("no package or no name for the move");
		return nullptr;
	}
	const EGSTN_MoveKind Kind = FGSTN_NewMoveAssetOptions::KindOf(Options.Template);
	const EGSTN_CombatMoveTemplate MainTemplate = Options.Template == EGSTN_MoveAssetTemplate::Strike || Options.Template == EGSTN_MoveAssetTemplate::WithGraph
		? EGSTN_CombatMoveTemplate::Strike
		: (Options.Template == EGSTN_MoveAssetTemplate::Action ? EGSTN_CombatMoveTemplate::Action : EGSTN_CombatMoveTemplate::Empty);
	FGSTN_NewCombatMoveOptions MainOptions = Options.ToTimelineOptions(MainTemplate);
	TArray<FString> Report = SanitizeOptions(MainOptions);
	const FString Folder = FPackageName::GetLongPackagePath(Outer->GetOutermost()->GetName());
	const FString Base = MoveBaseName(Name.ToString());
	const FName Label(TEXT("v1"));

	// The class first: a move that asks for one and cannot have it is not made
	TSoftClassPtr<UGameplayAbility> Behaviour;
	if (Kind != EGSTN_MoveKind::Data)
	{
		if (Options.ExistingBehaviour)
		{
			Behaviour = TSoftClassPtr<UGameplayAbility>(Options.ExistingBehaviour.Get());
			Report.Add(FString::Printf(TEXT("reuses the class %s"), *ClassName(Options.ExistingBehaviour.Get())));
		}
		else
		{
			UClass* Parent = Kind == EGSTN_MoveKind::Stance ? UGSTN_GA_StanceBase::StaticClass() : UGSTN_GA_BaseCombat::StaticClass();
			UClass* Made = NewBehaviour(Folder, TEXT("GA_") + Base, Parent, Kind == EGSTN_MoveKind::Phased, Kind != EGSTN_MoveKind::Stance, Report, OutError);
			if (!Made)
			{
				return nullptr;
			}
			Behaviour = TSoftClassPtr<UGameplayAbility>(Made);
		}
	}

	UGSTN_MoveDefinition* Move = NewObject<UGSTN_MoveDefinition>(Outer, Name, Flags);
	Move->Kind = Kind;
	Move->Behaviour = Behaviour;
	FGSTN_MoveVariant& Variant = Move->Variants.AddDefaulted_GetRef();
	Variant.Label = Label;
	Variant.State = EGSTN_MoveVariantState::Draft;
	Variant.Timeline = NewTimelineAsset(Folder, FString::Printf(TEXT("TL_%s_%s"), *Base, *Label.ToString()), MakeStarterTimeline(MainOptions), Report);

	TArray<FName> Phases;
	if (Kind == EGSTN_MoveKind::Phased)
	{
		for (const FName Phase : Options.PhaseNames)
		{
			if (!Phase.IsNone())
			{
				Phases.AddUnique(Phase);
			}
		}
	}
	else if (Kind == EGSTN_MoveKind::Stance)
	{
		Phases = { Move->StanceEnterPhase, Move->StanceLoopPhase };
		// A stance needs a way out (the validator says so): a held guard, the designer picks another later
		Move->bStanceExitOnRelease = true;
	}
	const FGSTN_CombatTimelineData PhaseData = MakeStarterTimeline(Options.ToTimelineOptions(EGSTN_CombatMoveTemplate::Empty));
	for (const FName Phase : Phases)
	{
		Variant.Phases.Add(Phase, NewTimelineAsset(Folder, FString::Printf(TEXT("TL_%s_%s_%s"), *Base, *Phase.ToString(), *Label.ToString()), PhaseData, Report));
	}
	Move->ActiveVariant = Label;
	Move->MarkPackageDirty();
	Report.Add(FString::Printf(TEXT("%s: %s, Kind %s, variant v1 (Bozza), %d frames, %d phases"), *Name.ToString(), *UEnum::GetDisplayValueAsText(Options.Template).ToString(),
		*UEnum::GetDisplayValueAsText(Kind).ToString(), MainOptions.TotalFrames, Phases.Num()));

	if (Options.Hookup.WantsBinding())
	{
		FString BindReport;
		AddMoveAssetToKit(Move, Options.Hookup, BindReport);
		Report.Add(BindReport);
	}
	OutReport = FString::Join(Report, TEXT("\n"));
	return Move;
}

bool UGSTN_CombatMoveAuthoring::AddMoveAssetToKit(UGSTN_MoveDefinition* Move, const FGSTN_MoveKitHookup& Hookup, FString& OutReport)
{
	OutReport.Reset();
	if (!Move)
	{
		OutReport = TEXT("no move: nothing bound");
		return false;
	}
	if (!Hookup.Command.IsValid())
	{
		OutReport = TEXT("no command: pick the command the move answers (Command.Attack.Neutral...), nothing bound");
		return false;
	}
	UGSTN_PrimaryKitDefinition* Kit = Hookup.Kit.IsNull() ? nullptr : Hookup.Kit.LoadSynchronous();
	UGSTN_WeaponDefinition* Weapon = Hookup.Weapon.IsNull() ? nullptr : Hookup.Weapon.LoadSynchronous();
	FGSTN_AbilityBinding Binding;
	Binding.Command = Hookup.Command;
	Binding.Requirements = Hookup.Requirements;
	Binding.Move = Move;
	TArray<FString> Lines;
	auto Bind = [&](UObject* Asset, TArray<FGSTN_AbilityBinding>& Bindings)
	{
		Asset->Modify();
		const bool bReplaced = UpsertBinding(Bindings, Binding);
		Asset->MarkPackageDirty();
		Lines.Add(FString::Printf(TEXT("%s: %s %s -> %s (run Validate on it: the command must be in its command set)"), *Asset->GetName(),
			bReplaced ? TEXT("replaced") : TEXT("added"), *Hookup.Command.ToString(), *Move->GetName()));
	};
	if (Kit)
	{
		Bind(Kit, Kit->KitBindings);
	}
	if (Weapon)
	{
		Bind(Weapon, Weapon->Bindings);
	}
	if (!Hookup.Kit.IsNull() && !Kit)
	{
		Lines.Add(FString::Printf(TEXT("kit %s does not load"), *Hookup.Kit.ToString()));
	}
	if (!Hookup.Weapon.IsNull() && !Weapon)
	{
		Lines.Add(FString::Printf(TEXT("weapon %s does not load"), *Hookup.Weapon.ToString()));
	}
	OutReport = Lines.IsEmpty() ? FString(TEXT("no kit and no weapon named: the move is not bound")) : FString::Join(Lines, TEXT("\n"));
	return Kit || Weapon;
}

bool UGSTN_CombatMoveAuthoring::UpsertBinding(TArray<FGSTN_AbilityBinding>& Bindings, const FGSTN_AbilityBinding& Binding)
{
	for (FGSTN_AbilityBinding& Existing : Bindings)
	{
		if (Existing.HasSameKey(Binding))
		{
			Existing = Binding;
			return true;
		}
	}
	Bindings.Add(Binding);
	return false;
}

bool UGSTN_CombatMoveAuthoring::AddMoveToKit(TSubclassOf<UGameplayAbility> MoveClass, const FGSTN_MoveKitHookup& Hookup, FString& OutReport)
{
	OutReport.Reset();
	UGSTN_PrimaryKitDefinition* Kit = Hookup.Kit.IsNull() ? nullptr : Hookup.Kit.LoadSynchronous();
	UGSTN_WeaponDefinition* Weapon = Hookup.Weapon.IsNull() ? nullptr : Hookup.Weapon.LoadSynchronous();
	TArray<FString> Missing;
	if (!Hookup.Kit.IsNull() && !Kit)
	{
		Missing.Add(FString::Printf(TEXT("kit %s does not load"), *Hookup.Kit.ToString()));
	}
	if (!Hookup.Weapon.IsNull() && !Weapon)
	{
		Missing.Add(FString::Printf(TEXT("weapon %s does not load"), *Hookup.Weapon.ToString()));
	}
	FString Report;
	const bool bBound = (Kit || Weapon) && AddMoveToKitAssets(MoveClass, Kit, Weapon, Hookup.Command, Hookup.Requirements, Report);
	if (!Report.IsEmpty())
	{
		Missing.Insert(Report, 0);
	}
	if (!Kit && !Weapon && Missing.IsEmpty())
	{
		Missing.Add(TEXT("no kit and no weapon named: the move is not bound"));
	}
	OutReport = FString::Join(Missing, TEXT("\n"));
	return bBound;
}

bool UGSTN_CombatMoveAuthoring::AddMoveToKitAssets(TSubclassOf<UGameplayAbility> MoveClass, UGSTN_PrimaryKitDefinition* Kit, UGSTN_WeaponDefinition* Weapon,
	FGameplayTag Command, const FGSTN_TagRequirements& Requirements, FString& OutReport)
{
	OutReport.Reset();
	if (!MoveClass)
	{
		OutReport = TEXT("no move class: nothing bound");
		return false;
	}
	if (!Command.IsValid())
	{
		OutReport = TEXT("no command: pick the command the move answers (Command.Attack.Neutral...), nothing bound");
		return false;
	}
	FGSTN_AbilityBinding Binding;
	Binding.Command = Command;
	Binding.Requirements = Requirements;
	Binding.Ability = TSoftClassPtr<UGameplayAbility>(MoveClass.Get());

	TArray<FString> Lines;
	auto Bind = [&](UObject* Asset, TArray<FGSTN_AbilityBinding>& Bindings)
	{
		Asset->Modify();
		const bool bReplaced = UpsertBinding(Bindings, Binding);
		Asset->MarkPackageDirty();
		Lines.Add(FString::Printf(TEXT("%s: %s %s -> %s (run Validate on it: the command must be in its command set)"), *Asset->GetName(),
			bReplaced ? TEXT("replaced") : TEXT("added"), *Command.ToString(), *MoveClass->GetName()));
	};
	if (Kit)
	{
		Bind(Kit, Kit->KitBindings);
	}
	if (Weapon)
	{
		Bind(Weapon, Weapon->Bindings);
	}
	OutReport = FString::Join(Lines, TEXT("\n"));
	return !Lines.IsEmpty();
}
