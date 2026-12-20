// Copyright KartWorld Studio. All Rights Reserved.

#include "KartSaveSubsystem.h"
#include "KartWorld.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "Kismet/GameplayStatics.h"

const FString UKartSaveSubsystem::DefaultProfileSlotName = TEXT("KartWorld_Profile");
const FString UKartSaveSubsystem::TimeTrialsSlotName = TEXT("KartWorld_TimeTrials");

UKartSaveGame::UKartSaveGame()
{
	// Starter cup is always unlocked by default.
	UnlockedCups.Add(FName(TEXT("MapleCup")));
}

void UKartSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	EnsureSaveGameObject();

	const FPlatformUserId PrimaryUser = ResolvePrimaryPlatformUserId();
	if (PrimaryUser.IsValid())
	{
		RequestLoadProfile(PrimaryUser, DefaultProfileSlotName);
	}
}

void UKartSaveSubsystem::Deinitialize()
{
	FlushPendingSaves();
	SlotQueues.Empty();
	InFlightSlots.Empty();
	GuestUsers.Empty();

	Super::Deinitialize();
}

UKartSaveGame* UKartSaveSubsystem::EnsureSaveGameObject()
{
	if (!ActiveSaveGame)
	{
		ActiveSaveGame = Cast<UKartSaveGame>(UGameplayStatics::CreateSaveGameObject(UKartSaveGame::StaticClass()));
		if (!ActiveSaveGame)
		{
			ActiveSaveGame = NewObject<UKartSaveGame>(this);
		}
	}
	return ActiveSaveGame;
}

UKartSaveGame* UKartSaveSubsystem::GetSaveGame()
{
	return EnsureSaveGameObject();
}

FString UKartSaveSubsystem::SanitizeSlotName(const FString& InSlotName) const
{
	const FString Source = InSlotName.IsEmpty() ? DefaultProfileSlotName : InSlotName;
	FString Clean;
	Clean.Reserve(Source.Len());

	for (const TCHAR Ch : Source)
	{
		if (FChar::IsAlnum(Ch) || Ch == TEXT('_') || Ch == TEXT('-'))
		{
			Clean.AppendChar(Ch);
		}
	}

	return Clean.IsEmpty() ? DefaultProfileSlotName : Clean;
}

void UKartSaveSubsystem::SetUserIsGuest(FPlatformUserId PlatformUserId, bool bIsGuest)
{
	if (!PlatformUserId.IsValid())
	{
		return;
	}

	if (bIsGuest)
	{
		GuestUsers.Add(PlatformUserId);
	}
	else
	{
		GuestUsers.Remove(PlatformUserId);
	}
}

bool UKartSaveSubsystem::IsUserGuest(FPlatformUserId PlatformUserId) const
{
	return !PlatformUserId.IsValid() || GuestUsers.Contains(PlatformUserId);
}

FPlatformUserId UKartSaveSubsystem::ResolvePrimaryPlatformUserId() const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const ULocalPlayer* FirstLP = GI->GetFirstGamePlayer())
		{
			const FPlatformUserId LPUser = FirstLP->GetPlatformUserId();
			if (LPUser.IsValid())
			{
				return LPUser;
			}
		}
	}

	return IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser();
}

int32 UKartSaveSubsystem::ResolveUserIndex(FPlatformUserId PlatformUserId) const
{
	const FPlatformUserId EffectiveUser = PlatformUserId.IsValid() ? PlatformUserId : ResolvePrimaryPlatformUserId();
	if (!EffectiveUser.IsValid() || GuestUsers.Contains(EffectiveUser))
	{
		return INDEX_NONE;
	}

	return FGenericPlatformMisc::GetUserIndexForPlatformUser(EffectiveUser);
}

void UKartSaveSubsystem::RequestLoadPrimaryProfile()
{
	RequestLoadProfile(ResolvePrimaryPlatformUserId(), DefaultProfileSlotName);
}

