// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSTN_MoveMigration.generated.h"

class UBlueprint;
class UClass;
class UGSTN_PrimaryKitDefinition;

/** What the migration reads about one ability class (move-as-asset phase 4) */
struct FGSTN_AbilityFacts
{
	FString Path;
	FString Name;
	FString Parent;
	bool bCombat = false;
	bool bHost = false;
	bool bStance = false;
	/** A wire in any graph of the Blueprint (event graph, functions, macros): the class has logic of its own */
	bool bHasLogic = false;
	TArray<FString> LogicNodes;
	/** Variables the Blueprint adds */
	TArray<FString> BlueprintVariables;
	/** "asset:<path>", "inline:<frames>f/<tracks>t", "none" */
	FString TimelineSource;
	TArray<FName> NamedKeys;
	TArray<FString> Playable;
	FString Cost;
	FString Cooldown;
	/** Properties of the combat ability whose value differs from GSTN_GA_TimelineMove's (the timeline fields left out) */
	TArray<FString> DiffFromTimelineMove;
	/** Kit and weapon bindings that name the class: "KIT_X: Command (override TL_Y)" */
	TArray<FString> BoundBy;
};

/** One row of the frame table: a binding of a kit (or one of its class's named phases) and the frame data it runs */
struct FGSTN_FrameTableRow
{
	FString Kit;
	FString Source;
	FString Command;
	FString Context;
	FString Class;
	FString Move;
	FString Phase;
	int32 Total = 0;
	int32 FirstActionable = 0;
	int32 Startup = 0;
	int32 Active = 0;
	int32 Recovery = 0;
	FString Cancel;
	FString Hitboxes;
	FString DataHash;
	FString Montage;

	static FString Header();
	FString ToCsv() const;
	/** What identifies the row before and after a migration: kit, source, command, context, phase */
	FString Key() const;
};

/**
 * The tools of the move-as-asset migration (phase 4): the inventory of the ability classes of the characters, the frame table of every kit (what
 * each binding plays, compiled through the real loadout assembly and converter), and the checksum of each kit's compiled table. The migration
 * itself executes a plan (Tools/GAS/move_migration_plan.json) written from the inventory.
 */
struct FGSTN_MoveMigration
{
	/** The facts of an ability class (a Blueprint's generated class) */
	static FGSTN_AbilityFacts ReadFacts(UClass* Class, const TArray<UGSTN_PrimaryKitDefinition*>& Kits);

	/** Is there a wire in any graph of the Blueprint (not the construction script)? OutNodes: the titles of the wired nodes */
	static bool HasGraphLogic(const UBlueprint& Blueprint, TArray<FString>* OutNodes = nullptr);

	/** The combat-ability properties whose values differ between the two default objects, by name (timeline fields left out) */
	static TArray<FString> DiffProperties(const UObject& A, const UObject& B);

	/** The rows of one kit: every binding of the kit and its primary weapon, and the named phases of their classes. OutChecksum: the compiled table's CRC */
	static TArray<FGSTN_FrameTableRow> BuildFrameTable(const UGSTN_PrimaryKitDefinition& Kit, uint32& OutChecksum, TArray<FString>& OutErrors);

	/** The kits under a content path (all loaded) */
	static TArray<UGSTN_PrimaryKitDefinition*> LoadKits(const FString& Root);
};

/**
 * UnrealEditor-Cmd <project> -run=GSTN_MoveMigration -Mode=<Inventory|FrameTable|Migrate> -Out=<file> [-Plan=<json>] [-DryRun] [-Root=/Game/GSTN]
 * Inventory: the facts of every GA_ under <Root>/Characters, one block each. FrameTable: the frame table CSV of every kit under <Root>/Characters and
 * <Root>/_Sandbox, then "# checksum,<kit>,<crc>" lines. Migrate: executes the plan (see GSTN_MoveMigrationPlan), saving only new assets and the kits it
 * rebinds; -DryRun saves nothing and writes what it would do
 */
UCLASS()
class UGSTN_MoveMigrationCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UGSTN_MoveMigrationCommandlet();
	virtual int32 Main(const FString& Params) override;
};

/**
 * The same three modes for a script: the editor module loads after the engine, too late for -run=<commandlet>, so the tool runs headless through
 * -run=pythonscript (Tools/GAS/move_migration.py) or from the editor's Python console
 */
UCLASS()
class UGSTN_MoveMigrationLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Mode Inventory, FrameTable or Migrate (Plan: the JSON plan; bDryRun: save nothing). Returns 0 when it worked */
	UFUNCTION(BlueprintCallable, Category = "GSTN Combat|Move Migration", meta = (DevelopmentOnly))
	static int32 RunMigrationTool(const FString& Mode, const FString& Out, const FString& Plan, bool bDryRun, const FString& Root = TEXT("/Game/GSTN"));
};
