// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#include "Migration/GSTN_MoveMigration.h"

#include "Abilities/GSTN_GA_BaseCombat.h"
#include "Abilities/GSTN_GA_StanceBase.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Details/GSTN_KitMoveMap.h"
#include "Dom/JsonObject.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "FileHelpers.h"
#include "GSTNCombatEditorModule.h"
#include "Input/GSTN_CombatSettings.h"
#include "Input/GSTN_InputSettings.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "Loadout/GSTN_CompiledBindingTable.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Moves/GSTN_MoveVariantOps.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "Timeline/GSTN_PhaseBarData.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

namespace GSTNMoveMigrationPrivate
{
	/** The timeline fields, the ones a move asset carries itself: not part of the class equivalence */
	bool IsTimelineField(const FName Name)
	{
		static const TSet<FName> Fields = { TEXT("Timeline"), TEXT("TimelineAsset"), TEXT("NamedTimelines"), TEXT("PlayableTimelines") };
		return Fields.Contains(Name);
	}

	FString ShortClass(const FSoftObjectPath& Path)
	{
		FString Name = Path.GetAssetName();
		Name.RemoveFromEnd(TEXT("_C"));
		return Name;
	}

	void Metrics(const FGSTN_CombatTimelineData* Data, FGSTN_FrameTableRow& Row)
	{
		if (!Data)
		{
			Row.DataHash = TEXT("none");
			return;
		}
		const FGSTN_PhaseBarData Bar = FGSTN_PhaseBarData::Compute(*Data);
		Row.Total = Data->TotalFrames;
		Row.FirstActionable = Data->FirstActionableFrame;
		Row.Startup = Bar.bHasActive ? Bar.StartupFrames : -1;
		Row.Active = Bar.ActiveFrames;
		Row.Recovery = Bar.RecoveryFrames;
		TArray<FString> Cancels;
		int32 HitTracks = 0;
		int32 Boxes = 0;
		for (const TInstancedStruct<FGSTN_TimelineTrack>& Instance : Data->Tracks)
		{
			if (const FGSTN_TimelineTrack_CancelWindow* Cancel = Instance.GetPtr<FGSTN_TimelineTrack_CancelWindow>())
			{
				Cancels.Add(FString::Printf(TEXT("%d-%d"), Cancel->StartFrame, Cancel->EndFrame));
			}
			if (Instance.GetScriptStruct() == FGSTN_TimelineTrack_Hitbox::StaticStruct())
			{
				++HitTracks;
				Boxes += Instance.Get<FGSTN_TimelineTrack_Hitbox>().Hitboxes.Num();
			}
		}
		Row.Cancel = FString::Join(Cancels, TEXT(" "));
		Row.Hitboxes = FString::Printf(TEXT("%dt/%db"), HitTracks, Boxes);
		Row.DataHash = FGSTN_MoveVariantOps::HashTimeline(*Data);
		Row.Montage = Data->Montage.GetAssetName();
	}

	FString Csv(const FString& Value)
	{
		return Value.Contains(TEXT(",")) || Value.Contains(TEXT("\"")) ? TEXT("\"") + Value.Replace(TEXT("\""), TEXT("\"\"")) + TEXT("\"") : Value;
	}
}

FString FGSTN_FrameTableRow::Header()
{
	return TEXT("kit,source,command,context,phase,class,move,total,faf,startup,active,recovery,cancel,hitboxes,montage,datahash");
}

FString FGSTN_FrameTableRow::ToCsv() const
{
	using GSTNMoveMigrationPrivate::Csv;
	return FString::Printf(TEXT("%s,%s,%s,%s,%s,%s,%s,%d,%d,%d,%d,%d,%s,%s,%s,%s"), *Csv(Kit), *Csv(Source), *Csv(Command), *Csv(Context), *Csv(Phase), *Csv(Class),
		*Csv(Move), Total, FirstActionable, Startup, Active, Recovery, *Csv(Cancel), *Csv(Hitboxes), *Csv(Montage), *DataHash);
}

