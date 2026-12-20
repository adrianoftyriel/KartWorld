// Copyright KartWorld Studio. All Rights Reserved.

#include "KartGameMode.h"
#include "KartAIController.h"
#include "KartGameInstance.h"
#include "KartGameState.h"
#include "KartItemComponent.h"
#include "KartMovementComponent.h"
#include "KartPawn.h"
#include "KartPlayerController.h"
#include "KartSaveSubsystem.h"
#include "KartViewportClient.h"
#include "KartWorld.h"
#include "SplineTrackManager.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AKartGameMode::AKartGameMode()
{
	GameStateClass = AKartGameState::StaticClass();
	PlayerControllerClass = AKartPlayerController::StaticClass();
	// Starting grid karts are spawned deterministically in SpawnStartingGrid().
	DefaultPawnClass = nullptr;

	KartPawnClass = AKartPawn::StaticClass();
	AIControllerClass = AKartAIController::StaticClass();
}

void AKartGameMode::StartPlay()
{
	Super::StartPlay();

	InitializeRace();
}

void AKartGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	UnbindTrackManagerDelegates();

	Super::EndPlay(EndPlayReason);
}

void AKartGameMode::InitializeRace()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UKartGameInstance* GI = GetGameInstance<UKartGameInstance>();
	const int32 NumHumans = GI ? FMath::Clamp(GI->GetNumLocalPlayers(), 1, UKartGameInstance::MaxLocalPlayers) : 1;
	const int32 TotalRacers = GI ? FMath::Clamp(GI->NumRacers, NumHumans, 8) : FMath::Max(NumHumans, 8);
	const int32 TotalLaps = GI ? FMath::Max(1, GI->NumLaps) : 3;
	const EKartAIDifficulty Difficulty = GI ? GI->AIDifficulty : EKartAIDifficulty::Normal;

	if (GI && GI->GetLocalPlayers().Num() < NumHumans)
	{
		GI->SetNumLocalPlayers(NumHumans);
	}

	TrackManager = ASplineTrackManager::Get(this);
	if (ASplineTrackManager* TM = TrackManager.Get())
	{
		TM->NumLaps = TotalLaps;
		TM->ResetRace();
		BindTrackManagerDelegates();
	}
	else
	{
		UE_LOG(LogKartWorld, Warning, TEXT("KartGameMode: No ASplineTrackManager found in level; using fallback grid and distance sorting."));
	}

	if (AKartGameState* GS = GetGameState<AKartGameState>())
	{
		GS->SetTotalLaps(TotalLaps);
		GS->BindToTrackManager(TrackManager.Get());
	}

	SpawnStartingGrid(NumHumans, TotalRacers, Difficulty);

	// Sync split-screen CVars, camera FOVs, and HUD safe-zone padding now that all karts and controllers exist.
	if (UKartViewportClient* KartViewport = Cast<UKartViewportClient>(World->GetGameViewport()))
	{
		KartViewport->RefreshSplitScreenNotifications();
	}

	BeginIntro();
}

FTransform AKartGameMode::GetGridTransformForSlot(int32 GridSlot) const
{
	if (const ASplineTrackManager* TM = TrackManager.Get())
	{
		return TM->GetStartGridTransform(GridSlot);
	}

	// Fallback 2-column staggered starting grid behind world origin when no spline track exists.
	const int32 Row = GridSlot / 2;
	const int32 Col = GridSlot % 2;
	const float X = -300.f - static_cast<float>(Row) * 420.f - (Col == 1 ? 150.f : 0.f);
	const float Y = (Col == 0) ? -220.f : 220.f;
	return FTransform(FRotator::ZeroRotator, FVector(X, Y, 60.f));
}

