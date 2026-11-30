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
	LoadoutAttempts = 0;
	bLoadoutPending = !TryApplyLoadout();
	SetActorTickEnabled(bLoadoutPending);
}

void AGSTN_EnemyAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bLoadoutPending)
	{
		bLoadoutPending = !TryApplyLoadout() && ++LoadoutAttempts < 300;
		if (!bLoadoutPending && LoadoutAttempts >= 300)
		{
			UE_LOG(LogGSTNEnemy, Error, TEXT("%s: gave up applying the loadout after 300 ticks (no PlayerState with a GSTN loadout component?)"), *GetName());
		}
		SetActorTickEnabled(bLoadoutPending);
	}
}

bool AGSTN_EnemyAIController::TryApplyLoadout()
{
	APlayerState* State = GetPlayerState<APlayerState>();
	if (!State || !GetPawn())
	{
		return false;
	}
	UGSTN_LoadoutComponent* LoadoutComponent = State->FindComponentByClass<UGSTN_LoadoutComponent>();
	if (!LoadoutComponent)
	{
		// The game mode's PlayerState class decides; without the component an AI fighter has no kit at all
		UE_LOG(LogGSTNEnemy, Error, TEXT("%s: the PlayerState %s has no UGSTN_LoadoutComponent, the enemy gets no kit"), *GetName(), *State->GetClass()->GetName());
		return true;
	}
	TArray<FString> Errors;
	if (!LoadoutComponent->AcceptLoadout(Loadout, Errors))
	{
		UE_LOG(LogGSTNEnemy, Error, TEXT("%s: loadout %s refused: %s"), *GetName(), *Loadout.PrimaryKit.ToString(), *FString::Join(Errors, TEXT("; ")));
	}
	return true;
}
