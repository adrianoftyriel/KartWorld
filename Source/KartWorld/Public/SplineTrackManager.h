// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KartTypes.h"
#include "SplineTrackManager.generated.h"

class USplineComponent;
class AKartPawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FKartLapCompleted, AKartPawn*, Pawn, int32, CompletedLap, float, LapTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FKartRacerFinished, AKartPawn*, Pawn, int32, Place, float, TotalTime);

/**
 * Defines a legal shortcut window along the closed-loop racing spline.
 * Forward progress jumps larger than MaxLegalStepDistance are permitted when
 * transitioning between EntryDistance and ExitDistance.
 */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartShortcutWindow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	float EntryDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	float ExitDistance = 0.f;
};

/**
 * Per-level spline racing line, checkpoint/lap progression, standings sorter,
 * wrong-way & fall/stuck respawn manager, and minimap projector.
 *
 * One instance per racing level; lookup via ASplineTrackManager::Get(WorldContext).
 */
UCLASS(Blueprintable)
class KARTWORLD_API ASplineTrackManager : public AActor
{
	GENERATED_BODY()

public:
	ASplineTrackManager();

	// ---- AActor ----
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Returns the first ASplineTrackManager in the given world (per-world weak cache with TActorIterator fallback). */
	UFUNCTION(BlueprintPure, Category = "Kart|Track", meta = (WorldContext = "WorldContext"))
	static ASplineTrackManager* Get(const UObject* WorldContext);

	// =========================== Track Configuration ===========================

