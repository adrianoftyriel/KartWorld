// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "KartTypes.h"
#include "KartGameState.generated.h"

class AKartPawn;
class ASplineTrackManager;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKartRaceStateChanged, EKartRaceState, NewState, EKartRaceState, OldState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartCountdownTick, int32, Value);

/**
 * Local race state authority (no networking/replication; KartWorld is local 1..4P split-screen).
 * Tracks race phase, countdown ticks, registered karts, and live standings mirrored from ASplineTrackManager.
 */
UCLASS()
class KARTWORLD_API AKartGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AKartGameState();

	// ---- AActor ----
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// =========================== Race State ===========================
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	EKartRaceState GetKartRaceState() const { return RaceState; }

	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void SetKartRaceState(EKartRaceState NewState);

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	int32 GetNumRacers() const;

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	int32 GetTotalLaps() const;

	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void SetTotalLaps(int32 InTotalLaps);

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	float GetRaceTime() const;

	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void SetRaceTime(float InRaceTime);

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	int32 GetCountdownValue() const { return CountdownValue; }

	/** Sets countdown value (3, 2, 1, 0 = GO) and broadcasts OnCountdownTick. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void SetCountdownValue(int32 InValue);

	// =========================== Standings & Roster ===========================
	/** 1-based place query (1 = leader). Returns nullptr if out of range. */
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	AKartPawn* GetPawnAtPlace(int32 Place) const;

	/** Returns 1-based race place for Pawn, or 0 if not found. */
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	int32 GetPlaceOf(const AKartPawn* Pawn) const;

	/** Fills Out with active karts ordered from 1st place to last place. */
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	void GetRacersByPlace(TArray<AKartPawn*>& Out) const;

	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void RegisterKart(AKartPawn* Pawn);

	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void UnregisterKart(AKartPawn* Pawn);

	const TArray<AKartPawn*>& GetAllKarts() const { return RegisteredKartsRaw; }

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	EKartSplitScreenMode GetSplitScreenMode() const;

	/** Binds to a track manager for live standings updates (auto-called in BeginPlay). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void BindToTrackManager(ASplineTrackManager* InTrackManager);

	// =========================== Delegates ===========================
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartRaceStateChanged OnRaceStateChanged;

	/** Broadcast with 3, 2, 1, 0 (GO!). */
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartCountdownTick OnCountdownTick;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSimpleEvent OnStandingsUpdated;

protected:
	void UnbindFromTrackManager();
	void PruneInvalidKarts();

	UFUNCTION()
	void HandleTrackStandingsChanged();

	UPROPERTY(Transient)
	EKartRaceState RaceState = EKartRaceState::Lobby;

	UPROPERTY(Transient)
	int32 TotalLaps = 3;

	UPROPERTY(Transient)
	int32 CountdownValue = 3;

	UPROPERTY(Transient)
	float FallbackRaceTime = 0.f;

	/** GC-tracked registered karts. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AKartPawn>> RegisteredKarts;

	/** Synchronized raw pointer mirror for zero-copy GetAllKarts() contract return. */
	TArray<AKartPawn*> RegisteredKartsRaw;

	UPROPERTY(Transient)
	TWeakObjectPtr<ASplineTrackManager> TrackManager;
};
