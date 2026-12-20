// Copyright KartWorld Studio. All Rights Reserved.

#include "KartPlayerController.h"
#include "KartGameState.h"
#include "KartHUDWidget.h"
#include "KartPawn.h"
#include "KartWorld.h"
#include "Blueprint/UserWidget.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"

AKartPlayerController::AKartPlayerController()
{
	bAutoManageActiveCameraTarget = true;
}

void AKartPlayerController::BeginPlay()
{
	Super::BeginPlay();

	EnsureRuntimeInputAssets();
	ApplyInputMappingContext();
	EnsureHUDWidget();

	if (AKartPawn* Kart = GetKartPawn())
	{
		if (Kart->CollisionBox)
		{
			SetAudioListenerOverride(Kart->CollisionBox, FVector::ZeroVector, FRotator::ZeroRotator);
		}
		if (HUDWidget)
		{
			HUDWidget->BindToPawn(Kart);
			SyncHUDToSplitScreen();
		}
	}
}

void AKartPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearAudioListenerOverride();

	if (HUDWidget)
	{
		HUDWidget->UnbindFromPawn();
		HUDWidget->RemoveFromParent();
		HUDWidget = nullptr;
	}
	if (PauseMenuWidget)
	{
		PauseMenuWidget->RemoveFromParent();
		PauseMenuWidget = nullptr;
	}
	if (ControllerDisconnectWidget)
	{
		ControllerDisconnectWidget->RemoveFromParent();
		ControllerDisconnectWidget = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void AKartPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();

	EnsureRuntimeInputAssets();
	ApplyInputMappingContext();
}

void AKartPlayerController::EnsureRuntimeInputAssets()
{
	if (!IA_Throttle)
	{
		IA_Throttle = NewObject<UInputAction>(this, TEXT("IA_KartThrottle"));
		IA_Throttle->ValueType = EInputActionValueType::Axis1D;
	}
	if (!IA_Brake)
	{
		IA_Brake = NewObject<UInputAction>(this, TEXT("IA_KartBrake"));
		IA_Brake->ValueType = EInputActionValueType::Axis1D;
	}
	if (!IA_Steer)
	{
		IA_Steer = NewObject<UInputAction>(this, TEXT("IA_KartSteer"));
		IA_Steer->ValueType = EInputActionValueType::Axis1D;
	}
	if (!IA_Drift)
	{
		IA_Drift = NewObject<UInputAction>(this, TEXT("IA_KartDrift"));
		IA_Drift->ValueType = EInputActionValueType::Boolean;
	}
	if (!IA_Item)
	{
		IA_Item = NewObject<UInputAction>(this, TEXT("IA_KartItem"));
		IA_Item->ValueType = EInputActionValueType::Boolean;
	}
	if (!IA_LookBack)
	{
		IA_LookBack = NewObject<UInputAction>(this, TEXT("IA_KartLookBack"));
		IA_LookBack->ValueType = EInputActionValueType::Boolean;
	}
	if (!IA_Pause)
	{
		IA_Pause = NewObject<UInputAction>(this, TEXT("IA_KartPause"));
		IA_Pause->ValueType = EInputActionValueType::Boolean;
		IA_Pause->bTriggerWhenPaused = true;
	}

	if (!DefaultMappingContext && !RuntimeMappingContext)
	{
		RuntimeMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_KartRuntimeFallback"));

		// Throttle: RT, Gamepad A (FaceButton_Bottom), W
		RuntimeMappingContext->MapKey(IA_Throttle, EKeys::Gamepad_RightTriggerAxis);
		RuntimeMappingContext->MapKey(IA_Throttle, EKeys::Gamepad_FaceButton_Bottom);
		RuntimeMappingContext->MapKey(IA_Throttle, EKeys::W);

		// Brake / Reverse: LT, Gamepad B (FaceButton_Right), S
		RuntimeMappingContext->MapKey(IA_Brake, EKeys::Gamepad_LeftTriggerAxis);
		RuntimeMappingContext->MapKey(IA_Brake, EKeys::Gamepad_FaceButton_Right);
		RuntimeMappingContext->MapKey(IA_Brake, EKeys::S);

		// Steer: Left Stick X, D (+1), A (-1 with Negate modifier)
		RuntimeMappingContext->MapKey(IA_Steer, EKeys::Gamepad_LeftX);
		RuntimeMappingContext->MapKey(IA_Steer, EKeys::D);
		{
			FEnhancedActionKeyMapping& LeftSteer = RuntimeMappingContext->MapKey(IA_Steer, EKeys::A);
			UInputModifierNegate* NegateModifier = NewObject<UInputModifierNegate>(RuntimeMappingContext);
			LeftSteer.Modifiers.Add(NegateModifier);
		}

		// Drift / Hop: RB, LB, LeftShift
		RuntimeMappingContext->MapKey(IA_Drift, EKeys::Gamepad_RightShoulder);
		RuntimeMappingContext->MapKey(IA_Drift, EKeys::Gamepad_LeftShoulder);
		RuntimeMappingContext->MapKey(IA_Drift, EKeys::LeftShift);

		// Use Item: X (FaceButton_Left), SpaceBar
		RuntimeMappingContext->MapKey(IA_Item, EKeys::Gamepad_FaceButton_Left);
		RuntimeMappingContext->MapKey(IA_Item, EKeys::SpaceBar);

		// Look Back: Y (FaceButton_Top), LeftAlt
		RuntimeMappingContext->MapKey(IA_LookBack, EKeys::Gamepad_FaceButton_Top);
		RuntimeMappingContext->MapKey(IA_LookBack, EKeys::LeftAlt);

		// Pause: Menu / Start (Gamepad_Special_Right), Escape
		RuntimeMappingContext->MapKey(IA_Pause, EKeys::Gamepad_Special_Right);
		RuntimeMappingContext->MapKey(IA_Pause, EKeys::Escape);

		UE_LOG(LogKartWorld, Log, TEXT("KartPlayerController: Built runtime fallback Enhanced Input mapping context."));
	}
}