FString FGSTN_FrameTableRow::Key() const
{
	return FString::Printf(TEXT("%s|%s|%s|%s|%s"), *Kit, *Source, *Command, *Context, *Phase);
}

bool FGSTN_MoveMigration::HasGraphLogic(const UBlueprint& Blueprint, TArray<FString>* OutNodes)
{
	TArray<const UEdGraph*> Graphs;
	for (const UEdGraph* Graph : Blueprint.UbergraphPages)
	{
		Graphs.Add(Graph);
	}
	for (const UEdGraph* Graph : Blueprint.FunctionGraphs)
	{
		if (Graph && Graph->GetFName() != TEXT("UserConstructionScript"))
		{
			Graphs.Add(Graph);
		}
	}
	for (const UEdGraph* Graph : Blueprint.MacroGraphs)
	{
		Graphs.Add(Graph);
	}
	bool bLogic = false;
	for (const UEdGraph* Graph : Graphs)
	{
		if (!Graph)
		{
			continue;
		}
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node)
			{
				continue;
			}
			const bool bWired = Node->Pins.ContainsByPredicate([](const UEdGraphPin* Pin) { return Pin && !Pin->LinkedTo.IsEmpty(); });
			if (bWired)
			{
				bLogic = true;
				if (OutNodes && OutNodes->Num() < 12)
				{
					OutNodes->AddUnique(FString::Printf(TEXT("%s:%s"), *Graph->GetName(), *Node->GetNodeTitle(ENodeTitleType::ListView).ToString()));
				}
			}
		}
	}
	// A function graph of its own (an override) is logic even when its only wire is entry -> result: counted above
	return bLogic;
}

TArray<FString> FGSTN_MoveMigration::DiffProperties(const UObject& A, const UObject& B)
{
	TArray<FString> Out;
	for (TFieldIterator<FProperty> It(UGSTN_GA_BaseCombat::StaticClass()); It; ++It)
	{
		const FProperty* Property = *It;
		if (GSTNMoveMigrationPrivate::IsTimelineField(Property->GetFName()) || Property->HasAnyPropertyFlags(CPF_Transient | CPF_DuplicateTransient))
		{
			continue;
		}
		if (!Property->Identical_InContainer(&A, &B))
		{
			Out.Add(Property->GetName());
		}
	}
	return Out;
}

