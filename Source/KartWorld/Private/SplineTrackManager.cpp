// Copyright KartWorld Studio. All Rights Reserved.

#include "SplineTrackManager.h"

#include "Components/SplineComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "KartMovementComponent.h"
#include "KartPawn.h"
#include "KartWorld.h"

TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<ASplineTrackManager>> ASplineTrackManager::WorldManagerCache;

ASplineTrackManager::ASplineTrackManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	RacingLine = CreateDefaultSubobject<USplineComponent>(TEXT("RacingLine"));
	RootComponent = RacingLine;
	RacingLine->SetClosedLoop(true);
}

void ASplineTrackManager::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (RacingLine)
	{
		RacingLine->SetClosedLoop(true);
	}
	RebuildTrackCache();
}

void ASplineTrackManager::BeginPlay()
{
	Super::BeginPlay();

	if (RacingLine)
	{
		RacingLine->SetClosedLoop(true);
	}
	RebuildTrackCache();

	if (UWorld* World = GetWorld())
	{
		WorldManagerCache.FindOrAdd(World) = this;
	}
}

void ASplineTrackManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (TWeakObjectPtr<ASplineTrackManager>* Cached = WorldManagerCache.Find(World))
		{
			if (Cached->Get() == this)
			{
				WorldManagerCache.Remove(World);
			}
		}
	}

	// Prune any dead worlds from the static cache.
	for (auto It = WorldManagerCache.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	Super::EndPlay(EndPlayReason);
}

ASplineTrackManager* ASplineTrackManager::Get(const UObject* WorldContext)
{
	if (!WorldContext || !GEngine)
	{
		return nullptr;
	}

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	if (!World)
	{
		return nullptr;
	}

	if (const TWeakObjectPtr<ASplineTrackManager>* Cached = WorldManagerCache.Find(World))
	{
		if (ASplineTrackManager* Manager = Cached->Get())
		{
			return Manager;
		}
	}

	for (TActorIterator<ASplineTrackManager> It(World); It; ++It)
	{
		if (ASplineTrackManager* Manager = *It)
		{
			WorldManagerCache.FindOrAdd(World) = Manager;
			return Manager;
		}
	}

	return nullptr;
}

void ASplineTrackManager::RebuildTrackCache()
{
	CheckpointDistances.Reset();

	if (!RacingLine)
	{
		CachedTrackLength = 0.f;
		MinimapBoundsMin = FVector2D::ZeroVector;
		MinimapBoundsSize = 1000.f;
		return;
	}

	RacingLine->UpdateSpline();
	CachedTrackLength = RacingLine->GetSplineLength();

	if (CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		MinimapBoundsMin = FVector2D::ZeroVector;
		MinimapBoundsSize = 1000.f;
		return;
	}

	const float Spacing = FMath::Max(100.f, CheckpointSpacing);
	const int32 NumCheckpoints = FMath::Max(2, FMath::FloorToInt(CachedTrackLength / Spacing));
	CheckpointDistances.Reserve(NumCheckpoints);
	for (int32 i = 0; i < NumCheckpoints; ++i)
	{
		CheckpointDistances.Add((CachedTrackLength * static_cast<float>(i)) / static_cast<float>(NumCheckpoints));
	}

	// Sample spline in world space to compute square XY minimap bounds with margin.
	constexpr int32 NumSamples = 128;
	FVector2D MinXY(FLT_MAX, FLT_MAX);
	FVector2D MaxXY(-FLT_MAX, -FLT_MAX);

	for (int32 i = 0; i < NumSamples; ++i)
	{
		const float Dist = (CachedTrackLength * static_cast<float>(i)) / static_cast<float>(NumSamples);
		const FVector Loc = RacingLine->GetLocationAtDistanceAlongSpline(Dist, ESplineCoordinateSpace::World);
		MinXY.X = FMath::Min(MinXY.X, Loc.X);
		MinXY.Y = FMath::Min(MinXY.Y, Loc.Y);
		MaxXY.X = FMath::Max(MaxXY.X, Loc.X);
		MaxXY.Y = FMath::Max(MaxXY.Y, Loc.Y);
	}

	const float SpanX = FMath::Max(100.f, MaxXY.X - MinXY.X);
	const float SpanY = FMath::Max(100.f, MaxXY.Y - MinXY.Y);
	const float RawMaxSpan = FMath::Max(SpanX, SpanY);
	const FVector2D Center = (MinXY + MaxXY) * 0.5f;

	MinimapBoundsSize = RawMaxSpan * (1.f + 2.f * FMath::Clamp(MinimapMarginFraction, 0.f, 0.4f));
	MinimapBoundsMin = Center - FVector2D(MinimapBoundsSize * 0.5f, MinimapBoundsSize * 0.5f);
}

