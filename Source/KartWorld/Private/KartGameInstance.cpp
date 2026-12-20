// Copyright KartWorld Studio. All Rights Reserved.

#include "KartGameInstance.h"
#include "KartGameState.h"
#include "KartHUDWidget.h"
#include "KartPlayerController.h"
#include "KartSaveSubsystem.h"
#include "KartWorld.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "OnlineSubsystem.h"

UKartGameInstance::UKartGameInstance()
{
	EnsureDefaultLoadouts();
}

void UKartGameInstance::Init()
{
	Super::Init();

	EnsureDefaultLoadouts();
	ApplyDisplaySettings();

	// Bind input device connection & pairing delegates (XR controller compliance + UE-287887 cache).
	IPlatformInputDeviceMapper& DeviceMapper = IPlatformInputDeviceMapper::Get();
	DeviceConnectionChangeHandle = DeviceMapper.GetOnInputDeviceConnectionChange().AddUObject(
		this, &UKartGameInstance::HandleInputDeviceConnectionChange);
	DevicePairingChangeHandle = DeviceMapper.GetOnInputDevicePairingChange().AddUObject(
		this, &UKartGameInstance::HandleInputDevicePairingChange);

	// Bind PLM Constrained / Suspend / Resume delegates.
	AppWillDeactivateHandle = FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(
		this, &UKartGameInstance::HandleApplicationWillDeactivate);
	AppHasReactivatedHandle = FCoreDelegates::ApplicationHasReactivatedDelegate.AddUObject(
		this, &UKartGameInstance::HandleApplicationHasReactivated);
	AppWillEnterBackgroundHandle = FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddUObject(
		this, &UKartGameInstance::HandleApplicationWillEnterBackground);
	AppHasEnteredForegroundHandle = FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddUObject(
		this, &UKartGameInstance::HandleApplicationHasEnteredForeground);

	RefreshDeviceUserCaches();

	UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance initialized (NumLocalPlayers=%d, NumRacers=%d, NumLaps=%d)."),
		GetNumLocalPlayers(), NumRacers, NumLaps);
}

void UKartGameInstance::Shutdown()
{
	IPlatformInputDeviceMapper& DeviceMapper = IPlatformInputDeviceMapper::Get();
	if (DeviceConnectionChangeHandle.IsValid())
	{
		DeviceMapper.GetOnInputDeviceConnectionChange().Remove(DeviceConnectionChangeHandle);
		DeviceConnectionChangeHandle.Reset();
	}
	if (DevicePairingChangeHandle.IsValid())
	{
		DeviceMapper.GetOnInputDevicePairingChange().Remove(DevicePairingChangeHandle);
		DevicePairingChangeHandle.Reset();
	}

	if (AppWillDeactivateHandle.IsValid())
	{
		FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(AppWillDeactivateHandle);
		AppWillDeactivateHandle.Reset();
	}
	if (AppHasReactivatedHandle.IsValid())
	{
		FCoreDelegates::ApplicationHasReactivatedDelegate.Remove(AppHasReactivatedHandle);
		AppHasReactivatedHandle.Reset();
	}
	if (AppWillEnterBackgroundHandle.IsValid())
	{
		FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(AppWillEnterBackgroundHandle);
		AppWillEnterBackgroundHandle.Reset();
	}
	if (AppHasEnteredForegroundHandle.IsValid())
	{
		FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(AppHasEnteredForegroundHandle);
		AppHasEnteredForegroundHandle.Reset();
	}

	DeviceToUserMap.Empty();
	UserToPlayerSlotMap.Empty();
	DisconnectedPlayerSlots.Empty();
	GuestUserIds.Empty();

	Super::Shutdown();
}

