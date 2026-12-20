// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "KartTypes.h"
#include "KartAIController.generated.h"

class AKartPawn;
class ASplineTrackManager;
class AKartGameState;

/**
 * Arcade kart AI controller driving an AKartPawn along the level's ASplineTrackManager.
 *
 * Features:
 *  - Speed-scaled look-ahead navigation along ASplineTrackManager::RacingLine
 *  - Proportional steering controller with difficulty-scaled imprecision
 *  - Curvature look-ahead speed modulation and automatic drift-boost charging/release
 *  - Overtake lateral avoidance around nearby karts
 *  - Track hazard avoidance scanning nearby AKartItemActorBase actors
 *  - Smart forward/backward item usage heuristics via AKartPawn::UseItem()
 *  - Smooth rubber-banding via UKartMovementComponent::SetExternalSpeedMultiplier()
 *  - Post-finish autopilot mode
 */
UCLASS(Blueprintable)
class KARTWORLD_API AKartAIController : public AAIController
{
	GENERATED_BODY()

public:
	AKartAIController();

	// ---- AController / AActor ----
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void Tick(float DeltaSeconds) override;

	// =========================== Public API ===========================

	UFUNCTION(BlueprintCallable, Category = "Kart|AI")
	void SetDifficulty(EKartAIDifficulty InDifficulty);

	UFUNCTION(BlueprintPure, Category = "Kart|AI")
	EKartAIDifficulty GetDifficulty() const { return Difficulty; }

	/** Enables clean cruise-only driving (used after crossing the finish line). */
	UFUNCTION(BlueprintCallable, Category = "Kart|AI")
	void SetAutopilot(bool bEnable);

	UFUNCTION(BlueprintPure, Category = "Kart|AI")
	bool IsAutopilot() const { return bAutopilot; }

	/** Preferred lateral offset from the spline centreline (cm, + right / - left). */
	UFUNCTION(BlueprintCallable, Category = "Kart|AI")
	void SetRacingLineOffset(float OffsetCm);

	UFUNCTION(BlueprintPure, Category = "Kart|AI")
	float GetRacingLineOffset() const { return BaseRacingLineOffset; }

	// =========================== Tuning ===========================

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|AI")
	EKartAIDifficulty Difficulty = EKartAIDifficulty::Normal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|AI", meta = (ClampMin = "200.0"))
	float MinLookAheadDistance = 550.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|AI", meta = (ClampMin = "400.0"))
	float MaxLookAheadDistance = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|AI", meta = (ClampMin = "0.1"))
	float LookAheadSpeedFactor = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|AI", meta = (ClampMin = "200.0"))
	float HazardScanRadius = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|AI", meta = (ClampMin = "0.02"))
	float HazardScanInterval = 0.10f;

protected:
	struct FAIDifficultyProfile
	{
		float BaseSpeedMultiplier = 0.98f;
		float RubberBandMin = 0.90f;
		float RubberBandMax = 1.06f;
		float SteeringNoiseAmp = 0.04f;
		float DriftSkill = 0.65f;
		EKartDriftTier TargetDriftTier = EKartDriftTier::Tier2;
		float ItemReactionDelay = 1.1f;
		float HazardAvoidWeight = 0.80f;
	};

	FAIDifficultyProfile GetDifficultyProfile() const;

	void UpdateAvoidanceOffsets(
		AKartPawn* Kart,
		const ASplineTrackManager* Track,
		const AKartGameState* GameState,
		float CurrentDist,
		float DeltaSeconds);

	void UpdateHazardScan(AKartPawn* Kart);

	void UpdateItemUsage(
		AKartPawn* Kart,
		const AKartGameState* GameState,
		float UpcomingCurvatureDeg,
		float DeltaSeconds);

	void UpdateRubberBanding(
		AKartPawn* Kart,
		const ASplineTrackManager* Track,
		float DeltaSeconds);

	void EvaluateTurnCurvature(
		const ASplineTrackManager* Track,
		float CurrentDist,
		float& OutCurvatureDeg,
		float& OutTurnSign) const;

	UPROPERTY(Transient)
	TWeakObjectPtr<AKartPawn> ControlledKart;

	UPROPERTY(Transient)
	bool bAutopilot = false;

	UPROPERTY(Transient)
	float BaseRacingLineOffset = 0.f;

	float CurrentLateralOffset = 0.f;
	float OvertakeOffset = 0.f;
	float HazardAvoidOffset = 0.f;
	float HazardScanTimer = 0.f;
	bool bThreatCloseBehind = false;

	bool bWantDrift = false;
	float DriftCooldown = 0.f;

	float ItemHoldTimer = 0.f;
	float ItemUseCooldown = 0.f;

	float StuckTimer = 0.f;
	float UnstickReverseTimer = 0.f;
	float UnstickSteerSign = 1.f;

	float CurrentSpeedMultiplier = 1.f;
	float NoisePhase = 0.f;
	FRandomStream RandomStream;
};