void ASplineTrackManager::RegisterRacer(AKartPawn* Pawn, int32 RacerIndex, int32 LocalPlayerIndex, bool bHuman)
{
	if (!Pawn)
	{
		return;
	}

	// Update existing entry if already registered.
	for (int32 i = 0; i < Standings.Num(); ++i)
	{
		if (Standings[i].Pawn.Get() == Pawn)
		{
			Standings[i].RacerIndex = RacerIndex;
			Standings[i].LocalPlayerIndex = bHuman ? LocalPlayerIndex : INDEX_NONE;
			Standings[i].bIsHuman = bHuman;
			if (FRacerRuntime* Runtime = FindRuntime(Pawn))
			{
				InitializeRacerTracking(Standings[i], *Runtime, Pawn);
			}
			SortAndPushStandings(true);
			return;
		}
	}

	FKartRacerState NewState;
	NewState.Pawn = Pawn;
	NewState.RacerIndex = RacerIndex;
	NewState.LocalPlayerIndex = bHuman ? LocalPlayerIndex : INDEX_NONE;
	NewState.bIsHuman = bHuman;

	FRacerRuntime NewRuntime;
	NewRuntime.Pawn = Pawn;

	InitializeRacerTracking(NewState, NewRuntime, Pawn);

	Standings.Add(NewState);
	RacerRuntimes.Add(NewRuntime);

	SortAndPushStandings(true);
	UE_LOG(LogKartWorld, Log, TEXT("SplineTrackManager: Registered racer %s (Index=%d, Human=%d, LocalPlayer=%d)"),
		*GetNameSafe(Pawn), RacerIndex, bHuman ? 1 : 0, NewState.LocalPlayerIndex);
}

void ASplineTrackManager::UnregisterRacer(AKartPawn* Pawn)
{
	if (!Pawn)
	{
		return;
	}

	const int32 RemovedStandings = Standings.RemoveAll([Pawn](const FKartRacerState& Entry)
	{
		return !Entry.Pawn.IsValid() || Entry.Pawn.Get() == Pawn;
	});

	RacerRuntimes.RemoveAll([Pawn](const FRacerRuntime& Runtime)
	{
		return !Runtime.Pawn.IsValid() || Runtime.Pawn.Get() == Pawn;
	});

	if (RemovedStandings > 0)
	{
		SortAndPushStandings(true);
	}
}

void ASplineTrackManager::StartRace()
{
	RebuildTrackCache();

	RaceTime = 0.f;
	bRaceRunning = true;
	bAllHumansFinishedBroadcast = false;
	bRaceFinishedBroadcast = false;
	TimeSinceAllHumansFinished = 0.f;

	for (FKartRacerState& State : Standings)
	{
		if (AKartPawn* Pawn = State.Pawn.Get())
		{
			if (FRacerRuntime* Runtime = FindRuntime(Pawn))
			{
				InitializeRacerTracking(State, *Runtime, Pawn);
			}
		}
	}

	SortAndPushStandings(true);
	UE_LOG(LogKartWorld, Log, TEXT("SplineTrackManager: Race started (%d racers, %d laps, track length %.1f cm)"),
		Standings.Num(), NumLaps, CachedTrackLength);
}

void ASplineTrackManager::ResetRace()
{
	RebuildTrackCache();

	RaceTime = 0.f;
	bRaceRunning = false;
	bAllHumansFinishedBroadcast = false;
	bRaceFinishedBroadcast = false;
	TimeSinceAllHumansFinished = 0.f;

	for (FKartRacerState& State : Standings)
	{
		if (AKartPawn* Pawn = State.Pawn.Get())
		{
			if (FRacerRuntime* Runtime = FindRuntime(Pawn))
			{
				InitializeRacerTracking(State, *Runtime, Pawn);
			}
		}
	}

	SortAndPushStandings(true);
}