void UKartGameInstance::EnsureDefaultLoadouts()
{
	if (PlayerLoadouts.Num() >= MaxLocalPlayers)
	{
		return;
	}

	PlayerLoadouts.SetNum(MaxLocalPlayers);

	PlayerLoadouts[0].Racer = EKartRacerId::Mountie;
	PlayerLoadouts[0].Vehicle = EKartVehicleId::MiningCart;
	PlayerLoadouts[0].Mount = EKartMountId::Moose;
	PlayerLoadouts[0].ColorVariant = 0;

	PlayerLoadouts[1].Racer = EKartRacerId::Bagpiper;
	PlayerLoadouts[1].Vehicle = EKartVehicleId::BagpipeRocketKart;
	PlayerLoadouts[1].Mount = EKartMountId::BlackfaceSheep;
	PlayerLoadouts[1].ColorVariant = 1;

	PlayerLoadouts[2].Racer = EKartRacerId::CarnivalDancer;
	PlayerLoadouts[2].Vehicle = EKartVehicleId::CocoBuggyV8;
	PlayerLoadouts[2].Mount = EKartMountId::Toucan;
	PlayerLoadouts[2].ColorVariant = 2;

	PlayerLoadouts[3].Racer = EKartRacerId::Lumberjack;
	PlayerLoadouts[3].Vehicle = EKartVehicleId::BeaverLogFlume;
	PlayerLoadouts[3].Mount = EKartMountId::GrizzlyBear;
	PlayerLoadouts[3].ColorVariant = 3;
}

void UKartGameInstance::ApplyDisplaySettings()
{
	bool bRequest4K = false;

#if (defined(PLATFORM_XSX) && PLATFORM_XSX) || KARTWORLD_PLATFORM_XSX
	bRequest4K = true;
#else
	bRequest4K = FParse::Param(FCommandLine::Get(), TEXT("fullscreen"));
#endif

	if (!bRequest4K)
	{
		return;
	}

	if (UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings())
	{
		UserSettings->SetScreenResolution(FIntPoint(3840, 2160));
		UserSettings->SetFullscreenMode(EWindowMode::Fullscreen);
		UserSettings->SetVSyncEnabled(true);
		UserSettings->SetFrameRateLimit(60.0f);
		UserSettings->ApplyResolutionSettings(false);
		UserSettings->ApplyNonResolutionSettings();

		UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: Requested 3840x2160 60Hz fullscreen display settings."));
	}
}

int32 UKartGameInstance::GetNumLocalPlayers() const
{
	const int32 ActiveCount = LocalPlayers.Num();
	if (ActiveCount > 0)
	{
		return FMath::Clamp(FMath::Max(ActiveCount, DesiredNumLocalPlayers), 1, MaxLocalPlayers);
	}
	return FMath::Clamp(DesiredNumLocalPlayers, 1, MaxLocalPlayers);
}

FPlatformUserId UKartGameInstance::AllocateLocalGuestUserId()
{
	const FPlatformUserId GuestId = IPlatformInputDeviceMapper::Get().AllocateNewUserId();
	if (GuestId.IsValid())
	{
		GuestUserIds.Add(GuestId);
		if (UKartSaveSubsystem* SaveSys = GetSubsystem<UKartSaveSubsystem>())
		{
			SaveSys->SetUserIsGuest(GuestId, true);
		}
		UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: Allocated local guest PlatformUserId=%d."), GuestId.GetInternalId());
	}
	return GuestId;
}

bool UKartGameInstance::JoinLocalGuest(FInputDeviceId Device)
{
	const FPlatformUserId GuestId = AllocateLocalGuestUserId();
	return JoinLocalPlayer(Device, GuestId);
}

