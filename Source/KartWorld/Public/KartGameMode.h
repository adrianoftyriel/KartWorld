// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "KartTypes.h"
#include "KartGameMode.generated.h"

class AKartAIController;
class AKartPawn;
class ASplineTrackManager;

/**
 * Local race game mode orchestrating:
 *  - Spawning 1..4 local human karts (from UKartGameInstance) + filling remaining grid slots
 *    up to NumRacers (default 8) with AI karts possessed by AKartAIController.
 *  - Placing all karts on ASplineTrackManager::GetStartGridTransform(Slot), applying loadouts
 *    and AI difficulty.
 *  - Driving the race state machine: Intro -> Countdown (3, 2, 1, 0=GO at 1s intervals) ->
 *    Racing -> Finished -> Podium.
 *  - Locking driving input until GO and invoking KartMovement->NotifyRaceStart() on GO.
 *  - Clean RestartRace() and ReturnToMenu() transitions.
 */
UCLASS()
class KARTWORLD_API AKartGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AKartGameMode();

	// ---- AGameModeBase / AActor ----
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// =========================== Spawn & Flow Config ===========================
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Spawn")
	TSubclassOf<AKartPawn> KartPawnClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Spawn")
	TSubclassOf<AKartAIController> AIControllerClass;

	/** Seconds spent in Intro camera fly-in before Countdown starts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Flow", meta = (ClampMin = "0.0"))
	float IntroDuration = 2.0f;

	/** Starting countdown integer (3 -> 2 -> 1 -> 0=GO). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Flow", meta = (ClampMin = "1", ClampMax = "5"))
	int32 CountdownStartValue = 3;

	/** Seconds between countdown ticks (default 1.0 s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Flow", meta = (ClampMin = "0.25"))
	float CountdownStepSeconds = 1.0f;

	/** Delay after all humans finish before transitioning Finished -> Podium. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kart|Flow", meta = (ClampMin = "0.5"))
	float FinishedToPodiumDelay = 4.0f;

	// =========================== Race Control ===========================
	/** Resets every kart back onto the starting grid and restarts Intro -> Countdown -> Racing. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Flow")
	void RestartRace();

	/** Flushes saves, unpauses, and opens the configured Main Menu map. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Flow")
	void ReturnToMenu();

	/** Returns all karts spawned for the current race (humans first, then AI). */
	const TArray<TObjectPtr<AKartPawn>>& GetSpawnedKarts() const { return SpawnedKarts; }

protected:
	void InitializeRace();
	void SpawnStartingGrid(int32 NumHumans, int32 TotalRacers, EKartAIDifficulty Difficulty);
	FTransform GetGridTransformForSlot(int32 GridSlot) const;
	FKartRacerLoadout BuildAILoadout(int32 AISlotIndex) const;

	void BeginIntro();
	void BeginCountdown();
	void AdvanceCountdown();
	void BeginRacing();
	void BeginFinished();
	void EnterPodium();

	void BindTrackManagerDelegates();
	void UnbindTrackManagerDelegates();

	UFUNCTION()
	void HandleRacerFinished(AKartPawn* Pawn, int32 Place, float TotalTime);
	UFUNCTION()
	void HandleAllHumansFinished();
	UFUNCTION()
	void HandleRaceFinished();

	UPROPERTY(Transient)
	TArray<TObjectPtr<AKartPawn>> SpawnedKarts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AKartAIController>> SpawnedAIControllers;

	UPROPERTY(Transient)
	TWeakObjectPtr<ASplineTrackManager> TrackManager;

	FTimerHandle IntroTimerHandle;
	FTimerHandle CountdownTimerHandle;
	FTimerHandle PodiumTimerHandle;

	int32 CurrentCountdownValue = 3;
};
