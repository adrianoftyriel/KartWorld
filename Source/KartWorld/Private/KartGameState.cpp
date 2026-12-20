// Copyright KartWorld Studio. All Rights Reserved.

#include "KartGameState.h"
#include "KartPawn.h"
#include "KartWorld.h"
#include "SplineTrackManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

AKartGameState::AKartGameState()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void AKartGameState::BeginPlay()
{
	Super::BeginPlay();

	if (ASplineTrackManager* FoundManager = ASplineTrackManager::Get(this))
	{
		BindToTrackManager(FoundManager);
	}
}

void AKartGameState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromTrackManager();
	Super::EndPlay(EndPlayReason);
}

void AKartGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (RaceState == EKartRaceState::Racing)
	{
		FallbackRaceTime += DeltaSeconds;
	}
}

void AKartGameState::SetKartRaceState(EKartRaceState NewState)
{
	if (RaceState == NewState)
	{
		return;
	}

	const EKartRaceState OldState = RaceState;
	RaceState = NewState;

	if (NewState == EKartRaceState::Intro || NewState == EKartRaceState::Countdown)
	{
		FallbackRaceTime = 0.f;
	}

	UE_LOG(LogKartWorld, Log, TEXT("KartGameState: RaceState %d -> %d"), static_cast<int32>(OldState), static_cast<int32>(NewState));
	OnRaceStateChanged.Broadcast(NewState, OldState);
}

int32 AKartGameState::GetNumRacers() const
{
	if (const ASplineTrackManager* TM = TrackManager.Get())
	{
		const int32 StandingsCount = TM->GetStandings().Num();
		if (StandingsCount > 0)
		{
			return StandingsCount;
		}
	}

	int32 ValidCount = 0;
	for (const TObjectPtr<AKartPawn>& Kart : RegisteredKarts)
	{
		if (IsValid(Kart))
		{
			++ValidCount;
		}
	}
	return ValidCount;
}

int32 AKartGameState::GetTotalLaps() const
{
	if (const ASplineTrackManager* TM = TrackManager.Get())
	{
		const int32 TrackLaps = TM->GetNumLaps();
		if (TrackLaps > 0)
		{
			return TrackLaps;
		}
	}
	return TotalLaps;
}

void AKartGameState::SetTotalLaps(int32 InTotalLaps)
{
	TotalLaps = FMath::Max(1, InTotalLaps);
}

float AKartGameState::GetRaceTime() const
{
	if (const ASplineTrackManager* TM = TrackManager.Get())
	{
		if (TM->IsRaceRunning() || TM->GetRaceTime() > 0.f)
		{
			return TM->GetRaceTime();
		}
	}
	return FallbackRaceTime;
}

void AKartGameState::SetRaceTime(float InRaceTime)
{
	FallbackRaceTime = FMath::Max(0.f, InRaceTime);
}

void AKartGameState::SetCountdownValue(int32 InValue)
{
	CountdownValue = InValue;
	UE_LOG(LogKartWorld, Log, TEXT("KartGameState: Countdown tick -> %d"), CountdownValue);
	OnCountdownTick.Broadcast(CountdownValue);
}

AKartPawn* AKartGameState::GetPawnAtPlace(int32 Place) const
{
	if (Place < 1)
	{
		return nullptr;
	}

	TArray<AKartPawn*> Ordered;
	GetRacersByPlace(Ordered);
	const int32 Index = Place - 1;
	return Ordered.IsValidIndex(Index) ? Ordered[Index] : nullptr;
}

int32 AKartGameState::GetPlaceOf(const AKartPawn* Pawn) const
{
	if (!IsValid(Pawn))
	{
		return 0;
	}

	if (const ASplineTrackManager* TM = TrackManager.Get())
	{
		FKartRacerState State;
		if (TM->GetRacerState(Pawn, State) && State.Place > 0)
		{
			return State.Place;
		}
	}

	TArray<AKartPawn*> Ordered;
	GetRacersByPlace(Ordered);
	const int32 Index = Ordered.IndexOfByKey(Pawn);
	return Index != INDEX_NONE ? (Index + 1) : 0;
}