bool UKartGameInstance::JoinLocalPlayer(FInputDeviceId Device, FPlatformUserId User)
{
	if (LocalPlayers.Num() >= MaxLocalPlayers)
	{
		UE_LOG(LogKartPlatform, Warning, TEXT("KartGameInstance: Cannot join local player; already at max %d players."), MaxLocalPlayers);
		return false;
	}

	FPlatformUserId EffectiveUser = User;
	if (!EffectiveUser.IsValid())
	{
		EffectiveUser = AllocateLocalGuestUserId();
		if (!EffectiveUser.IsValid())
		{
			UE_LOG(LogKartPlatform, Warning, TEXT("KartGameInstance: Failed to allocate a valid PlatformUserId for local player."));
			return false;
		}
	}

	// Prevent duplicate LocalPlayer for the same platform user.
	if (FindLocalPlayerSlotForUser(EffectiveUser) != INDEX_NONE)
	{
		UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: PlatformUserId=%d is already joined."), EffectiveUser.GetInternalId());
		return false;
	}

	FString ErrorMessage;
	ULocalPlayer* NewPlayer = CreateLocalPlayer(EffectiveUser, ErrorMessage, /*bSpawnPlayerController=*/true);
	if (!NewPlayer)
	{
		UE_LOG(LogKartPlatform, Warning, TEXT("KartGameInstance: CreateLocalPlayer failed for User=%d: %s"),
			EffectiveUser.GetInternalId(), *ErrorMessage);
		return false;
	}

	if (Device.IsValid())
	{
		DeviceToUserMap.Add(Device, EffectiveUser);
	}

	DesiredNumLocalPlayers = FMath::Clamp(LocalPlayers.Num(), 1, MaxLocalPlayers);
	RebuildUserSlotMap();

	UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: Joined LocalPlayer slot %d (User=%d, Device=%d)."),
		LocalPlayers.Num() - 1, EffectiveUser.GetInternalId(), Device.GetId());
	return true;
}

bool UKartGameInstance::RemoveLocalPlayer(int32 LocalPlayerIndex)
{
	if (LocalPlayerIndex <= 0 || !LocalPlayers.IsValidIndex(LocalPlayerIndex))
	{
		return false;
	}

	ULocalPlayer* PlayerToRemove = LocalPlayers[LocalPlayerIndex];
	if (!PlayerToRemove)
	{
		return false;
	}

	const FPlatformUserId RemovedUser = PlayerToRemove->GetPlatformUserId();
	const bool bRemoved = Super::RemoveLocalPlayer(PlayerToRemove);
	if (bRemoved)
	{
		DisconnectedPlayerSlots.Remove(LocalPlayerIndex);
		UserToPlayerSlotMap.Remove(RemovedUser);
		DesiredNumLocalPlayers = FMath::Clamp(LocalPlayers.Num(), 1, MaxLocalPlayers);
		RebuildUserSlotMap();
		UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: Removed LocalPlayer slot %d (now %d players)."),
			LocalPlayerIndex, LocalPlayers.Num());
	}
	return bRemoved;
}

void UKartGameInstance::SetNumLocalPlayers(int32 NumPlayers)
{
	const int32 ClampedTarget = FMath::Clamp(NumPlayers, 1, MaxLocalPlayers);
	DesiredNumLocalPlayers = ClampedTarget;

	// If the world/viewport isn't ready yet, DesiredNumLocalPlayers will be honored by AKartGameMode.
	if (!GetWorld())
	{
		return;
	}

	while (LocalPlayers.Num() > ClampedTarget)
	{
		if (!RemoveLocalPlayer(LocalPlayers.Num() - 1))
		{
			break;
		}
	}

	while (LocalPlayers.Num() < ClampedTarget)
	{
		if (!JoinLocalGuest(INPUTDEVICEID_NONE))
		{
			break;
		}
	}

	RebuildUserSlotMap();
}

