// Copyright KartWorld Studio. All Rights Reserved.

#include "KartAIController.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "KartGameState.h"
#include "KartItemActorBase.h"
#include "KartItemComponent.h"
#include "KartMovementComponent.h"
#include "KartPawn.h"
#include "KartWorld.h"
#include "SplineTrackManager.h"

AKartAIController::AKartAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = false;
}

void AKartAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ControlledKart = Cast<AKartPawn>(InPawn);
	if (AKartPawn* Kart = ControlledKart.Get())
	{
		// Deterministic per-controller seed so AI racers spread naturally across lines.
		const int32 Seed = static_cast<int32>(GetUniqueID()) ^ static_cast<int32>(Kart->GetUniqueID());
		RandomStream.Initialize(Seed);
		NoisePhase = RandomStream.FRandRange(0.f, UE_TWO_PI);

		if (FMath::IsNearlyZero(BaseRacingLineOffset))
		{
			BaseRacingLineOffset = RandomStream.FRandRange(-240.f, 240.f);
		}
		CurrentLateralOffset = BaseRacingLineOffset;
		CurrentSpeedMultiplier = GetDifficultyProfile().BaseSpeedMultiplier;

		if (Kart->KartMovement)
		{
			Kart->KartMovement->SetExternalSpeedMultiplier(CurrentSpeedMultiplier);
		}

		UE_LOG(LogKartWorld, Log, TEXT("KartAIController %s possessed %s (Difficulty=%d, LineOffset=%.1f)"),
			*GetName(), *GetNameSafe(Kart), static_cast<int32>(Difficulty), BaseRacingLineOffset);
	}
}

void AKartAIController::OnUnPossess()
{
	if (AKartPawn* Kart = ControlledKart.Get())
	{
		Kart->SetThrottle(0.f);
		Kart->SetBrake(0.f);
		Kart->SetSteer(0.f);
		Kart->SetDrift(false);
		if (Kart->KartMovement)
		{
			Kart->KartMovement->SetExternalSpeedMultiplier(1.f);
		}
	}

	ControlledKart.Reset();
	Super::OnUnPossess();
}

void AKartAIController::SetDifficulty(EKartAIDifficulty InDifficulty)
{
	Difficulty = InDifficulty;
	if (!bAutopilot)
	{
		const FAIDifficultyProfile Profile = GetDifficultyProfile();
		CurrentSpeedMultiplier = FMath::Clamp(CurrentSpeedMultiplier, Profile.RubberBandMin, Profile.RubberBandMax);
	}
}

void AKartAIController::SetAutopilot(bool bEnable)
{
	bAutopilot = bEnable;
	if (bAutopilot)
	{
		bWantDrift = false;
		if (AKartPawn* Kart = ControlledKart.Get())
		{
			Kart->SetDrift(false);
		}
	}
}

void AKartAIController::SetRacingLineOffset(float OffsetCm)
{
	BaseRacingLineOffset = OffsetCm;
}

AKartAIController::FAIDifficultyProfile AKartAIController::GetDifficultyProfile() const
{
	FAIDifficultyProfile Profile;
	switch (Difficulty)
	{
	case EKartAIDifficulty::Easy:
		Profile.BaseSpeedMultiplier = 0.90f;
		Profile.RubberBandMin = 0.88f;
		Profile.RubberBandMax = 1.00f;
		Profile.SteeringNoiseAmp = 0.08f;
		Profile.DriftSkill = 0.35f;
		Profile.TargetDriftTier = EKartDriftTier::Tier1;
		Profile.ItemReactionDelay = 1.80f;
		Profile.HazardAvoidWeight = 0.55f;
		break;

	case EKartAIDifficulty::Normal:
		Profile.BaseSpeedMultiplier = 0.98f;
		Profile.RubberBandMin = 0.90f;
		Profile.RubberBandMax = 1.06f;
		Profile.SteeringNoiseAmp = 0.04f;
		Profile.DriftSkill = 0.65f;
		Profile.TargetDriftTier = EKartDriftTier::Tier2;
		Profile.ItemReactionDelay = 1.10f;
		Profile.HazardAvoidWeight = 0.80f;
		break;

	case EKartAIDifficulty::Hard:
		Profile.BaseSpeedMultiplier = 1.03f;
		Profile.RubberBandMin = 0.94f;
		Profile.RubberBandMax = 1.10f;
		Profile.SteeringNoiseAmp = 0.015f;
		Profile.DriftSkill = 0.90f;
		Profile.TargetDriftTier = EKartDriftTier::Tier2;
		Profile.ItemReactionDelay = 0.65f;
		Profile.HazardAvoidWeight = 1.00f;
		break;

	case EKartAIDifficulty::Insane:
		Profile.BaseSpeedMultiplier = 1.07f;
		Profile.RubberBandMin = 0.98f;
		Profile.RubberBandMax = 1.14f;
		Profile.SteeringNoiseAmp = 0.0f;
		Profile.DriftSkill = 1.00f;
		Profile.TargetDriftTier = EKartDriftTier::Tier3;
		Profile.ItemReactionDelay = 0.35f;
		Profile.HazardAvoidWeight = 1.20f;
		break;
	}
	return Profile;
}

void AKartAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AKartPawn* Kart = ControlledKart.Get();
	if (!Kart || !Kart->KartMovement)
	{
		return;
	}

	UWorld* World = GetWorld();
	ASplineTrackManager* Track = ASplineTrackManager::Get(this);
	if (!World || !Track || Track->GetTrackLength() <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	UKartMovementComponent* Movement = Kart->KartMovement;
	const AKartGameState* GameState = World->GetGameState<AKartGameState>();
	const FAIDifficultyProfile Profile = GetDifficultyProfile();

	// Hold countdown throttle on higher difficulties for a chance at start boost.
	if (Movement->IsInputLocked())
	{
		const bool bTryStartBoost = (GameState && GameState->GetKartRaceState() == EKartRaceState::Countdown
			&& GameState->GetCountdownValue() <= 1
			&& Difficulty != EKartAIDifficulty::Easy);
		Kart->SetThrottle(bTryStartBoost ? 1.f : 0.f);
		Kart->SetBrake(0.f);
		Kart->SetSteer(0.f);
		Kart->SetDrift(false);
		return;
	}

	const FVector KartLoc = Kart->GetActorLocation();
	const float CurrentDist = Track->GetClosestDistance(KartLoc);
	const float ForwardSpeed = Movement->GetForwardSpeed();
	const float MaxSpeed = FMath::Max(100.f, Movement->Tuning.MaxSpeed);

	// ---- Unstick reverse manoeuvre if wedged against a wall ----
	if (UnstickReverseTimer > 0.f)
	{
		UnstickReverseTimer = FMath::Max(0.f, UnstickReverseTimer - DeltaSeconds);
		Kart->SetThrottle(0.f);
		Kart->SetBrake(1.f);
		Kart->SetSteer(UnstickSteerSign);
		Kart->SetDrift(false);
		return;
	}

	if (!Movement->IsSpinningOut() && FMath::Abs(ForwardSpeed) < 80.f)
	{
		StuckTimer += DeltaSeconds;
		if (StuckTimer >= 1.6f)
		{
			StuckTimer = 0.f;
			UnstickReverseTimer = 0.65f;
			const FTransform SplineXf = Track->GetTransformAtDistance(CurrentDist);
			const FVector ToCenter = SplineXf.GetLocation() - KartLoc;
			const FVector KartRight = FVector::CrossProduct(Movement->GetGroundNormal(), Movement->GetKartForward()).GetSafeNormal();
			// Counter-steer away from center while reversing so the nose rotates toward the spline.
			UnstickSteerSign = (FVector::DotProduct(ToCenter, KartRight) >= 0.f) ? -1.f : 1.f;
			return;
		}
	}
	else
	{
		StuckTimer = 0.f;
	}

	// ---- Lateral avoidance (nearby karts + track hazards) ----
	UpdateAvoidanceOffsets(Kart, Track, GameState, CurrentDist, DeltaSeconds);

	// ---- Speed-scaled spline look-ahead target ----
	const float LookAheadDist = FMath::Clamp(
		MinLookAheadDistance + FMath::Max(0.f, ForwardSpeed) * LookAheadSpeedFactor,
		MinLookAheadDistance,
		MaxLookAheadDistance);

	const float TargetDist = CurrentDist + LookAheadDist;
	const float HalfUsableWidth = Track->GetTrackWidthAtDistance(TargetDist) * 0.38f;
	const float DesiredLateralOffset = FMath::Clamp(
		BaseRacingLineOffset + OvertakeOffset + HazardAvoidOffset,
		-HalfUsableWidth,
		HalfUsableWidth);
	CurrentLateralOffset = FMath::FInterpTo(CurrentLateralOffset, DesiredLateralOffset, DeltaSeconds, 3.8f);

	const FTransform TargetXf = Track->GetTransformAtDistance(TargetDist);
	const FVector TargetRight = Track->GetRightVectorAtDistance(TargetDist);
	const FVector TargetPos = TargetXf.GetLocation() + TargetRight * CurrentLateralOffset;

	// ---- Steering P-controller ----
	const FVector KartForward = Movement->GetKartForward();
	const FVector KartUp = Movement->GetGroundNormal();
	const FVector KartRight = FVector::CrossProduct(KartUp, KartForward).GetSafeNormal();

	const FVector ToTarget = TargetPos - KartLoc;
	const float LocalForward = FVector::DotProduct(ToTarget, KartForward);
	const float LocalRight = FVector::DotProduct(ToTarget, KartRight);
	const float AngleRad = FMath::Atan2(LocalRight, FMath::Max(1.f, LocalForward));
	const float AngleDeg = FMath::RadiansToDegrees(AngleRad);

	NoisePhase += DeltaSeconds * 1.9f;
	const float Noise = bAutopilot ? 0.f : (FMath::Sin(NoisePhase) * Profile.SteeringNoiseAmp);
	float SteerCmd = FMath::Clamp((AngleDeg / 32.f) + Noise, -1.f, 1.f);

	// ---- Curvature evaluation for throttle/brake & drift ----
	float CurvatureDeg = 0.f;
	float TurnSign = 0.f;
	EvaluateTurnCurvature(Track, CurrentDist, CurvatureDeg, TurnSign);

	float ThrottleCmd = bAutopilot ? 0.85f : 1.f;
	float BrakeCmd = 0.f;

	if (CurvatureDeg > 55.f && ForwardSpeed > MaxSpeed * 0.72f && !Movement->IsDrifting())
	{
		ThrottleCmd = FMath::Lerp(0.55f, 0.85f, Profile.DriftSkill);
		if (FMath::Abs(AngleDeg) > 48.f)
		{
			BrakeCmd = 0.35f;
		}
	}
	else if (FMath::Abs(AngleDeg) > 65.f && ForwardSpeed > MaxSpeed * 0.5f)
	{
		ThrottleCmd = 0.45f;
		BrakeCmd = 0.30f;
	}

	// ---- Automatic drift engagement & mini-turbo tier release ----
	if (DriftCooldown > 0.f)
	{
		DriftCooldown = FMath::Max(0.f, DriftCooldown - DeltaSeconds);
	}

	if (!bAutopilot && !Movement->IsSpinningOut() && !Movement->IsDizzy())
	{
		const float MinDriftEntryAngle = FMath::Lerp(36.f, 18.f, Profile.DriftSkill);
		const float MinEntrySpeed = Movement->Tuning.MinDriftSpeed * 1.15f;

		if (!Movement->IsDrifting())
		{
			if (DriftCooldown <= 0.f
				&& ForwardSpeed > MinEntrySpeed
				&& CurvatureDeg >= MinDriftEntryAngle
				&& FMath::Abs(SteerCmd) >= 0.35f)
			{
				bWantDrift = true;
			}
			else if (CurvatureDeg < MinDriftEntryAngle * 0.7f)
			{
				bWantDrift = false;
			}
		}
		else
		{
			const float DriftDir = Movement->GetDriftDirection();
			const EKartDriftTier CurrentTier = Movement->GetDriftTier();
			const bool bTurnEnded = (CurvatureDeg < 13.f) || (TurnSign != 0.f && (TurnSign * DriftDir) < 0.f);
			const bool bReachedTargetTier = (static_cast<uint8>(CurrentTier) >= static_cast<uint8>(Profile.TargetDriftTier))
				&& (FMath::Abs(AngleDeg) < 20.f);

			if (bTurnEnded || bReachedTargetTier)
			{
				bWantDrift = false;
				DriftCooldown = 0.35f;
			}
			else
			{
				// Modulate steer around drift direction so the kart tracks the corner apex cleanly.
				SteerCmd = FMath::Clamp((AngleDeg / 26.f), -1.f, 1.f);
			}
		}
	}
	else
	{
		bWantDrift = false;
	}

	Kart->SetThrottle(ThrottleCmd);
	Kart->SetBrake(BrakeCmd);
	Kart->SetSteer(SteerCmd);
	Kart->SetDrift(bWantDrift);

	// ---- Item heuristics & rubber-banding ----
	UpdateItemUsage(Kart, GameState, CurvatureDeg, DeltaSeconds);
	UpdateRubberBanding(Kart, Track, DeltaSeconds);
}

