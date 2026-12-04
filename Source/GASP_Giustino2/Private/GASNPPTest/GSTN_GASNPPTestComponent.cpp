// GAS + NPP + Mover network test harness.

#include "GASNPPTest/GSTN_GASNPPTestComponent.h"

#include "Abilities/NpAbilitySystemComponent.h"
#include "Attributes/GSTN_CombatAttributeSet.h"
#include "Attributes/GSTN_HealthAttributeSet.h"
#include "Attributes/GSTN_MeterAttributeSet.h"
#include "DataTypes/AbilitySimulationDataTypes.h"
#include "DefaultMovementSet/InstantMovementEffects/BasicInstantMovementEffects.h"
#include "DefaultMovementSet/Modes/SimpleWalkingMode.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetDriver.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "Events/GSTN_SimEventSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GASNPPTest/GSTN_TestAttributeSet.h"
#include "Abilities/GSTN_GA_Dash.h"
#include "Abilities/GSTN_GA_PlatformJump.h"
#include "GASNPPTest/GSTN_TestCombatAbilities.h"
#include "GASNPPTest/GSTN_TestEffects.h"
#include "GASNPPTest/GSTN_TestProbeAbilities.h"
#include "GSTN_CombatTags.h"
#include "Input/GSTN_InputScript.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kits/GSTN_CombatAssetTypes.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Loadout/GSTN_LoadoutComponent.h"
#include "Mover/GSTN_MoverSimStateTracker.h"
#include "Movement/GSTN_LayeredMove_RunSkid.h"
#include "Movement/GSTN_RunStageSyncState.h"
#include "Presentation/GSTN_RunPresentationComponent.h"
#include "GSTN_CharacterAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimMontage.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "MoverComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "HAL/ThreadSafeBool.h"
#include "Hits/GSTN_HitExtensions.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "Simulation/GSTN_CombatTableSet.h"
#include "World/GSTN_StepSnapshot.h"
#include "Pickups/GSTN_KitPickup.h"

UGSTN_GASNPPTestComponent::UGSTN_GASNPPTestComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
	bWantsInitializeComponent = true;
	// For the separate-process bridge's RPCs only (no replicated property)
	SetIsReplicatedByDefault(true);
}

void UGSTN_GASNPPTestComponent::InitializeComponent()
{
	Super::InitializeComponent();

	// The harness pawn has no loadout yet, so it gets the combat attribute set here (the ability system creates the listed sets
	// when its simulation state initialises, later than this). The production path is the loadout wiring (C7/C15), which needs the
	// owner's ok on the game mode / PlayerState Blueprints
	if (UNpAbilitySystemComponent* Asc = GetOwner()->FindComponentByClass<UNpAbilitySystemComponent>())
	{
		Asc->DefaultAttributes.AddUnique(UGSTN_CombatAttributeSet::StaticClass());
		// The meters of the C18 scenarios (ex_meter, super_code): the same early creation
		Asc->DefaultAttributes.AddUnique(UGSTN_MeterAttributeSet::StaticClass());
		Asc->GetOrCreateAttributeSubobject_Mutable(UGSTN_MeterAttributeSet::StaticClass());
		// The health set of the hit scenarios (M4 H9): damage percent, health, the resistances the victim side reads
		Asc->DefaultAttributes.AddUnique(UGSTN_HealthAttributeSet::StaticClass());
		Asc->GetOrCreateAttributeSubobject_Mutable(UGSTN_HealthAttributeSet::StaticClass());
		// The ability system may have initialised its simulation already (components initialise in their own order): create it
		// now as well, the lookup by class keeps it from being added twice
		Asc->GetOrCreateAttributeSubobject_Mutable(UGSTN_CombatAttributeSet::StaticClass());
	}

	// Before any BeginPlay: the combat component compiles its timeline registry there, and the list must be the same on every machine
	if (UGSTN_CombatSimComponent* Combat = GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>())
	{
		Combat->AdoptableTimelines.AddUnique(UGSTN_GA_TestTriggeredTimeline::StaticClass());
		Combat->AdoptableTimelines.AddUnique(UGSTN_GA_TestWeaponSwitch::StaticClass());
		// Weapon 0 is the primary, 1 the support: mechanism test effects (real support weapons ship without a stats effect)
		Combat->WeaponStats.Reset();
		Combat->WeaponStats.AddDefaulted_GetRef().Effect = UGSTN_GE_TestPrimaryWeaponStats::StaticClass();
		Combat->WeaponStats.AddDefaulted_GetRef().Effect = UGSTN_GE_TestSupportWeaponStats::StaticClass();
		// Bit 20 is bound to no button of the test input config: the hitstop scenario taps it as a scripted button (every machine alike)
		Combat->HitstopTestButton = 20;
		Combat->HitstopTestFrames = 8;
	}
}

void UGSTN_GASNPPTestComponent::BeginPlay()
{
	Super::BeginPlay();

	// The pawn Blueprints' component templates were saved with replication off, which wins over the constructor default: the bridge's RPCs need it
	// on, on every copy (a non-replicated component runs a client RPC locally and drops a server one)
	SetIsReplicated(true);

	if (!TestMappingContext && !DefaultTestMappingContext.IsNull())
	{
		TestMappingContext = DefaultTestMappingContext.LoadSynchronous();
	}
	UE_CLOG(!TestMappingContext, LogTemp, Error, TEXT("%s: no test mapping context (set TestMappingContext or DefaultTestMappingContext in DefaultGame.ini), test input will not work"), *GetName());

	Mover = GetOwner()->FindComponentByClass<UMoverComponent>();
	AbilitySystem = GetOwner()->FindComponentByClass<UNpAbilitySystemComponent>();

	if (GetOwner()->HasAuthority())
	{
		SpawnLocation = GetOwner()->GetActorLocation();
		bHasSpawnLocation = true;
	}

	if (Mover)
	{
		SimState = UGSTN_MoverSimStateTracker::FindOrAdd(Mover);
		Mover->OnPreSimulationTick.AddDynamic(this, &UGSTN_GASNPPTestComponent::HandlePreSimulationTick);
		Mover->OnPostSimulationRollback.AddDynamic(this, &UGSTN_GASNPPTestComponent::HandlePostSimulationRollback);
	}

	if (AbilitySystem)
	{
		// Machines initialise the ability system and this component in different orders, so the sets would be listed in a different
		// order on each, and the sync state compares them by position. Put them in a fixed order (by class name)
		TArray<UAttributeSet*> Sets = AbilitySystem->GetSpawnedAttributes();
		Sets.Sort([](const UAttributeSet& A, const UAttributeSet& B) { return A.GetClass()->GetName() < B.GetClass()->GetName(); });
		AbilitySystem->SetSpawnedAttributes(Sets);

		AbilitySystem->OnSimulationPreTick.AddUObject(this, &UGSTN_GASNPPTestComponent::HandleAbilityPreTick);
	}

	// The authority publishes each timeline start once (clients get nothing): count them by source, for scenario_triggered_timeline
	if (UGSTN_SimEventSubsystem* Events = UGSTN_SimEventSubsystem::Get(this))
	{
		TimelineStartedListener = Events->ListenNative(FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(GSTNCombatTags::Event_TimelineStarted)),
			[this](const FGSTN_SimEvent& Event)
			{
				if (Event.Instigator.Get() == GetOwner())
				{
					const FName Source = Event.Tags.HasTagExact(GSTNCombatTags::Source_Adopted) ? FName("adopted") : Event.Tags.HasTagExact(GSTNCombatTags::Source_Forced) ? FName("forced") : FName("command");
					++TimelineStartedCounts.FindOrAdd(Source);
				}
			}).Id;
		HitEventListener = Events->ListenNative(FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{ GSTNCombatTags::Event_HitLanded, GSTNCombatTags::Event_HitReceived, GSTNCombatTags::Event_KO, GSTNCombatTags::Event_Impact_Bounce })),
			[this](const FGSTN_SimEvent& Event)
			{
				const bool bTarget = Event.Target.Get() == GetOwner();
				const bool bInstigator = Event.Instigator.Get() == GetOwner();
				if (!bTarget && !bInstigator)
				{
					return;
				}
				const TCHAR* Type = Event.EventType == GSTNCombatTags::Event_HitLanded ? TEXT("HitLanded") : Event.EventType == GSTNCombatTags::Event_HitReceived ? TEXT("HitReceived") : Event.EventType == GSTNCombatTags::Event_Impact_Bounce ? TEXT("ImpactBounce") : TEXT("KO");
				TArray<FString> Names;
				for (const FGameplayTag& Tag : Event.Tags)
				{
					Names.Add(Tag.ToString());
				}
				HitEventLog.Add(FString::Printf(TEXT("%c:%s:%d:%.1f:%s"), bTarget ? TEXT('T') : TEXT('I'), Type, Event.Frame, Event.Magnitude, *FString::Join(Names, TEXT(","))));
			}).Id;
		WeaponSwitchedListener = Events->ListenNative(FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(GSTNCombatTags::Event_WeaponSwitched)),
			[this](const FGSTN_SimEvent& Event)
			{
				if (Event.Instigator.Get() == GetOwner())
				{
					++WeaponSwitchedCount;
				}
			}).Id;
	}
}

void UGSTN_GASNPPTestComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Mover)
	{
		Mover->OnPreSimulationTick.RemoveDynamic(this, &UGSTN_GASNPPTestComponent::HandlePreSimulationTick);
		Mover->OnPostSimulationRollback.RemoveDynamic(this, &UGSTN_GASNPPTestComponent::HandlePostSimulationRollback);
	}
	if (AbilitySystem)
	{
		AbilitySystem->OnSimulationPreTick.RemoveAll(this);
	}
	if (TimelineStartedListener != INDEX_NONE)
	{
		if (UGSTN_SimEventSubsystem* Events = UGSTN_SimEventSubsystem::Get(this))
		{
			FGSTN_SimEventListenerHandle Handle;
			Handle.Id = TimelineStartedListener;
			Events->StopListening(Handle);
		}
		TimelineStartedListener = INDEX_NONE;
	}
	if (HitEventListener != INDEX_NONE)
	{
		if (UGSTN_SimEventSubsystem* Events = UGSTN_SimEventSubsystem::Get(this))
		{
			FGSTN_SimEventListenerHandle Handle;
			Handle.Id = HitEventListener;
			Events->StopListening(Handle);
		}
		HitEventListener = INDEX_NONE;
	}
	if (WeaponSwitchedListener != INDEX_NONE)
	{
		if (UGSTN_SimEventSubsystem* Events = UGSTN_SimEventSubsystem::Get(this))
		{
			FGSTN_SimEventListenerHandle Handle;
			Handle.Id = WeaponSwitchedListener;
			Events->StopListening(Handle);
		}
		WeaponSwitchedListener = INDEX_NONE;
	}
	Super::EndPlay(EndPlayReason);
}