void ASplineTrackManager::InitializeRacerTracking(FKartRacerState& State, FRacerRuntime& Runtime, AKartPawn* Pawn)
{
	State.CurrentLap = 1;
	State.bFinished = false;
	State.FinishTime = 0.f;
	State.CurrentLapTime = 0.f;
	State.BestLapTime = 0.f;
	State.LapTimes.Reset();
	State.bWrongWay = false;

	Runtime.CompletedLaps = 0;
	Runtime.WrongWayTimer = 0.f;
	Runtime.StuckTimer = 0.f;
	Runtime.RespawnCooldown = 0.f;

	const float StartDist = Pawn ? GetClosestDistance(Pawn->GetActorLocation()) : 0.f;
	const bool bBehindLine = (CachedTrackLength > KINDA_SMALL_NUMBER) && (StartDist > CachedTrackLength * 0.5f);

	Runtime.bStartedBehindLine = bBehindLine;
	Runtime.WrapCounter = bBehindLine ? -1 : 0;
	Runtime.PrevSplineDistance = StartDist;
	Runtime.bHasValidCheckpointTransform = true;

	State.DistanceAlongSpline = StartDist;
	State.NextCheckpoint = (CheckpointDistances.Num() > 1) ? 1 : 0;
	State.RaceDistance = static_cast<float>(Runtime.WrapCounter) * CachedTrackLength + StartDist;
	State.LastCheckpointTransform = GetTransformAtDistance(StartDist);
}

bool ASplineTrackManager::GetRacerState(const AKartPawn* Pawn, FKartRacerState& Out) const
{
	if (!Pawn)
	{
		return false;
	}

	for (const FKartRacerState& State : Standings)
	{
		if (State.Pawn.Get() == Pawn)
		{
			Out = State;
			return true;
		}
	}

	return false;
}

void ASplineTrackManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		RebuildTrackCache();
		if (CachedTrackLength <= KINDA_SMALL_NUMBER)
		{
			return;
		}
	}

	// Remove any destroyed pawns cleanly.
	const bool bHadInvalid = Standings.RemoveAll([](const FKartRacerState& Entry) { return !Entry.Pawn.IsValid(); }) > 0;
	if (bHadInvalid)
	{
		RacerRuntimes.RemoveAll([](const FRacerRuntime& Runtime) { return !Runtime.Pawn.IsValid(); });
	}

	if (bRaceRunning)
	{
		RaceTime += DeltaSeconds;
	}

	TArray<TWeakObjectPtr<AKartPawn>> NewlyFinished;
	for (FKartRacerState& State : Standings)
	{
		AKartPawn* Pawn = State.Pawn.Get();
		FRacerRuntime* Runtime = FindRuntime(Pawn);
		if (Pawn && Runtime)
		{
			UpdateRacerProgress(State, *Runtime, DeltaSeconds, NewlyFinished);
		}
	}

	SortAndPushStandings(bHadInvalid || NewlyFinished.Num() > 0);

	for (const TWeakObjectPtr<AKartPawn>& FinishedWeak : NewlyFinished)
	{
		if (AKartPawn* FinishedPawn = FinishedWeak.Get())
		{
			FKartRacerState FinalState;
			if (GetRacerState(FinishedPawn, FinalState))
			{
				OnRacerFinished.Broadcast(FinishedPawn, FinalState.Place, FinalState.FinishTime);
				UE_LOG(LogKartWorld, Log, TEXT("SplineTrackManager: Racer %s finished in P%d (%.2fs)"),
					*GetNameSafe(FinishedPawn), FinalState.Place, FinalState.FinishTime);
			}
		}
	}

	if (bRaceRunning)
	{
		CheckRaceCompletion(DeltaSeconds);
	}
}