void AKartAIController::EvaluateTurnCurvature(
	const ASplineTrackManager* Track,
	float CurrentDist,
	float& OutCurvatureDeg,
	float& OutTurnSign) const
{
	OutCurvatureDeg = 0.f;
	OutTurnSign = 0.f;

	if (!Track)
	{
		return;
	}

	const FTransform NearXf = Track->GetTransformAtDistance(CurrentDist + 250.f);
	const FTransform MidXf = Track->GetTransformAtDistance(CurrentDist + 1100.f);
	const FTransform FarXf = Track->GetTransformAtDistance(CurrentDist + 1950.f);

	const FVector F0 = NearXf.GetUnitAxis(EAxis::X).GetSafeNormal();
	const FVector F1 = MidXf.GetUnitAxis(EAxis::X).GetSafeNormal();
	const FVector F2 = FarXf.GetUnitAxis(EAxis::X).GetSafeNormal();
	const FVector Up = NearXf.GetUnitAxis(EAxis::Z).GetSafeNormal();

	const float AngleNearMid = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(F0, F1), -1.f, 1.f)));
	const float AngleNearFar = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(F0, F2), -1.f, 1.f)));

	if (AngleNearMid >= AngleNearFar)
	{
		OutCurvatureDeg = AngleNearMid;
		const float CrossZ = FVector::DotProduct(FVector::CrossProduct(F0, F1), Up);
		OutTurnSign = (FMath::Abs(CrossZ) > 0.02f) ? FMath::Sign(CrossZ) : 0.f;
	}
	else
	{
		OutCurvatureDeg = AngleNearFar;
		const float CrossZ = FVector::DotProduct(FVector::CrossProduct(F0, F2), Up);
		OutTurnSign = (FMath::Abs(CrossZ) > 0.02f) ? FMath::Sign(CrossZ) : 0.f;
	}
}