void UGSTN_GASNPPTestComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bInputReady)
	{
		TrySetupInput();
	}
	if (bMirror)
	{
		SendMirrorRecord(DeltaTime);
	}
}

bool UGSTN_GASNPPTestComponent::RemoteExec(const FString& Command)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->HasAuthority() || Pawn->IsLocallyControlled() || !Pawn->GetController())
	{
		return false;
	}
	// Python runs under the editor's script execution guard, which makes every RPC local (AActor::GetFunctionCallspace): lift it for this send only
	TGuardValue<bool> RemoteCall(GAllowActorScriptExecutionInEditor, false);
	ClientRemoteExec(Command);
	return true;
}

void UGSTN_GASNPPTestComponent::ClientRemoteExec_Implementation(const FString& Command)
{
	RunRemoteCommand(Command);
}

void UGSTN_GASNPPTestComponent::RunRemoteCommand(const FString& Command)
{
	FString Verb, Rest;
	if (!Command.Split(TEXT(" "), &Verb, &Rest))
	{
		Verb = Command;
	}
	TArray<FString> Args;
	Rest.ParseIntoArrayWS(Args);
	const auto LoadAction = [&Args]() { return Args.Num() > 0 ? LoadObject<UInputAction>(nullptr, *Args[0]) : nullptr; };
	bool bOk = false;
	if (Verb == TEXT("hold") && Args.Num() >= 4)
	{
		bOk = StartHoldingInput(LoadAction(), FVector(FCString::Atod(*Args[1]), FCString::Atod(*Args[2]), FCString::Atod(*Args[3])));
	}
	else if (Verb == TEXT("release"))
	{
		bOk = StopHoldingInput(LoadAction());
	}
	else if (Verb == TEXT("press"))
	{
		bOk = PressInput(LoadAction());
	}
	else if (Verb == TEXT("tap") && Args.Num() >= 1)
	{
		if (UGSTN_CombatSimComponent* Combat = GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>())
		{
			Combat->TapScriptedButtons(FCString::Atoi(*Args[0]));
			bOk = true;
		}
	}
	else if (Verb == TEXT("exec") && GEngine)
	{
		bOk = GEngine->Exec(GetWorld(), *Rest);
	}
	else if (Verb == TEXT("mirror"))
	{
		FlushMirror();
		bMirror = Args.Num() > 0 && Args[0] == TEXT("1");
		MirrorFunction = Args.Num() > 1 ? Args[1] : FString();
		SetComponentTickInterval(bMirror ? 0.f : 0.25f);
		// A record reads the presentation of this engine frame (the link presentation ticks in TG_PostPhysics) and the frame the pawn is shown at
		// together: from the default TG_PrePhysics it paired the previous frame's presentation with this frame's last step (F15)
		SetTickGroup(bMirror ? TG_PostUpdateWork : TG_PrePhysics);
		bOk = true;
	}
	UE_LOG(LogTemp, Log, TEXT("GASNPP_REMOTE %s -> %s"), *Command, bOk ? TEXT("ok") : TEXT("FAILED"));
}

namespace
{
	/** Calls a static UFunction "<class path>:<name>" that takes an actor first and returns an FString; "?" when it cannot */
	FString CallMirrorFunction(const FString& Path, AActor* Actor)
	{
		FString ClassPath, Name;
		if (!Path.Split(TEXT(":"), &ClassPath, &Name))
		{
			return TEXT("?");
		}
		UClass* Class = FindObject<UClass>(nullptr, *ClassPath);
		UFunction* Function = Class ? Class->FindFunctionByName(*Name) : nullptr;
		FStrProperty* Return = Function ? CastField<FStrProperty>(Function->GetReturnProperty()) : nullptr;
		FObjectPropertyBase* First = Function ? CastField<FObjectPropertyBase>(Function->PropertyLink) : nullptr;
		if (!Return || !First)
		{
			return TEXT("?");
		}
		uint8* Params = static_cast<uint8*>(FMemory_Alloca_Aligned(Function->ParmsSize, Function->GetMinAlignment()));
		FMemory::Memzero(Params, Function->ParmsSize);
		for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			It->InitializeValue_InContainer(Params);
		}
		First->SetObjectPropertyValue_InContainer(Params, Actor);
		Class->GetDefaultObject()->ProcessEvent(Function, Params);
		FString Out = Return->GetPropertyValue_InContainer(Params);
		for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			It->DestroyValue_InContainer(Params);
		}
		return Out;
	}
}

void UGSTN_GASNPPTestComponent::SendMirrorRecord(float DeltaTime)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled() || Pawn->HasAuthority())
	{
		return;
	}
	TStringBuilder<1024> Record;
	Record.Appendf(TEXT("%.4f %d %.1f"), FPlatformTime::Seconds(), RollbackCount, DeltaTime * 1000.f);
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		if (!It->FindComponentByClass<UGSTN_GASNPPTestComponent>())
		{
			continue;
		}
		const APlayerState* PlayerState = It->GetPlayerState();
		const FString Key = PlayerState ? FString::Printf(TEXT("P%d"), PlayerState->GetPlayerId()) : It->GetName();
		const UMoverComponent* PawnMover = It->FindComponentByClass<UMoverComponent>();
		const FString Text = MirrorFunction.IsEmpty() ? FString() : CallMirrorFunction(MirrorFunction, *It);
		// The frame this world shows the pawn at (its Mover's last step, the authority's frame numbering): the host lines the record up with its own
		// pose of that frame (link_mp's frame-aligned presentation check)
		const int32 ShownFrame = PawnMover ? PawnMover->GetLastTimeStep().ServerFrame : INDEX_NONE;
		Record.Appendf(TEXT("|%s %s %d %s"), *Key, PawnMover ? *PawnMover->GetMovementModeName().ToString() : TEXT("-"), ShownFrame, Text.IsEmpty() ? TEXT("-") : *Text);
	}
	MirrorRecords.Add(FString(Record.ToView()));
	// Written to a file on this machine, not sent over the game connection: an RPC per frame competed with the client's input upstream (records
	// were dropped while the client walked, and the extra traffic is not what the test measures). Whole lines, appended twice a second
	const double Now = FPlatformTime::Seconds();
	if (Now - MirrorFlushTime >= 0.5)
	{
		FlushMirror();
		MirrorFlushTime = Now;
	}
}

FString UGSTN_GASNPPTestComponent::GetMirrorFilePath(const FString& PawnKey)
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Logs") / TEXT("mirror") / (PawnKey + TEXT(".txt")));
}

void UGSTN_GASNPPTestComponent::FlushMirror()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
	if (MirrorRecords.IsEmpty() || !PlayerState)
	{
		return;
	}
	const FString Text = FString::Join(MirrorRecords, TEXT("\n")) + TEXT("\n");
	FFileHelper::SaveStringToFile(Text, *GetMirrorFilePath(FString::Printf(TEXT("P%d"), PlayerState->GetPlayerId())),
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	MirrorRecords.Reset();
}

double UGSTN_GASNPPTestComponent::GetPlatformSeconds()
{
	return FPlatformTime::Seconds();
}

FString UGSTN_GASNPPTestComponent::GetNetDriverTotals(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UNetDriver* Driver = World ? World->GetNetDriver() : nullptr;
	return Driver ? FString::Printf(TEXT("%u %u"), Driver->OutTotalBytes, Driver->InTotalBytes) : FString();
}

bool UGSTN_GASNPPTestComponent::ClearPackageDirtyFlag(UObject* Object)
{
	UPackage* Package = Object ? Object->GetPackage() : nullptr;
	if (!Package)
	{
		return false;
	}
	Package->SetDirtyFlag(false);
	return true;
}

void UGSTN_GASNPPTestComponent::TrySetupInput()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled() || !AbilitySystem || !TestMappingContext)
	{
		return;
	}

	const APlayerController* PlayerController = Cast<APlayerController>(Pawn->GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	if (!LocalPlayer || !PlayerController->InputComponent)
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		InputSubsystem->AddMappingContext(TestMappingContext, 10);
	}

	// Refresh actor info now that the controller exists, then bind the ability input actions.
	AbilitySystem->RefreshAvatarActor(GetOwner());
	AbilitySystem->AddMappingContext(TestMappingContext);
	bInputReady = true;
}

UEnhancedInputLocalPlayerSubsystem* UGSTN_GASNPPTestComponent::GetLocalInputSubsystem() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PlayerController = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	return LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
}

bool UGSTN_GASNPPTestComponent::StartHoldingInput(UInputAction* Action, FVector Value)
{
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = GetLocalInputSubsystem();
	if (!InputSubsystem || !Action)
	{
		return false;
	}
	InputSubsystem->StartContinuousInputInjectionForAction(Action, Value, {}, {});
	return true;
}

bool UGSTN_GASNPPTestComponent::StopHoldingInput(UInputAction* Action)
{
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = GetLocalInputSubsystem();
	if (!InputSubsystem || !Action)
	{
		return false;
	}
	InputSubsystem->StopContinuousInputInjectionForAction(Action);
	return true;
}

bool UGSTN_GASNPPTestComponent::PressInput(UInputAction* Action)
{
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = GetLocalInputSubsystem();
	if (!InputSubsystem || !Action)
	{
		return false;
	}
	InputSubsystem->InjectInputForAction(Action, FInputActionValue(true), {}, {});
	return true;
}

namespace
{
	/** Temporary diagnosis (startup singles, review of the in-window mismatches): logs the Mover mode and the floor check of every
	    pawn when either changes. Off by default: `gstn.test.LogMoverModeChanges 1` in the world to watch. */
	static TAutoConsoleVariable<int32> CVarLogMoverModeChanges(TEXT("gstn.test.LogMoverModeChanges"), 0,
		TEXT("Log Mover mode and floor-hit changes (GASNPP_MODE) and probe activations (GASNPP_ACT) of the test pawns."), ECVF_Default);
}