void ASplineTrackManager::UpdateRacerProgress(
	FKartRacerState& State,
	FRacerRuntime& Runtime,
	float DeltaSeconds,
	TArray<TWeakObjectPtr<AKartPawn>>& OutNewlyFinished)
{
	AKartPawn* Pawn = State.Pawn.Get();
	if (!Pawn || !RacingLine)
	{
		return;
	}

	if (Runtime.RespawnCooldown > 0.f)
	{
		Runtime.RespawnCooldown = FMath::Max(0.f, Runtime.RespawnCooldown - DeltaSeconds);
	}

	const FVector PawnLoc = Pawn->GetActorLocation();
	const float RawClosestDist = GetClosestDistance(PawnLoc);
	const FVector NearestSplineLoc = RacingLine->GetLocationAtDistanceAlongSpline(RawClosestDist, ESplineCoordinateSpace::World);

	// ---- Fall-off & stuck detection ----
	const float Speed = Pawn->GetVelocity().Size();
	const float LateralDist2D = FVector::Dist2D(PawnLoc, NearestSplineLoc);
	const float LocalTrackWidth = GetTrackWidthAtDistance(RawClosestDist);
	const bool bInputLocked = Pawn->KartMovement ? Pawn->KartMovement->IsInputLocked() : false;
	const bool bSpinningOut = Pawn->KartMovement ? Pawn->KartMovement->IsSpinningOut() : false;
	const bool bAirborne = Pawn->KartMovement ? !Pawn->KartMovement->IsGrounded() : false;

	bool bNeedsRespawn = (PawnLoc.Z < (NearestSplineLoc.Z - FallRespawnZOffset));

	if (bRaceRunning && !State.bFinished && !bInputLocked && !bSpinningOut)
	{
		const bool bOffTrackStuck = (LateralDist2D > LocalTrackWidth * 0.55f) && (Speed < 150.f);
		const bool bAIStuck = !State.bIsHuman && (Speed < 80.f);
		const bool bAirStuck = bAirborne && (Speed < 120.f);

		if (bOffTrackStuck || bAIStuck || bAirStuck)
		{
			Runtime.StuckTimer += DeltaSeconds;
			if (Runtime.StuckTimer >= StuckRespawnSeconds)
			{
				bNeedsRespawn = true;
			}
		}
		else
		{
			Runtime.StuckTimer = 0.f;
		}
	}
	else
	{
		Runtime.StuckTimer = 0.f;
	}

	if (bNeedsRespawn && Runtime.RespawnCooldown <= 0.f)
	{
		const FTransform RespawnXf = GetRespawnTransform(Pawn);
		Pawn->RespawnAt(RespawnXf);
		Runtime.RespawnCooldown = 2.0f;
		Runtime.StuckTimer = 0.f;
		Runtime.WrongWayTimer = 0.f;
		State.bWrongWay = false;

		const float RespawnDist = GetClosestDistance(RespawnXf.GetLocation());
		Runtime.PrevSplineDistance = RespawnDist;
		State.DistanceAlongSpline = RespawnDist;
		UE_LOG(LogKartWorld, Verbose, TEXT("SplineTrackManager: Auto-respawned %s at distance %.1f"), *GetNameSafe(Pawn), RespawnDist);
		return;
	}

	// If race isn't running yet, keep spline distance synced without accumulating timers/laps.
	if (!bRaceRunning)
	{
		Runtime.PrevSplineDistance = RawClosestDist;
		State.DistanceAlongSpline = RawClosestDist;
		State.RaceDistance = static_cast<float>(Runtime.WrapCounter) * CachedTrackLength + RawClosestDist;
		State.bWrongWay = false;
		return;
	}

	// Finished racers only keep spline distance updated for minimap blips.
	if (State.bFinished)
	{
		Runtime.PrevSplineDistance = RawClosestDist;
		State.DistanceAlongSpline = RawClosestDist;
		State.bWrongWay = false;
		return;
	}

	State.CurrentLapTime += DeltaSeconds;

	const float PrevDist = Runtime.PrevSplineDistance;
	const float SignedDelta = ComputeSignedDelta(PrevDist, RawClosestDist);

	// Anti-cheat: reject large forward progress jumps unless inside a configured shortcut window.
	bool bLegalShortcut = false;
	if (SignedDelta > MaxLegalStepDistance)
	{
		bLegalShortcut = IsShortcutJump(PrevDist, RawClosestDist);
		if (!bLegalShortcut)
		{
			// Ignore illegal forward jump; keep PrevSplineDistance unchanged.
			return;
		}
	}
	else if (SignedDelta < -MaxLegalStepDistance)
	{
		// Large backward teleport / cut — also reject to avoid wrap glitches.
		return;
	}

	const bool bWrappedForward = (SignedDelta > 0.f) && (RawClosestDist < PrevDist);
	const bool bWrappedBackward = (SignedDelta < 0.f) && (RawClosestDist > PrevDist);
	const int32 NumCheckpoints = CheckpointDistances.Num();

	// Handle crossing the start line after spawning on the grid behind distance 0.
	if (Runtime.bStartedBehindLine)
	{
		if (bWrappedForward)
		{
			Runtime.bStartedBehindLine = false;
			Runtime.WrapCounter = 0;
			State.NextCheckpoint = (NumCheckpoints > 1) ? 1 : 0;
			State.LastCheckpointTransform = GetTransformAtDistance(0.f);
			Runtime.bHasValidCheckpointTransform = true;
		}
	}
	else
	{
		// Advance sequential intermediate checkpoints (1 .. NumCheckpoints - 1).
		if (SignedDelta > 0.f && NumCheckpoints > 1)
		{
			int32 Guard = 0;
			while (State.NextCheckpoint != 0 && Guard < NumCheckpoints)
			{
				const float TargetCpDist = CheckpointDistances[State.NextCheckpoint];
				if (DidCrossForward(PrevDist, RawClosestDist, TargetCpDist, SignedDelta))
				{
					State.LastCheckpointTransform = GetTransformAtDistance(TargetCpDist);
					Runtime.bHasValidCheckpointTransform = true;
					State.NextCheckpoint = (State.NextCheckpoint + 1) % NumCheckpoints;
					++Guard;
				}
				else
				{
					break;
				}
			}
		}

		// Handle wrap across distance 0 (start/finish line).
		if (bWrappedForward)
		{
			if (State.NextCheckpoint == 0 && Runtime.WrapCounter == Runtime.CompletedLaps)
			{
				// All checkpoints passed in order: complete a lap!
				Runtime.CompletedLaps += 1;
				Runtime.WrapCounter = Runtime.CompletedLaps;

				const float CompletedLapTime = State.CurrentLapTime;
				const int32 CompletedLapNum = Runtime.CompletedLaps;
				State.LapTimes.Add(CompletedLapTime);
				if (State.BestLapTime <= 0.f || CompletedLapTime < State.BestLapTime)
				{
					State.BestLapTime = CompletedLapTime;
				}
				State.CurrentLapTime = 0.f;
				State.LastCheckpointTransform = GetTransformAtDistance(0.f);
				Runtime.bHasValidCheckpointTransform = true;
				State.NextCheckpoint = (NumCheckpoints > 1) ? 1 : 0;

				const bool bJustFinished = (Runtime.CompletedLaps >= NumLaps);
				State.CurrentLap = bJustFinished ? NumLaps : FMath::Clamp(Runtime.CompletedLaps + 1, 1, NumLaps);

				OnLapCompleted.Broadcast(Pawn, CompletedLapNum, CompletedLapTime);

				if (bJustFinished)
				{
					State.bFinished = true;
					State.FinishTime = RaceTime;
					State.DistanceAlongSpline = RawClosestDist;
					State.RaceDistance = static_cast<float>(NumLaps) * CachedTrackLength + RawClosestDist;
					Runtime.PrevSplineDistance = RawClosestDist;
					OutNewlyFinished.Add(Pawn);
					return;
				}
			}
			else if (Runtime.WrapCounter < Runtime.CompletedLaps)
			{
				// Recovering forward after previously reversing across the start line.
				Runtime.WrapCounter += 1;
			}
			// Otherwise: tried to cross finish line without hitting checkpoints; do not increment WrapCounter.
		}
		else if (bWrappedBackward)
		{
			Runtime.WrapCounter -= 1;
		}
	}

	Runtime.PrevSplineDistance = RawClosestDist;
	State.DistanceAlongSpline = RawClosestDist;

	// Monotonic race distance capped below next lap until all checkpoints are cleared.
	const float MaxAllowedProgress = (static_cast<float>(Runtime.CompletedLaps + 1) * CachedTrackLength) - 1.f;
	const float RawRaceDist = static_cast<float>(Runtime.WrapCounter) * CachedTrackLength + RawClosestDist;
	State.RaceDistance = FMath::Min(RawRaceDist, MaxAllowedProgress);

	// ---- Wrong-way detection ----
	const FVector Velocity = Pawn->GetVelocity();
	if (Velocity.SizeSquared() > (100.f * 100.f))
	{
		const FVector SplineTangent = RacingLine->GetDirectionAtDistanceAlongSpline(RawClosestDist, ESplineCoordinateSpace::World);
		const float Dot = FVector::DotProduct(Velocity.GetSafeNormal(), SplineTangent);
		if (Dot < -0.3f)
		{
			Runtime.WrongWayTimer += DeltaSeconds;
			if (Runtime.WrongWayTimer >= WrongWayThresholdSeconds)
			{
				State.bWrongWay = true;
			}
		}
		else
		{
			Runtime.WrongWayTimer = 0.f;
			State.bWrongWay = false;
		}
	}
	else
	{
		Runtime.WrongWayTimer = 0.f;
		State.bWrongWay = false;
	}
}