void AKartAIController::UpdateAvoidanceOffsets(
	AKartPawn* Kart,
	const ASplineTrackManager* Track,
	const AKartGameState* GameState,
	float CurrentDist,
	float DeltaSeconds)
{
	float TargetOvertake = 0.f;

	if (GameState && Kart && Kart->KartMovement)
	{
		const FVector KartLoc = Kart->GetActorLocation();
		const FVector Forward = Kart->KartMovement->GetKartForward();
		const FVector Right = FVector::CrossProduct(Kart->KartMovement->GetGroundNormal(), Forward).GetSafeNormal();

		float ClosestAhead = 1500.f;
		const TArray<AKartPawn*>& AllKarts = GameState->GetAllKarts();
		for (AKartPawn* Other : AllKarts)
		{
			if (!Other || Other == Kart)
			{
				continue;
			}

			const FVector Delta = Other->GetActorLocation() - KartLoc;
			const float LocalF = FVector::DotProduct(Delta, Forward);
			const float LocalR = FVector::DotProduct(Delta, Right);

			if (LocalF > 60.f && LocalF < ClosestAhead && FMath::Abs(LocalR) < 300.f)
			{
				ClosestAhead = LocalF;
				// Prefer passing on the side opposite the blocking kart, unless that pushes off-track.
				float AvoidSign = (FMath::Abs(LocalR) > 25.f) ? -FMath::Sign(LocalR) : ((BaseRacingLineOffset >= 0.f) ? -1.f : 1.f);
				if (Track)
				{
					const FVector SplineLoc = Track->GetTransformAtDistance(CurrentDist).GetLocation();
					const FVector SplineRight = Track->GetRightVectorAtDistance(CurrentDist);
					const float CurrentTrackLateral = FVector::DotProduct(KartLoc - SplineLoc, SplineRight);
					const float EdgeLimit = Track->GetTrackWidthAtDistance(CurrentDist) * 0.35f;
					if ((CurrentTrackLateral + AvoidSign * 280.f) > EdgeLimit || (CurrentTrackLateral + AvoidSign * 280.f) < -EdgeLimit)
					{
						AvoidSign = -AvoidSign;
					}
				}
				const float Urgency = 1.f - (LocalF / 1500.f);
				TargetOvertake = AvoidSign * (240.f + 160.f * Urgency);
			}
		}
	}

	OvertakeOffset = FMath::FInterpTo(OvertakeOffset, TargetOvertake, DeltaSeconds, 4.0f);

	// Periodic scan for nearby AKartItemActorBase hazards.
	HazardScanTimer -= DeltaSeconds;
	if (HazardScanTimer <= 0.f)
	{
		HazardScanTimer = HazardScanInterval;
		UpdateHazardScan(Kart);
	}
}

