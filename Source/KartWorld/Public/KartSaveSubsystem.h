// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KartTypes.h"
#include "KartSaveSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKartSaveOperationCompleted, const FString&, SlotName, bool, bSuccess);

/**
 * Persistent save payload stored per Xbox profile (Connected Storage via XGameSave on XSX,
 * local .sav file on Win64/Linux).
 */
UCLASS(BlueprintType)
class KARTWORLD_API UKartSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UKartSaveGame();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save")
	int32 SaveVersion = 1;

	/** Best single-lap time in seconds per track. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Records")
	TMap<EKartTrackId, float> BestLapTimes;

	/** Best total race time in seconds per track. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Records")
	TMap<EKartTrackId, float> BestRaceTimes;

	/** Unlocked Grand Prix cup identifiers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Progression")
	TArray<FName> UnlockedCups;

	/** Audio / accessibility / gameplay settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MasterVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MusicVolume = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SFXVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Settings")
	bool bRumbleEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Settings")
	bool bAutoAccelerate = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Settings")
	EKartAIDifficulty PreferredDifficulty = EKartAIDifficulty::Normal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save|Profile")
	FKartRacerLoadout LastLoadout;
};

/**
 * Xbox Connected Storage / local save abstraction.
 *
 * - Always resolves UserIndex from FPlatformUserId via FGenericPlatformMisc::GetUserIndexForPlatformUser
 *   (never hardcodes user index 0).
 * - Uses a serialized per-slot async queue via UGameplayStatics::AsyncSaveGameToSlot / AsyncLoadGameFromSlot
 *   so overlapping save/load requests on the same slot never collide.
 * - Provides FlushPendingSaves() for GDKX PLM Suspend (ApplicationWillEnterBackgroundDelegate).
 * - Gracefully falls back to in-memory session storage for local guests or declined/offline storage.
 */
UCLASS()
class KARTWORLD_API UKartSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static const FString DefaultProfileSlotName;
	static const FString TimeTrialsSlotName;

	// ---- USubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// =========================== Async Queue API ===========================
	/** Queues an async load for the given platform user (or primary user if invalid). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	void RequestLoadProfile(FPlatformUserId PlatformUserId, const FString& SlotName = TEXT("KartWorld_Profile"));

	/** Queues an async save of the active profile for the given platform user (or primary user if invalid). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	void RequestSaveProfile(FPlatformUserId PlatformUserId, const FString& SlotName = TEXT("KartWorld_Profile"));

	/** Convenience overload using the primary local player's platform user ID. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	void RequestLoadPrimaryProfile();

	/** Convenience overload using the primary local player's platform user ID. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	void RequestSavePrimaryProfile();

	/**
	 * Immediately flushes pending save operations for PLM Suspend (ApplicationWillEnterBackgroundDelegate).
	 * Only writes synchronously to slots that do not currently have an in-flight async operation.
	 */
	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	void FlushPendingSaves();

	// =========================== Data Access ===========================
	/** Returns the active in-memory save game object (creating a default one if not yet loaded). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	UKartSaveGame* GetSaveGame();

	UFUNCTION(BlueprintPure, Category = "Kart|Save")
	const UKartSaveGame* GetSaveGameReadOnly() const { return ActiveSaveGame; }

	/** Records a completed lap time. Returns true if it beats the stored best lap for the track. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	bool RecordLapTime(EKartTrackId TrackId, float LapTimeSeconds);

	/** Records a completed total race time. Returns true if it beats the stored best race time for the track. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	bool RecordRaceTime(EKartTrackId TrackId, float RaceTimeSeconds);

	/** Returns stored best lap time in seconds, or 0.0 if none recorded. */
	UFUNCTION(BlueprintPure, Category = "Kart|Save")
	float GetBestLapTime(EKartTrackId TrackId) const;

	/** Returns stored best total race time in seconds, or 0.0 if none recorded. */
	UFUNCTION(BlueprintPure, Category = "Kart|Save")
	float GetBestRaceTime(EKartTrackId TrackId) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Save")
	bool IsCupUnlocked(FName CupId) const;

	UFUNCTION(BlueprintCallable, Category = "Kart|Save")
	void UnlockCup(FName CupId);

	UFUNCTION(BlueprintPure, Category = "Kart|Save")
	bool HasUnsavedChanges() const { return bHasDirtyData; }

	UFUNCTION(BlueprintPure, Category = "Kart|Save")
	bool IsSlotBusy(const FString& SlotName) const;

	// =========================== Guest / User Helpers ===========================
	void SetUserIsGuest(FPlatformUserId PlatformUserId, bool bIsGuest);
	bool IsUserGuest(FPlatformUserId PlatformUserId) const;

	/** Resolves the platform user index from a PlatformUserId. Returns INDEX_NONE for guests/invalid users. */
	int32 ResolveUserIndex(FPlatformUserId PlatformUserId) const;

	/** Resolves the primary local player's PlatformUserId via GameInstance or IPlatformInputDeviceMapper. */
	FPlatformUserId ResolvePrimaryPlatformUserId() const;

	// =========================== Delegates ===========================
	UPROPERTY(BlueprintAssignable, Category = "Kart|Save|Events")
	FKartSaveOperationCompleted OnSaveCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Save|Events")
	FKartSaveOperationCompleted OnLoadCompleted;

protected:
	enum class ESaveOpType : uint8
	{
		Load,
		Save
	};

	struct FPendingSaveOp
	{
		ESaveOpType Type = ESaveOpType::Save;
		FString SlotName;
		FPlatformUserId PlatformUserId = PLATFORMUSERID_NONE;
		int32 UserIndex = INDEX_NONE;
	};

	UKartSaveGame* EnsureSaveGameObject();
	FString SanitizeSlotName(const FString& InSlotName) const;
	void EnqueueOperation(const FPendingSaveOp& Op);
	void PumpSlotQueue(const FString& SlotName);

	void HandleAsyncSaveFinished(const FString& SlotName, const int32 UserIndex, bool bSuccess);
	void HandleAsyncLoadFinished(const FString& SlotName, const int32 UserIndex, USaveGame* LoadedGame);

	UPROPERTY(Transient)
	TObjectPtr<UKartSaveGame> ActiveSaveGame;

	/** Per-slot FIFO queue ensuring strictly serialized async operations per container/slot. */
	TMap<FString, TArray<FPendingSaveOp>> SlotQueues;

	/** Slots currently executing an async save/load call. */
	TSet<FString> InFlightSlots;

	/** Platform users flagged as local guests (in-memory only; never written to Connected Storage). */
	TSet<FPlatformUserId> GuestUsers;

	bool bHasDirtyData = false;
	bool bStorageUnavailable = false;
	FPlatformUserId LastRequestedUserId = PLATFORMUSERID_NONE;
};