void AKartPlayerController::ApplyInputMappingContext()
{
	if (bMappingContextApplied)
	{
		return;
	}

	ULocalPlayer* LP = GetLocalPlayer();
	if (!LP)
	{
		return;
	}

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if (!InputSubsystem)
	{
		return;
	}

	UInputMappingContext* ActiveContext = DefaultMappingContext ? DefaultMappingContext.Get() : RuntimeMappingContext.Get();
	if (ActiveContext)
	{
		InputSubsystem->AddMappingContext(ActiveContext, InputMappingPriority);
		bMappingContextApplied = true;
	}
}

void AKartPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	EnsureRuntimeInputAssets();
	ApplyInputMappingContext();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogKartWorld, Warning, TEXT("KartPlayerController: InputComponent is not UEnhancedInputComponent."));
		return;
	}

	if (IA_Throttle)
	{
		EnhancedInput->BindAction(IA_Throttle, ETriggerEvent::Triggered, this, &AKartPlayerController::HandleThrottleInput);
		EnhancedInput->BindAction(IA_Throttle, ETriggerEvent::Completed, this, &AKartPlayerController::HandleThrottleCompleted);
		EnhancedInput->BindAction(IA_Throttle, ETriggerEvent::Canceled, this, &AKartPlayerController::HandleThrottleCompleted);
	}
	if (IA_Brake)
	{
		EnhancedInput->BindAction(IA_Brake, ETriggerEvent::Triggered, this, &AKartPlayerController::HandleBrakeInput);
		EnhancedInput->BindAction(IA_Brake, ETriggerEvent::Completed, this, &AKartPlayerController::HandleBrakeCompleted);
		EnhancedInput->BindAction(IA_Brake, ETriggerEvent::Canceled, this, &AKartPlayerController::HandleBrakeCompleted);
	}
	if (IA_Steer)
	{
		EnhancedInput->BindAction(IA_Steer, ETriggerEvent::Triggered, this, &AKartPlayerController::HandleSteerInput);
		EnhancedInput->BindAction(IA_Steer, ETriggerEvent::Completed, this, &AKartPlayerController::HandleSteerCompleted);
		EnhancedInput->BindAction(IA_Steer, ETriggerEvent::Canceled, this, &AKartPlayerController::HandleSteerCompleted);
	}
	if (IA_Drift)
	{
		EnhancedInput->BindAction(IA_Drift, ETriggerEvent::Started, this, &AKartPlayerController::HandleDriftStarted);
		EnhancedInput->BindAction(IA_Drift, ETriggerEvent::Completed, this, &AKartPlayerController::HandleDriftEnded);
		EnhancedInput->BindAction(IA_Drift, ETriggerEvent::Canceled, this, &AKartPlayerController::HandleDriftEnded);
	}
	if (IA_Item)
	{
		EnhancedInput->BindAction(IA_Item, ETriggerEvent::Started, this, &AKartPlayerController::HandleItemStarted);
	}
	if (IA_LookBack)
	{
		EnhancedInput->BindAction(IA_LookBack, ETriggerEvent::Started, this, &AKartPlayerController::HandleLookBackStarted);
		EnhancedInput->BindAction(IA_LookBack, ETriggerEvent::Completed, this, &AKartPlayerController::HandleLookBackEnded);
		EnhancedInput->BindAction(IA_LookBack, ETriggerEvent::Canceled, this, &AKartPlayerController::HandleLookBackEnded);
	}
	if (IA_Pause)
	{
		EnhancedInput->BindAction(IA_Pause, ETriggerEvent::Started, this, &AKartPlayerController::HandlePauseStarted);
	}
}

void AKartPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ApplyInputMappingContext();

	if (AKartPawn* Kart = Cast<AKartPawn>(InPawn))
	{
		// 4-listener spatial audio: anchor this LocalPlayer's listener to their kart chassis rather than camera.
		if (Kart->CollisionBox)
		{
			SetAudioListenerOverride(Kart->CollisionBox, FVector::ZeroVector, FRotator::ZeroRotator);
		}

		EnsureHUDWidget();
		if (HUDWidget)
		{
			HUDWidget->BindToPawn(Kart);
			SyncHUDToSplitScreen();
		}
	}
}

void AKartPlayerController::OnUnPossess()
{
	ClearAudioListenerOverride();

	if (HUDWidget)
	{
		HUDWidget->UnbindFromPawn();
	}

	Super::OnUnPossess();
}

void AKartPlayerController::EnsureHUDWidget()
{
	if (!IsLocalController() || HUDWidget)
	{
		return;
	}

	if (!HUDWidgetClass || HUDWidgetClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return;
	}

	HUDWidget = CreateWidget<UKartHUDWidget>(this, HUDWidgetClass);
	if (HUDWidget)
	{
		// Per-player split-screen HUD MUST always use AddToPlayerScreen(), never AddToViewport().
		HUDWidget->AddToPlayerScreen(10);
		SyncHUDToSplitScreen();
	}
}

void AKartPlayerController::SyncHUDToSplitScreen()
{
	if (!HUDWidget)
	{
		return;
	}

	int32 NumPlayers = 1;
	EKartSplitScreenMode Mode = EKartSplitScreenMode::Single;

	if (const UWorld* World = GetWorld())
	{
		if (const UGameInstance* GI = World->GetGameInstance())
		{
			NumPlayers = FMath::Clamp(GI->GetLocalPlayers().Num(), 1, 4);
		}
		if (const AKartGameState* GS = World->GetGameState<AKartGameState>())
		{
			Mode = GS->GetSplitScreenMode();
		}
	}

	HUDWidget->SetSplitScreenLayout(Mode, NumPlayers, GetLocalPlayerSlotIndex());
}

void AKartPlayerController::ShowPauseMenu(bool bShow)
{
	UGameplayStatics::SetGamePaused(this, bShow);

	if (bShow)
	{
		if (!PauseMenuWidget && PauseMenuWidgetClass && !PauseMenuWidgetClass->HasAnyClassFlags(CLASS_Abstract))
		{
			PauseMenuWidget = CreateWidget<UUserWidget>(this, PauseMenuWidgetClass);
		}
		if (PauseMenuWidget && !PauseMenuWidget->IsInViewport())
		{
			PauseMenuWidget->AddToViewport(100);
		}

		FInputModeGameAndUI Mode;
		if (PauseMenuWidget)
		{
			Mode.SetWidgetToFocus(PauseMenuWidget->TakeWidget());
		}
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}
	else
	{
		if (PauseMenuWidget && PauseMenuWidget->IsInViewport())
		{
			PauseMenuWidget->RemoveFromParent();
		}

		FInputModeGameOnly Mode;
		SetInputMode(Mode);
		bShowMouseCursor = false;
	}
}

