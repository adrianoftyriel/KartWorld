// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "KartTypes.h"
#include "KartPlayerController.generated.h"

class AKartPawn;
class UInputAction;
class UInputMappingContext;
class UKartHUDWidget;
class UUserWidget;
struct FInputActionValue;

/**
 * Per-LocalPlayer controller for 1..4P split-screen arcade kart racing:
 *  - Sets up Enhanced Input per ULocalPlayer via UEnhancedInputLocalPlayerSubsystem.
 *  - Dynamically constructs a full runtime UInputMappingContext + UInputActions if no
 *    editor DefaultMappingContext asset is assigned.
 *  - Overrides the per-LocalPlayer spatial audio listener to the possessed kart's CollisionBox
 *    (4-listener AudioMixerXAudio2 spatial audio).
 *  - Spawns per-player UKartHUDWidget via AddToPlayerScreen(10) and global Pause /
 *    Controller-Disconnect modals via AddToViewport(100).
 */
UCLASS(Blueprintable)
class KARTWORLD_API AKartPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AKartPlayerController();

	// ---- APlayerController / AController / AActor ----
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void ReceivedPlayer() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	// =========================== Input Assets ===========================
	/** Optional authored Enhanced Input mapping context. If null, a complete runtime fallback is generated. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	int32 InputMappingPriority = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	TObjectPtr<UInputAction> IA_Throttle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	TObjectPtr<UInputAction> IA_Brake;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	TObjectPtr<UInputAction> IA_Steer;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	TObjectPtr<UInputAction> IA_Drift;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	TObjectPtr<UInputAction> IA_Item;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	TObjectPtr<UInputAction> IA_LookBack;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Input")
	TObjectPtr<UInputAction> IA_Pause;

	// =========================== UI Classes ===========================
	/** Concrete Blueprint subclass of UKartHUDWidget (e.g. WBP_KartHUD). Attached via AddToPlayerScreen(10). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|UI")
	TSubclassOf<UKartHUDWidget> HUDWidgetClass;

	/** Global full-screen pause menu widget. Attached via AddToViewport(100). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|UI")
	TSubclassOf<UUserWidget> PauseMenuWidgetClass;

	/** Global Xbox XR controller-disconnected modal. Attached via AddToViewport(100). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|UI")
	TSubclassOf<UUserWidget> ControllerDisconnectWidgetClass;

	// =========================== UI Control ===========================
	/** Shows or hides the global pause overlay (AddToViewport(100)) and pauses/resumes the game. */
	UFUNCTION(BlueprintCallable, Category = "Kart|UI")
	void ShowPauseMenu(bool bShow);

	/** Shows or hides the global controller-disconnect modal (AddToViewport(100)). */
	UFUNCTION(BlueprintCallable, Category = "Kart|UI")
	void ShowControllerDisconnectModal(bool bShow, int32 DisconnectedPlayerIndex = -1);

	UFUNCTION(BlueprintPure, Category = "Kart|UI")
	UKartHUDWidget* GetHUDWidget() const { return HUDWidget; }

	UFUNCTION(BlueprintPure, Category = "Kart|UI")
	bool IsPauseMenuVisible() const;

	UFUNCTION(BlueprintPure, Category = "Kart|UI")
	bool IsControllerDisconnectModalVisible() const;

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	AKartPawn* GetKartPawn() const;

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	int32 GetLocalPlayerSlotIndex() const;

protected:
	void EnsureRuntimeInputAssets();
	void ApplyInputMappingContext();
	void EnsureHUDWidget();
	void SyncHUDToSplitScreen();

	// ---- Enhanced Input handlers ----
	void HandleThrottleInput(const FInputActionValue& Value);
	void HandleThrottleCompleted(const FInputActionValue& Value);
	void HandleBrakeInput(const FInputActionValue& Value);
	void HandleBrakeCompleted(const FInputActionValue& Value);
	void HandleSteerInput(const FInputActionValue& Value);
	void HandleSteerCompleted(const FInputActionValue& Value);
	void HandleDriftStarted(const FInputActionValue& Value);
	void HandleDriftEnded(const FInputActionValue& Value);
	void HandleItemStarted(const FInputActionValue& Value);
	void HandleLookBackStarted(const FInputActionValue& Value);
	void HandleLookBackEnded(const FInputActionValue& Value);
	void HandlePauseStarted(const FInputActionValue& Value);

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> RuntimeMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UKartHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> PauseMenuWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> ControllerDisconnectWidget;

	bool bMappingContextApplied = false;
	bool bLookBackHeld = false;
	int32 LastDisconnectedPlayerIndex = INDEX_NONE;
};
