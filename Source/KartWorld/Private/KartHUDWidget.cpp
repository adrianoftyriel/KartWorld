// Copyright KartWorld Studio. All Rights Reserved.

#include "KartHUDWidget.h"
#include "KartGameState.h"
#include "KartItemComponent.h"
#include "KartMovementComponent.h"
#include "KartPawn.h"
#include "KartWorld.h"
#include "SplineTrackManager.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"

UKartHUDWidget::UKartHUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UKartHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	RefreshSafeZone();
	BindWorldDelegates();
}

void UKartHUDWidget::NativeDestruct()
{
	UnbindFromPawn();
	Super::NativeDestruct();
}

void UKartHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	PollTelemetry();

	MinimapPollAccumulator += InDeltaTime;
	if (MinimapPollAccumulator >= MinimapUpdateInterval)
	{
		MinimapPollAccumulator = 0.f;
		if (ASplineTrackManager* TM = BoundTrackManager.Get())
		{
			TM->GetMinimapBlips(CachedMinimapBlips);
			OnMinimapUpdated(CachedMinimapBlips);
		}
	}
}

void UKartHUDWidget::BindToPawn(AKartPawn* InPawn)
{
	UnbindFromPawn();

	if (!IsValid(InPawn))
	{
		return;
	}

	BoundPawn = InPawn;
	const int32 PawnSlot = InPawn->GetLocalPlayerIndex();
	if (PawnSlot >= 0)
	{
		LocalPlayerIndex = PawnSlot;
	}

	// Bind pawn race delegates.
	InPawn->OnPlaceChanged.AddDynamic(this, &UKartHUDWidget::HandlePawnPlaceChanged);
	InPawn->OnLapChanged.AddDynamic(this, &UKartHUDWidget::HandlePawnLapChanged);
	InPawn->OnPawnFinished.AddDynamic(this, &UKartHUDWidget::HandlePawnFinished);
	InPawn->OnWrongWayChanged.AddDynamic(this, &UKartHUDWidget::HandlePawnWrongWay);

	// Bind movement component delegates.
	if (UKartMovementComponent* Movement = InPawn->KartMovement)
	{
		Movement->OnDriftTierChanged.AddDynamic(this, &UKartHUDWidget::HandleDriftTierChanged);
	}

	// Bind item component delegates.
	if (UKartItemComponent* Items = InPawn->ItemComponent)
	{
		Items->OnItemChanged.AddDynamic(this, &UKartHUDWidget::HandleItemChanged);
		Items->OnRouletteStarted.AddDynamic(this, &UKartHUDWidget::HandleRouletteStarted);
		Items->OnRouletteFinished.AddDynamic(this, &UKartHUDWidget::HandleRouletteFinished);
	}

	BindWorldDelegates();

	// Reset change-throttling state and immediately push an initial telemetry snapshot.
	LastReportedSpeedKph = -1.f;
	bLastBoosting = false;
	LastReportedBoost01 = -1.f;
	LastRouletteDisplay = EKartItemType::None;
	MinimapPollAccumulator = MinimapUpdateInterval;

	PollTelemetry();

	OnLapChanged(CachedHUDData.Lap, CachedHUDData.TotalLaps);
	OnPlaceChanged(CachedHUDData.Place, CachedHUDData.Place, CachedHUDData.NumRacers);
	OnDriftTierChanged(CachedHUDData.DriftTier);
	OnItemChanged(CachedHUDData.HeldItem, CachedHUDData.HeldItemCharges);
	OnWrongWay(CachedHUDData.bWrongWay);
}

