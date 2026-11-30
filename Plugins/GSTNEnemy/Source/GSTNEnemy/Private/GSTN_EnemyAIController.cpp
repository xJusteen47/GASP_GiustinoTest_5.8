#include "GSTN_EnemyAIController.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Loadout/GSTN_LoadoutComponent.h"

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
