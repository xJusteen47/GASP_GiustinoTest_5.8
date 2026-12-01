// Producers of the input command (GAS-NPP fork).

#include "Sources/GSTN_InputSource.h"

#include "Bindings/GSTN_CommandBindingSet.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "Input/GSTN_InputOptionsSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Input/GSTN_DirectionClassifier.h"
#include "Input/GSTN_InputConfig.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "NetworkPredictionWorldManager.h"

FGSTN_InputViewContext FGSTN_InputViewSampler::Sample(const AActor* Owner)
{
	const UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	const UNetworkPredictionWorldManager* Manager = World ? World->GetSubsystem<UNetworkPredictionWorldManager>() : nullptr;
	if (!Manager)
	{
		return FGSTN_InputViewContext();
	}
	// Called from the fork's ProduceInput, before the frame is ticked: PendingFrame is the frame this command is for, exactly what the
	// fork itself pairs with the interpolation time it sends
	const FFixedTickState& TickState = Manager->GetFixedTickState();
	return FromClocks(World->GetNetMode() != NM_Client, TickState.GetTotalSimTimeMS(), TickState.Interpolation.InterpolatedTimeMS);
}

void UGSTN_PlayerInputSource::ProduceInput(const FGSTN_InputSourceContext& Context, int32 DeltaTimeMS, FGSTN_InputCmd& Out)
{
	const APawn* Pawn = Cast<APawn>(Context.Owner);
	APlayerController* PlayerController = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	const UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);
	const UEnhancedPlayerInput* PlayerInput = InputSubsystem ? InputSubsystem->GetPlayerInput() : nullptr;
	if (!PlayerInput || !Context.Config)
	{
		return;
	}

	// The automatic right stick actions of the config (UGSTN_InputConfig::bAutoAimActions) need their mapping context on this local player
	UEnhancedInputLocalPlayerSubsystem* MutableSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);
	if (UInputMappingContext* AutoContext = Context.Config->GetAutoMappingContext())
	{
		if (MutableSubsystem && !MutableSubsystem->HasMappingContext(AutoContext))
		{
			MutableSubsystem->AddMappingContext(AutoContext, Context.Config->AutoMappingPriority);
		}
	}
	// The config's own contexts on, the base game's ones it replaces off (GASP's IMC_Sandbox, re-added by its Blueprint at BeginPlay)
	if (MutableSubsystem)
	{
		Context.Config->ApplyMappingContexts(*MutableSubsystem);
	}

	// The input component exists only once the pawn is possessed locally; until then the held read below is all there is
	if (UEnhancedInputComponent* InputComponent = Cast<UEnhancedInputComponent>(PlayerController->InputComponent))
	{
		EnsureBound(*InputComponent, *Context.Config);
	}

	// The actions were resolved when the host set up (UGSTN_InputConfig::ResolveActions): nothing is loaded here
	const int32 NumButtons = FMath::Min(Context.Config->Buttons.Num(), UGSTN_InputConfig::MaxButtons);
	for (int32 Index = 0; Index < NumButtons; ++Index)
	{
		const UInputAction* Action = Context.Config->GetButtonAction(Index);
		if (Action && PlayerInput->GetActionValue(Action).Get<bool>())
		{
			Out.HeldButtons |= 1u << Index;
		}
	}
	Out.PressedButtons |= PendingTaps;
	PendingTaps = 0;

	if (const UInputAction* MoveAction = Context.Config->GetMoveAction())
	{
		FVector2D Stick = PlayerInput->GetActionValue(MoveAction).Get<FVector2D>();
		// The player's one dead zone (radial, remapped), before anything reads the stick; the mapping context keeps only a hardware floor
		Stick = UGSTN_InputOptionsSubsystem::ApplyRadialDeadZone(Stick, UGSTN_InputOptionsSubsystem::GetFor(LocalPlayer).MoveStickDeadZone);
		if (Stick.SizeSquared() > 1.0)
		{
			Stick = Stick.GetSafeNormal();
		}
		Out.StickX = FGSTN_DirectionClassifier::QuantizeStickAxis(static_cast<float>(Stick.X));
		Out.StickY = FGSTN_DirectionClassifier::QuantizeStickAxis(static_cast<float>(Stick.Y));
	}

	if (const UInputAction* AimStickAction = Context.Config->GetAimStickAction())
	{
		FVector2D AimStick = PlayerInput->GetActionValue(AimStickAction).Get<FVector2D>();
		if (AimStick.SizeSquared() > 1.0)
		{
			AimStick = AimStick.GetSafeNormal();
		}
		Out.AimStickX = FGSTN_DirectionClassifier::QuantizeStickAxis(static_cast<float>(AimStick.X));
		Out.AimStickY = FGSTN_DirectionClassifier::QuantizeStickAxis(static_cast<float>(AimStick.Y));
	}

	const FRotator ControlRotation = PlayerController->GetControlRotation();
	Out.CameraYaw = FGSTN_DirectionClassifier::QuantizeYaw(static_cast<float>(ControlRotation.Yaw));

	// An aim mode of the pawn (IGSTN_CommandAimProvider: the reticle, a held throw) wins over the config: it sends the converged aim while on
	FRotator ProvidedAim;
	const UObject* AimProvider = Pawn->GetClass()->ImplementsInterface(UGSTN_CommandAimProvider::StaticClass()) ? static_cast<const UObject*>(Pawn)
		: Pawn->FindComponentByInterface(UGSTN_CommandAimProvider::StaticClass());
	const IGSTN_CommandAimProvider* Provider = Cast<IGSTN_CommandAimProvider>(AimProvider);
	if (Provider && Provider->GetCommandAim(ProvidedAim))
	{
		Out.bHasAim = true;
		Out.AimYaw = FGSTN_DirectionClassifier::QuantizeAim(static_cast<float>(ProvidedAim.Yaw));
		Out.AimPitch = FGSTN_DirectionClassifier::QuantizeAim(static_cast<float>(ProvidedAim.Pitch));
	}
	else if (Context.Config->bSendCameraAim)
	{
		Out.bHasAim = true;
		Out.AimYaw = FGSTN_DirectionClassifier::QuantizeAim(static_cast<float>(ControlRotation.Yaw));
		Out.AimPitch = FGSTN_DirectionClassifier::QuantizeAim(static_cast<float>(ControlRotation.Pitch));
	}

	// Not device input: the context the buttons above were pressed in (how far back the player saw the other pawns). AI sources leave it at
	// the present, which is what they see
	Out.ViewContext = FGSTN_InputViewSampler::Sample(Context.Owner);
}