void UKartSaveSubsystem::RequestSavePrimaryProfile()
{
	RequestSaveProfile(ResolvePrimaryPlatformUserId(), DefaultProfileSlotName);
}

void UKartSaveSubsystem::RequestLoadProfile(FPlatformUserId PlatformUserId, const FString& SlotName)
{
	const FString CleanSlot = SanitizeSlotName(SlotName);
	const FPlatformUserId EffectiveUser = PlatformUserId.IsValid() ? PlatformUserId : ResolvePrimaryPlatformUserId();
	LastRequestedUserId = EffectiveUser;

	const int32 UserIndex = ResolveUserIndex(EffectiveUser);
	if (UserIndex == INDEX_NONE)
	{
		UE_LOG(LogKartPlatform, Log, TEXT("SaveSubsystem: Guest/invalid user for load on slot '%s'; using in-memory profile."), *CleanSlot);
		EnsureSaveGameObject();
		OnLoadCompleted.Broadcast(CleanSlot, true);
		return;
	}

	FPendingSaveOp Op;
	Op.Type = ESaveOpType::Load;
	Op.SlotName = CleanSlot;
	Op.PlatformUserId = EffectiveUser;
	Op.UserIndex = UserIndex;
	EnqueueOperation(Op);
}

void UKartSaveSubsystem::RequestSaveProfile(FPlatformUserId PlatformUserId, const FString& SlotName)
{
	const FString CleanSlot = SanitizeSlotName(SlotName);
	const FPlatformUserId EffectiveUser = PlatformUserId.IsValid() ? PlatformUserId : ResolvePrimaryPlatformUserId();
	LastRequestedUserId = EffectiveUser;

	EnsureSaveGameObject();

	const int32 UserIndex = ResolveUserIndex(EffectiveUser);
	if (UserIndex == INDEX_NONE || bStorageUnavailable)
	{
		UE_LOG(LogKartPlatform, Log, TEXT("SaveSubsystem: Skipping persistent save for slot '%s' (guest or storage unavailable); keeping in-memory state."), *CleanSlot);
		bHasDirtyData = false;
		OnSaveCompleted.Broadcast(CleanSlot, false);
		return;
	}

	FPendingSaveOp Op;
	Op.Type = ESaveOpType::Save;
	Op.SlotName = CleanSlot;
	Op.PlatformUserId = EffectiveUser;
	Op.UserIndex = UserIndex;
	EnqueueOperation(Op);
}

void UKartSaveSubsystem::EnqueueOperation(const FPendingSaveOp& Op)
{
	TArray<FPendingSaveOp>& Queue = SlotQueues.FindOrAdd(Op.SlotName);

	// Coalesce consecutive pending saves for the same slot and user to avoid redundant Connected Storage writes.
	if (Op.Type == ESaveOpType::Save && Queue.Num() > 0 && Queue.Last().Type == ESaveOpType::Save && Queue.Last().UserIndex == Op.UserIndex)
	{
		Queue.Last() = Op;
	}
	else
	{
		Queue.Add(Op);
	}

	PumpSlotQueue(Op.SlotName);
}

void UKartSaveSubsystem::PumpSlotQueue(const FString& SlotName)
{
	if (InFlightSlots.Contains(SlotName))
	{
		return;
	}

	TArray<FPendingSaveOp>* QueuePtr = SlotQueues.Find(SlotName);
	if (!QueuePtr || QueuePtr->Num() == 0)
	{
		return;
	}

	const FPendingSaveOp Op = (*QueuePtr)[0];
	QueuePtr->RemoveAt(0);
	InFlightSlots.Add(SlotName);

	if (Op.Type == ESaveOpType::Load)
	{
		FAsyncLoadGameFromSlotDelegate LoadDelegate;
		LoadDelegate.BindUObject(this, &UKartSaveSubsystem::HandleAsyncLoadFinished);
		UGameplayStatics::AsyncLoadGameFromSlot(Op.SlotName, Op.UserIndex, LoadDelegate);
	}
	else
	{
		UKartSaveGame* SaveObj = EnsureSaveGameObject();
		FAsyncSaveGameToSlotDelegate SaveDelegate;
		SaveDelegate.BindUObject(this, &UKartSaveSubsystem::HandleAsyncSaveFinished);
		UGameplayStatics::AsyncSaveGameToSlot(SaveObj, Op.SlotName, Op.UserIndex, SaveDelegate);
	}
}