void AKartAIController::UpdateHazardScan(AKartPawn* Kart)
{
	HazardAvoidOffset = 0.f;
	bThreatCloseBehind = false;

	UWorld* World = GetWorld();
	if (!World || !Kart || !Kart->KartMovement)
	{
		return;
	}

	const FAIDifficultyProfile Profile = GetDifficultyProfile();
	const FVector KartLoc = Kart->GetActorLocation();
	const FVector Forward = Kart->KartMovement->GetKartForward();
	const FVector Right = FVector::CrossProduct(Kart->KartMovement->GetGroundNormal(), Forward).GetSafeNormal();
	const FVector ScanCenter = KartLoc + Forward * (HazardScanRadius * 0.35f);

	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(KART_CHANNEL_ITEM);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(KartAIHazardScan), false, Kart);
	TArray<FOverlapResult> Overlaps;

	if (!World->OverlapMultiByObjectType(
		Overlaps,
		ScanCenter,
		FQuat::Identity,
		ObjParams,
		FCollisionShape::MakeSphere(HazardScanRadius),
		QueryParams))
	{
		return;
	}

	float BestAvoidOffset = 0.f;
	float BestThreatScore = 0.f;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		const AKartItemActorBase* Hazard = Cast<AKartItemActorBase>(Overlap.GetActor());
		if (!Hazard || !Hazard->IsHazard() || Hazard->IsOwnerImmune(Kart))
		{
			continue;
		}

		const FVector Delta = Hazard->GetActorLocation() - KartLoc;
		const float LocalF = FVector::DotProduct(Delta, Forward);
		const float LocalR = FVector::DotProduct(Delta, Right);
		const float DangerHalfWidth = Hazard->GetHazardRadius() + 180.f;

		// Incoming threat close behind/beside (triggers Tartan Shield defense).
		if (LocalF < 150.f && LocalF > -900.f && FMath::Abs(LocalR) < 350.f)
		{
			const FVector HazardVel = Hazard->GetVelocity();
			if (HazardVel.SizeSquared() > (200.f * 200.f) && FVector::DotProduct(HazardVel.GetSafeNormal(), -Delta.GetSafeNormal()) > 0.5f)
			{
				bThreatCloseBehind = true;
			}
		}

		// Ahead hazard within steering corridor.
		if (LocalF > 40.f && LocalF < HazardScanRadius && FMath::Abs(LocalR) < DangerHalfWidth)
		{
			const float Proximity = 1.f - (LocalF / HazardScanRadius);
			const float ThreatScore = Proximity * (1.f - (FMath::Abs(LocalR) / DangerHalfWidth));
			if (ThreatScore > BestThreatScore)
			{
				BestThreatScore = ThreatScore;
				const float EvadeSign = (FMath::Abs(LocalR) > 15.f) ? -FMath::Sign(LocalR) : ((BaseRacingLineOffset >= 0.f) ? -1.f : 1.f);
				BestAvoidOffset = EvadeSign * (DangerHalfWidth + 140.f) * Profile.HazardAvoidWeight;
			}
		}
	}

	HazardAvoidOffset = BestAvoidOffset;
}