void UGSTN_GASNPPTestComponent::HandlePreSimulationTick(const FMoverTimeStep& TimeStep, const FMoverInputCmdContext& InputCmd)
{
	if (CVarLogMoverModeChanges.GetValueOnGameThread() != 0 && Mover)
	{
		FHitResult Floor;
		const bool bFloor = Mover->TryGetFloorCheckHitResult(Floor);
		const FName Mode = SimState ? SimState->GetMovementModeName() : Mover->GetMovementModeName();
		if (Mode != LoggedMode || bFloor != bLoggedFloor)
		{
			UE_LOG(LogTemp, Display, TEXT("GASNPP_MODE %s role=%d frame=%d resim=%d mode=%s->%s floor=%d->%d blocking=%d walkable=%d z=%.2f vel=%s"),
				*GetNameSafe(GetOwner()), static_cast<int32>(GetOwner()->GetLocalRole()), TimeStep.ServerFrame, TimeStep.bIsResimulating ? 1 : 0,
				*LoggedMode.ToString(), *Mode.ToString(), bLoggedFloor ? 1 : 0, bFloor ? 1 : 0, Floor.bBlockingHit ? 1 : 0,
				Floor.bBlockingHit && Floor.IsValidBlockingHit() ? 1 : 0, GetOwner()->GetActorLocation().Z, *(SimState ? SimState->GetVelocity() : Mover->GetVelocity()).ToCompactString());
			LoggedMode = Mode;
			bLoggedFloor = bFloor;
		}
	}

	{
		FSimHistoryEntry& Entry = SimHistory.AddDefaulted_GetRef();
		Entry.SimTimeMs = TimeStep.BaseSimTimeMs;
		Entry.ServerFrame = TimeStep.ServerFrame;
		Entry.Location = GetOwner()->GetActorLocation();
		Entry.Yaw = GetOwner()->GetActorRotation().Yaw;
		Entry.bResimulating = TimeStep.bIsResimulating;
		if (SimState)
		{
			Entry.Velocity = SimState->GetVelocity();
			Entry.Mode = SimState->GetMovementModeName();
		}
		else if (Mover)
		{
			Entry.Velocity = Mover->GetVelocity();
			Entry.Mode = Mover->GetMovementModeName();
		}
		if (AbilitySystem)
		{
			FGameplayTagContainer OwnedTags;
			AbilitySystem->GetOwnedGameplayTags(OwnedTags);
			for (const FGameplayTag& Tag : OwnedTags)
			{
				// The test state, and the combat state and lock the victim side projects (M4 H9)
				const FString Name = Tag.ToString();
				if (Name.StartsWith(TEXT("Test.")) || Name.StartsWith(TEXT("Combat.State.")) || Name.StartsWith(TEXT("Combat.Lock.")))
				{
					Entry.Tags.Add(Name);
				}
			}
		}
		if (SimState)
		{
			// Movement QA: the Mover-side locomotion state of the frame (run stage, skid and its tags, which are Mover tags, not owned tags)
			const FMoverSyncState& Sync = SimState->GetSyncState();
			if (const FGSTN_RunStageState* Run = FGSTN_RunStageMover::Find(Sync))
			{
				Entry.RunStage = Run->Stage;
				Entry.RunFrames = Run->FramesSinceMoveStart;
			}
			if (const FGSTN_LayeredMove_RunSkid* Skid = FGSTN_LayeredMove_RunSkid::FindActive(Sync))
			{
				Entry.SkidPhase = static_cast<int32>(Skid->GetPhase());
				FGameplayTagContainer SkidTags;
				Skid->GetGameplayTags(SkidTags);
				for (const FGameplayTag& Tag : SkidTags)
				{
					Entry.Tags.Add(Tag.ToString());
				}
			}
		}
		// The ability system ticked this frame before Mover: the montage a timeline started on this frame is on the slot already
		if (AbilitySystem)
		{
			float MontageTime = 0.f;
			if (const UAnimMontage* Playing = AbilitySystem->GetPlayingSyncedMontage(MontageTime))
			{
				Entry.Montage = Playing->GetFName();
			}
		}
		if (const UGSTN_CombatSimComponent* Combat = GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>())
		{
			const FGSTN_CombatSyncState* CombatSync = Combat->GetSyncState();
			if (CombatSync && CombatSync->Core.ActionState == EGSTN_ActionState::InTimeline)
			{
				Entry.TimelineEntry = CombatSync->Core.ActiveTimeline;
				Entry.TimelineFrame = Combat->GetEvaluatedTimelineFrame();
				const UGSTN_CombatTableSet* Tables = Combat->GetActiveTableSet();
				if (Tables && Tables->TimelineRegistry.IsValidIndex(Entry.TimelineEntry) && Tables->TimelineRegistry[Entry.TimelineEntry])
				{
					Entry.TimelineClass = Tables->TimelineRegistry[Entry.TimelineEntry]->GetFName();
				}
			}
			Entry.bHitstop = CombatSync && CombatSync->Core.IsInHitstop(TimeStep.ServerFrame);
		}
		if (SimHistory.Num() > 4000)
		{
			SimHistory.RemoveAt(0, 2000, EAllowShrinking::No);
		}
	}

	++SimTickCount;
	if (TimeStep.bIsResimulating)
	{
		++ResimTickCount;
		if (AbilitySystem && AbilitySystem->IsReSimulating())
		{
			++AbilityResimTickCount;
		}
	}

	ApplyStatsProbe();
}

void UGSTN_GASNPPTestComponent::HandleAbilityPreTick(const FAbilitySystemTimeStep& TimeStep)
{
	AbilityFrame = TimeStep.ServerFrame;
}

void UGSTN_GASNPPTestComponent::ApplyStatsProbe()
{
	if (!Mover || !AbilitySystem || (!bStatsProbeEnabled && !bStatsBaseCaptured))
	{
		return;
	}

	UCommonLegacyMovementSettings* Settings = Mover->FindSharedSettings_Mutable<UCommonLegacyMovementSettings>();
	if (!Settings)
	{
		return;
	}

	if (!bStatsProbeEnabled)
	{
		// Switched off: put back what was captured, once. Speeds are not the probe's: the stats modifier owns them
		Mover->SetGravityOverride(false);
		bStatsBaseCaptured = false;
		AppliedSpeedScale = 1.f;
		AppliedGravityScale = 1.f;
		return;
	}

	if (!bStatsBaseCaptured)
	{
		// Captured once, before the first rewrite: every later tick assigns base * scale, never a delta on the current value
		BaseMaxSpeed = Settings->MaxSpeed;
		BaseGravity = Mover->GetGravityAcceleration();
		bStatsBaseCaptured = true;
	}

	// The ability system ticks before Mover, so this is the attribute value of the frame about to be simulated, restored
	// by a rollback like the rest of the ability system state
	bool bFound = false;
	const float SpeedScale = AbilitySystem->GetGameplayAttributeValue(UGSTN_TestAttributeSet::GetProbeSpeedScaleAttribute(), bFound);
	AppliedSpeedScale = bFound ? SpeedScale : 1.f;
	const float GravityScale = AbilitySystem->GetGameplayAttributeValue(UGSTN_TestAttributeSet::GetProbeGravityScaleAttribute(), bFound);
	AppliedGravityScale = bFound ? GravityScale : 1.f;

	// Only gravity is the probe's. The speeds follow the WalkSpeed stat through the real FGSTN_StatsMovementModifier (the preset
	// effects change it together with ProbeSpeedScale, which the checks use as the expected factor)
	Mover->SetGravityOverride(true, BaseGravity * AppliedGravityScale);
}

void UGSTN_GASNPPTestComponent::HandlePostSimulationRollback(const FMoverTimeStep& CurrentTimeStep, const FMoverTimeStep& ExpungedTimeStep)
{
	++RollbackCount;
	RolledBackTimeMs += FMath::Max(0.0, ExpungedTimeStep.BaseSimTimeMs - CurrentTimeStep.BaseSimTimeMs);
}

void UGSTN_GASNPPTestComponent::ResetCounters()
{
	RollbackCount = 0;
	RolledBackTimeMs = 0.0;
	SimTickCount = 0;
	ResimTickCount = 0;
	AbilityResimTickCount = 0;
	ProbeCounters.Reset();
}

void UGSTN_GASNPPTestComponent::RecordProbeAttempt(FName Probe, bool bRestoring)
{
	FGSTN_ProbeCounters& Counters = ProbeCounters.FindOrAdd(Probe);
	++Counters.Attempts;
	Counters.AttemptsRestoring += bRestoring ? 1 : 0;
}

void UGSTN_GASNPPTestComponent::RecordProbeActivation(FName Probe, bool bResimulating, bool bRestoring)
{
	// Which path produced each activation: role, ability frame, and the flags the counters below are classified with (same cvar as the mode log)
	if (CVarLogMoverModeChanges.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogTemp, Display, TEXT("GASNPP_ACT %s probe=%s role=%d frame=%d resim=%d restoring=%d"),
			*GetNameSafe(GetOwner()), *Probe.ToString(), static_cast<int32>(GetOwner()->GetLocalRole()), AbilityFrame, bResimulating ? 1 : 0, bRestoring ? 1 : 0);
	}

	FGSTN_ProbeCounters& Counters = ProbeCounters.FindOrAdd(Probe);
	if (bRestoring)
	{
		++Counters.ActivationsRestoring;
		return;
	}
	// The ability system's IsReSimulating() is false on the path that re-runs an activation after a rollback, so the flag
	// alone counts a re-fire as a forward activation. A forward activation always lands on a frame beyond every earlier one;
	// anything at or below LastFrame (the highest activation frame seen) is the simulation replaying a frame.
	if (bResimulating || AbilityFrame <= Counters.LastFrame)
	{
		++Counters.ActivationsResim;
	}
	else
	{
		++Counters.Activations;
	}
	Counters.LastFrame = FMath::Max(Counters.LastFrame, AbilityFrame);
}

void UGSTN_GASNPPTestComponent::RecordProbeEnd(FName Probe)
{
	ProbeCounters.FindOrAdd(Probe).EndFrame = AbilityFrame;
}

namespace
{
	TSubclassOf<UGameplayAbility> ResolveTriggerProbe(const FString& Name)
	{
		if (Name == TEXT("EventRaiser")) { return UGSTN_GA_ProbeEventRaiser::StaticClass(); }
		if (Name == TEXT("EventTarget")) { return UGSTN_GA_ProbeEventTarget::StaticClass(); }
		if (Name == TEXT("TagRaiser")) { return UGSTN_GA_ProbeTagRaiser::StaticClass(); }
		if (Name == TEXT("TagTarget")) { return UGSTN_GA_ProbeTagTarget::StaticClass(); }
		if (Name == TEXT("TimelineTarget")) { return UGSTN_GA_TestTriggeredTimeline::StaticClass(); }
		if (Name == TEXT("SwitchTarget")) { return UGSTN_GA_TestWeaponSwitch::StaticClass(); }
		if (Name == TEXT("Launcher")) { return UGSTN_GA_TestLaunch::StaticClass(); }
		return nullptr;
	}