FKartRacerLoadout AKartGameMode::BuildAILoadout(int32 AISlotIndex) const
{
	static constexpr EKartRacerId RacerPool[] = {
		EKartRacerId::Mountie,
		EKartRacerId::Lumberjack,
		EKartRacerId::Beaver,
		EKartRacerId::HighlandShepherd,
		EKartRacerId::Bagpiper,
		EKartRacerId::ThistleKnight,
		EKartRacerId::CarnivalDancer,
		EKartRacerId::BeachFootballer,
		EKartRacerId::JungleExplorer
	};

	static constexpr EKartVehicleId VehiclePool[] = {
		EKartVehicleId::MiningCart,
		EKartVehicleId::BeaverLogFlume,
		EKartVehicleId::BagpipeRocketKart,
		EKartVehicleId::ArgyleBuggy,
		EKartVehicleId::SoccerBallTurboKart,
		EKartVehicleId::CocoBuggyV8
	};

	static constexpr EKartMountId MountPool[] = {
		EKartMountId::None,
		EKartMountId::Moose,
		EKartMountId::GrizzlyBear,
		EKartMountId::BlackfaceSheep,
		EKartMountId::Toucan,
		EKartMountId::Capybara
	};

	FKartRacerLoadout Loadout;
	Loadout.Racer = RacerPool[(AISlotIndex + 2) % UE_ARRAY_COUNT(RacerPool)];
	Loadout.Vehicle = VehiclePool[(AISlotIndex + 1) % UE_ARRAY_COUNT(VehiclePool)];
	Loadout.Mount = MountPool[AISlotIndex % UE_ARRAY_COUNT(MountPool)];
	Loadout.ColorVariant = AISlotIndex % 4;
	return Loadout;
}

void AKartGameMode::SpawnStartingGrid(int32 NumHumans, int32 TotalRacers, EKartAIDifficulty Difficulty)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	SpawnedKarts.Reset();
	SpawnedAIControllers.Reset();

	UClass* PawnSpawnClass = KartPawnClass ? KartPawnClass.Get() : AKartPawn::StaticClass();
	UClass* AISpawnClass = AIControllerClass ? AIControllerClass.Get() : AKartAIController::StaticClass();

	UKartGameInstance* GI = GetGameInstance<UKartGameInstance>();
	AKartGameState* GS = GetGameState<AKartGameState>();
	ASplineTrackManager* TM = TrackManager.Get();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	for (int32 Slot = 0; Slot < TotalRacers; ++Slot)
	{
		const FTransform GridTransform = GetGridTransformForSlot(Slot);
		AKartPawn* Kart = World->SpawnActorDeferred<AKartPawn>(
			PawnSpawnClass,
			GridTransform,
			this,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Kart)
		{
			UE_LOG(LogKartWorld, Error, TEXT("KartGameMode: Failed to spawn AKartPawn for grid slot %d."), Slot);
			continue;
		}

		// Prevent UE from auto-spawning a throwaway default AAIController before we possess the kart below.
		Kart->AutoPossessAI = EAutoPossessAI::Disabled;
		UGameplayStatics::FinishSpawningActor(Kart, GridTransform);

		// Lock driving until the GO tick of the countdown.
		Kart->SetDrivingEnabled(false);

		SpawnedKarts.Add(Kart);
		if (GS)
		{
			GS->RegisterKart(Kart);
		}

		const bool bIsHuman = (Slot < NumHumans);
		if (bIsHuman)
		{
			APlayerController* PC = nullptr;
			if (GI && GI->GetLocalPlayers().IsValidIndex(Slot) && GI->GetLocalPlayers()[Slot])
			{
				PC = GI->GetLocalPlayers()[Slot]->GetPlayerController(World);
			}
			if (!PC)
			{
				PC = UGameplayStatics::GetPlayerController(World, Slot);
			}

			if (PC)
			{
				PC->Possess(Kart);
			}

			if (GI)
			{
				Kart->ApplyLoadout(GI->GetPlayerLoadout(Slot));
			}

			if (TM)
			{
				TM->RegisterRacer(Kart, Slot, Slot, /*bHuman=*/true);
			}
		}
		else
		{
			AKartAIController* AIController = World->SpawnActor<AKartAIController>(AISpawnClass, GridTransform, SpawnParams);
			if (AIController)
			{
				AIController->SetDifficulty(Difficulty);
				AIController->SetAutopilot(false);
				AIController->Possess(Kart);
				SpawnedAIControllers.Add(AIController);
			}

			Kart->ApplyLoadout(BuildAILoadout(Slot - NumHumans));

			if (TM)
			{
				TM->RegisterRacer(Kart, Slot, INDEX_NONE, /*bHuman=*/false);
			}
		}
	}

	UE_LOG(LogKartWorld, Log, TEXT("KartGameMode: Spawned %d karts (%d humans, %d AI)."),
		SpawnedKarts.Num(), NumHumans, FMath::Max(0, SpawnedKarts.Num() - NumHumans));
}