void UKartHUDWidget::UnbindFromPawn()
{
	if (AKartPawn* Pawn = BoundPawn.Get())
	{
		Pawn->OnPlaceChanged.RemoveDynamic(this, &UKartHUDWidget::HandlePawnPlaceChanged);
		Pawn->OnLapChanged.RemoveDynamic(this, &UKartHUDWidget::HandlePawnLapChanged);
		Pawn->OnPawnFinished.RemoveDynamic(this, &UKartHUDWidget::HandlePawnFinished);
		Pawn->OnWrongWayChanged.RemoveDynamic(this, &UKartHUDWidget::HandlePawnWrongWay);

		if (UKartMovementComponent* Movement = Pawn->KartMovement)
		{
			Movement->OnDriftTierChanged.RemoveDynamic(this, &UKartHUDWidget::HandleDriftTierChanged);
		}

		if (UKartItemComponent* Items = Pawn->ItemComponent)
		{
			Items->OnItemChanged.RemoveDynamic(this, &UKartHUDWidget::HandleItemChanged);
			Items->OnRouletteStarted.RemoveDynamic(this, &UKartHUDWidget::HandleRouletteStarted);
			Items->OnRouletteFinished.RemoveDynamic(this, &UKartHUDWidget::HandleRouletteFinished);
		}
	}

	BoundPawn.Reset();
	UnbindWorldDelegates();
}

void UKartHUDWidget::BindWorldDelegates()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!BoundGameState.IsValid())
	{
		if (AKartGameState* GS = World->GetGameState<AKartGameState>())
		{
			BoundGameState = GS;
			GS->OnCountdownTick.AddDynamic(this, &UKartHUDWidget::HandleCountdownTick);
			GS->OnRaceStateChanged.AddDynamic(this, &UKartHUDWidget::HandleRaceStateChanged);
		}
	}

	if (!BoundTrackManager.IsValid())
	{
		if (ASplineTrackManager* TM = ASplineTrackManager::Get(this))
		{
			BoundTrackManager = TM;
			TM->OnLapCompleted.AddDynamic(this, &UKartHUDWidget::HandleTrackLapCompleted);
		}
	}
}

void UKartHUDWidget::UnbindWorldDelegates()
{
	if (AKartGameState* GS = BoundGameState.Get())
	{
		GS->OnCountdownTick.RemoveDynamic(this, &UKartHUDWidget::HandleCountdownTick);
		GS->OnRaceStateChanged.RemoveDynamic(this, &UKartHUDWidget::HandleRaceStateChanged);
	}
	BoundGameState.Reset();

	if (ASplineTrackManager* TM = BoundTrackManager.Get())
	{
		TM->OnLapCompleted.RemoveDynamic(this, &UKartHUDWidget::HandleTrackLapCompleted);
	}
	BoundTrackManager.Reset();
}

void UKartHUDWidget::SetSplitScreenLayout(EKartSplitScreenMode Mode, int32 NumPlayers, int32 InPlayerIndex)
{
	CurrentLayoutMode = Mode;
	CurrentNumPlayers = FMath::Clamp(NumPlayers, 1, 4);
	LocalPlayerIndex = FMath::Max(0, InPlayerIndex);

	RefreshSafeZone();
	OnSplitScreenLayoutChanged(CurrentLayoutMode, CurrentNumPlayers, LocalPlayerIndex, EffectiveSafeZonePadding);
}

void UKartHUDWidget::SetControllerDisconnected(bool bDisconnected)
{
	OnHUDControllerDisconnected.Broadcast(bDisconnected);
	OnControllerDisconnected(bDisconnected);
}