FGSTN_AbilityFacts FGSTN_MoveMigration::ReadFacts(UClass* Class, const TArray<UGSTN_PrimaryKitDefinition*>& Kits)
{
	FGSTN_AbilityFacts Facts;
	if (!Class)
	{
		return Facts;
	}
	Facts.Path = FSoftObjectPath(Class).ToString();
	Facts.Name = Class->GetName();
	Facts.Name.RemoveFromEnd(TEXT("_C"));
	Facts.Parent = Class->GetSuperClass() ? Class->GetSuperClass()->GetName() : FString();
	Facts.bCombat = Class->IsChildOf(UGSTN_GA_BaseCombat::StaticClass());
	Facts.bStance = Class->IsChildOf(UGSTN_GA_StanceBase::StaticClass());
	if (const UBlueprint* Blueprint = Cast<UBlueprint>(Class->ClassGeneratedBy))
	{
		Facts.bHasLogic = HasGraphLogic(*Blueprint, &Facts.LogicNodes);
		for (const FBPVariableDescription& Variable : Blueprint->NewVariables)
		{
			Facts.BlueprintVariables.Add(Variable.VarName.ToString());
		}
	}
	if (const UGSTN_GA_BaseCombat* Defaults = Facts.bCombat ? Cast<UGSTN_GA_BaseCombat>(Class->GetDefaultObject()) : nullptr)
	{
		Facts.bHost = Defaults->IsHost();
		if (!Defaults->TimelineAsset.IsNull())
		{
			Facts.TimelineSource = TEXT("asset:") + Defaults->TimelineAsset.ToString();
		}
		else if (Defaults->Timeline.TotalFrames > 0 || !Defaults->Timeline.Tracks.IsEmpty())
		{
			Facts.TimelineSource = FString::Printf(TEXT("inline:%df/%dt"), Defaults->Timeline.TotalFrames, Defaults->Timeline.Tracks.Num());
		}
		else
		{
			Facts.TimelineSource = TEXT("none");
		}
		Defaults->NamedTimelines.GetKeys(Facts.NamedKeys);
		for (const TSoftObjectPtr<UGSTN_CombatTimeline>& Playable : Defaults->PlayableTimelines)
		{
			Facts.Playable.Add(Playable.ToString());
		}
		if (const FClassProperty* Cost = FindFProperty<FClassProperty>(UGameplayAbility::StaticClass(), TEXT("CostGameplayEffectClass")))
		{
			const UObject* Value = Cost->GetObjectPropertyValue_InContainer(Defaults);
			Facts.Cost = Value ? Value->GetName() : FString();
		}
		if (const FClassProperty* Cooldown = FindFProperty<FClassProperty>(UGameplayAbility::StaticClass(), TEXT("CooldownGameplayEffectClass")))
		{
			const UObject* Value = Cooldown->GetObjectPropertyValue_InContainer(Defaults);
			Facts.Cooldown = Value ? Value->GetName() : FString();
		}
		Facts.DiffFromTimelineMove = DiffProperties(*Defaults, *GetDefault<UGSTN_GA_TimelineMove>());
	}
	const FSoftObjectPath ClassPath(Class);
	for (const UGSTN_PrimaryKitDefinition* Kit : Kits)
	{
		auto Scan = [&Facts, &ClassPath](const FString& Owner, const TArray<FGSTN_AbilityBinding>& Bindings)
		{
			for (const FGSTN_AbilityBinding& Binding : Bindings)
			{
				if (Binding.Ability.ToSoftObjectPath() == ClassPath)
				{
					Facts.BoundBy.Add(FString::Printf(TEXT("%s: %s [%s]%s%s"), *Owner, *Binding.Command.ToString(), *FGSTN_KitMoveMap::ContextLabel(Binding.Requirements),
						Binding.TimelineOverride.IsNull() ? TEXT("") : *(TEXT(" override ") + Binding.TimelineOverride.GetAssetName()),
						Binding.Move.IsNull() ? TEXT("") : *(TEXT(" move ") + Binding.Move.GetAssetName())));
				}
			}
		};
		Scan(Kit->GetName(), Kit->KitBindings);
		if (const UGSTN_WeaponDefinition* Weapon = Kit->PrimaryWeapon.LoadSynchronous())
		{
			Scan(Weapon->GetName() + TEXT(" (of ") + Kit->GetName() + TEXT(")"), Weapon->Bindings);
		}
	}
	return Facts;
}

TArray<UGSTN_PrimaryKitDefinition*> FGSTN_MoveMigration::LoadKits(const FString& Root)
{
	TArray<UGSTN_PrimaryKitDefinition*> Out;
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	FARFilter Filter;
	Filter.PackagePaths.Add(*Root);
	Filter.bRecursivePaths = true;
	Filter.ClassPaths.Add(UGSTN_PrimaryKitDefinition::StaticClass()->GetClassPathName());
	Filter.bRecursiveClasses = true;
	TArray<FAssetData> Assets;
	Registry.GetAssets(Filter, Assets);
	Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackageName.LexicalLess(B.PackageName); });
	for (const FAssetData& Asset : Assets)
	{
		if (UGSTN_PrimaryKitDefinition* Kit = Cast<UGSTN_PrimaryKitDefinition>(Asset.GetAsset()))
		{
			Out.Add(Kit);
		}
	}
	return Out;
}