void AKartGameMode::BeginIntro()
{
	if (AKartGameState* GS = GetGameState<AKartGameState>())
	{
		GS->SetKartRaceState(EKartRaceState::Intro);
	}

	if (IntroDuration <= 0.f)
	{
		BeginCountdown();
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(IntroTimerHandle, this, &AKartGameMode::BeginCountdown, IntroDuration, false);
	}
}

void AKartGameMode::BeginCountdown()
{
	CurrentCountdownValue = FMath::Max(1, CountdownStartValue);

	if (AKartGameState* GS = GetGameState<AKartGameState>())
	{
		GS->SetKartRaceState(EKartRaceState::Countdown);
		GS->SetCountdownValue(CurrentCountdownValue);
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			CountdownTimerHandle,
			this,
			&AKartGameMode::AdvanceCountdown,
			FMath::Max(0.25f, CountdownStepSeconds),
			true);
	}
}

void AKartGameMode::AdvanceCountdown()
{
	--CurrentCountdownValue;

	if (AKartGameState* GS = GetGameState<AKartGameState>())
	{
		GS->SetCountdownValue(FMath::Max(0, CurrentCountdownValue));
	}

	if (CurrentCountdownValue <= 0)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(CountdownTimerHandle);
		}
		BeginRacing();
	}
}

void AKartGameMode::BeginRacing()
{
	if (AKartGameState* GS = GetGameState<AKartGameState>())
	{
		GS->SetKartRaceState(EKartRaceState::Racing);
	}

	if (ASplineTrackManager* TM = TrackManager.Get())
	{
		TM->StartRace();
	}

	for (const TObjectPtr<AKartPawn>& Kart : SpawnedKarts)
	{
		if (!IsValid(Kart))
		{
			continue;
		}

		Kart->SetDrivingEnabled(true);
		if (Kart->KartMovement)
		{
			Kart->KartMovement->NotifyRaceStart();
		}
	}
}

void AKartGameMode::BeginFinished()
{
	AKartGameState* GS = GetGameState<AKartGameState>();
	if (!GS || GS->GetKartRaceState() == EKartRaceState::Finished || GS->GetKartRaceState() == EKartRaceState::Podium)
	{
		return;
	}

	GS->SetKartRaceState(EKartRaceState::Finished);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PodiumTimerHandle,
			this,
			&AKartGameMode::EnterPodium,
			FMath::Max(0.5f, FinishedToPodiumDelay),
			false);
	}
}

void AKartGameMode::EnterPodium()
{
	if (AKartGameState* GS = GetGameState<AKartGameState>())
	{
		GS->SetKartRaceState(EKartRaceState::Podium);
	}
}

void AKartGameMode::RestartRace()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().ClearAllTimersForObject(this);
	UGameplayStatics::SetGamePaused(this, false);

	if (const UKartGameInstance* GI = GetGameInstance<UKartGameInstance>())
	{
		for (ULocalPlayer* LP : GI->GetLocalPlayers())
		{
			if (LP)
			{
				if (AKartPlayerController* PC = Cast<AKartPlayerController>(LP->GetPlayerController(World)))
				{
					PC->ShowPauseMenu(false);
				}
			}
		}
	}

	for (int32 Slot = 0; Slot < SpawnedKarts.Num(); ++Slot)
	{
		AKartPawn* Kart = SpawnedKarts[Slot];
		if (!IsValid(Kart))
		{
			continue;
		}

		const FTransform GridTransform = GetGridTransformForSlot(Slot);
		Kart->RespawnAt(GridTransform);
		Kart->SetDrivingEnabled(false);

		if (Kart->ItemComponent)
		{
			Kart->ItemComponent->ClearItems();
		}

		if (AKartAIController* AI = Cast<AKartAIController>(Kart->GetController()))
		{
			AI->SetAutopilot(false);
		}
	}

	// Reset track tracking AFTER karts are back on the starting grid so spline start positions initialize cleanly.
	if (ASplineTrackManager* TM = TrackManager.Get())
	{
		TM->ResetRace();
	}

	if (AKartGameState* GS = GetGameState<AKartGameState>())
	{
		GS->SetRaceTime(0.f);
	}

	BeginIntro();
}