void ASplineTrackManager::SortAndPushStandings(bool bForceBroadcast)
{
	TMap<const AKartPawn*, int32> PreviousPlaces;
	PreviousPlaces.Reserve(Standings.Num());
	for (const FKartRacerState& State : Standings)
	{
		if (const AKartPawn* Pawn = State.Pawn.Get())
		{
			PreviousPlaces.Add(Pawn, State.Place);
		}
	}

	Standings.Sort([](const FKartRacerState& A, const FKartRacerState& B)
	{
		if (A.bFinished != B.bFinished)
		{
			return A.bFinished;
		}
		if (A.bFinished)
		{
			if (!FMath::IsNearlyEqual(A.FinishTime, B.FinishTime, KINDA_SMALL_NUMBER))
			{
				return A.FinishTime < B.FinishTime;
			}
			return A.RacerIndex < B.RacerIndex;
		}
		if (!FMath::IsNearlyEqual(A.RaceDistance, B.RaceDistance, 0.1f))
		{
			return A.RaceDistance > B.RaceDistance;
		}
		return A.RacerIndex < B.RacerIndex;
	});

	bool bOrderChanged = bForceBroadcast;
	for (int32 i = 0; i < Standings.Num(); ++i)
	{
		FKartRacerState& State = Standings[i];
		State.Place = i + 1;

		if (AKartPawn* Pawn = State.Pawn.Get())
		{
			const int32* PrevPlace = PreviousPlaces.Find(Pawn);
			if (!PrevPlace || *PrevPlace != State.Place)
			{
				bOrderChanged = true;
			}
			Pawn->SetRaceStateData(State);
		}
	}

	if (bOrderChanged)
	{
		OnStandingsChanged.Broadcast();
	}
}