void UKartSaveSubsystem::HandleAsyncSaveFinished(const FString& SlotName, const int32 UserIndex, bool bSuccess)
{
	InFlightSlots.Remove(SlotName);

	if (bSuccess)
	{
		bHasDirtyData = false;
		bStorageUnavailable = false;
		UE_LOG(LogKartPlatform, Log, TEXT("SaveSubsystem: Async save succeeded for slot '%s' (UserIndex=%d)."), *SlotName, UserIndex);
	}
	else
	{
		UE_LOG(LogKartPlatform, Warning, TEXT("SaveSubsystem: Async save failed for slot '%s' (UserIndex=%d); falling back to in-memory session."), *SlotName, UserIndex);
	}

	OnSaveCompleted.Broadcast(SlotName, bSuccess);
	PumpSlotQueue(SlotName);
}

void UKartSaveSubsystem::HandleAsyncLoadFinished(const FString& SlotName, const int32 UserIndex, USaveGame* LoadedGame)
{
	InFlightSlots.Remove(SlotName);

	bool bSuccess = false;
	if (UKartSaveGame* KartSave = Cast<UKartSaveGame>(LoadedGame))
	{
		ActiveSaveGame = KartSave;
		bHasDirtyData = false;
		bStorageUnavailable = false;
		bSuccess = true;
		UE_LOG(LogKartPlatform, Log, TEXT("SaveSubsystem: Async load succeeded for slot '%s' (UserIndex=%d)."), *SlotName, UserIndex);
	}
	else
	{
		EnsureSaveGameObject();
		UE_LOG(LogKartPlatform, Log, TEXT("SaveSubsystem: No existing save in slot '%s' (UserIndex=%d); initialized fresh profile."), *SlotName, UserIndex);
	}

	OnLoadCompleted.Broadcast(SlotName, bSuccess);
	PumpSlotQueue(SlotName);
}

void UKartSaveSubsystem::FlushPendingSaves()
{
	// Never issue a synchronous write on a slot that already has an in-flight async operation.
	// For any queued save (or dirty profile) on an idle slot, flush synchronously before PLM suspend.
	UKartSaveGame* SaveObj = EnsureSaveGameObject();

	TArray<FString> SlotsToFlush;
	for (TPair<FString, TArray<FPendingSaveOp>>& Pair : SlotQueues)
	{
		const FString& SlotName = Pair.Key;
		if (InFlightSlots.Contains(SlotName))
		{
			UE_LOG(LogKartPlatform, Log, TEXT("SaveSubsystem: Slot '%s' has an in-flight async op during flush; deferring to async completion."), *SlotName);
			continue;
		}

		int32 SaveUserIndex = INDEX_NONE;
		for (const FPendingSaveOp& Op : Pair.Value)
		{
			if (Op.Type == ESaveOpType::Save && Op.UserIndex != INDEX_NONE)
			{
				SaveUserIndex = Op.UserIndex;
			}
		}

		// Drop queued operations for this idle slot since we are flushing the latest state now.
		Pair.Value.Empty();

		if (SaveUserIndex != INDEX_NONE && !bStorageUnavailable)
		{
			const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveObj, SlotName, SaveUserIndex);
			UE_LOG(LogKartPlatform, Log, TEXT("SaveSubsystem: Flushed slot '%s' (UserIndex=%d) -> %s."), *SlotName, SaveUserIndex, bSaved ? TEXT("OK") : TEXT("FAILED"));
			if (bSaved)
			{
				bHasDirtyData = false;
			}
			SlotsToFlush.Add(SlotName);
		}
	}

	// If data is still dirty and the default profile slot is idle and wasn't already flushed, flush it now.
	if (bHasDirtyData && !bStorageUnavailable && !InFlightSlots.Contains(DefaultProfileSlotName) && !SlotsToFlush.Contains(DefaultProfileSlotName))
	{
		const int32 UserIndex = ResolveUserIndex(LastRequestedUserId);
		if (UserIndex != INDEX_NONE)
		{
			const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveObj, DefaultProfileSlotName, UserIndex);
			UE_LOG(LogKartPlatform, Log, TEXT("SaveSubsystem: Flushed dirty default profile (UserIndex=%d) -> %s."), UserIndex, bSaved ? TEXT("OK") : TEXT("FAILED"));
			if (bSaved)
			{
				bHasDirtyData = false;
			}
		}
	}
}