	/** Closed-loop spline defining the track centreline and forward direction. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Track")
	TObjectPtr<USplineComponent> RacingLine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track", meta = (ClampMin = "1"))
	int32 NumLaps = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track", meta = (ClampMin = "200.0"))
	float TrackWidth = 1400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track", meta = (ClampMin = "100.0"))
	float CheckpointSpacing = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	EKartTrackId TrackId = EKartTrackId::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FKartShortcutWindow> ShortcutWindows;

	/** Maximum forward progress jump (cm) accepted in a single tick outside a shortcut window. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|Rules", meta = (ClampMin = "500.0"))
	float MaxLegalStepDistance = 4000.f;

	/** Seconds driving backwards (velocity dot tangent < -0.3) before bWrongWay activates. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|Rules", meta = (ClampMin = "0.2"))
	float WrongWayThresholdSeconds = 1.5f;

	/** Auto-respawn if kart Z drops more than this distance below nearest spline Z. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|Rules", meta = (ClampMin = "500.0"))
	float FallRespawnZOffset = 5000.f;

	/** Seconds a kart may remain stuck before auto-respawning at its last checkpoint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|Rules", meta = (ClampMin = "1.0"))
	float StuckRespawnSeconds = 4.0f;

	/** Seconds after all human racers finish before OnRaceFinished fires automatically. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|Rules", meta = (ClampMin = "1.0"))
	float PostHumanFinishTimeout = 30.0f;

	/** Start grid spacing behind distance 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|StartGrid", meta = (ClampMin = "100.0"))
	float GridStartOffset = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|StartGrid", meta = (ClampMin = "150.0"))
	float GridRowSpacing = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|StartGrid", meta = (ClampMin = "0.0"))
	float GridStaggerOffset = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|StartGrid", meta = (ClampMin = "50.0"))
	float GridColumnOffset = 220.f;

	/** Extra Z lift (cm) when placing karts on start grid or respawn points. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|StartGrid")
	float SpawnHeightOffset = 65.f;

	/** Fractional padding added around spline XY bounds for minimap projection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track|Minimap", meta = (ClampMin = "0.0", ClampMax = "0.4"))
	float MinimapMarginFraction = 0.08f;

	// =========================== Race Management API ===========================

	UFUNCTION(BlueprintCallable, Category = "Kart|Track")
	void RegisterRacer(AKartPawn* Pawn, int32 RacerIndex, int32 LocalPlayerIndex, bool bHuman);

	UFUNCTION(BlueprintCallable, Category = "Kart|Track")
	void UnregisterRacer(AKartPawn* Pawn);

	UFUNCTION(BlueprintCallable, Category = "Kart|Track")
	void StartRace();

	UFUNCTION(BlueprintCallable, Category = "Kart|Track")
	void ResetRace();

	// =========================== Queries ===========================

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	const TArray<FKartRacerState>& GetStandings() const { return Standings; }

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	bool GetRacerState(const AKartPawn* Pawn, FKartRacerState& Out) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	float GetTrackLength() const { return CachedTrackLength; }

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	int32 GetNumLaps() const { return NumLaps; }

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	float GetRaceTime() const { return RaceTime; }

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	bool IsRaceRunning() const { return bRaceRunning; }

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	FTransform GetTransformAtDistance(float Distance) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	float GetClosestDistance(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	float GetTrackWidthAtDistance(float Distance) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	FVector GetRightVectorAtDistance(float Distance) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	FTransform GetStartGridTransform(int32 GridSlot) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	FTransform GetRespawnTransform(const AKartPawn* Pawn) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	FVector2D GetMinimapPosition(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Kart|Track")
	void GetMinimapBlips(TArray<FKartMinimapBlip>& Out) const;

	// =========================== Delegates ===========================

	UPROPERTY(BlueprintAssignable, Category = "Kart|Track|Events")
	FKartLapCompleted OnLapCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Track|Events")
	FKartRacerFinished OnRacerFinished;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Track|Events")
	FKartSimpleEvent OnStandingsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Track|Events")
	FKartSimpleEvent OnAllHumansFinished;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Track|Events")
	FKartSimpleEvent OnRaceFinished;

protected:
	struct FRacerRuntime
	{
		TWeakObjectPtr<AKartPawn> Pawn;
		int32 CompletedLaps = 0;
		int32 WrapCounter = 0;
		bool bStartedBehindLine = false;
		bool bHasValidCheckpointTransform = false;
		float PrevSplineDistance = 0.f;
		float WrongWayTimer = 0.f;
		float StuckTimer = 0.f;
		float RespawnCooldown = 0.f;
	};

	void RebuildTrackCache();
	float WrapDistance(float Distance) const;
	float ComputeSignedDelta(float FromDist, float ToDist) const;
	bool IsShortcutJump(float FromDist, float ToDist) const;
	bool IsDistanceInsideRange(float Distance, float StartDist, float EndDist, float Tolerance) const;
	bool DidCrossForward(float PrevDist, float NewDist, float TargetDist, float SignedDelta) const;
	FRacerRuntime* FindRuntime(const AKartPawn* Pawn);
	const FRacerRuntime* FindRuntime(const AKartPawn* Pawn) const;
	void InitializeRacerTracking(FKartRacerState& State, FRacerRuntime& Runtime, AKartPawn* Pawn);
	void UpdateRacerProgress(
		FKartRacerState& State,
		FRacerRuntime& Runtime,
		float DeltaSeconds,
		TArray<TWeakObjectPtr<AKartPawn>>& OutNewlyFinished);
	void SortAndPushStandings(bool bForceBroadcast = false);
	void CheckRaceCompletion(float DeltaSeconds);

	UPROPERTY(Transient)
	TArray<FKartRacerState> Standings;

	TArray<FRacerRuntime> RacerRuntimes;

	TArray<float> CheckpointDistances;

	float CachedTrackLength = 0.f;
	FVector2D MinimapBoundsMin = FVector2D::ZeroVector;
	float MinimapBoundsSize = 1000.f;

	float RaceTime = 0.f;
	bool bRaceRunning = false;
	bool bAllHumansFinishedBroadcast = false;
	bool bRaceFinishedBroadcast = false;
	float TimeSinceAllHumansFinished = 0.f;

	static TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<ASplineTrackManager>> WorldManagerCache;
};