FString UKartGameInstance::GetPlayerDisplayName(int32 LocalPlayerIndex) const
{
	const int32 DisplaySlot = FMath::Max(1, LocalPlayerIndex + 1);
	const FString GuestFallback = FString::Printf(TEXT("Player %d (Guest)"), DisplaySlot);

	if (!LocalPlayers.IsValidIndex(LocalPlayerIndex) || !LocalPlayers[LocalPlayerIndex])
	{
		return GuestFallback;
	}

	const FPlatformUserId UserId = LocalPlayers[LocalPlayerIndex]->GetPlatformUserId();
	if (!UserId.IsValid() || GuestUserIds.Contains(UserId))
	{
		return GuestFallback;
	}

	if (const IOnlineSubsystem* OSS = IOnlineSubsystem::Get())
	{
		const IOnlineIdentityPtr Identity = OSS->GetIdentityInterface();
		if (Identity.IsValid())
		{
			const int32 UserIndex = FGenericPlatformMisc::GetUserIndexForPlatformUser(UserId);
			if (UserIndex != INDEX_NONE && Identity->GetLoginStatus(UserIndex) != ELoginStatus::NotLoggedIn)
			{
				const FString Nickname = Identity->GetPlayerNickname(UserIndex);
				if (!Nickname.IsEmpty())
				{
					return Nickname;
				}
			}
		}
	}

	return GuestFallback;
}

bool UKartGameInstance::IsLocalPlayerGuest(int32 LocalPlayerIndex) const
{
	if (!LocalPlayers.IsValidIndex(LocalPlayerIndex) || !LocalPlayers[LocalPlayerIndex])
	{
		return true;
	}
	const FPlatformUserId UserId = LocalPlayers[LocalPlayerIndex]->GetPlatformUserId();
	return !UserId.IsValid() || GuestUserIds.Contains(UserId);
}

FKartRacerLoadout& UKartGameInstance::GetPlayerLoadout(int32 LocalPlayerIndex)
{
	EnsureDefaultLoadouts();
	const int32 ClampedIndex = FMath::Clamp(LocalPlayerIndex, 0, MaxLocalPlayers - 1);
	return PlayerLoadouts[ClampedIndex];
}

FKartRacerLoadout UKartGameInstance::GetPlayerLoadoutCopy(int32 LocalPlayerIndex) const
{
	if (PlayerLoadouts.IsValidIndex(LocalPlayerIndex))
	{
		return PlayerLoadouts[LocalPlayerIndex];
	}
	return FKartRacerLoadout();
}

void UKartGameInstance::SetPlayerLoadout(int32 LocalPlayerIndex, const FKartRacerLoadout& InLoadout)
{
	EnsureDefaultLoadouts();
	const int32 ClampedIndex = FMath::Clamp(LocalPlayerIndex, 0, MaxLocalPlayers - 1);
	PlayerLoadouts[ClampedIndex] = InLoadout;
}

FName UKartGameInstance::GetMapNameForTrack(EKartTrackId Track) const
{
	switch (Track)
	{
	case EKartTrackId::Canada_RockyMountainMine:
		return FName(TEXT("/Game/KartWorld/Maps/L_Canada_RockyMountainMine"));
	case EKartTrackId::Scotland_HighlandLoch:
		return FName(TEXT("/Game/KartWorld/Maps/L_Scotland_HighlandLoch"));
	case EKartTrackId::Brazil_CarnivalCoast:
		return FName(TEXT("/Game/KartWorld/Maps/L_Brazil_CarnivalCoast"));
	default:
		return MainMenuMapName;
	}
}

void UKartGameInstance::RefreshDeviceUserCaches()
{
	DeviceToUserMap.Empty();

	const IPlatformInputDeviceMapper& DeviceMapper = IPlatformInputDeviceMapper::Get();
	TArray<FPlatformUserId> ActiveUsers;
	DeviceMapper.GetAllActiveUsers(ActiveUsers);

	for (const FPlatformUserId& UserId : ActiveUsers)
	{
		if (!UserId.IsValid())
		{
			continue;
		}

		TArray<FInputDeviceId> UserDevices;
		DeviceMapper.GetAllInputDevicesForUser(UserId, UserDevices);
		for (const FInputDeviceId& DeviceId : UserDevices)
		{
			if (DeviceId.IsValid())
			{
				DeviceToUserMap.Add(DeviceId, UserId);
			}
		}
	}

	RebuildUserSlotMap();
}

