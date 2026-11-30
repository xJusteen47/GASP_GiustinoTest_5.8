// Dev commands to put an enemy fighter in front of the first player: playtests without editing a shared level.

#include "AIController.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "UObject/SoftObjectPath.h"

#if !UE_BUILD_SHIPPING
namespace GSTNEnemyCommands
{
	/** Short names of the prototype enemies; anything else is read as a Blueprint class path */
	static FString ResolveClassPath(const FString& Arg)
	{
		if (Arg.IsEmpty() || Arg.Equals(TEXT("Gorilla"), ESearchCase::IgnoreCase))
		{
			return TEXT("/Game/GSTN/Characters/Enemies/Gorilla/BP_Enemy_Gorilla.BP_Enemy_Gorilla_C");
		}
		return Arg.EndsWith(TEXT("_C")) ? Arg : Arg + TEXT("_C");
	}

	/**
	 * gstn.Enemy.Spawn [Gorilla|ClassPath] [Distance=700]: on the authority, spawns the enemy Distance cm in front of the first player, facing
	 * them, and lets its AI controller possess it (the controller applies the loadout)
	 */
	static FAutoConsoleCommandWithWorldAndArgs SpawnCommand(TEXT("gstn.Enemy.Spawn"),
		TEXT("Spawn an enemy fighter in front of the first player (authority). Args: [Gorilla|ClassPath] [Distance=700]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || World->GetNetMode() == NM_Client)
			{
				UE_LOG(LogTemp, Warning, TEXT("gstn.Enemy.Spawn: run it on the authority (server or listen host)"));
				return;
			}
			const FString Path = ResolveClassPath(Args.Num() > 0 ? Args[0] : FString());
			UClass* Class = FSoftClassPath(Path).TryLoadClass<APawn>();
			if (!Class)
			{
				UE_LOG(LogTemp, Warning, TEXT("gstn.Enemy.Spawn: no pawn class at %s"), *Path);
				return;
			}
			const APlayerController* Player = World->GetFirstPlayerController();
			const APawn* PlayerPawn = Player ? Player->GetPawn() : nullptr;
			if (!PlayerPawn)
			{
				UE_LOG(LogTemp, Warning, TEXT("gstn.Enemy.Spawn: no player pawn"));
				return;
			}
			const float Distance = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 700.f;
			const FVector Up = PlayerPawn->GetActorUpVector();
			const FVector Forward = FVector::VectorPlaneProject(PlayerPawn->GetActorForwardVector(), Up).GetSafeNormal();
			const FVector Above = PlayerPawn->GetActorLocation() + Forward * Distance + Up * 200.f;
			FHitResult Floor;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(GSTN_EnemySpawn), false, PlayerPawn);
			// The capsule of a Blueprint pawn is a Blueprint component, so the class default knows no half height: spawn well above the floor,
			// then stand the pawn on it with its real capsule (a 1.7x enemy spawned at a player's height sank into the ground)
			const bool bFloor = World->LineTraceSingleByChannel(Floor, Above, Above - Up * 2000.f, ECC_WorldStatic, Params);
			const FVector At = bFloor ? Floor.ImpactPoint + Up * 400.f : Above;
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			APawn* Enemy = World->SpawnActor<APawn>(Class, At, FRotationMatrix::MakeFromZX(Up, -Forward).Rotator(), SpawnParams);
			if (!Enemy)
			{
				UE_LOG(LogTemp, Warning, TEXT("gstn.Enemy.Spawn: spawn of %s failed"), *Path);
				return;
			}
			if (const UCapsuleComponent* Capsule = Enemy->FindComponentByClass<UCapsuleComponent>(); Capsule && bFloor)
			{
				Enemy->SetActorLocation(Floor.ImpactPoint + Up * (Capsule->GetScaledCapsuleHalfHeight() + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
			if (!Enemy->GetController())
			{
				Enemy->SpawnDefaultController();
			}
			UE_LOG(LogTemp, Log, TEXT("gstn.Enemy.Spawn: %s at %s, controller %s"), *Enemy->GetName(), *Enemy->GetActorLocation().ToCompactString(),
				Enemy->GetController() ? *Enemy->GetController()->GetName() : TEXT("none"));
		}));

	/** gstn.Enemy.Clear: destroys every pawn an AI controller possesses (authority) */
	static FAutoConsoleCommandWithWorld ClearCommand(TEXT("gstn.Enemy.Clear"), TEXT("Destroy every AI-controlled pawn (authority)"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (!World || World->GetNetMode() == NM_Client)
			{
				return;
			}
			TArray<APawn*> ToDestroy;
			for (TActorIterator<APawn> It(World); It; ++It)
			{
				if (Cast<AAIController>(It->GetController()))
				{
					ToDestroy.Add(*It);
				}
			}
			for (APawn* Pawn : ToDestroy)
			{
				if (AController* Controller = Pawn->GetController())
				{
					Controller->UnPossess();
					Controller->Destroy();
				}
				Pawn->Destroy();
			}
			UE_LOG(LogTemp, Log, TEXT("gstn.Enemy.Clear: %d enemies removed"), ToDestroy.Num());
		}));
}
#endif
