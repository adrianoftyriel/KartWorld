// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KartTrackActors.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;
class AKartPawn;

/**
 * Track boost panel actor. Overlapping karts receive a BoostPanel speed burst
 * subject to a short per-kart cooldown.
 */
UCLASS(Blueprintable)
class KARTWORLD_API AKartBoostPad : public AActor
{
	GENERATED_BODY()

public:
	AKartBoostPad();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BoostPad")
	TObjectPtr<UBoxComponent> TriggerBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BoostPad")
	TObjectPtr<UStaticMeshComponent> PadMesh;

	/** If > 0, overrides KartMovement->Tuning.BoostPanelDuration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BoostPad", meta = (ClampMin = "0.0"))
	float BoostDurationOverride = 0.f;

	/** If > 0, overrides KartMovement->Tuning.BoostSpeedMultiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BoostPad", meta = (ClampMin = "0.0"))
	float SpeedMultiplierOverride = 0.f;

	/** Minimum seconds before the same kart can re-trigger this pad. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BoostPad", meta = (ClampMin = "0.0"))
	float PerKartCooldown = 0.75f;

	/** Blueprint hook for pad VFX/SFX when triggered. */
	UFUNCTION(BlueprintImplementableEvent, Category = "BoostPad")
	void OnKartBoosted(AKartPawn* Kart);

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlapBegin(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	TMap<TWeakObjectPtr<AKartPawn>, double> LastTriggerTimes;
};

/**
 * Out-of-bounds / hazard kill volume that returns overlapping karts to their
 * last valid checkpoint on the level's ASplineTrackManager.
 */
UCLASS(Blueprintable)
class KARTWORLD_API AKartRespawnVolume : public AActor
{
	GENERATED_BODY()

public:
	AKartRespawnVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RespawnVolume")
	TObjectPtr<UBoxComponent> TriggerBox;

	/** Minimum seconds before the same kart can re-trigger this volume. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RespawnVolume", meta = (ClampMin = "0.0"))
	float PerKartCooldown = 1.0f;

	/** Blueprint hook for splash / lakitu VFX/SFX when triggered. */
	UFUNCTION(BlueprintImplementableEvent, Category = "RespawnVolume")
	void OnKartRespawned(AKartPawn* Kart);

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlapBegin(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	TMap<TWeakObjectPtr<AKartPawn>, double> LastRespawnTimes;
};