	/** Clears every spec of the ability system whose class passes Predicate. Returns how many were cleared. */
	template <typename PredicateType>
	int32 ClearAbilitiesWhere(UNpAbilitySystemComponent& AbilitySystem, PredicateType Predicate)
	{
		TArray<FGameplayAbilitySpecHandle> Handles;
		for (const FGameplayAbilitySpec& Spec : AbilitySystem.GetActivatableAbilities())
		{
			if (Spec.Ability && Predicate(Spec.Ability->GetClass()))
			{
				Handles.Add(Spec.Handle);
			}
		}
		for (const FGameplayAbilitySpecHandle& Handle : Handles)
		{
			AbilitySystem.ClearAbility(Handle);
		}
		return Handles.Num();
	}
}

bool UGSTN_GASNPPTestComponent::ServerGrantProbe(const FString& Name)
{
	const TSubclassOf<UGameplayAbility> AbilityClass = ResolveTriggerProbe(Name);
	if (!AbilitySystem || !GetOwner()->HasAuthority() || !AbilityClass || AbilitySystem->FindAbilitySpecFromClass(AbilityClass))
	{
		return false;
	}
	return AbilitySystem->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, nullptr)).IsValid();
}

int32 UGSTN_GASNPPTestComponent::ServerRevokeProbes()
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return 0;
	}
	return ClearAbilitiesWhere(*AbilitySystem, [](const UClass* AbilityClass) { return AbilityClass->IsChildOf(UGSTN_ProbeAbilityBase::StaticClass()) || AbilityClass->IsChildOf(UGSTN_GA_TestTriggeredTimeline::StaticClass()) || AbilityClass->IsChildOf(UGSTN_GA_TestWeaponSwitch::StaticClass()) || AbilityClass->IsChildOf(UGSTN_GA_TestLaunch::StaticClass()); });
}

int32 UGSTN_GASNPPTestComponent::ServerSetJumpKit(bool bGrant)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return 0;
	}
	if (!bGrant)
	{
		return ClearAbilitiesWhere(*AbilitySystem, [](const UClass* AbilityClass) { return AbilityClass->IsChildOf(UGSTN_GA_PlatformJump::StaticClass()); });
	}

	int32 Granted = 0;
	for (const TSubclassOf<UGameplayAbility> AbilityClass : { TSubclassOf<UGameplayAbility>(UGSTN_GA_PlatformJump::StaticClass()), TSubclassOf<UGameplayAbility>(UGSTN_GA_PlatformFastFall::StaticClass()) })
	{
		if (!AbilitySystem->FindAbilitySpecFromClass(AbilityClass))
		{
			Granted += AbilitySystem->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, nullptr)).IsValid() ? 1 : 0;
		}
	}
	return Granted;
}

int32 UGSTN_GASNPPTestComponent::ServerSetMoveKit(bool bDash, bool bDodge, bool bInteract)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return 0;
	}

	const auto Apply = [this](bool bGrant, std::initializer_list<TSubclassOf<UGameplayAbility>> Classes)
	{
		int32 Changed = 0;
		for (const TSubclassOf<UGameplayAbility>& AbilityClass : Classes)
		{
			if (bGrant)
			{
				if (!AbilitySystem->FindAbilitySpecFromClass(AbilityClass))
				{
					Changed += AbilitySystem->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, nullptr)).IsValid() ? 1 : 0;
				}
			}
			else
			{
				Changed += ClearAbilitiesWhere(*AbilitySystem, [&AbilityClass](const UClass* Existing) { return Existing == AbilityClass.Get(); });
			}
		}
		return Changed;
	};
	int32 Changed = Apply(bDash, { UGSTN_GA_Dash::StaticClass() });
	Changed += Apply(bDodge, { UGSTN_GA_GroundDodge::StaticClass(), UGSTN_GA_AirDodge::StaticClass(), UGSTN_GA_TestEscapeDodge::StaticClass(), UGSTN_GA_TestPlantedGroundDodge::StaticClass() });
	Changed += Apply(bInteract, { UGSTN_GA_TestGrab::StaticClass(), UGSTN_GA_TestPickUp::StaticClass() });
	return Changed;
}

bool UGSTN_GASNPPTestComponent::ServerSetHitstun(bool bApply)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return false;
	}
	if (HitstunEffectHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(HitstunEffectHandle);
		HitstunEffectHandle = FActiveGameplayEffectHandle();
	}
	if (bApply)
	{
		HitstunEffectHandle = AbilitySystem->ApplyGameplayEffectToSelf(GetDefault<UGSTN_GE_TestHitstun>(), 1.f, AbilitySystem->MakeEffectContext());
	}
	return !bApply || HitstunEffectHandle.IsValid();
}

bool UGSTN_GASNPPTestComponent::ServerSetMovementLock(bool bApply)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return false;
	}
	if (MovementLockEffectHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(MovementLockEffectHandle);
		MovementLockEffectHandle = FActiveGameplayEffectHandle();
	}
	if (bApply)
	{
		MovementLockEffectHandle = AbilitySystem->ApplyGameplayEffectToSelf(GetDefault<UGSTN_GE_TestMovementLock>(), 1.f, AbilitySystem->MakeEffectContext());
	}
	return !bApply || MovementLockEffectHandle.IsValid();
}

bool UGSTN_GASNPPTestComponent::ServerSetEscapeKit(bool bApply)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return false;
	}
	if (EscapeEffectHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(EscapeEffectHandle);
		EscapeEffectHandle = FActiveGameplayEffectHandle();
	}
	if (bApply)
	{
		EscapeEffectHandle = AbilitySystem->ApplyGameplayEffectToSelf(GetDefault<UGSTN_GE_TestEscapeKit>(), 1.f, AbilitySystem->MakeEffectContext());
	}
	return !bApply || EscapeEffectHandle.IsValid();
}

bool UGSTN_GASNPPTestComponent::ServerSetPlanted(bool bApply)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return false;
	}
	if (PlantedEffectHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(PlantedEffectHandle);
		PlantedEffectHandle = FActiveGameplayEffectHandle();
	}
	if (bApply)
	{
		PlantedEffectHandle = AbilitySystem->ApplyGameplayEffectToSelf(GetDefault<UGSTN_GE_TestPlanted>(), 1.f, AbilitySystem->MakeEffectContext());
	}
	return !bApply || PlantedEffectHandle.IsValid();
}

namespace
{
	/** The harness' fake attacker outcome (M4 H12): every hit bounces while the switch is on. The registry and the switch are process-wide, like the registry */
	struct FGSTN_TestForcedRicochet : IGSTN_AttackerOutcomeExtension
	{
		virtual FName GetName() const override { return TEXT("Test.ForcedRicochet"); }
		virtual EGSTN_AttackerHitOutcome Evaluate(const FGSTN_HitContextView& View) const override
		{
			return bForce ? EGSTN_AttackerHitOutcome::Ricochet : EGSTN_AttackerHitOutcome::Normal;
		}
		FThreadSafeBool bForce { false };
	};

	FGSTN_TestForcedRicochet& ForcedRicochet()
	{
		static FGSTN_TestForcedRicochet Instance;
		static const bool bRegistered = FGSTN_AttackerOutcomeRegistry::Get().Register(&Instance);
		(void)bRegistered;
		return Instance;
	}
}

void UGSTN_GASNPPTestComponent::SetForceRicochet(bool bForce)
{
	ForcedRicochet().bForce = bForce;
}

FString UGSTN_GASNPPTestComponent::GetDodgeWindow(bool bAir)
{
	const UGSTN_GA_MoveTimeline* Dodge = bAir ? static_cast<const UGSTN_GA_MoveTimeline*>(GetDefault<UGSTN_GA_AirDodge>()) : GetDefault<UGSTN_GA_GroundDodge>();
	for (const TInstancedStruct<FGSTN_TimelineTrack>& Track : Dodge->GetTimelineData().Tracks)
	{
		const FGSTN_TimelineTrack* Base = Track.GetPtr<FGSTN_TimelineTrack>();
		if (Base && Base->GetKind() == EGSTN_TimelineTrackKind::HurtboxModifier)
		{
			return FString::Printf(TEXT("%d,%d"), Base->StartFrame, Base->EndFrame);
		}
	}
	return TEXT("-1,-1");
}

bool UGSTN_GASNPPTestComponent::SetTestGravity(FVector Acceleration, bool bEnable)
{
	UMoverComponent* GravityMover = GetOwner()->FindComponentByClass<UMoverComponent>();
	if (!GravityMover)
	{
		return false;
	}
	GravityMover->SetGravityOverride(bEnable, bEnable ? Acceleration : FVector::ZeroVector);
	return true;
}

int32 UGSTN_GASNPPTestComponent::ServerGrantBulk(int32 FirstIndex, int32 Count)
{
	const TArray<TSubclassOf<UGameplayAbility>>& Classes = GSTNProbe::GetGrantClasses();
	if (!AbilitySystem || !GetOwner()->HasAuthority() || Classes.IsEmpty())
	{
		return 0;
	}

	int32 Granted = 0;
	const int32 Total = FMath::Min(Count, Classes.Num());
	for (int32 Offset = 0; Offset < Total; ++Offset)
	{
		const int32 Index = ((FirstIndex + Offset) % Classes.Num() + Classes.Num()) % Classes.Num();
		if (!AbilitySystem->FindAbilitySpecFromClass(Classes[Index]))
		{
			Granted += AbilitySystem->GiveAbility(FGameplayAbilitySpec(Classes[Index], 1, INDEX_NONE, nullptr)).IsValid() ? 1 : 0;
		}
	}
	return Granted;
}

int32 UGSTN_GASNPPTestComponent::ServerRevokeBulk()
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return 0;
	}
	return ClearAbilitiesWhere(*AbilitySystem, [](const UClass* AbilityClass) { return AbilityClass->IsChildOf(UGSTN_GA_ProbeGrantBase::StaticClass()); });
}

bool UGSTN_GASNPPTestComponent::ServerSetBulkEffect(bool bApply)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return false;
	}
	if (BulkEffectHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(BulkEffectHandle);
		BulkEffectHandle = FActiveGameplayEffectHandle();
	}
	if (bApply)
	{
		BulkEffectHandle = AbilitySystem->ApplyGameplayEffectToSelf(GetDefault<UGSTN_GE_ProbeBulk>(), 1.f, AbilitySystem->MakeEffectContext());
	}
	return !bApply || BulkEffectHandle.IsValid();
}