FMargin UKartHUDWidget::ComputeQuadrantSafeZonePadding(const FMargin& RawSafeZone, EKartSplitScreenMode Mode, int32 InPlayerIndex)
{
	// Apply title-safe insets only on outer screen edges so split-screen quadrants never double-pad along interior seams.
	switch (Mode)
	{
	case EKartSplitScreenMode::TwoPlayerHorizontal:
		// Player 0 = Top banner (Left, Top, Right); Player 1 = Bottom banner (Left, Bottom, Right).
		if (InPlayerIndex == 0)
		{
			return FMargin(RawSafeZone.Left, RawSafeZone.Top, RawSafeZone.Right, 0.f);
		}
		return FMargin(RawSafeZone.Left, 0.f, RawSafeZone.Right, RawSafeZone.Bottom);

	case EKartSplitScreenMode::ThreePlayerFavorTop:
		// Player 0 = Top full-width banner; Player 1 = Bottom-Left; Player 2 = Bottom-Right.
		if (InPlayerIndex == 0)
		{
			return FMargin(RawSafeZone.Left, RawSafeZone.Top, RawSafeZone.Right, 0.f);
		}
		if (InPlayerIndex == 1)
		{
			return FMargin(RawSafeZone.Left, 0.f, 0.f, RawSafeZone.Bottom);
		}
		return FMargin(0.f, 0.f, RawSafeZone.Right, RawSafeZone.Bottom);

	case EKartSplitScreenMode::FourPlayerGrid:
		// 2x2 Grid: P0=TL, P1=TR, P2=BL, P3=BR.
		switch (InPlayerIndex)
		{
		case 0:  return FMargin(RawSafeZone.Left, RawSafeZone.Top, 0.f, 0.f);
		case 1:  return FMargin(0.f, RawSafeZone.Top, RawSafeZone.Right, 0.f);
		case 2:  return FMargin(RawSafeZone.Left, 0.f, 0.f, RawSafeZone.Bottom);
		default: return FMargin(0.f, 0.f, RawSafeZone.Right, RawSafeZone.Bottom);
		}

	case EKartSplitScreenMode::Single:
	default:
		return RawSafeZone;
	}
}

void UKartHUDWidget::RefreshSafeZone()
{
	FMargin RawSafeZonePx(0.f);

	FVector2D ViewportSize(3840.f, 2160.f);
	if (const UWorld* World = GetWorld())
	{
		if (UGameViewportClient* Viewport = World->GetGameViewport())
		{
			Viewport->GetViewportSize(ViewportSize);
		}
	}

	if (FSlateApplication::IsInitialized() && ViewportSize.X > 0.f && ViewportSize.Y > 0.f)
	{
		FSlateApplication::Get().GetSafeZoneSize(RawSafeZonePx, ViewportSize);
	}

	const float ViewportScale = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
	const FMargin RawSafeZoneSlate(
		RawSafeZonePx.Left / ViewportScale,
		RawSafeZonePx.Top / ViewportScale,
		RawSafeZonePx.Right / ViewportScale,
		RawSafeZonePx.Bottom / ViewportScale);

	EffectiveSafeZonePadding = ComputeQuadrantSafeZonePadding(RawSafeZoneSlate, CurrentLayoutMode, LocalPlayerIndex);
}

void UKartHUDWidget::PollTelemetry()
{
	AKartPawn* Pawn = BoundPawn.Get();
	if (!IsValid(Pawn))
	{
		return;
	}

	Pawn->BuildHUDData(CachedHUDData);

	if (const AKartGameState* GS = BoundGameState.Get())
	{
		CachedHUDData.TotalLaps = GS->GetTotalLaps();
		CachedHUDData.NumRacers = FMath::Max(1, GS->GetNumRacers());
		CachedHUDData.RaceTime = GS->GetRaceTime();
	}

	if (const ASplineTrackManager* TM = BoundTrackManager.Get())
	{
		CachedHUDData.MinimapPosition = TM->GetMinimapPosition(Pawn->GetActorLocation());
		CachedHUDData.MinimapHeadingDeg = Pawn->GetActorRotation().Yaw;
	}

	// Change-throttled speed event.
	if (LastReportedSpeedKph < 0.f || FMath::Abs(CachedHUDData.SpeedKph - LastReportedSpeedKph) >= 0.25f)
	{
		LastReportedSpeedKph = CachedHUDData.SpeedKph;
		OnSpeedChanged(CachedHUDData.SpeedKph, CachedHUDData.Speed01);
	}

	// Change-throttled boost event.
	const bool bBoostChanged = (CachedHUDData.bBoosting != bLastBoosting) ||
		(CachedHUDData.bBoosting && FMath::Abs(CachedHUDData.Boost01 - LastReportedBoost01) >= 0.02f) ||
		(LastReportedBoost01 < 0.f);
	if (bBoostChanged)
	{
		bLastBoosting = CachedHUDData.bBoosting;
		LastReportedBoost01 = CachedHUDData.Boost01;
		OnBoostStateChanged(CachedHUDData.bBoosting, CachedHUDData.Boost01);
	}

	// Item roulette display tick while spinning.
	if (CachedHUDData.bItemRouletteSpinning && CachedHUDData.RouletteDisplayItem != LastRouletteDisplay)
	{
		LastRouletteDisplay = CachedHUDData.RouletteDisplayItem;
		OnItemRouletteTick(LastRouletteDisplay);
	}
}