void UKartGameInstance::RebuildUserSlotMap()
{
	UserToPlayerSlotMap.Empty();

	for (int32 Slot = 0; Slot < LocalPlayers.Num(); ++Slot)
	{
		if (const ULocalPlayer* LP = LocalPlayers[Slot])
		{
			const FPlatformUserId UserId = LP->GetPlatformUserId();
			if (UserId.IsValid())
			{
				UserToPlayerSlotMap.Add(UserId, Slot);
			}
		}
	}
}

int32 UKartGameInstance::FindLocalPlayerSlotForUser(FPlatformUserId PlatformUserId) const
{
	if (!PlatformUserId.IsValid())
	{
		return INDEX_NONE;
	}

	if (const int32* CachedSlot = UserToPlayerSlotMap.Find(PlatformUserId))
	{
		if (LocalPlayers.IsValidIndex(*CachedSlot))
		{
			return *CachedSlot;
		}
	}

	for (int32 Slot = 0; Slot < LocalPlayers.Num(); ++Slot)
	{
		if (const ULocalPlayer* LP = LocalPlayers[Slot])
		{
			if (LP->GetPlatformUserId() == PlatformUserId)
			{
				return Slot;
			}
		}
	}

	return INDEX_NONE;
}

bool UKartGameInstance::DoesUserHaveAnyConnectedDevice(FPlatformUserId PlatformUserId) const
{
	if (!PlatformUserId.IsValid())
	{
		return false;
	}

	const IPlatformInputDeviceMapper& DeviceMapper = IPlatformInputDeviceMapper::Get();
	TArray<FInputDeviceId> Devices;
	DeviceMapper.GetAllInputDevicesForUser(PlatformUserId, Devices);

	for (const FInputDeviceId& DeviceId : Devices)
	{
		if (DeviceMapper.GetInputDeviceConnectionState(DeviceId) == EInputDeviceConnectionState::Connected)
		{
			return true;
		}
	}
	return false;
}

void UKartGameInstance::PauseActiveRaceForSystemEvent(bool bShowPauseMenu, int32 DisconnectedSlot)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const AKartGameState* GS = World->GetGameState<AKartGameState>();
	const bool bIsActiveRace = !GS ||
		(GS->GetKartRaceState() == EKartRaceState::Intro ||
		 GS->GetKartRaceState() == EKartRaceState::Countdown ||
		 GS->GetKartRaceState() == EKartRaceState::Racing);

	if (bIsActiveRace)
	{
		UGameplayStatics::SetGamePaused(World, true);
		OnPauseRequested.Broadcast();

		if (ULocalPlayer* FirstLP = GetFirstGamePlayer())
		{
			if (AKartPlayerController* PrimaryPC = Cast<AKartPlayerController>(FirstLP->GetPlayerController(World)))
			{
				if (DisconnectedSlot != INDEX_NONE)
				{
					PrimaryPC->ShowControllerDisconnectModal(true, DisconnectedSlot);
				}
				else if (bShowPauseMenu)
				{
					PrimaryPC->ShowPauseMenu(true);
				}
			}
		}
	}
}

void UKartGameInstance::NotifyPlayerDisconnectState(int32 LocalPlayerIndex, bool bDisconnected)
{
	UWorld* World = GetWorld();
	if (!World || !LocalPlayers.IsValidIndex(LocalPlayerIndex))
	{
		return;
	}

	if (ULocalPlayer* LP = LocalPlayers[LocalPlayerIndex])
	{
		if (AKartPlayerController* PC = Cast<AKartPlayerController>(LP->GetPlayerController(World)))
		{
			if (UKartHUDWidget* HUD = PC->GetHUDWidget())
			{
				HUD->SetControllerDisconnected(bDisconnected);
			}
		}
	}
}

