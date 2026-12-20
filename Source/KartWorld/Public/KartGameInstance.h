// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "KartTypes.h"
#include "KartGameInstance.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartControllerDisconnected, int32, LocalPlayerIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartControllerReconnected, int32, LocalPlayerIndex);

/**
 * Persistent game instance managing:
 *  - 1..4 local split-screen players, guest allocation, and per-player loadouts.
 *  - Race session settings (SelectedTrack, NumLaps, NumRacers, AIDifficulty).
 *  - 4K UHD (3840x2160) display setup on XSX and Win64 -fullscreen.
 *  - Retail Xbox Series X (GDKX) XR compliance:
 *      * IPlatformInputDeviceMapper connection/pairing monitoring with DeviceToUserMap &
 *        UserToPlayerSlotMap caches (UE-287887 disconnect workaround).
 *      * FCoreDelegates PLM Constrained / Suspend / Resume lifecycle hooks.
 *      * XR-045/046 local guest sign-in & display name helper.
 */
UCLASS()
class KARTWORLD_API UKartGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	UKartGameInstance();

	static constexpr int32 MaxLocalPlayers = 4;

	// ---- UGameInstance ----
	virtual void Init() override;
	virtual void Shutdown() override;

	// =========================== Local Players (1..4) ===========================
	UFUNCTION(BlueprintPure, Category = "Kart|Players")
	int32 GetNumLocalPlayers() const;

	/** Adds a local player bound to Device/User (allocating a local guest if User is invalid). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Players")
	bool JoinLocalPlayer(FInputDeviceId Device, FPlatformUserId User);

	/** Convenience helper for P2..P4 local couch guest join (XR-045: never requires online privilege). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Players")
	bool JoinLocalGuest(FInputDeviceId Device);

	/** Allocates a fresh FPlatformUserId for a local guest via IPlatformInputDeviceMapper::AllocateNewUserId(). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Players")
	FPlatformUserId AllocateLocalGuestUserId();

	using Super::RemoveLocalPlayer;

	/** Removes a local player by index (1..3; player 0 is never removed). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Players")
	bool RemoveLocalPlayer(int32 LocalPlayerIndex);

	/** Adjusts active local player count (clamped 1..4) for menus, lobby setup, or debug. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Players")
	void SetNumLocalPlayers(int32 NumPlayers);

	/** XR-046 display name: Modern Gamertag when signed in, or "Player N (Guest)" fallback. */
	UFUNCTION(BlueprintPure, Category = "Kart|Players")
	FString GetPlayerDisplayName(int32 LocalPlayerIndex) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Players")
	bool IsLocalPlayerGuest(int32 LocalPlayerIndex) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Players")
	bool HasAnyDisconnectedActivePlayer() const { return DisconnectedPlayerSlots.Num() > 0; }

	// =========================== Loadouts & Session Config ===========================
	/** Direct C++ reference to per-player loadout (clamped 0..3). */
	FKartRacerLoadout& GetPlayerLoadout(int32 LocalPlayerIndex);

	UFUNCTION(BlueprintPure, Category = "Kart|Session")
	FKartRacerLoadout GetPlayerLoadoutCopy(int32 LocalPlayerIndex) const;

	UFUNCTION(BlueprintCallable, Category = "Kart|Session")
	void SetPlayerLoadout(int32 LocalPlayerIndex, const FKartRacerLoadout& InLoadout);

	UFUNCTION(BlueprintPure, Category = "Kart|Session")
	FName GetMapNameForTrack(EKartTrackId Track) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Session")
	TArray<FKartRacerLoadout> PlayerLoadouts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Session")
	EKartTrackId SelectedTrack = EKartTrackId::Canada_RockyMountainMine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Session", meta = (ClampMin = "1", ClampMax = "9"))
	int32 NumLaps = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Session", meta = (ClampMin = "1", ClampMax = "8"))
	int32 NumRacers = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Session")
	EKartAIDifficulty AIDifficulty = EKartAIDifficulty::Normal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Session")
	FName MainMenuMapName = FName(TEXT("/Game/KartWorld/Maps/L_MainMenu"));

	// =========================== XR Delegates ===========================
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartControllerDisconnected OnControllerDisconnected;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartControllerReconnected OnControllerReconnected;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSimpleEvent OnPauseRequested;

protected:
	void EnsureDefaultLoadouts();
	void ApplyDisplaySettings();
	void RefreshDeviceUserCaches();
	void RebuildUserSlotMap();
	int32 FindLocalPlayerSlotForUser(FPlatformUserId PlatformUserId) const;
	bool DoesUserHaveAnyConnectedDevice(FPlatformUserId PlatformUserId) const;
	void PauseActiveRaceForSystemEvent(bool bShowPauseMenu, int32 DisconnectedSlot = INDEX_NONE);
	void NotifyPlayerDisconnectState(int32 LocalPlayerIndex, bool bDisconnected);
	void VerifyConnectedDevicesAfterResume();

	// ---- IPlatformInputDeviceMapper callbacks ----
	void HandleInputDeviceConnectionChange(EInputDeviceConnectionState NewConnectionState, FPlatformUserId PlatformUserId, FInputDeviceId InputDeviceId);
	void HandleInputDevicePairingChange(FInputDeviceId InputDeviceId, FPlatformUserId NewUserPlatformId, FPlatformUserId OldUserPlatformId);

	// ---- FCoreDelegates PLM lifecycle callbacks ----
	void HandleApplicationWillDeactivate();
	void HandleApplicationHasReactivated();
	void HandleApplicationWillEnterBackground();
	void HandleApplicationHasEnteredForeground();

	/** Desired local player count (1..4) maintained across level transitions. */
	int32 DesiredNumLocalPlayers = 1;

	/** UE-287887 workaround caches: retain Device -> User and User -> LocalPlayer slot mappings before disconnect arrives. */
	TMap<FInputDeviceId, FPlatformUserId> DeviceToUserMap;
	TMap<FPlatformUserId, int32> UserToPlayerSlotMap;

	/** Active player slots (0..3) currently missing a connected controller. */
	TSet<int32> DisconnectedPlayerSlots;

	/** Platform users allocated as local guests (no Connected Storage writes). */
	TSet<FPlatformUserId> GuestUserIds;

	// ---- Delegate handles for clean Shutdown unbinding ----
	FDelegateHandle DeviceConnectionChangeHandle;
	FDelegateHandle DevicePairingChangeHandle;
	FDelegateHandle AppWillDeactivateHandle;
	FDelegateHandle AppHasReactivatedHandle;
	FDelegateHandle AppWillEnterBackgroundHandle;
	FDelegateHandle AppHasEnteredForegroundHandle;
};