bool UGSTN_GASNPPTestComponent::ServerEquipPrimaryWeapon(bool bEquip)
{
	UGSTN_CombatSimComponent* Combat = GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>();
	if (!AbilitySystem || !Combat || !GetOwner()->HasAuthority())
	{
		return false;
	}
	if (bEquip)
	{
		return FGSTN_WeaponStatsSwap::Execute(*AbilitySystem, Combat->WeaponStats, INDEX_NONE, 0);
	}
	int32 Removed = 0;
	for (const FGSTN_WeaponStatsEntry& Weapon : Combat->WeaponStats)
	{
		Removed += UGSTN_GE_WeaponStats::Remove(*AbilitySystem, Weapon.Effect);
	}
	return true;
}

bool UGSTN_GASNPPTestComponent::ServerResetToSpawn(FVector Offset)
{
	if (!Mover || !bHasSpawnLocation || !GetOwner()->HasAuthority())
	{
		return false;
	}
	TSharedPtr<FTeleportEffect> Teleport = MakeShared<FTeleportEffect>();
	Teleport->TargetLocation = SpawnLocation + Offset;
	// The spawn is a little above the floor and a lane may sit on other ground: stand the capsule on the floor under the lane, or the pawn would be
	// left floating in Walking (the mode does not look for a floor while it stands still) and the first move of the scenario would start with a fall
	FHitResult Floor;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GASNPPTestReset), false, GetOwner());
	if (GetWorld()->LineTraceSingleByChannel(Floor, Teleport->TargetLocation + FVector(0.0, 0.0, 50.0), Teleport->TargetLocation - FVector(0.0, 0.0, 600.0), ECC_Visibility, Params))
	{
		Teleport->TargetLocation.Z = Floor.ImpactPoint.Z + GetOwner()->GetSimpleCollisionHalfHeight() + 1.0;
	}
	Teleport->bUseActorRotation = true;
	Mover->QueueInstantMovementEffect(Teleport);

	return true;
}

bool UGSTN_GASNPPTestComponent::ServerTeleportExact(FVector Location)
{
	if (!Mover || !GetOwner()->HasAuthority())
	{
		return false;
	}
	TSharedPtr<FTeleportEffect> Teleport = MakeShared<FTeleportEffect>();
	Teleport->TargetLocation = Location;
	Teleport->bUseActorRotation = true;
	Mover->QueueInstantMovementEffect(Teleport);

	TSharedPtr<FApplyVelocityEffect> Stop = MakeShared<FApplyVelocityEffect>();
	Stop->VelocityToApply = FVector::ZeroVector;
	Stop->bAdditiveVelocity = false;
	// A pawn left in Walking in the air does not look for a floor while it stands still: it has to fall
	Stop->ForceMovementMode = TEXT("Falling");
	Mover->QueueInstantMovementEffect(Stop);
	return true;
}


bool UGSTN_GASNPPTestComponent::ServerResetTestState(FVector Offset)
{
	if (!ServerResetToSpawn(Offset))
	{
		return false;
	}
	// The teleport keeps the velocity, and a pawn left in the air would land wherever it was going. The mode is not forced: a forced Walking leaves the
	// pawn without the floor result of a mode that arrived by itself and the first ground move of the scenario (a dodge) did nothing; the harness
	// waits until the sim reports Walking at rest instead
	TSharedPtr<FApplyVelocityEffect> Stop = MakeShared<FApplyVelocityEffect>();
	Stop->VelocityToApply = FVector::ZeroVector;
	Stop->bAdditiveVelocity = false;
	Mover->QueueInstantMovementEffect(Stop);

	ServerRevokeProbes();
	ServerRevokeBulk();
	ServerSetBulkEffect(false);
	ServerSetStatsPreset(0);
	ServerSetHitstun(false);
	ServerSetMovementLock(false);
	ServerSetEscapeKit(false);
	ServerSetPlanted(false);
	SetForceRicochet(false);
	ServerEquipPrimaryWeapon(false);
	bStatsProbeEnabled = false;
	HitEventLog.Reset();
	if (UGSTN_CombatSimComponent* Combat = GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>())
	{
		// A knocked out pawn plays again
		Combat->ServerRespawn();
	}
	if (AbilitySystem)
	{
		// The damage a hit scenario left on the victim
		ServerSetDamagePercent(0.f);
		if (AbilitySystem->HasAttributeSetForAttribute(UGSTN_HealthAttributeSet::GetHealthAttribute()))
		{
			const float MaxHealth = AbilitySystem->GetNumericAttribute(UGSTN_HealthAttributeSet::GetMaxHealthAttribute());
			if (AbilitySystem->GetNumericAttribute(UGSTN_HealthAttributeSet::GetHealthAttribute()) < MaxHealth)
			{
				AbilitySystem->SetNumericAttributeBase(UGSTN_HealthAttributeSet::GetHealthAttribute(), MaxHealth);
			}
		}
		// Only a meter that is not empty: a write is an out-of-band change that the owner reconciles
		for (const FGameplayAttribute& Meter : { UGSTN_MeterAttributeSet::GetExMeterAttribute(), UGSTN_MeterAttributeSet::GetSuperMeterAttribute() })
		{
			if (AbilitySystem->HasAttributeSetForAttribute(Meter) && AbilitySystem->GetNumericAttribute(Meter) > 0.f)
			{
				AbilitySystem->SetNumericAttributeBase(Meter, 0.f);
			}
		}
	}
	return true;
}

bool UGSTN_GASNPPTestComponent::ServerSetDamagePercent(float Percent)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority() || !AbilitySystem->HasAttributeSetForAttribute(UGSTN_HealthAttributeSet::GetDamagePercentAttribute()))
	{
		return false;
	}
	// Only a change: a write is an out-of-band change that the owner reconciles
	if (!FMath::IsNearlyEqual(AbilitySystem->GetNumericAttribute(UGSTN_HealthAttributeSet::GetDamagePercentAttribute()), Percent))
	{
		AbilitySystem->SetNumericAttributeBase(UGSTN_HealthAttributeSet::GetDamagePercentAttribute(), Percent);
	}
	return true;
}

FString UGSTN_GASNPPTestComponent::GetHitEventLog() const
{
	return FString::Join(HitEventLog, TEXT(";"));
}

FString UGSTN_GASNPPTestComponent::ReadSnapshotEntry(int32 Frame)
{
	UGSTN_CombatSimComponent* Combat = GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>();
	const FGSTN_CombatSyncState* State = Combat ? Combat->GetSyncState() : nullptr;
	if (!State)
	{
		return FString();
	}
	FGSTN_SnapshotEntry Entry;
	Entry.Hurtboxes = Combat->HurtboxSet.LoadSynchronous();
	const int32 ReadFrame = Frame >= 0 ? Frame : State->Core.Input.History.GetLatestFrame();
	if (!Combat->ReadSnapshotEntry(ReadFrame, Entry))
	{
		return FString();
	}
	auto Vec = [](const FVector& V) { return TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(V.X), MakeShared<FJsonValueNumber>(V.Y), MakeShared<FJsonValueNumber>(V.Z) }; };
	TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetNumberField(TEXT("frame"), ReadFrame);
	Json->SetArrayField(TEXT("loc"), Vec(Entry.Transform.GetLocation()));
	Json->SetArrayField(TEXT("vel"), Vec(Entry.Velocity));
	Json->SetArrayField(TEXT("up"), Vec(Entry.Up));
	Json->SetArrayField(TEXT("facing"), Vec(Entry.Facing));
	Json->SetBoolField(TEXT("inHitstop"), Entry.bInHitstop);
	Json->SetNumberField(TEXT("actionState"), static_cast<int32>(Entry.ActionState));
	TArray<TSharedPtr<FJsonValue>> Hurt;
	for (const FGSTN_HurtboxFrameState& H : Entry.HurtStates)
	{
		Hurt.Add(MakeShared<FJsonValueNumber>(static_cast<int32>(H.State)));
	}
	Json->SetArrayField(TEXT("hurtStates"), Hurt);
	Json->SetNumberField(TEXT("reactionFlags"), Entry.Reaction.Flags);
	Json->SetNumberField(TEXT("damagePercent"), Entry.Reaction.GetDamagePercent());
	FString Out;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
	FJsonSerializer::Serialize(Json, Writer);
	return Out;
}

UGSTN_LoadoutComponent* UGSTN_GASNPPTestComponent::EnsureLoadoutComponent()
{
	// A loadout component wired into the test character Blueprint wins (it grants on the owner's own ability system)
	if (UGSTN_LoadoutComponent* OnPawn = GetOwner()->FindComponentByClass<UGSTN_LoadoutComponent>())
	{
		return OnPawn;
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UGSTN_LoadoutComponent* Found = PlayerState->FindComponentByClass<UGSTN_LoadoutComponent>())
	{
		return Found;
	}
	if (!PlayerState->HasAuthority())
	{
		return nullptr;
	}
	// A replicated component made at runtime: the PlayerState Blueprint is shared and stays as it is
	UGSTN_LoadoutComponent* Created = NewObject<UGSTN_LoadoutComponent>(PlayerState, TEXT("GSTNTestLoadout"));
	Created->SetIsReplicated(true);
	Created->RegisterComponent();
	return Created;
}

FString UGSTN_GASNPPTestComponent::ServerApplyTestLoadout(const FString& KitName, const FString& SupportWeaponName)
{
	return ServerApplyTestLoadoutWithSupers(KitName, SupportWeaponName, FString());
}

FString UGSTN_GASNPPTestComponent::ServerSpawnKitPickup(const FString& KitName, const FString& SupportWeaponName, FVector Location, float Yaw)
{
	UWorld* World = GetWorld();
	if (!World || !GetOwner()->HasAuthority())
	{
		return TEXT("not the authority");
	}
	FGSTN_LoadoutData Data;
	Data.PrimaryKit = FPrimaryAssetId(GSTNCombatAssetTypes::PrimaryKit(), FName(*KitName));
	if (!SupportWeaponName.IsEmpty())
	{
		Data.AdditionalWeapons.Add(FPrimaryAssetId(GSTNCombatAssetTypes::Weapon(), FName(*SupportWeaponName)));
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGSTN_KitPickup* Pickup = World->SpawnActor<AGSTN_KitPickup>(AGSTN_KitPickup::StaticClass(), Location, FRotator(0.f, Yaw, 0.f), Params);
	if (!Pickup)
	{
		return TEXT("spawn failed");
	}
	Pickup->SetLoadout(Data);
	return Pickup->GetName();
}

bool UGSTN_GASNPPTestComponent::ServerGrantMeter(int32 Which)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return false;
	}
	const UGameplayEffect* Effect = Which == 0 ? static_cast<const UGameplayEffect*>(GetDefault<UGSTN_GE_TestExMeterGrant>()) : GetDefault<UGSTN_GE_TestSuperMeterGrant>();
	// Instant: the handle of the application is not valid by design
	AbilitySystem->ApplyGameplayEffectToSelf(Effect, 1.f, AbilitySystem->MakeEffectContext());
	return true;
}