void UKartGameInstance::HandleInputDeviceConnectionChange(
	EInputDeviceConnectionState NewConnectionState,
	FPlatformUserId PlatformUserId,
	FInputDeviceId InputDeviceId)
{
	RebuildUserSlotMap();

	if (NewConnectionState == EInputDeviceConnectionState::Connected)
	{
		FPlatformUserId ResolvedUser = PlatformUserId;
		if (!ResolvedUser.IsValid() && InputDeviceId.IsValid())
		{
			if (const FPlatformUserId* CachedUser = DeviceToUserMap.Find(InputDeviceId))
			{
				ResolvedUser = *CachedUser;
			}
		}

		if (InputDeviceId.IsValid() && ResolvedUser.IsValid())
		{
			DeviceToUserMap.Add(InputDeviceId, ResolvedUser);
		}

		const int32 Slot = FindLocalPlayerSlotForUser(ResolvedUser);
		UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: InputDevice %d CONNECTED (User=%d, Slot=%d)."),
			InputDeviceId.GetId(), ResolvedUser.GetInternalId(), Slot);

		if (Slot != INDEX_NONE && DisconnectedPlayerSlots.Remove(Slot) > 0)
		{
			NotifyPlayerDisconnectState(Slot, false);
			OnControllerReconnected.Broadcast(Slot);

			// Dismiss global disconnect modal once all active players have a connected device,
			// but remain paused so players explicitly confirm resume (XR compliance).
			if (DisconnectedPlayerSlots.Num() == 0)
			{
				if (UWorld* World = GetWorld())
				{
					if (ULocalPlayer* FirstLP = GetFirstGamePlayer())
					{
						if (AKartPlayerController* PrimaryPC = Cast<AKartPlayerController>(FirstLP->GetPlayerController(World)))
						{
							PrimaryPC->ShowControllerDisconnectModal(false, INDEX_NONE);
						}
					}
				}
			}
		}
	}
	else if (NewConnectionState == EInputDeviceConnectionState::Disconnected)
	{
		// UE-287887 workaround: PlatformUserId may arrive as PLATFORMUSERID_NONE on disconnect;
		// resolve the previously paired user from DeviceToUserMap.
		FPlatformUserId ResolvedUser = PlatformUserId;
		if (!ResolvedUser.IsValid() && InputDeviceId.IsValid())
		{
			if (const FPlatformUserId* CachedUser = DeviceToUserMap.Find(InputDeviceId))
			{
				ResolvedUser = *CachedUser;
			}
		}

		const int32 Slot = FindLocalPlayerSlotForUser(ResolvedUser);
		UE_LOG(LogKartPlatform, Warning, TEXT("KartGameInstance: InputDevice %d DISCONNECTED (User=%d, Slot=%d)."),
			InputDeviceId.GetId(), ResolvedUser.GetInternalId(), Slot);

		if (Slot != INDEX_NONE && !DoesUserHaveAnyConnectedDevice(ResolvedUser))
		{
			DisconnectedPlayerSlots.Add(Slot);
			NotifyPlayerDisconnectState(Slot, true);
			PauseActiveRaceForSystemEvent(/*bShowPauseMenu=*/false, Slot);
			OnControllerDisconnected.Broadcast(Slot);
		}
	}
}