void AKartGameMode::ReturnToMenu()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().ClearAllTimersForObject(this);
	UGameplayStatics::SetGamePaused(this, false);

	FName MenuMap(TEXT("/Game/KartWorld/Maps/L_MainMenu"));
	if (UKartGameInstance* GI = GetGameInstance<UKartGameInstance>())
	{
		if (UKartSaveSubsystem* SaveSys = GI->GetSubsystem<UKartSaveSubsystem>())
		{
			SaveSys->FlushPendingSaves();
		}
		if (!GI->MainMenuMapName.IsNone())
		{
			MenuMap = GI->MainMenuMapName;
		}
	}

	UGameplayStatics::OpenLevel(this, MenuMap);
}

void AKartGameMode::BindTrackManagerDelegates()
{
	if (ASplineTrackManager* TM = TrackManager.Get())
	{
		TM->OnRacerFinished.AddDynamic(this, &AKartGameMode::HandleRacerFinished);
		TM->OnAllHumansFinished.AddDynamic(this, &AKartGameMode::HandleAllHumansFinished);
		TM->OnRaceFinished.AddDynamic(this, &AKartGameMode::HandleRaceFinished);
	}
}

void AKartGameMode::UnbindTrackManagerDelegates()
{
	if (ASplineTrackManager* TM = TrackManager.Get())
	{
		TM->OnRacerFinished.RemoveDynamic(this, &AKartGameMode::HandleRacerFinished);
		TM->OnAllHumansFinished.RemoveDynamic(this, &AKartGameMode::HandleAllHumansFinished);
		TM->OnRaceFinished.RemoveDynamic(this, &AKartGameMode::HandleRaceFinished);
	}
}

void AKartGameMode::HandleRacerFinished(AKartPawn* Pawn, int32 Place, float TotalTime)
{
	if (!IsValid(Pawn))
	{
		return;
	}

	Pawn->OnRaceFinishedLocal();

	if (AKartAIController* AI = Cast<AKartAIController>(Pawn->GetController()))
	{
		AI->SetAutopilot(true);
	}

	// Persist primary player's best times via UKartSaveSubsystem (respecting guest/offline fallback).
	if (Pawn->IsHumanKart() && Pawn->GetLocalPlayerIndex() == 0)
	{
		if (UKartGameInstance* GI = GetGameInstance<UKartGameInstance>())
		{
			if (UKartSaveSubsystem* SaveSys = GI->GetSubsystem<UKartSaveSubsystem>())
			{
				const ASplineTrackManager* TM = TrackManager.Get();
				const EKartTrackId TrackId = (TM && TM->TrackId != EKartTrackId::None) ? TM->TrackId : GI->SelectedTrack;

				bool bRecordBroken = SaveSys->RecordRaceTime(TrackId, TotalTime);
				const float BestLap = Pawn->GetRaceStateData().BestLapTime;
				if (BestLap > 0.f)
				{
					bRecordBroken |= SaveSys->RecordLapTime(TrackId, BestLap);
				}

				if (bRecordBroken || SaveSys->HasUnsavedChanges())
				{
					SaveSys->RequestSavePrimaryProfile();
				}
			}
		}
	}
}

void AKartGameMode::HandleAllHumansFinished()
{
	BeginFinished();
}

void AKartGameMode::HandleRaceFinished()
{
	BeginFinished();
}