void AKartGameState::GetRacersByPlace(TArray<AKartPawn*>& Out) const
{
	Out.Reset();

	if (const ASplineTrackManager* TM = TrackManager.Get())
	{
		const TArray<FKartRacerState>& Standings = TM->GetStandings();
		if (Standings.Num() > 0)
		{
			Out.Reserve(Standings.Num());
			for (const FKartRacerState& Entry : Standings)
			{
				if (AKartPawn* Pawn = Entry.Pawn.Get())
				{
					if (IsValid(Pawn))
					{
						Out.Add(Pawn);
					}
				}
			}
			if (Out.Num() > 0)
			{
				return;
			}
		}
	}

	// Fallback when no ASplineTrackManager is present: sort registered karts by RaceDistance descending.
	Out.Reserve(RegisteredKarts.Num());
	for (const TObjectPtr<AKartPawn>& Kart : RegisteredKarts)
	{
		if (IsValid(Kart))
		{
			Out.Add(Kart.Get());
		}
	}

	Out.Sort([](const AKartPawn& A, const AKartPawn& B)
	{
		return A.GetRaceDistance() > B.GetRaceDistance();
	});
}

void AKartGameState::RegisterKart(AKartPawn* Pawn)
{
	if (!IsValid(Pawn))
	{
		return;
	}

	PruneInvalidKarts();

	if (!RegisteredKarts.Contains(Pawn))
	{
		RegisteredKarts.Add(Pawn);
		RegisteredKartsRaw.Add(Pawn);
		OnStandingsUpdated.Broadcast();
	}
}

void AKartGameState::UnregisterKart(AKartPawn* Pawn)
{
	if (!Pawn)
	{
		return;
	}

	const int32 RemovedCount = RegisteredKarts.Remove(Pawn);
	RegisteredKartsRaw.Remove(Pawn);
	PruneInvalidKarts();

	if (RemovedCount > 0)
	{
		OnStandingsUpdated.Broadcast();
	}
}

void AKartGameState::PruneInvalidKarts()
{
	bool bChanged = false;
	for (int32 i = RegisteredKarts.Num() - 1; i >= 0; --i)
	{
		if (!IsValid(RegisteredKarts[i]))
		{
			RegisteredKarts.RemoveAtSwap(i);
			bChanged = true;
		}
	}

	if (bChanged || RegisteredKartsRaw.Num() != RegisteredKarts.Num())
	{
		RegisteredKartsRaw.Reset(RegisteredKarts.Num());
		for (const TObjectPtr<AKartPawn>& Kart : RegisteredKarts)
		{
			if (IsValid(Kart))
			{
				RegisteredKartsRaw.Add(Kart.Get());
			}
		}
	}
}

EKartSplitScreenMode AKartGameState::GetSplitScreenMode() const
{
	int32 NumLocalPlayers = 1;
	if (const UWorld* World = GetWorld())
	{
		if (const UGameInstance* GI = World->GetGameInstance())
		{
			NumLocalPlayers = FMath::Max(1, GI->GetNumLocalPlayers());
		}
		else if (GEngine)
		{
			NumLocalPlayers = FMath::Max(1, GEngine->GetNumGamePlayers(const_cast<UWorld*>(World)));
		}
	}

	switch (NumLocalPlayers)
	{
	case 1:  return EKartSplitScreenMode::Single;
	case 2:  return EKartSplitScreenMode::TwoPlayerHorizontal;
	case 3:  return EKartSplitScreenMode::ThreePlayerFavorTop;
	default: return EKartSplitScreenMode::FourPlayerGrid;
	}
}

void AKartGameState::BindToTrackManager(ASplineTrackManager* InTrackManager)
{
	if (TrackManager.Get() == InTrackManager)
	{
		return;
	}

	UnbindFromTrackManager();
	TrackManager = InTrackManager;

	if (ASplineTrackManager* TM = TrackManager.Get())
	{
		TM->OnStandingsChanged.AddDynamic(this, &AKartGameState::HandleTrackStandingsChanged);
		if (TM->GetNumLaps() > 0)
		{
			TotalLaps = TM->GetNumLaps();
		}
	}
}

void AKartGameState::UnbindFromTrackManager()
{
	if (ASplineTrackManager* TM = TrackManager.Get())
	{
		TM->OnStandingsChanged.RemoveDynamic(this, &AKartGameState::HandleTrackStandingsChanged);
	}
	TrackManager.Reset();
}

void AKartGameState::HandleTrackStandingsChanged()
{
	OnStandingsUpdated.Broadcast();
}