void ASplineTrackManager::CheckRaceCompletion(float DeltaSeconds)
{
	if (bRaceFinishedBroadcast || Standings.Num() == 0)
	{
		return;
	}

	int32 TotalHumans = 0;
	int32 FinishedHumans = 0;
	int32 FinishedTotal = 0;

	for (const FKartRacerState& State : Standings)
	{
		if (State.bIsHuman)
		{
			++TotalHumans;
			if (State.bFinished)
			{
				++FinishedHumans;
			}
		}
		if (State.bFinished)
		{
			++FinishedTotal;
		}
	}

	if (TotalHumans > 0 && FinishedHumans == TotalHumans && !bAllHumansFinishedBroadcast)
	{
		bAllHumansFinishedBroadcast = true;
		TimeSinceAllHumansFinished = 0.f;
		OnAllHumansFinished.Broadcast();
		UE_LOG(LogKartWorld, Log, TEXT("SplineTrackManager: All %d human racers finished."), TotalHumans);
	}

	if (bAllHumansFinishedBroadcast)
	{
		TimeSinceAllHumansFinished += DeltaSeconds;
	}

	const bool bAllFinished = (FinishedTotal == Standings.Num());
	const bool bTimeoutExpired = bAllHumansFinishedBroadcast && (TimeSinceAllHumansFinished >= PostHumanFinishTimeout);

	if (bAllFinished || bTimeoutExpired)
	{
		bRaceFinishedBroadcast = true;
		bRaceRunning = false;
		OnRaceFinished.Broadcast();
		UE_LOG(LogKartWorld, Log, TEXT("SplineTrackManager: Race finished (AllFinished=%d, Timeout=%d, RaceTime=%.2fs)"),
			bAllFinished ? 1 : 0, bTimeoutExpired ? 1 : 0, RaceTime);
	}
}