void UKartHUDWidget::HandlePawnPlaceChanged(int32 NewPlace, int32 OldPlace)
{
	CachedHUDData.Place = NewPlace;
	const int32 NumRacers = BoundGameState.IsValid() ? FMath::Max(1, BoundGameState->GetNumRacers()) : CachedHUDData.NumRacers;
	CachedHUDData.NumRacers = NumRacers;
	OnPlaceChanged(NewPlace, OldPlace, NumRacers);
}

void UKartHUDWidget::HandlePawnLapChanged(int32 NewLap, int32 TotalLaps)
{
	CachedHUDData.Lap = NewLap;
	CachedHUDData.TotalLaps = TotalLaps;
	OnLapChanged(NewLap, TotalLaps);
}

void UKartHUDWidget::HandlePawnFinished(float TotalTime, int32 FinalPlace)
{
	CachedHUDData.Place = FinalPlace;
	OnRaceFinished(FinalPlace, TotalTime);
}

void UKartHUDWidget::HandlePawnWrongWay(bool bWrongWay)
{
	CachedHUDData.bWrongWay = bWrongWay;
	OnWrongWay(bWrongWay);
}

void UKartHUDWidget::HandleDriftTierChanged(EKartDriftTier NewTier)
{
	CachedHUDData.DriftTier = NewTier;
	OnDriftTierChanged(NewTier);
}

void UKartHUDWidget::HandleItemChanged(EKartItemType Item, int32 Charges)
{
	CachedHUDData.HeldItem = Item;
	CachedHUDData.HeldItemCharges = Charges;
	OnHUDItemChanged.Broadcast(Item, Charges);
	OnItemChanged(Item, Charges);
}

void UKartHUDWidget::HandleRouletteStarted()
{
	CachedHUDData.bItemRouletteSpinning = true;
	LastRouletteDisplay = EKartItemType::None;
	OnItemRouletteStarted();
}

void UKartHUDWidget::HandleRouletteFinished(EKartItemType Item, int32 Charges)
{
	CachedHUDData.bItemRouletteSpinning = false;
	CachedHUDData.HeldItem = Item;
	CachedHUDData.HeldItemCharges = Charges;
	LastRouletteDisplay = EKartItemType::None;

	OnItemRouletteFinished(Item);
	OnHUDItemChanged.Broadcast(Item, Charges);
	OnItemChanged(Item, Charges);
}

void UKartHUDWidget::HandleCountdownTick(int32 Value)
{
	OnCountdown(Value);
}

void UKartHUDWidget::HandleRaceStateChanged(EKartRaceState NewState, EKartRaceState OldState)
{
	OnRaceStateChanged(NewState);
}

void UKartHUDWidget::HandleTrackLapCompleted(AKartPawn* Pawn, int32 CompletedLap, float LapTime)
{
	if (!Pawn || Pawn != BoundPawn.Get())
	{
		return;
	}

	const float BestLap = Pawn->GetRaceStateData().BestLapTime;
	const bool bIsBestLap = (BestLap <= 0.f) || (LapTime <= BestLap + KINDA_SMALL_NUMBER);
	CachedHUDData.BestLapTime = (BestLap > 0.f) ? BestLap : LapTime;
	OnLapCompleted(CompletedLap, LapTime, bIsBestLap);
}