void AKartPlayerController::ShowControllerDisconnectModal(bool bShow, int32 DisconnectedPlayerIndex)
{
	LastDisconnectedPlayerIndex = bShow ? DisconnectedPlayerIndex : INDEX_NONE;

	if (HUDWidget && (DisconnectedPlayerIndex == INDEX_NONE || DisconnectedPlayerIndex == GetLocalPlayerSlotIndex()))
	{
		HUDWidget->SetControllerDisconnected(bShow);
	}

	if (bShow)
	{
		if (!ControllerDisconnectWidget && ControllerDisconnectWidgetClass && !ControllerDisconnectWidgetClass->HasAnyClassFlags(CLASS_Abstract))
		{
			ControllerDisconnectWidget = CreateWidget<UUserWidget>(this, ControllerDisconnectWidgetClass);
		}
		if (ControllerDisconnectWidget && !ControllerDisconnectWidget->IsInViewport())
		{
			// ZOrder 120 renders above PauseMenuWidget (100) and matches hud_layout_4k.json.
			ControllerDisconnectWidget->AddToViewport(120);
		}
	}
	else
	{
		if (ControllerDisconnectWidget && ControllerDisconnectWidget->IsInViewport())
		{
			ControllerDisconnectWidget->RemoveFromParent();
		}
	}
}

bool AKartPlayerController::IsPauseMenuVisible() const
{
	return PauseMenuWidget != nullptr && PauseMenuWidget->IsInViewport();
}

bool AKartPlayerController::IsControllerDisconnectModalVisible() const
{
	return ControllerDisconnectWidget != nullptr && ControllerDisconnectWidget->IsInViewport();
}

AKartPawn* AKartPlayerController::GetKartPawn() const
{
	return Cast<AKartPawn>(GetPawn());
}

int32 AKartPlayerController::GetLocalPlayerSlotIndex() const
{
	if (const UWorld* World = GetWorld())
	{
		if (const UGameInstance* GI = World->GetGameInstance())
		{
			if (const ULocalPlayer* LP = GetLocalPlayer())
			{
				const int32 FoundIndex = GI->GetLocalPlayers().IndexOfByKey(LP);
				if (FoundIndex != INDEX_NONE)
				{
					return FoundIndex;
				}
			}
		}
	}
	return 0;
}

void AKartPlayerController::HandleThrottleInput(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetThrottle(Value.Get<float>());
	}
}

void AKartPlayerController::HandleThrottleCompleted(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetThrottle(0.f);
	}
}

void AKartPlayerController::HandleBrakeInput(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetBrake(Value.Get<float>());
	}
}

void AKartPlayerController::HandleBrakeCompleted(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetBrake(0.f);
	}
}

void AKartPlayerController::HandleSteerInput(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetSteer(Value.Get<float>());
	}
}

void AKartPlayerController::HandleSteerCompleted(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetSteer(0.f);
	}
}

void AKartPlayerController::HandleDriftStarted(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetDrift(true);
	}
}

void AKartPlayerController::HandleDriftEnded(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetDrift(false);
	}
}

void AKartPlayerController::HandleItemStarted(const FInputActionValue& Value)
{
	if (AKartPawn* Kart = GetKartPawn())
	{
		const bool bAimBackward = bLookBackHeld || (GetInputAnalogKeyState(EKeys::Gamepad_LeftY) < -0.5f);
		Kart->UseItem(bAimBackward);
	}
}

void AKartPlayerController::HandleLookBackStarted(const FInputActionValue& Value)
{
	bLookBackHeld = true;
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetLookBack(true);
	}
}

void AKartPlayerController::HandleLookBackEnded(const FInputActionValue& Value)
{
	bLookBackHeld = false;
	if (AKartPawn* Kart = GetKartPawn())
	{
		Kart->SetLookBack(false);
	}
}

void AKartPlayerController::HandlePauseStarted(const FInputActionValue& Value)
{
	const bool bCurrentlyPaused = UGameplayStatics::IsGamePaused(this);
	ShowPauseMenu(!bCurrentlyPaused);
}