float ASplineTrackManager::WrapDistance(float Distance) const
{
	if (CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	float Wrapped = FMath::Fmod(Distance, CachedTrackLength);
	if (Wrapped < 0.f)
	{
		Wrapped += CachedTrackLength;
	}
	return Wrapped;
}

float ASplineTrackManager::ComputeSignedDelta(float FromDist, float ToDist) const
{
	if (CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	float Delta = ToDist - FromDist;
	const float HalfLen = CachedTrackLength * 0.5f;
	if (Delta > HalfLen)
	{
		Delta -= CachedTrackLength;
	}
	else if (Delta < -HalfLen)
	{
		Delta += CachedTrackLength;
	}
	return Delta;
}

bool ASplineTrackManager::IsDistanceInsideRange(float Distance, float StartDist, float EndDist, float Tolerance) const
{
	if (CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const float D = WrapDistance(Distance);
	const float S = WrapDistance(StartDist - Tolerance);
	const float E = WrapDistance(EndDist + Tolerance);

	if (S <= E)
	{
		return (D >= S) && (D <= E);
	}
	return (D >= S) || (D <= E);
}

bool ASplineTrackManager::IsShortcutJump(float FromDist, float ToDist) const
{
	constexpr float EndpointTolerance = 600.f;
	for (const FKartShortcutWindow& Window : ShortcutWindows)
	{
		if (IsDistanceInsideRange(FromDist, Window.EntryDistance, Window.ExitDistance, EndpointTolerance) &&
			IsDistanceInsideRange(ToDist, Window.EntryDistance, Window.ExitDistance, EndpointTolerance))
		{
			return true;
		}
	}
	return false;
}

bool ASplineTrackManager::DidCrossForward(float PrevDist, float NewDist, float TargetDist, float SignedDelta) const
{
	if (SignedDelta <= 0.f || CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	if (TargetDist <= KINDA_SMALL_NUMBER)
	{
		return NewDist < PrevDist;
	}

	if (NewDist >= PrevDist)
	{
		return (PrevDist < TargetDist) && (NewDist >= TargetDist);
	}

	// Wrapped forward across 0.
	return (PrevDist < TargetDist) || (NewDist >= TargetDist);
}

ASplineTrackManager::FRacerRuntime* ASplineTrackManager::FindRuntime(const AKartPawn* Pawn)
{
	if (!Pawn)
	{
		return nullptr;
	}
	for (FRacerRuntime& Runtime : RacerRuntimes)
	{
		if (Runtime.Pawn.Get() == Pawn)
		{
			return &Runtime;
		}
	}
	return nullptr;
}

const ASplineTrackManager::FRacerRuntime* ASplineTrackManager::FindRuntime(const AKartPawn* Pawn) const
{
	if (!Pawn)
	{
		return nullptr;
	}
	for (const FRacerRuntime& Runtime : RacerRuntimes)
	{
		if (Runtime.Pawn.Get() == Pawn)
		{
			return &Runtime;
		}
	}
	return nullptr;
}

FTransform ASplineTrackManager::GetTransformAtDistance(float Distance) const
{
	if (!RacingLine || CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		return GetActorTransform();
	}

	const float Wrapped = WrapDistance(Distance);
	const FVector Location = RacingLine->GetLocationAtDistanceAlongSpline(Wrapped, ESplineCoordinateSpace::World);
	const FVector Forward = RacingLine->GetDirectionAtDistanceAlongSpline(Wrapped, ESplineCoordinateSpace::World);
	const FVector Up = RacingLine->GetUpVectorAtDistanceAlongSpline(Wrapped, ESplineCoordinateSpace::World);
	const FQuat Rotation = FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat();
	return FTransform(Rotation, Location, FVector::OneVector);
}

float ASplineTrackManager::GetClosestDistance(const FVector& WorldLocation) const
{
	if (!RacingLine || CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}

	const float InputKey = RacingLine->FindInputKeyClosestToWorldLocation(WorldLocation);
	return WrapDistance(RacingLine->GetDistanceAlongSplineAtSplineInputKey(InputKey));
}

float ASplineTrackManager::GetTrackWidthAtDistance(float Distance) const
{
	if (!RacingLine || CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		return TrackWidth;
	}

	const float Wrapped = WrapDistance(Distance);
	const FVector Scale = RacingLine->GetScaleAtDistanceAlongSpline(Wrapped);
	return TrackWidth * FMath::Max(0.25f, FMath::Abs(Scale.Y));
}

FVector ASplineTrackManager::GetRightVectorAtDistance(float Distance) const
{
	if (!RacingLine || CachedTrackLength <= KINDA_SMALL_NUMBER)
	{
		return GetActorRightVector();
	}

	return RacingLine->GetRightVectorAtDistanceAlongSpline(WrapDistance(Distance), ESplineCoordinateSpace::World);
}

FTransform ASplineTrackManager::GetStartGridTransform(int32 GridSlot) const
{
	const int32 Slot = FMath::Max(0, GridSlot);
	const int32 Row = Slot / 2;
	const int32 Col = Slot % 2;

	const float DistBehind = GridStartOffset
		+ static_cast<float>(Row) * GridRowSpacing
		+ ((Col == 1) ? GridStaggerOffset : 0.f);

	const float SplineDist = WrapDistance(-DistBehind);
	const FTransform BaseXf = GetTransformAtDistance(SplineDist);
	const FVector Right = GetRightVectorAtDistance(SplineDist);
	const FVector Up = BaseXf.GetUnitAxis(EAxis::Z);

	const float LocalWidth = GetTrackWidthAtDistance(SplineDist);
	const float ClampedLateral = FMath::Min(GridColumnOffset, LocalWidth * 0.25f);
	const float LateralSign = (Col == 0) ? -1.f : 1.f;

	const FVector Location = BaseXf.GetLocation() + Right * (LateralSign * ClampedLateral) + Up * SpawnHeightOffset;
	return FTransform(BaseXf.GetRotation(), Location, FVector::OneVector);
}

FTransform ASplineTrackManager::GetRespawnTransform(const AKartPawn* Pawn) const
{
	FTransform BaseXf = GetTransformAtDistance(0.f);

	if (Pawn)
	{
		const FRacerRuntime* Runtime = FindRuntime(Pawn);
		FKartRacerState State;
		if (Runtime && Runtime->bHasValidCheckpointTransform && GetRacerState(Pawn, State))
		{
			BaseXf = State.LastCheckpointTransform;
		}
		else
		{
			BaseXf = GetTransformAtDistance(GetClosestDistance(Pawn->GetActorLocation()));
		}
	}

	const FVector Up = BaseXf.GetUnitAxis(EAxis::Z);
	BaseXf.AddToTranslation(Up * SpawnHeightOffset);
	return BaseXf;
}

FVector2D ASplineTrackManager::GetMinimapPosition(const FVector& WorldLocation) const
{
	if (MinimapBoundsSize <= KINDA_SMALL_NUMBER)
	{
		return FVector2D(0.5f, 0.5f);
	}

	const float U = (WorldLocation.X - MinimapBoundsMin.X) / MinimapBoundsSize;
	const float V = (WorldLocation.Y - MinimapBoundsMin.Y) / MinimapBoundsSize;
	return FVector2D(FMath::Clamp(U, 0.f, 1.f), FMath::Clamp(V, 0.f, 1.f));
}

void ASplineTrackManager::GetMinimapBlips(TArray<FKartMinimapBlip>& Out) const
{
	Out.Reset(Standings.Num());

	for (const FKartRacerState& State : Standings)
	{
		if (const AKartPawn* Pawn = State.Pawn.Get())
		{
			FKartMinimapBlip Blip;
			Blip.Position = GetMinimapPosition(Pawn->GetActorLocation());
			Blip.Place = State.Place;
			Blip.RacerIndex = State.RacerIndex;
			Blip.LocalPlayerIndex = State.LocalPlayerIndex;
			Blip.bIsHuman = State.bIsHuman;
			Out.Add(Blip);
		}
	}
}