void AKartAIController::UpdateItemUsage(
	AKartPawn* Kart,
	const AKartGameState* GameState,
	float UpcomingCurvatureDeg,
	float DeltaSeconds)
{
	if (ItemUseCooldown > 0.f)
	{
		ItemUseCooldown = FMath::Max(0.f, ItemUseCooldown - DeltaSeconds);
	}

	if (bAutopilot || !Kart || !Kart->ItemComponent || !Kart->KartMovement)
	{
		ItemHoldTimer = 0.f;
		return;
	}

	if (GameState && GameState->GetKartRaceState() != EKartRaceState::Racing)
	{
		ItemHoldTimer = 0.f;
		return;
	}

	UKartItemComponent* ItemComp = Kart->ItemComponent;
	const EKartItemType HeldItem = ItemComp->GetHeldItem();
	if (HeldItem == EKartItemType::None || ItemComp->IsRouletteSpinning())
	{
		ItemHoldTimer = 0.f;
		return;
	}

	ItemHoldTimer += DeltaSeconds;
	const FAIDifficultyProfile Profile = GetDifficultyProfile();
	if (ItemUseCooldown > 0.f || ItemHoldTimer < Profile.ItemReactionDelay)
	{
		return;
	}

	// Scan opponents ahead/behind via AKartGameState.
	bool bTargetAhead = false;
	float ClosestAheadDist = FLT_MAX;
	float ClosestAheadLateral = FLT_MAX;

	bool bTargetBehind = false;
	float ClosestBehindDist = FLT_MAX;

	bool bOpponentVeryClose = false;

	if (GameState)
	{
		const FVector KartLoc = Kart->GetActorLocation();
		const FVector Forward = Kart->KartMovement->GetKartForward();
		const FVector Right = FVector::CrossProduct(Kart->KartMovement->GetGroundNormal(), Forward).GetSafeNormal();

		const TArray<AKartPawn*>& AllKarts = GameState->GetAllKarts();
		for (const AKartPawn* Other : AllKarts)
		{
			if (!Other || Other == Kart)
			{
				continue;
			}

			const FVector Delta = Other->GetActorLocation() - KartLoc;
			const float Dist = Delta.Size();
			if (Dist < 900.f)
			{
				bOpponentVeryClose = true;
			}

			const float LocalF = FVector::DotProduct(Delta, Forward);
			const float LocalR = FVector::DotProduct(Delta, Right);

			if (LocalF > 200.f && LocalF < 2600.f && FMath::Abs(LocalR) < 420.f)
			{
				if (LocalF < ClosestAheadDist)
				{
					bTargetAhead = true;
					ClosestAheadDist = LocalF;
					ClosestAheadLateral = FMath::Abs(LocalR);
				}
			}
			else if (LocalF < -100.f && LocalF > -1400.f && FMath::Abs(LocalR) < 420.f)
			{
				const float BackDist = -LocalF;
				if (BackDist < ClosestBehindDist)
				{
					bTargetBehind = true;
					ClosestBehindDist = BackDist;
				}
			}
		}
	}

	bool bShouldUse = false;
	bool bUseBackward = false;

	switch (HeldItem)
	{
	case EKartItemType::TartanShield:
		if (!ItemComp->IsShieldActive() && (bThreatCloseBehind || (bTargetBehind && ClosestBehindDist < 900.f) || ItemHoldTimer > 2.5f))
		{
			bShouldUse = true;
		}
		break;

	case EKartItemType::EspressoTripleBoost:
		if (!Kart->KartMovement->IsBoosting() && (UpcomingCurvatureDeg < 24.f || ItemHoldTimer > 3.5f))
		{
			bShouldUse = true;
		}
		break;

	case EKartItemType::MooseAntlerRam:
		if (!ItemComp->IsRamActive() && ((bTargetAhead && ClosestAheadDist < 1500.f) || UpcomingCurvatureDeg < 25.f || ItemHoldTimer > 3.0f))
		{
			bShouldUse = true;
		}
		break;

	case EKartItemType::SambaRocket:
		if (Kart->GetPlace() > 1 || ItemHoldTimer > 4.0f)
		{
			bShouldUse = true;
		}
		break;

	case EKartItemType::BagpipeSonicBlast:
		if (bOpponentVeryClose || ItemHoldTimer > 4.5f)
		{
			bShouldUse = true;
		}
		break;

	case EKartItemType::HaggisBomb:
		if (bTargetAhead && ClosestAheadDist < 2000.f)
		{
			bShouldUse = true;
			bUseBackward = false;
		}
		else if (bTargetBehind && ClosestBehindDist < 750.f)
		{
			bShouldUse = true;
			bUseBackward = true;
		}
		else if (ItemHoldTimer > 5.0f)
		{
			bShouldUse = true;
			bUseBackward = (Kart->GetPlace() == 1);
		}
		break;

	case EKartItemType::CurlingStone:
		if (bTargetAhead && ClosestAheadDist < 2400.f && ClosestAheadLateral < 280.f)
		{
			bShouldUse = true;
			bUseBackward = false;
		}
		else if (bTargetBehind && ClosestBehindDist < 1000.f)
		{
			bShouldUse = true;
			bUseBackward = true;
		}
		else if (ItemHoldTimer > 5.0f)
		{
			bShouldUse = true;
			bUseBackward = (Kart->GetPlace() == 1);
		}
		break;

	case EKartItemType::SyrupSlick:
	case EKartItemType::BeaverDam:
		if (bTargetBehind && ClosestBehindDist < 1100.f)
		{
			bShouldUse = true;
			bUseBackward = true;
		}
		else if (UpcomingCurvatureDeg > 25.f || ItemHoldTimer > 4.0f)
		{
			bShouldUse = true;
			bUseBackward = true;
		}
		break;

	default:
		break;
	}

	if (bShouldUse)
	{
		Kart->UseItem(bUseBackward);
		ItemHoldTimer = 0.f;
		ItemUseCooldown = 0.65f;
	}
}