TArray<FGSTN_FrameTableRow> FGSTN_MoveMigration::BuildFrameTable(const UGSTN_PrimaryKitDefinition& Kit, uint32& OutChecksum, TArray<FString>& OutErrors)
{
	using namespace GSTNMoveMigrationPrivate;
	TArray<FGSTN_FrameTableRow> Rows;
	FGSTN_ResolvedLoadout Resolved;
	Resolved.Kit = &Kit;
	if (const UGSTN_WeaponDefinition* Weapon = Kit.PrimaryWeapon.LoadSynchronous())
	{
		Resolved.Weapons.Add(Weapon);
	}
	FGSTN_CompileInput Input;
	FGSTN_LoadoutAssembly::BuildCompileInput(Resolved, 1, Input);
	FGSTN_CompileReport Report;
	const FGSTN_CompiledBindingTable Compiled = FGSTN_BindingTableCompiler::Compile(Input, UGSTN_InputSettings::Get(), &Report);
	FGSTN_CombatTableConvertInput Convert([](const FSoftObjectPath& Path) { return TSoftClassPtr<UObject>(Path).LoadSynchronous(); });
	Convert.InputSettings = &UGSTN_InputSettings::Get();
	Convert.CombatSettings = &UGSTN_CombatSettings::Get();
	UGSTN_CombatTableSet* Set = FGSTN_CombatTableConverter::Convert(GetTransientPackage(), Compiled, Convert, &Report);
	for (const FText& Error : Report.Errors)
	{
		OutErrors.Add(Kit.GetName() + TEXT(": ") + Error.ToString());
	}
	OutChecksum = Set ? Set->ComputeChecksum() : 0;
	if (!Set)
	{
		return Rows;
	}
	TSet<FString> NamedDone;
	for (const FGSTN_CompiledEntry& Entry : Compiled.Entries)
	{
		FGSTN_FrameTableRow Row;
		Row.Kit = Kit.GetName();
		Row.Source = Entry.Source == EGSTN_EntrySource::Kit ? FString(TEXT("kit"))
			: FString::Printf(TEXT("%s%d"), Entry.Source == EGSTN_EntrySource::Weapon ? TEXT("weapon") : TEXT("super"), Entry.SourceIndex);
		Row.Command = Entry.Command.ToString();
		Row.Context = FGSTN_KitMoveMap::ContextLabel(Entry.Requirements);
		Row.Phase = TEXT("main");
		Row.Class = ShortClass(Entry.Ability);
		const int32 Index = Entry.TimelineIndex;
		const UGSTN_MoveDefinition* Move = Set->GetMoveDefinition(Index);
		Row.Move = Move ? Move->GetName() : FString();
		Metrics(Index != INDEX_NONE ? Set->GetTimelineData(Index) : nullptr, Row);
		Rows.Add(Row);

		// The named phases the class's graph plays by name: one row each, once per class and kit
		UClass* Class = TSoftClassPtr<UObject>(Entry.Ability).LoadSynchronous();
		const UGSTN_GA_BaseCombat* Defaults = Class ? Cast<UGSTN_GA_BaseCombat>(Class->GetDefaultObject()) : nullptr;
		if (!Defaults || NamedDone.Contains(Row.Class))
		{
			continue;
		}
		NamedDone.Add(Row.Class);
		TArray<FName> Keys;
		Defaults->NamedTimelines.GetKeys(Keys);
		Keys.Sort(FNameLexicalLess());
		for (const FName Key : Keys)
		{
			FGSTN_FrameTableRow Named = Row;
			Named.Source = TEXT("class");
			Named.Command = TEXT("-");
			Named.Context = TEXT("-");
			Named.Phase = TEXT("named:") + Key.ToString();
			Named.Move.Reset();
			const int32 NamedIndex = Set->FindNamedPlayEntry(Class, Key);
			Metrics(NamedIndex != INDEX_NONE ? Set->GetTimelineData(NamedIndex) : nullptr, Named);
			Rows.Add(Named);
		}
	}
	// The phases of the move assets (after the migration): played by Play Phase And Wait
	for (int32 Index = 0; Index < Set->TimelineRegistry.Num(); ++Index)
	{
		const UGSTN_MoveDefinition* Move = Set->GetMoveDefinition(Index);
		const FGSTN_MoveVariant* Variant = Move ? Move->ResolveVariant() : nullptr;
		if (!Variant)
		{
			continue;
		}
		for (const TPair<FName, TSoftObjectPtr<UGSTN_CombatTimeline>>& Phase : Variant->Phases)
		{
			if (Set->TimelineOverrides.IsValidIndex(Index) && Set->TimelineOverrides[Index] && Set->TimelineOverrides[Index]->GetPathName() == Phase.Value.ToString())
			{
				FGSTN_FrameTableRow Row;
				Row.Kit = Kit.GetName();
				Row.Source = TEXT("move");
				Row.Command = TEXT("-");
				Row.Context = TEXT("-");
				Row.Phase = TEXT("phase:") + Phase.Key.ToString();
				Row.Class = Set->TimelineRegistry[Index] ? Set->TimelineRegistry[Index]->GetName() : FString();
				Row.Move = Move->GetName();
				Metrics(Set->GetTimelineData(Index), Row);
				if (!Rows.ContainsByPredicate([&Row](const FGSTN_FrameTableRow& Other) { return Other.Key() == Row.Key() && Other.Move == Row.Move; }))
				{
					Rows.Add(Row);
				}
			}
		}
	}
	return Rows;
}