void UKartGameInstance::HandleInputDevicePairingChange(
	FInputDeviceId InputDeviceId,
	FPlatformUserId NewUserPlatformId,
	FPlatformUserId OldUserPlatformId)
{
	RebuildUserSlotMap();

	if (InputDeviceId.IsValid())
	{
		if (NewUserPlatformId.IsValid())
		{
			DeviceToUserMap.Add(InputDeviceId, NewUserPlatformId);
		}
		else
		{
			DeviceToUserMap.Remove(InputDeviceId);
		}
	}

	UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: InputDevice %d pairing changed OldUser=%d -> NewUser=%d."),
		InputDeviceId.GetId(), OldUserPlatformId.GetInternalId(), NewUserPlatformId.GetInternalId());

	// Check if the old user lost their last controller.
	const int32 OldSlot = FindLocalPlayerSlotForUser(OldUserPlatformId);
	if (OldSlot != INDEX_NONE && OldUserPlatformId != NewUserPlatformId && !DoesUserHaveAnyConnectedDevice(OldUserPlatformId))
	{
		DisconnectedPlayerSlots.Add(OldSlot);
		NotifyPlayerDisconnectState(OldSlot, true);
		PauseActiveRaceForSystemEvent(/*bShowPauseMenu=*/false, OldSlot);
		OnControllerDisconnected.Broadcast(OldSlot);
	}

	// Check if the new user recovered a disconnected slot.
	const int32 NewSlot = FindLocalPlayerSlotForUser(NewUserPlatformId);
	if (NewSlot != INDEX_NONE && DisconnectedPlayerSlots.Remove(NewSlot) > 0)
	{
		NotifyPlayerDisconnectState(NewSlot, false);
		OnControllerReconnected.Broadcast(NewSlot);
	}
}

void UKartGameInstance::HandleApplicationWillDeactivate()
{
	// Xbox Guide opened / PLM Constrained: immediately pause any active race.
	UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: ApplicationWillDeactivate (Constrained) -> pausing active race."));
	PauseActiveRaceForSystemEvent(/*bShowPauseMenu=*/true, INDEX_NONE);
}

void UKartGameInstance::HandleApplicationHasReactivated()
{
	// XR Compliance: NEVER auto-unpause on reactivation; stay on Pause Menu until player confirms.
	UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: ApplicationHasReactivated (Unconstrained) -> remaining paused for explicit player resume."));
}

void UKartGameInstance::HandleApplicationWillEnterBackground()
{
	// PLM Suspend (~1s window): pause race and flush any pending save writes immediately.
	UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: ApplicationWillEnterBackground (Suspend) -> flushing pending saves."));
	PauseActiveRaceForSystemEvent(/*bShowPauseMenu=*/true, INDEX_NONE);

	if (UKartSaveSubsystem* SaveSys = GetSubsystem<UKartSaveSubsystem>())
	{
		SaveSys->FlushPendingSaves();
	}
}

void UKartGameInstance::HandleApplicationHasEnteredForeground()
{
	// PLM Resume / Quick Resume: re-verify connected devices and display settings.
	UE_LOG(LogKartPlatform, Log, TEXT("KartGameInstance: ApplicationHasEnteredForeground (Resume) -> verifying input devices."));
	RefreshDeviceUserCaches();
	VerifyConnectedDevicesAfterResume();
}

void UKartGameInstance::VerifyConnectedDevicesAfterResume()
{
	for (int32 Slot = 0; Slot < LocalPlayers.Num(); ++Slot)
	{
		const ULocalPlayer* LP = LocalPlayers[Slot];
		if (!LP)
		{
			continue;
		}

		const FPlatformUserId UserId = LP->GetPlatformUserId();
		if (!UserId.IsValid())
		{
			continue;
		}

		const bool bHasDevice = DoesUserHaveAnyConnectedDevice(UserId);
		if (!bHasDevice)
		{
			if (!DisconnectedPlayerSlots.Contains(Slot))
			{
				DisconnectedPlayerSlots.Add(Slot);
				NotifyPlayerDisconnectState(Slot, true);
				PauseActiveRaceForSystemEvent(/*bShowPauseMenu=*/false, Slot);
				OnControllerDisconnected.Broadcast(Slot);
			}
		}
		else if (DisconnectedPlayerSlots.Remove(Slot) > 0)
		{
			NotifyPlayerDisconnectState(Slot, false);
			OnControllerReconnected.Broadcast(Slot);
		}
	}
}