void AKartAIController::UpdateRubberBanding(
	AKartPawn* Kart,
	const ASplineTrackManager* Track,
	float DeltaSeconds)
{
	if (!Kart || !Kart->KartMovement || !Track)
	{
		return;
	}

	if (bAutopilot || !Track->IsRaceRunning())
	{
		CurrentSpeedMultiplier = FMath::FInterpTo(CurrentSpeedMultiplier, 0.92f, DeltaSeconds, 2.0f);
		Kart->KartMovement->SetExternalSpeedMultiplier(CurrentSpeedMultiplier);
		return;
	}

	const FAIDifficultyProfile Profile = GetDifficultyProfile();

	// Locate the leading human racer's progress (fallback to overall leader if no humans).
	float ReferenceDist = Kart->GetRaceDistance();
	bool bFoundHuman = false;
	const TArray<FKartRacerState>& Standings = Track->GetStandings();

	for (const FKartRacerState& State : Standings)
	{
		if (State.bIsHuman)
		{
			ReferenceDist = State.RaceDistance;
			bFoundHuman = true;
			break;
		}
	}

	if (!bFoundHuman && Standings.Num() > 0)
	{
		ReferenceDist = Standings[0].RaceDistance;
	}

	// Positive DeltaDist means this AI is behind the human leader -> speed up smoothly.
	// Negative DeltaDist means this AI is ahead of the human leader -> ease off smoothly.
	const float DeltaDist = ReferenceDist - Kart->GetRaceDistance();
	const float NormalizedDelta = FMath::Clamp(DeltaDist / 6000.f, -1.f, 1.f);

	float TargetMult = Profile.BaseSpeedMultiplier + (NormalizedDelta * 0.12f);
	TargetMult = FMath::Clamp(TargetMult, Profile.RubberBandMin, Profile.RubberBandMax);
	TargetMult = FMath::Clamp(TargetMult, 0.88f, 1.14f);

	CurrentSpeedMultiplier = FMath::FInterpTo(CurrentSpeedMultiplier, TargetMult, DeltaSeconds, 1.5f);
	Kart->KartMovement->SetExternalSpeedMultiplier(CurrentSpeedMultiplier);
}
