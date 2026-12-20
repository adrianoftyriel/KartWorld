// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Layout/Margin.h"
#include "KartTypes.h"
#include "KartHUDWidget.generated.h"

class AKartPawn;
class AKartGameState;
class ASplineTrackManager;

/**
 * C++ base class for per-player 4K split-screen HUD widgets (e.g. WBP_KartHUD built by @gemini-neon).
 *
 * Always attached per LocalPlayer via AddToPlayerScreen(ZOrder) — NEVER AddToViewport().
 * Automatically queries FSlateApplication safe-zone insets and zeroes interior edges based on
 * split-screen quadrant so 2P/3P/4P HUDs never double-pad along split dividers.
 *
 * Blueprint subclasses implement the BlueprintImplementableEvent hooks below and/or bind directly
 * to GetHUDData() / GetMinimapBlips().
 */
UCLASS(Abstract, Blueprintable)
class KARTWORLD_API UKartHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UKartHUDWidget(const FObjectInitializer& ObjectInitializer);

	// ---- UUserWidget ----
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// =========================== Binding ===========================
	/** Binds this HUD widget to a player's kart and game/track delegates. */
	UFUNCTION(BlueprintCallable, Category = "Kart|HUD")
	void BindToPawn(AKartPawn* InPawn);

	/** Unbinds all delegates. Called automatically on NativeDestruct or re-bind. */
	UFUNCTION(BlueprintCallable, Category = "Kart|HUD")
	void UnbindFromPawn();

	/** Updates split-screen layout mode & outer-edge-only Xbox title-safe margin, then notifies BP. */
	UFUNCTION(BlueprintCallable, Category = "Kart|HUD")
	void SetSplitScreenLayout(EKartSplitScreenMode Mode, int32 NumPlayers, int32 InPlayerIndex);

	/** Notifies HUD when the owning player's controller disconnects or reconnects (XR compliance). */
	UFUNCTION(BlueprintCallable, Category = "Kart|HUD")
	void SetControllerDisconnected(bool bDisconnected);

	// =========================== Queries ===========================
	UFUNCTION(BlueprintPure, Category = "Kart|HUD")
	const FKartHUDData& GetHUDData() const { return CachedHUDData; }

	UFUNCTION(BlueprintPure, Category = "Kart|HUD")
	const TArray<FKartMinimapBlip>& GetMinimapBlips() const { return CachedMinimapBlips; }

	UFUNCTION(BlueprintPure, Category = "Kart|HUD")
	AKartPawn* GetOwningKart() const { return BoundPawn.Get(); }

	UFUNCTION(BlueprintPure, Category = "Kart|HUD")
	EKartSplitScreenMode GetSplitScreenMode() const { return CurrentLayoutMode; }

	UFUNCTION(BlueprintPure, Category = "Kart|HUD")
	int32 GetLocalPlayerIndex() const { return LocalPlayerIndex; }

	UFUNCTION(BlueprintPure, Category = "Kart|HUD")
	FMargin GetEffectiveSafeZonePadding() const { return EffectiveSafeZonePadding; }

	/** Computes outer-edge-only safe-zone padding (in Slate units) for a given split-screen quadrant. */
	UFUNCTION(BlueprintPure, Category = "Kart|HUD")
	static FMargin ComputeQuadrantSafeZonePadding(const FMargin& RawSafeZone, EKartSplitScreenMode Mode, int32 InPlayerIndex);

	// =========================== Blueprint Events (for WBP_KartHUD) ===========================
	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnSpeedChanged(float SpeedKph, float Speed01);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnLapChanged(int32 Lap, int32 TotalLaps);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnPlaceChanged(int32 NewPlace, int32 OldPlace, int32 NumRacers);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnDriftTierChanged(EKartDriftTier NewTier);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnBoostStateChanged(bool bBoosting, float Boost01);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnItemChanged(EKartItemType Item, int32 Charges);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnItemRouletteStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnItemRouletteTick(EKartItemType DisplayItem);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnItemRouletteFinished(EKartItemType FinalItem);

	/** Value: 3, 2, 1, 0 (= GO!). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnCountdown(int32 Value);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnRaceStateChanged(EKartRaceState NewState);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnWrongWay(bool bWrongWay);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnLapCompleted(int32 CompletedLap, float LapTime, bool bIsBestLap);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnRaceFinished(int32 FinalPlace, float TotalTime);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnMinimapUpdated(const TArray<FKartMinimapBlip>& Blips);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnSplitScreenLayoutChanged(EKartSplitScreenMode Mode, int32 NumPlayers, int32 PlayerIndex, FMargin SafeZonePadding);

	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|HUD|Events")
	void OnControllerDisconnected(bool bDisconnected);

	// =========================== C++ Multicast Delegates (optional listeners) ===========================
	UPROPERTY(BlueprintAssignable, Category = "Kart|HUD|Delegates")
	FKartItemChanged OnHUDItemChanged;

	UPROPERTY(BlueprintAssignable, Category = "Kart|HUD|Delegates")
	FKartBoolEvent OnHUDControllerDisconnected;

protected:
	void RefreshSafeZone();
	void PollTelemetry();
	void BindWorldDelegates();
	void UnbindWorldDelegates();

	UFUNCTION()
	void HandlePawnPlaceChanged(int32 NewPlace, int32 OldPlace);
	UFUNCTION()
	void HandlePawnLapChanged(int32 NewLap, int32 TotalLaps);
	UFUNCTION()
	void HandlePawnFinished(float TotalTime, int32 FinalPlace);
	UFUNCTION()
	void HandlePawnWrongWay(bool bWrongWay);
	UFUNCTION()
	void HandleDriftTierChanged(EKartDriftTier NewTier);
	UFUNCTION()
	void HandleItemChanged(EKartItemType Item, int32 Charges);
	UFUNCTION()
	void HandleRouletteStarted();
	UFUNCTION()
	void HandleRouletteFinished(EKartItemType Item, int32 Charges);
	UFUNCTION()
	void HandleCountdownTick(int32 Value);
	UFUNCTION()
	void HandleRaceStateChanged(EKartRaceState NewState, EKartRaceState OldState);
	UFUNCTION()
	void HandleTrackLapCompleted(AKartPawn* Pawn, int32 CompletedLap, float LapTime);

	UPROPERTY(Transient)
	TWeakObjectPtr<AKartPawn> BoundPawn;

	UPROPERTY(Transient)
	TWeakObjectPtr<AKartGameState> BoundGameState;

	UPROPERTY(Transient)
	TWeakObjectPtr<ASplineTrackManager> BoundTrackManager;

	UPROPERTY(Transient)
	FKartHUDData CachedHUDData;

	UPROPERTY(Transient)
	TArray<FKartMinimapBlip> CachedMinimapBlips;

	UPROPERTY(Transient)
	EKartSplitScreenMode CurrentLayoutMode = EKartSplitScreenMode::Single;

	UPROPERTY(Transient)
	int32 CurrentNumPlayers = 1;

	UPROPERTY(Transient)
	int32 LocalPlayerIndex = 0;

	UPROPERTY(Transient)
	FMargin EffectiveSafeZonePadding;

	/** Last reported values for change-throttled events. */
	float LastReportedSpeedKph = -1.f;
	bool bLastBoosting = false;
	float LastReportedBoost01 = -1.f;
	EKartItemType LastRouletteDisplay = EKartItemType::None;
	float MinimapPollAccumulator = 0.f;

	/** Minimap refresh rate in seconds (default 20 Hz to save UMG CPU in 4P split-screen). */
	UPROPERTY(EditDefaultsOnly, Category = "Kart|HUD", meta = (ClampMin = "0.016", ClampMax = "0.25"))
	float MinimapUpdateInterval = 0.05f;
};