void UGSTN_PlayerInputSource::EnsureBound(UEnhancedInputComponent& InputComponent, const UGSTN_InputConfig& Config)
{
	if (BoundComponent.Get() == &InputComponent && BoundConfig.Get() == &Config)
	{
		return;
	}

	Unbind();
	BoundComponent = &InputComponent;
	BoundConfig = &Config;

	const int32 NumButtons = FMath::Min(Config.Buttons.Num(), UGSTN_InputConfig::MaxButtons);
	for (int32 Index = 0; Index < NumButtons; ++Index)
	{
		if (const UInputAction* Action = Config.GetButtonAction(Index))
		{
			BindingHandles.Add(InputComponent.BindAction(Action, ETriggerEvent::Started, this, &UGSTN_PlayerInputSource::HandleButtonStarted).GetHandle());
		}
	}
}

void UGSTN_PlayerInputSource::Unbind()
{
	if (UEnhancedInputComponent* InputComponent = BoundComponent.Get())
	{
		for (const uint32 Handle : BindingHandles)
		{
			InputComponent->RemoveBindingByHandle(Handle);
		}
	}
	BindingHandles.Reset();
	BoundComponent.Reset();
	BoundConfig.Reset();
}

void UGSTN_PlayerInputSource::HandleButtonStarted(const FInputActionInstance& Instance)
{
	const UGSTN_InputConfig* Config = BoundConfig.Get();
	if (!Config)
	{
		return;
	}

	const int32 NumButtons = FMath::Min(Config->Buttons.Num(), UGSTN_InputConfig::MaxButtons);
	for (int32 Index = 0; Index < NumButtons; ++Index)
	{
		if (Config->GetButtonAction(Index) == Instance.GetSourceAction().Get())
		{
			PendingTaps |= 1u << Index;
		}
	}
}

void UGSTN_PlayerInputSource::BeginDestroy()
{
	Unbind();
	Super::BeginDestroy();
}

void UGSTN_AIInputSource::ProduceInput(const FGSTN_InputSourceContext& Context, int32 DeltaTimeMS, FGSTN_InputCmd& Out)
{
	Out.HeldButtons = Held;
	Out.PressedButtons = Taps;
	Taps = 0;

	FVector2D Clamped = Stick;
	if (Clamped.SizeSquared() > 1.0)
	{
		Clamped = Clamped.GetSafeNormal();
	}
	Out.StickX = FGSTN_DirectionClassifier::QuantizeStickAxis(static_cast<float>(Clamped.X));
	Out.StickY = FGSTN_DirectionClassifier::QuantizeStickAxis(static_cast<float>(Clamped.Y));

	if (ForcedCommand.IsValid() && Context.Table)
	{
		Out.ForcedCommand = Context.Table->ToForcedCommand(ForcedCommand);
	}
	ForcedCommand = FGameplayTag();

	if (bAimSet)
	{
		Out.bHasAim = true;
		Out.AimYaw = FGSTN_DirectionClassifier::QuantizeAim(static_cast<float>(Aim.Yaw));
		Out.AimPitch = FGSTN_DirectionClassifier::QuantizeAim(static_cast<float>(Aim.Pitch));
	}
}

void UGSTN_AIInputSource::SetAim(FRotator AimRotation)
{
	Aim = AimRotation;
	bAimSet = true;
}

void UGSTN_AIInputSource::ClearAim()
{
	Aim = FRotator::ZeroRotator;
	bAimSet = false;
}

void UGSTN_AIInputSource::SetHeld(int32 Mask)
{
	Held = static_cast<uint32>(Mask);
}

void UGSTN_AIInputSource::Tap(int32 Mask)
{
	Taps |= static_cast<uint32>(Mask);
}

void UGSTN_AIInputSource::SetStick(FVector2D WorldPlane)
{
	Stick = WorldPlane;
}

void UGSTN_AIInputSource::RequestCommand(FGameplayTag Command)
{
	ForcedCommand = Command;
}