// Commandlet ------------------------------------------------------------------------------------------------------------------------

UGSTN_MoveMigrationCommandlet::UGSTN_MoveMigrationCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

namespace GSTNMoveMigrationPrivate
{
	TArray<UClass*> LoadCharacterAbilities(const FString& Root)
	{
		TArray<UClass*> Out;
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		FARFilter Filter;
		Filter.PackagePaths.Add(*(Root / TEXT("Characters")));
		Filter.bRecursivePaths = true;
		Filter.ClassPaths.Add(UBlueprint::StaticClass()->GetClassPathName());
		Filter.bRecursiveClasses = true;
		TArray<FAssetData> Assets;
		Registry.GetAssets(Filter, Assets);
		Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackageName.LexicalLess(B.PackageName); });
		for (const FAssetData& Asset : Assets)
		{
			if (!Asset.AssetName.ToString().StartsWith(TEXT("GA_")))
			{
				continue;
			}
			if (const UBlueprint* Blueprint = Cast<UBlueprint>(Asset.GetAsset()); Blueprint && Blueprint->GeneratedClass)
			{
				Out.Add(Blueprint->GeneratedClass);
			}
		}
		return Out;
	}

	int32 RunInventory(const FString& Root, const FString& OutPath)
	{
		TArray<UGSTN_PrimaryKitDefinition*> Kits = FGSTN_MoveMigration::LoadKits(Root);
		FString Text;
		for (UClass* Class : LoadCharacterAbilities(Root))
		{
			const FGSTN_AbilityFacts F = FGSTN_MoveMigration::ReadFacts(Class, Kits);
			Text += FString::Printf(TEXT("== %s\n path=%s\n parent=%s combat=%d host=%d stance=%d logic=%d\n timeline=%s\n named=[%s] playable=[%s]\n cost=%s cooldown=%s\n diff=[%s]\n bpvars=[%s]\n logicnodes=[%s]\n"),
				*F.Name, *F.Path, *F.Parent, F.bCombat, F.bHost, F.bStance, F.bHasLogic, *F.TimelineSource,
				*FString::JoinBy(F.NamedKeys, TEXT(","), [](const FName& N) { return N.ToString(); }), *FString::Join(F.Playable, TEXT(",")), *F.Cost, *F.Cooldown,
				*FString::Join(F.DiffFromTimelineMove, TEXT(",")), *FString::Join(F.BlueprintVariables, TEXT(",")), *FString::Join(F.LogicNodes, TEXT(" | ")));
			for (const FString& Bound : F.BoundBy)
			{
				Text += TEXT(" bound ") + Bound + TEXT("\n");
			}
		}
		return FFileHelper::SaveStringToFile(Text, *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ? 0 : 1;
	}

	int32 RunFrameTable(const FString& Root, const FString& OutPath)
	{
		FString Text = FGSTN_FrameTableRow::Header() + TEXT("\n");
		TArray<FString> Checksums;
		TArray<FString> Errors;
		TArray<UGSTN_PrimaryKitDefinition*> Kits = FGSTN_MoveMigration::LoadKits(Root / TEXT("Characters"));
		Kits.Append(FGSTN_MoveMigration::LoadKits(Root / TEXT("_Sandbox")));
		for (const UGSTN_PrimaryKitDefinition* Kit : Kits)
		{
			uint32 Checksum = 0;
			TArray<FGSTN_FrameTableRow> Rows = FGSTN_MoveMigration::BuildFrameTable(*Kit, Checksum, Errors);
			Rows.Sort([](const FGSTN_FrameTableRow& A, const FGSTN_FrameTableRow& B) { return A.Key() < B.Key(); });
			for (const FGSTN_FrameTableRow& Row : Rows)
			{
				Text += Row.ToCsv() + TEXT("\n");
			}
			Checksums.Add(FString::Printf(TEXT("# checksum,%s,%08x"), *Kit->GetName(), Checksum));
		}
		Text += FString::Join(Checksums, TEXT("\n")) + TEXT("\n");
		for (const FString& Error : Errors)
		{
			Text += TEXT("# error,") + Error.Replace(TEXT("\n"), TEXT(" ")) + TEXT("\n");
		}
		return FFileHelper::SaveStringToFile(Text, *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ? 0 : 1;
	}
}

int32 RunMovePlan(const FString& PlanPath, const FString& OutPath, bool bDryRun);

int32 UGSTN_MoveMigrationCommandlet::Main(const FString& Params)
{
	FString Mode;
	FString Out;
	FString Plan;
	FString Root = TEXT("/Game/GSTN");
	FParse::Value(*Params, TEXT("Mode="), Mode);
	FParse::Value(*Params, TEXT("Out="), Out);
	FParse::Value(*Params, TEXT("Plan="), Plan);
	FParse::Value(*Params, TEXT("Root="), Root);
	return UGSTN_MoveMigrationLibrary::RunMigrationTool(Mode, Out, Plan, FParse::Param(*Params, TEXT("DryRun")), Root);
}

int32 UGSTN_MoveMigrationLibrary::RunMigrationTool(const FString& Mode, const FString& InOut, const FString& Plan, bool bDryRun, const FString& Root)
{
	using namespace GSTNMoveMigrationPrivate;
	FString Out = InOut;
	if (Out.IsEmpty())
	{
		Out = FPaths::ProjectSavedDir() / TEXT("MoveMigration") / (Mode + TEXT(".txt"));
	}
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.SearchAllAssets(true);
	int32 Result = 1;
	if (Mode == TEXT("Inventory"))
	{
		Result = RunInventory(Root, Out);
	}
	else if (Mode == TEXT("FrameTable"))
	{
		Result = RunFrameTable(Root, Out);
	}
	else if (Mode == TEXT("Migrate"))
	{
		Result = RunMovePlan(Plan, Out, bDryRun);
	}
	else
	{
		UE_LOG(LogGSTNCombatEditor, Error, TEXT("GSTN_MoveMigration: -Mode=Inventory|FrameTable|Migrate"));
	}
	UE_LOG(LogGSTNCombatEditor, Display, TEXT("GSTN_MoveMigration %s -> %s (result %d)"), *Mode, *Out, Result);
	return Result;
}