bool UKartSaveSubsystem::RecordLapTime(EKartTrackId TrackId, float LapTimeSeconds)
{
	if (TrackId == EKartTrackId::None || LapTimeSeconds <= 0.f)
	{
		return false;
	}

	UKartSaveGame* SaveObj = EnsureSaveGameObject();
	const float* Existing = SaveObj->BestLapTimes.Find(TrackId);
	if (!Existing || *Existing <= 0.f || LapTimeSeconds < *Existing)
	{
		SaveObj->BestLapTimes.Add(TrackId, LapTimeSeconds);
		bHasDirtyData = true;
		return true;
	}
	return false;
}

bool UKartSaveSubsystem::RecordRaceTime(EKartTrackId TrackId, float RaceTimeSeconds)
{
	if (TrackId == EKartTrackId::None || RaceTimeSeconds <= 0.f)
	{
		return false;
	}

	UKartSaveGame* SaveObj = EnsureSaveGameObject();
	const float* Existing = SaveObj->BestRaceTimes.Find(TrackId);
	if (!Existing || *Existing <= 0.f || RaceTimeSeconds < *Existing)
	{
		SaveObj->BestRaceTimes.Add(TrackId, RaceTimeSeconds);
		bHasDirtyData = true;
		return true;
	}
	return false;
}

float UKartSaveSubsystem::GetBestLapTime(EKartTrackId TrackId) const
{
	if (!ActiveSaveGame)
	{
		return 0.f;
	}
	const float* Found = ActiveSaveGame->BestLapTimes.Find(TrackId);
	return Found ? *Found : 0.f;
}

float UKartSaveSubsystem::GetBestRaceTime(EKartTrackId TrackId) const
{
	if (!ActiveSaveGame)
	{
		return 0.f;
	}
	const float* Found = ActiveSaveGame->BestRaceTimes.Find(TrackId);
	return Found ? *Found : 0.f;
}

bool UKartSaveSubsystem::IsCupUnlocked(FName CupId) const
{
	return ActiveSaveGame ? ActiveSaveGame->UnlockedCups.Contains(CupId) : false;
}

void UKartSaveSubsystem::UnlockCup(FName CupId)
{
	if (CupId.IsNone())
	{
		return;
	}

	UKartSaveGame* SaveObj = EnsureSaveGameObject();
	if (!SaveObj->UnlockedCups.Contains(CupId))
	{
		SaveObj->UnlockedCups.Add(CupId);
		bHasDirtyData = true;
	}
}

bool UKartSaveSubsystem::IsSlotBusy(const FString& SlotName) const
{
	const FString CleanSlot = SanitizeSlotName(SlotName);
	if (InFlightSlots.Contains(CleanSlot))
	{
		return true;
	}
	const TArray<FPendingSaveOp>* QueuePtr = SlotQueues.Find(CleanSlot);
	return QueuePtr && QueuePtr->Num() > 0;
}
