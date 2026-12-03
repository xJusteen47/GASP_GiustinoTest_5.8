#include "GSTN_EnemyAIController.h"

#include "Components/StateTreeAIComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GSTN_EnemyArchetype.h"
#include "GSTN_FighterBrainSource.h"
#include "Loadout/GSTN_LoadoutComponent.h"
#include "Sources/GSTN_InputSource.h"
#include "StateTree.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNEnemy, Log, All);

AGSTN_EnemyAIController::AGSTN_EnemyAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bWantsPlayerState = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void AGSTN_EnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (InPawn)
	{
		ApplyArchetypeFromPawn(*InPawn);
	}
	SetGenericTeamId(FGenericTeamId(Team));
	if (!HasAuthority() || !Loadout.PrimaryKit.IsValid())
	{
		return;
	}
	// First attempt on the next tick: a spawned pawn is possessed from PostInitializeComponents, before its components (the loadout one
	// and the combat component that binds to it) have begun play
	LoadoutAttempts = 0;
	bLoadoutPending = true;
	SetActorTickEnabled(true);
}

void AGSTN_EnemyAIController::ApplyArchetypeFromPawn(APawn& InPawn)
{
	const UGSTN_EnemyConfigComponent* Config = InPawn.FindComponentByClass<UGSTN_EnemyConfigComponent>();
	const UGSTN_EnemyArchetype* Archetype = Config ? Config->Archetype.Get() : nullptr;
	if (!Archetype)
	{
		return;
	}

	Loadout = Archetype->Loadout;
	Team = Archetype->Team;

	// Bind or update the pawn's AI input source without linking GSTNCombatNP directly
	UActorComponent* ProviderComponent = nullptr;
	IGSTN_AIInputSourceProvider* Provider = nullptr;
	for (UActorComponent* Component : InPawn.GetComponents())
	{
		if (IGSTN_AIInputSourceProvider* Found = Cast<IGSTN_AIInputSourceProvider>(Component))
		{
			ProviderComponent = Component;
			Provider = Found;
			break;
		}
	}

	if (!HasAuthority())
	{
		return;
	}

	if (!Archetype->StateTreeAsset.IsNull())
	{
		if (UStateTree* Tree = Archetype->StateTreeAsset.LoadSynchronous())
		{
			if (Provider)
			{
				UGSTN_AIInputSource* Existing = Provider->GetAIInputSource();
				if (!Existing || Existing->IsA<UGSTN_FighterBrainSource>())
				{
					Provider->SetAIInputSource(NewObject<UGSTN_AIInputSource>(ProviderComponent));
				}
			}
			if (!StateTreeComponent)
			{
				StateTreeComponent = NewObject<UStateTreeAIComponent>(this, TEXT("GSTN_EnemyStateTree"));
				StateTreeComponent->RegisterComponent();
			}
			StateTreeComponent->SetStartLogicAutomatically(false);
			StateTreeComponent->SetStateTree(Tree);
			StateTreeComponent->StartLogic();
		}
		return;
	}

	if (Provider)
	{
		UGSTN_FighterBrainSource* Brain = Cast<UGSTN_FighterBrainSource>(Provider->GetAIInputSource());
		if (!Brain)
		{
			Brain = NewObject<UGSTN_FighterBrainSource>(ProviderComponent);
			Provider->SetAIInputSource(Brain);
		}
		Brain->Tuning = Archetype->BrainTuning;
		if (!Archetype->Actions.IsEmpty())
		{
			Brain->Actions = Archetype->Actions;
		}
	}
}

void AGSTN_EnemyAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bLoadoutPending)
	{
		bLoadoutPending = !TryApplyLoadout() && ++LoadoutAttempts < 300;
		if (!bLoadoutPending && LoadoutAttempts >= 300)
		{
			UE_LOG(LogGSTNEnemy, Error, TEXT("%s: gave up applying the loadout after 300 ticks (pawn never began play?)"), *GetName());
		}
		SetActorTickEnabled(bLoadoutPending);
	}
}

bool AGSTN_EnemyAIController::TryApplyLoadout()
{
	APawn* MyPawn = GetPawn();
	if (!MyPawn || !MyPawn->HasActorBegunPlay())
	{
		return false;
	}
	// Same order as the combat component's own lookup (UGSTN_CombatSimComponent::PollLoadoutComponent): a loadout component on the pawn
	// (the test character has one; the hub's PlayerState is the engine's plain class) wins over one on the PlayerState
	UGSTN_LoadoutComponent* LoadoutComponent = MyPawn->FindComponentByClass<UGSTN_LoadoutComponent>();
	if (!LoadoutComponent)
	{
		APlayerState* State = GetPlayerState<APlayerState>();
		if (!State)
		{
			return false;
		}
		LoadoutComponent = State->FindComponentByClass<UGSTN_LoadoutComponent>();
		if (!LoadoutComponent)
		{
			UE_LOG(LogGSTNEnemy, Error, TEXT("%s: no UGSTN_LoadoutComponent on the pawn %s nor on its PlayerState %s, the enemy gets no kit"), *GetName(),
				*MyPawn->GetName(), *State->GetClass()->GetName());
			return true;
		}
	}
	TArray<FString> Errors;
	if (!LoadoutComponent->AcceptLoadout(Loadout, Errors))
	{
		UE_LOG(LogGSTNEnemy, Error, TEXT("%s: loadout %s refused: %s"), *GetName(), *Loadout.PrimaryKit.ToString(), *FString::Join(Errors, TEXT("; ")));
	}
	else
	{
		UE_LOG(LogGSTNEnemy, Log, TEXT("%s: loadout %s accepted for %s (team %d)"), *GetName(), *Loadout.PrimaryKit.ToString(), *MyPawn->GetName(), Team);
	}
	return true;
}