FString UGSTN_GASNPPTestComponent::ServerApplyTestLoadoutWithSupers(const FString& KitName, const FString& SupportWeaponName, const FString& SuperNamesCsv)
{
	UGSTN_CombatSimComponent* Combat = GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>();
	UGSTN_LoadoutComponent* Loadout = EnsureLoadoutComponent();
	if (!Combat || !Loadout || !GetOwner()->HasAuthority())
	{
		return TEXT("no combat component, no loadout component or not the authority");
	}

	FGSTN_LoadoutData Data;
	Data.PrimaryKit = FPrimaryAssetId(GSTNCombatAssetTypes::PrimaryKit(), FName(*KitName));
	if (!SupportWeaponName.IsEmpty())
	{
		Data.AdditionalWeapons.Add(FPrimaryAssetId(GSTNCombatAssetTypes::Weapon(), FName(*SupportWeaponName)));
	}
	TArray<FString> SuperNames;
	SuperNamesCsv.ParseIntoArray(SuperNames, TEXT(","), true);
	for (const FString& SuperName : SuperNames)
	{
		Data.Supers.Add(FPrimaryAssetId(GSTNCombatAssetTypes::Super(), FName(*SuperName.TrimStartAndEnd())));
	}
	TArray<FString> Errors;
	if (!Combat->ServerApplyLoadoutChange(Loadout, Data, Errors))
	{
		return FString::Join(Errors, TEXT(" | "));
	}
	return TEXT("OK");
}

bool UGSTN_GASNPPTestComponent::ServerSetStatsPreset(int32 Preset)
{
	if (!AbilitySystem || !GetOwner()->HasAuthority())
	{
		return false;
	}
	if (StatsEffectHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(StatsEffectHandle);
		StatsEffectHandle = FActiveGameplayEffectHandle();
	}

	const UGameplayEffect* Effect = nullptr;
	if (Preset == 1)
	{
		Effect = GetDefault<UGSTN_GE_ProbeStatsFast>();
	}
	else if (Preset == 2)
	{
		Effect = GetDefault<UGSTN_GE_ProbeStatsSlow>();
	}
	if (Effect)
	{
		StatsEffectHandle = AbilitySystem->ApplyGameplayEffectToSelf(Effect, 1.f, AbilitySystem->MakeEffectContext());
	}
	return !Effect || StatsEffectHandle.IsValid();
}

int32 UGSTN_GASNPPTestComponent::CountOwnedBulkSpecs() const
{
	if (!AbilitySystem)
	{
		return 0;
	}
	int32 Owned = 0;
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : GSTNProbe::GetGrantClasses())
	{
		Owned += AbilitySystem->FindAbilitySpecFromClass(AbilityClass) ? 1 : 0;
	}
	return Owned;
}

FString UGSTN_GASNPPTestComponent::GetPresentationSnapshot() const
{
	TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return TEXT("{}");
	}
	if (const UGSTN_RunPresentationComponent* Run = Owner->FindComponentByClass<UGSTN_RunPresentationComponent>())
	{
		const FGSTN_FootSlideState& Slide = Run->GetFootSlide();
		TSharedRef<FJsonObject> S = MakeShared<FJsonObject>();
		S->SetNumberField(TEXT("src"), static_cast<int32>(Slide.Source));
		S->SetNumberField(TEXT("phase"), static_cast<int32>(Slide.SkidPhase));
		S->SetNumberField(TEXT("speed"), Slide.Speed);
		S->SetNumberField(TEXT("frame"), Slide.Frame);
		Json->SetObjectField(TEXT("slide"), S);
		FGSTN_AdditiveReactionRequest Lean;
		Run->GetAdditiveReaction(Lean);
		float LeanDeg = 0.f;
		for (const FGSTN_AdditiveReactionLayer& Layer : Lean.Layers)
		{
			LeanDeg = FMath::Max(LeanDeg, Layer.IsActive() ? Layer.PlaceholderAngleDeg * Layer.Weight : 0.f);
		}
		Json->SetNumberField(TEXT("lean"), LeanDeg);
	}

	// Movement QA diagnosis: the shared settings the falling mode turns and caps with, and the run state's airborne latch
	if (const UMoverComponent* MoverComp = Owner->FindComponentByClass<UMoverComponent>())
	{
		if (const UCommonLegacyMovementSettings* Shared = MoverComp->FindSharedSettings<UCommonLegacyMovementSettings>())
		{
			Json->SetNumberField(TEXT("turnRate"), Shared->TurningRate);
			Json->SetNumberField(TEXT("maxSpeed"), Shared->MaxSpeed);
		}
		if (const FGSTN_RunStageState* Run = FGSTN_RunStageMover::Find(MoverComp->GetSyncState()))
		{
			Json->SetBoolField(TEXT("runAirborne"), Run->bAirborne);
		}
	}
	// The mesh the main anim graph drives (the GSTN parent), else the first animated one
	USkeletalMeshComponent* Mesh = nullptr;
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Owner);
	for (USkeletalMeshComponent* Candidate : Meshes)
	{
		if (Candidate && Candidate->GetAnimInstance() && (!Mesh || Candidate->GetAnimInstance()->IsA<UGSTN_CharacterAnimInstance>()))
		{
			Mesh = Candidate;
		}
	}
	UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (Anim)
	{
		const UAnimMontage* Montage = Anim->GetCurrentActiveMontage();
		Json->SetStringField(TEXT("montage"), Montage ? Montage->GetName() : FString());
		if (const UGSTN_CharacterAnimInstance* Main = Cast<UGSTN_CharacterAnimInstance>(Anim))
		{
			Json->SetBoolField(TEXT("override"), Main->bOverrideLayerActive);
			Json->SetStringField(TEXT("overrideClass"), GetNameSafe(Main->ActiveOverrideLayerClass));
		}
		// The anim Blueprint's own variables (GASP's gait, movement state, in-air flags...), so a check can name them without C++
		TSharedRef<FJsonObject> Vars = MakeShared<FJsonObject>();
		int32 Count = 0;
		for (TFieldIterator<FProperty> It(Anim->GetClass()); It && Count < 200; ++It)
		{
			const FProperty* Prop = *It;
			if (!Cast<UBlueprintGeneratedClass>(Prop->GetOwnerClass()))
			{
				continue;
			}
			if (!(Prop->IsA<FBoolProperty>() || Prop->IsA<FNumericProperty>() || Prop->IsA<FEnumProperty>() || Prop->IsA<FNameProperty>()))
			{
				continue;
			}
			FString Value;
			Prop->ExportTextItem_InContainer(Value, Anim, nullptr, nullptr, PPF_None);
			Vars->SetStringField(Prop->GetName(), Value);
			++Count;
		}
		Json->SetObjectField(TEXT("abp"), Vars);
	}
	if (Mesh)
	{
		const UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(Owner->GetRootComponent());
		const double Bottom = Capsule ? Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight() : Owner->GetActorLocation().Z;
		TSharedRef<FJsonObject> Pose = MakeShared<FJsonObject>();
		for (const TCHAR* Bone : { TEXT("pelvis"), TEXT("foot_l"), TEXT("foot_r") })
		{
			if (Mesh->GetBoneIndex(Bone) != INDEX_NONE)
			{
				Pose->SetNumberField(Bone, Mesh->GetSocketLocation(Bone).Z - Bottom);
			}
		}
		Json->SetObjectField(TEXT("pose"), Pose);
	}
	FString Result;
	TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Result);
	FJsonSerializer::Serialize(Json, Writer);
	return Result;
}

FString UGSTN_GASNPPTestComponent::DrainSimHistory()
{
	auto Vec = [](const FVector& V) -> TArray<TSharedPtr<FJsonValue>>
	{
		return { MakeShared<FJsonValueNumber>(V.X), MakeShared<FJsonValueNumber>(V.Y), MakeShared<FJsonValueNumber>(V.Z) };
	};
	TArray<TSharedPtr<FJsonValue>> Out;
	for (const FSimHistoryEntry& Entry : SimHistory)
	{
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetNumberField(TEXT("t"), Entry.SimTimeMs);
		Json->SetNumberField(TEXT("fr"), Entry.ServerFrame);
		Json->SetArrayField(TEXT("loc"), Vec(Entry.Location));
		Json->SetNumberField(TEXT("yaw"), Entry.Yaw);
		Json->SetArrayField(TEXT("vel"), Vec(Entry.Velocity));
		Json->SetStringField(TEXT("mode"), Entry.Mode.ToString());
		Json->SetBoolField(TEXT("rs"), Entry.bResimulating);
		Json->SetNumberField(TEXT("stage"), Entry.RunStage);
		Json->SetNumberField(TEXT("runfr"), Entry.RunFrames);
		Json->SetNumberField(TEXT("skid"), Entry.SkidPhase);
		Json->SetStringField(TEXT("mont"), Entry.Montage.IsNone() ? FString() : Entry.Montage.ToString());
		Json->SetNumberField(TEXT("tl"), Entry.TimelineEntry);
		Json->SetNumberField(TEXT("tlf"), Entry.TimelineFrame);
		Json->SetStringField(TEXT("tlc"), Entry.TimelineClass.IsNone() ? FString() : Entry.TimelineClass.ToString());
		Json->SetBoolField(TEXT("hs"), Entry.bHitstop);
		TArray<TSharedPtr<FJsonValue>> Tags;
		for (const FString& Tag : Entry.Tags)
		{
			Tags.Add(MakeShared<FJsonValueString>(Tag));
		}
		Json->SetArrayField(TEXT("tags"), Tags);
		Out.Add(MakeShared<FJsonValueObject>(Json));
	}
	SimHistory.Reset();
	FString Result;
	TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Result);
	FJsonSerializer::Serialize(Out, Writer);
	return Result;
}

FString UGSTN_GASNPPTestComponent::GetStateSnapshot() const
{
	TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	const AActor* Owner = GetOwner();

	Json->SetStringField(TEXT("actor"), Owner->GetName());
	Json->SetStringField(TEXT("role"), UEnum::GetValueAsString(Owner->GetLocalRole()));
	Json->SetNumberField(TEXT("rollbacks"), RollbackCount);
	Json->SetNumberField(TEXT("rolledBackMs"), RolledBackTimeMs);
	Json->SetNumberField(TEXT("simTicks"), SimTickCount);
	Json->SetNumberField(TEXT("resimTicks"), ResimTickCount);
	Json->SetNumberField(TEXT("abilityResimTicks"), AbilityResimTickCount);
	Json->SetBoolField(TEXT("inputReady"), bInputReady);

	const FVector Location = Owner->GetActorLocation();
	Json->SetArrayField(TEXT("location"), { MakeShared<FJsonValueNumber>(Location.X), MakeShared<FJsonValueNumber>(Location.Y), MakeShared<FJsonValueNumber>(Location.Z) });
	Json->SetNumberField(TEXT("yaw"), Owner->GetActorRotation().Yaw);

	if (Mover)
	{
		const FVector Velocity = Mover->GetVelocity();
		Json->SetArrayField(TEXT("velocity"), { MakeShared<FJsonValueNumber>(Velocity.X), MakeShared<FJsonValueNumber>(Velocity.Y), MakeShared<FJsonValueNumber>(Velocity.Z) });
		Json->SetStringField(TEXT("mode"), Mover->GetMovementModeName().ToString());
		Json->SetNumberField(TEXT("simTimeMs"), Mover->GetLastTimeStep().BaseSimTimeMs);
		Json->SetNumberField(TEXT("serverFrame"), Mover->GetLastTimeStep().ServerFrame);
	}

	if (AbilitySystem)
	{
		TSharedRef<FJsonObject> Attributes = MakeShared<FJsonObject>();
		for (const FGameplayAttribute& Attribute : { UGSTN_TestAttributeSet::GetHealthAttribute(), UGSTN_TestAttributeSet::GetStaminaAttribute(),
			UGSTN_TestAttributeSet::GetProbeEventCountAttribute(), UGSTN_TestAttributeSet::GetProbeTagCountAttribute(),
			UGSTN_TestAttributeSet::GetProbeSpeedScaleAttribute(), UGSTN_TestAttributeSet::GetProbeGravityScaleAttribute() })
		{
			bool bFound = false;
			const float Value = AbilitySystem->GetGameplayAttributeValue(Attribute, bFound);
			if (bFound)
			{
				Attributes->SetNumberField(Attribute.GetName(), Value);
			}
		}
		Json->SetObjectField(TEXT("attributes"), Attributes);

		FGameplayTagContainer OwnedTags;
		AbilitySystem->GetOwnedGameplayTags(OwnedTags);
		TArray<TSharedPtr<FJsonValue>> Tags;
		for (const FGameplayTag& Tag : OwnedTags)
		{
			if (Tag.ToString().StartsWith(TEXT("Test.")))
			{
				Tags.Add(MakeShared<FJsonValueString>(Tag.ToString()));
			}
		}
		Json->SetArrayField(TEXT("tags"), Tags);

		TArray<TSharedPtr<FJsonValue>> Effects;
		for (const FActiveGameplayEffectHandle& Handle : AbilitySystem->GetActiveEffects(FGameplayEffectQuery()))
		{
			if (const FActiveGameplayEffect* Effect = AbilitySystem->GetActiveGameplayEffect(Handle))
			{
				Effects.Add(MakeShared<FJsonValueString>(GetNameSafe(Effect->Spec.Def)));
			}
		}
		Json->SetArrayField(TEXT("effects"), Effects);

		TSharedRef<FJsonObject> Cooldowns = MakeShared<FJsonObject>();
		for (const FGameplayTag& CooldownTag : { GSTNTestTags::Cooldown_Dash.GetTag(), GSTNTestTags::Cooldown_Buff.GetTag() })
		{
			const TArray<float> Remaining = AbilitySystem->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(CooldownTag)));
			Cooldowns->SetNumberField(CooldownTag.ToString(), Remaining.Num() ? Remaining[0] : 0.f);
		}
		Json->SetObjectField(TEXT("cooldowns"), Cooldowns);
		Json->SetBoolField(TEXT("abilityResimulating"), AbilitySystem->IsReSimulating());

		// M3 probes. Counters are per machine and not rolled back (see FGSTN_ProbeCounters); the rest is read from the
		// ability system and Mover as they are now.
		TSharedRef<FJsonObject> ProbeJson = MakeShared<FJsonObject>();
		ProbeJson->SetNumberField(TEXT("ownedBulkSpecs"), CountOwnedBulkSpecs());
		ProbeJson->SetNumberField(TEXT("specs"), AbilitySystem->GetActivatableAbilities().Num());

		TArray<FString> ActiveNames;
		for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
		{
			if (Spec.Ability && Spec.IsActive())
			{
				ActiveNames.Add(Spec.Ability->GetClass()->GetName());
			}
		}
		ActiveNames.Sort();
		TArray<TSharedPtr<FJsonValue>> ActiveJson;
		for (const FString& ActiveName : ActiveNames)
		{
			ActiveJson.Add(MakeShared<FJsonValueString>(ActiveName));
		}
		ProbeJson->SetArrayField(TEXT("activeAbilities"), ActiveJson);

		TSharedRef<FJsonObject> TriggersJson = MakeShared<FJsonObject>();
		for (const TPair<FName, FGSTN_ProbeCounters>& Pair : ProbeCounters)
		{
			TSharedRef<FJsonObject> CountersJson = MakeShared<FJsonObject>();
			CountersJson->SetNumberField(TEXT("attempts"), Pair.Value.Attempts);
			CountersJson->SetNumberField(TEXT("attemptsRestoring"), Pair.Value.AttemptsRestoring);
			CountersJson->SetNumberField(TEXT("activations"), Pair.Value.Activations);
			CountersJson->SetNumberField(TEXT("activationsResim"), Pair.Value.ActivationsResim);
			CountersJson->SetNumberField(TEXT("activationsRestoring"), Pair.Value.ActivationsRestoring);
			CountersJson->SetNumberField(TEXT("lastFrame"), Pair.Value.LastFrame);
			CountersJson->SetNumberField(TEXT("endFrame"), Pair.Value.EndFrame);
			TriggersJson->SetObjectField(Pair.Key.ToString(), CountersJson);
		}
		ProbeJson->SetObjectField(TEXT("triggers"), TriggersJson);

		TSharedRef<FJsonObject> StatsJson = MakeShared<FJsonObject>();
		StatsJson->SetBoolField(TEXT("enabled"), bStatsProbeEnabled);
		StatsJson->SetNumberField(TEXT("speedScale"), AppliedSpeedScale);
		StatsJson->SetNumberField(TEXT("gravityScale"), AppliedGravityScale);
		if (Mover)
		{
			const UCommonLegacyMovementSettings* Settings = Mover->FindSharedSettings<UCommonLegacyMovementSettings>();
			StatsJson->SetNumberField(TEXT("maxSpeed"), Settings ? Settings->MaxSpeed : -1.f);
			StatsJson->SetNumberField(TEXT("baseMaxSpeed"), BaseMaxSpeed);
			StatsJson->SetNumberField(TEXT("gravityZ"), Mover->GetGravityAcceleration().Z);
			float RunSpeed = -1.f;
			if (const UBaseMovementMode* Walking = Mover->FindMode_Mutable(UBaseMovementMode::StaticClass(), FName(TEXT("Walking"))))
			{
				if (const FFloatProperty* Property = CastField<FFloatProperty>(Walking->GetClass()->FindPropertyByName(TEXT("RunSpeed"))))
				{
					RunSpeed = Property->GetPropertyValue_InContainer(Walking);
				}
			}
			StatsJson->SetNumberField(TEXT("gaitRunSpeed"), RunSpeed);
			bool bWalkFound = false;
			StatsJson->SetNumberField(TEXT("walkSpeedStat"), AbilitySystem->GetGameplayAttributeValue(UGSTN_CombatAttributeSet::GetWalkSpeedAttribute(), bWalkFound));
			StatsJson->SetBoolField(TEXT("hasCombatSet"), bWalkFound);
			bool bMeterFound = false;
			StatsJson->SetNumberField(TEXT("exMeter"), AbilitySystem->GetGameplayAttributeValue(UGSTN_MeterAttributeSet::GetExMeterAttribute(), bMeterFound));
			StatsJson->SetNumberField(TEXT("superMeter"), AbilitySystem->GetGameplayAttributeValue(UGSTN_MeterAttributeSet::GetSuperMeterAttribute(), bMeterFound));
			StatsJson->SetBoolField(TEXT("hasMeterSet"), bMeterFound);
			const USimpleWalkingMode* SimpleWalking = Cast<USimpleWalkingMode>(Mover->FindMode_Mutable(UBaseMovementMode::StaticClass(), FName(TEXT("Walking"))));
			StatsJson->SetNumberField(TEXT("maxSpeedOverride"), SimpleWalking ? SimpleWalking->MaxSpeedOverride : -2.f);
		}
		ProbeJson->SetObjectField(TEXT("stats"), StatsJson);
		Json->SetObjectField(TEXT("probe"), ProbeJson);
	}

	if (const UGSTN_CombatSimComponent* Combat = Owner->FindComponentByClass<UGSTN_CombatSimComponent>())
	{
		if (const FGSTN_CombatSyncState* CombatState = Combat->GetSyncState())
		{
			// The input history in notation, oldest first: server and client must show the same newest events
			TSharedRef<FJsonObject> CombatJson = MakeShared<FJsonObject>();
			CombatJson->SetStringField(TEXT("history"), FGSTN_InputScript::Describe(CombatState->Core.Input.History, 8));
			CombatJson->SetNumberField(TEXT("heldButtons"), CombatState->Core.Input.History.GetHeldButtons());
			CombatJson->SetNumberField(TEXT("historyFrame"), CombatState->Core.Input.History.GetLatestFrame());
			TSharedRef<FJsonObject> StartedJson = MakeShared<FJsonObject>();
			for (const TPair<FName, int32>& Pair : TimelineStartedCounts)
			{
				StartedJson->SetNumberField(Pair.Key.ToString(), Pair.Value);
			}
			CombatJson->SetObjectField(TEXT("timelineStarted"), StartedJson);
			CombatJson->SetNumberField(TEXT("weaponSwitched"), WeaponSwitchedCount);
			CombatJson->SetNumberField(TEXT("activeWeapon"), CombatState->Core.ActiveWeaponIndex);
			{
				const FGSTN_JumpState& Jump = CombatState->Core.Jump;
				TSharedRef<FJsonObject> JumpJson = MakeShared<FJsonObject>();
				JumpJson->SetNumberField(TEXT("phase"), static_cast<int32>(Jump.Phase));
				JumpJson->SetNumberField(TEXT("startFrame"), Jump.StartFrame);
				JumpJson->SetBoolField(TEXT("cut"), Jump.bJumpCut);
				JumpJson->SetBoolField(TEXT("window_over"), Jump.bHoldWindowOver);
				JumpJson->SetBoolField(TEXT("fastFalling"), Jump.bFastFalling);
				JumpJson->SetNumberField(TEXT("airJumpsUsed"), Jump.AirJumpsUsed);
				JumpJson->SetNumberField(TEXT("coyote"), Jump.CoyoteFramesLeft);
				JumpJson->SetNumberField(TEXT("squat"), Jump.SquatFramesLeft);
				// Spin jump diagnosis (2026-12-01): the fields FGSTN_DrillTickExtension::ReadGroundJumpStart reads
				JumpJson->SetBoolField(TEXT("takeoffAir"), Jump.bTakeoffWasAir);
				JumpJson->SetBoolField(TEXT("knocked"), Jump.bKnocked);
				if (const UMoverComponent* GravityMover = Owner->FindComponentByClass<UMoverComponent>())
				{
					const FVector Gravity = GravityMover->GetGravityAcceleration();
					JumpJson->SetArrayField(TEXT("gravity"), { MakeShared<FJsonValueNumber>(Gravity.X), MakeShared<FJsonValueNumber>(Gravity.Y), MakeShared<FJsonValueNumber>(Gravity.Z) });
				}
				CombatJson->SetObjectField(TEXT("jump"), JumpJson);
			}
			CombatJson->SetArrayField(TEXT("request"), { MakeShared<FJsonValueNumber>(CombatState->Core.Input.RequestedBinding), MakeShared<FJsonValueNumber>(CombatState->Core.Input.RequestFrame) });
			CombatJson->SetNumberField(TEXT("pausedTotal"), CombatState->Core.PausedFramesTotal);
			CombatJson->SetNumberField(TEXT("timelinePaused"), CombatState->Core.TimelinePausedFrames);
			CombatJson->SetNumberField(TEXT("loadoutRevision"), CombatState->Core.LoadoutRevision);
			// The table set the simulation is on: the revision it swapped to, its checksum and size, and the frames the gate ran closed
			CombatJson->SetNumberField(TEXT("tableRevision"), CombatState->Core.TableRevision);
			if (const UGSTN_CombatTableSet* TableSet = Combat->FindTableSet(CombatState->Core.TableRevision))
			{
				CombatJson->SetStringField(TEXT("tableCrc"), FString::Printf(TEXT("%08x"), TableSet->Checksum));
				CombatJson->SetNumberField(TEXT("tableBindings"), TableSet->Table.Bindings.Num());
			}
			CombatJson->SetNumberField(TEXT("tableGateClosed"), Combat->GetGateClosedFrames());
			// Run stages (dash r3: the L3 boost never fired in the captures): the stage counters and whether the boost command is in the
			// table and seen this frame. Read on the game thread after the step, so "boostNow" is the frame's command, not the sim's view
			if (const UMoverComponent* RunMover = Owner->FindComponentByClass<UMoverComponent>())
			{
				if (const FGSTN_RunStageState* Run = FGSTN_RunStageMover::Find(RunMover->GetSyncState()))
				{
					TSharedRef<FJsonObject> RunJson = MakeShared<FJsonObject>();
					RunJson->SetNumberField(TEXT("stage"), Run->Stage);
					RunJson->SetNumberField(TEXT("sinceMove"), Run->FramesSinceMoveStart);
					RunJson->SetNumberField(TEXT("sinceRelease"), Run->FramesSinceStickRelease);
					RunJson->SetNumberField(TEXT("stamp"), Run->StampFrames);
					RunJson->SetNumberField(TEXT("dash"), Run->DashFrames);
					RunJson->SetNumberField(TEXT("dashTop"), Run->DashTopSpeed);   // momentum dash (2026-11-28): the burst's latched top speed
					// Readable run stages S1: the step's burst counter, the frame the stage began and the frames counted towards the next
					RunJson->SetNumberField(TEXT("entry"), Run->EntryFrames);
					RunJson->SetNumberField(TEXT("stageFrom"), Run->StageEnteredFrame);
					RunJson->SetNumberField(TEXT("inStage"), Run->FramesInStage);
					const FGameplayTag BoostTag = FGameplayTag::RequestGameplayTag(TEXT("Command.Movement.RunBoost"), false);
					RunJson->SetNumberField(TEXT("boostCmd"), BoostTag.IsValid() ? Combat->FindCommandIndex(BoostTag) : -2);
					RunJson->SetBoolField(TEXT("boostNow"), BoostTag.IsValid() && Combat->WasCommandEnteredWithin(BoostTag, 0));
					CombatJson->SetObjectField(TEXT("run"), RunJson);
				}
			}
			// The clips the main anim graph plays this frame (Blend Stack and motion matching players register tick records): asset,
			// weight, time, heaviest first, at most 4. Python cannot read the state machine, so this is how a capture names the clip
			if (const USkeletalMeshComponent* AnimMesh = Owner->FindComponentByClass<USkeletalMeshComponent>())
			{
				if (UAnimInstance* PlayAnim = AnimMesh->GetAnimInstance())
				{
					TArray<const FAnimTickRecord*> Records;
					for (const FAnimTickRecord& Record : PlayAnim->GetUngroupedActivePlayersRead())
					{
						Records.Add(&Record);
					}
					for (const TPair<FName, FAnimGroupInstance>& Group : PlayAnim->GetSyncGroupMapRead())
					{
						for (const FAnimTickRecord& Record : Group.Value.ActivePlayers)
						{
							Records.Add(&Record);
						}
					}
					Records.Sort([](const FAnimTickRecord& A, const FAnimTickRecord& B) { return A.EffectiveBlendWeight > B.EffectiveBlendWeight; });
					TArray<TSharedPtr<FJsonValue>> Players;
					for (int32 Index = 0; Index < FMath::Min(Records.Num(), 4); ++Index)
					{
						const FAnimTickRecord& Record = *Records[Index];
						Players.Add(MakeShared<FJsonValueString>(FString::Printf(TEXT("%s %.2f %.3f"), *GetNameSafe(Record.SourceAsset),
							Record.EffectiveBlendWeight, Record.TimeAccumulator ? *Record.TimeAccumulator : -1.f)));
					}
					// Montages are not tick records (a montage evaluates its segments itself), so the moves played as montages
					// were invisible here: add every active montage with its blend weight and position, same "asset weight time"
					// format. Tools/AnimPipeline/capture_assert.py sums the matching entries (project rule 10, ASSERT: OK)
					for (const FAnimMontageInstance* MontageInstance : PlayAnim->MontageInstances)
					{
						if (MontageInstance && MontageInstance->Montage && MontageInstance->IsValid())
						{
							Players.Add(MakeShared<FJsonValueString>(FString::Printf(TEXT("%s %.2f %.3f"), *GetNameSafe(MontageInstance->Montage),
								MontageInstance->GetWeight(), MontageInstance->GetPosition())));
						}
					}
					CombatJson->SetArrayField(TEXT("anim"), Players);
				}
			}
			CombatJson->SetBoolField(TEXT("inTimeline"), CombatState->Core.ActionState == EGSTN_ActionState::InTimeline);
			CombatJson->SetNumberField(TEXT("timeline"), CombatState->Core.ActiveTimeline);
			CombatJson->SetNumberField(TEXT("actionState"), static_cast<int32>(CombatState->Core.ActionState));
			CombatJson->SetNumberField(TEXT("timelineStart"), CombatState->Core.TimelineStartFrame);
			Json->SetObjectField(TEXT("combat"), CombatJson);
		}
	}

	// The loadout of the PlayerState, on every machine that has the component (the server made it, the clients replicate it)
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		{
			const APlayerState* PlayerState = Pawn->GetPlayerState();
			const UGSTN_LoadoutComponent* Loadout = GetOwner()->FindComponentByClass<UGSTN_LoadoutComponent>();
			if (!Loadout && PlayerState)
			{
				Loadout = PlayerState->FindComponentByClass<UGSTN_LoadoutComponent>();
			}
			if (Loadout)
			{
				const TSharedRef<FJsonObject> LoadoutJson = MakeShared<FJsonObject>();
				LoadoutJson->SetNumberField(TEXT("revision"), Loadout->GetRevision());
				LoadoutJson->SetStringField(TEXT("kit"), Loadout->GetApplied().PrimaryKit.PrimaryAssetName.ToString());
				TArray<TSharedPtr<FJsonValue>> Weapons;
				for (const FPrimaryAssetId& Id : Loadout->GetApplied().AdditionalWeapons)
				{
					Weapons.Add(MakeShared<FJsonValueString>(Id.PrimaryAssetName.ToString()));
				}
				LoadoutJson->SetArrayField(TEXT("additionalWeapons"), Weapons);
				LoadoutJson->SetBoolField(TEXT("kitResolved"), Loadout->GetResolvedKit() != nullptr);
				LoadoutJson->SetNumberField(TEXT("tableEntries"), Loadout->GetCompiledTable().Entries.Num());
				LoadoutJson->SetNumberField(TEXT("grantedAbilities"), Loadout->GetCompiledTable().GrantedAbilities.Num());
				// M11 L10: timelines a kit mod derived for this loadout (GSTNKitMods names them GSTNModTL_*): > 0 = the mods reached the table
				int32 DerivedTimelines = 0;
				for (const FGSTN_TimelineRegistryEntry& Entry : Loadout->GetCompiledTable().Registry)
				{
					DerivedTimelines += Entry.TimelineOverride.GetAssetName().StartsWith(TEXT("GSTNModTL_")) ? 1 : 0;
				}
				LoadoutJson->SetNumberField(TEXT("derivedTimelines"), DerivedTimelines);
				// The table bytes are the same on every machine for the same loadout: compare the checksums
				TArray<uint8> TableBytes;
				Loadout->GetCompiledTable().WriteBytes(TableBytes);
				LoadoutJson->SetStringField(TEXT("tableCrc"), FString::Printf(TEXT("%08x"), FCrc::MemCrc32(TableBytes.GetData(), TableBytes.Num())));
				Json->SetObjectField(TEXT("loadout"), LoadoutJson);
			}
		}
	}

	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
	FJsonSerializer::Serialize(Json, Writer);
	return Out;
}
