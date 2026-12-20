// Copyright KartWorld Studio. All Rights Reserved.

#include "KartMovementComponent.h"
#include "KartWorld.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Components/PrimitiveComponent.h"

UKartMovementComponent::UKartMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	bAutoRegisterUpdatedComponent = true;
}

void UKartMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UpdatedComponent)
	{
		HeadingYawDeg = UpdatedComponent->GetComponentRotation().Yaw;
		SmoothedUp = UpdatedComponent->GetUpVector().GetSafeNormal();
		if (SmoothedUp.IsNearlyZero())
		{
			SmoothedUp = FVector::UpVector;
		}
	}
}

void UKartMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!UpdatedComponent || ShouldSkipUpdate(DeltaTime))
	{
		return;
	}

	// Clamp incoming frame DeltaTime to prevent spiral-of-death on hitches or debugger breaks.
	const float ClampedDelta = FMath::Clamp(DeltaTime, 0.f, 0.1f);
	AccumulatedTime += ClampedDelta;

	const float Step = FMath::Clamp(FixedStepSeconds, 0.002f, 0.0333f);
	int32 StepsRun = 0;
	constexpr int32 MaxSubstepsPerFrame = 12;

	while (AccumulatedTime >= Step && StepsRun < MaxSubstepsPerFrame)
	{
		StepSimulation(Step);
		AccumulatedTime -= Step;
		SimTime += Step;
		++StepsRun;
	}

	if (StepsRun == MaxSubstepsPerFrame && AccumulatedTime > Step)
	{
		AccumulatedTime = FMath::Fmod(AccumulatedTime, Step);
	}
}

float UKartMovementComponent::GetMaxSpeed() const
{
	return ComputeMaxSpeed();
}

// =====================================================================================
//  Input
// =====================================================================================

void UKartMovementComponent::SetThrottleInput(float Value01)
{
	ThrottleInput = FMath::Clamp(Value01, 0.f, 1.f);
}

void UKartMovementComponent::SetBrakeInput(float Value01)
{
	BrakeInput = FMath::Clamp(Value01, 0.f, 1.f);
}

void UKartMovementComponent::SetSteerInput(float ValueMinus1To1)
{
	SteerInput = FMath::Clamp(ValueMinus1To1, -1.f, 1.f);
}

void UKartMovementComponent::SetDriftInput(bool bHeld)
{
	if (bHeld && !bDriftHeld)
	{
		bDriftPressedEdge = true;
	}
	bDriftHeld = bHeld;
}

void UKartMovementComponent::SetInputLocked(bool bLocked)
{
	bInputLocked = bLocked;
	if (bLocked)
	{
		bDriftPressedEdge = false;
		if (bDrifting)
		{
			EndDrift(false);
		}
	}
}

void UKartMovementComponent::NotifyRaceStart()
{
	// Start boost if the player began holding throttle within Tuning.StartBoostWindow before GO.
	if (ThrottleInput > 0.5f && ThrottleHeldTime > 0.f && ThrottleHeldTime <= Tuning.StartBoostWindow)
	{
		ApplyBoost(EKartBoostSource::StartBoost, Tuning.StartBoostDuration);
		UE_LOG(LogKartPhysics, Verbose, TEXT("Kart %s earned StartBoost (held %.2fs)"), *GetNameSafe(GetOwner()), ThrottleHeldTime);
	}
}

// =====================================================================================
//  Effects
// =====================================================================================

void UKartMovementComponent::ApplyBoost(EKartBoostSource Source, float DurationSeconds, float SpeedMultiplierOverride)
{
	if (DurationSeconds <= 0.f)
	{
		return;
	}

	const float Mult = (SpeedMultiplierOverride > 0.f) ? SpeedMultiplierOverride : Tuning.BoostSpeedMultiplier;
	const bool bWasBoosting = (BoostTimeRemaining > 0.f);

	BoostTimeRemaining = FMath::Max(BoostTimeRemaining, DurationSeconds);
	BoostTimeTotal = FMath::Max(BoostTimeTotal, BoostTimeRemaining);
	BoostMultiplier = bWasBoosting ? FMath::Max(BoostMultiplier, Mult) : Mult;
	LastBoostSource = Source;

	// Boosts clear slow and immediately kick speed forward toward boosted cruise speed.
	SlowTimeRemaining = 0.f;
	SlowMultiplier = 1.f;
	const float TargetKick = Tuning.MaxSpeed * BoostMultiplier * 0.85f;
	if (ForwardSpeed < TargetKick)
	{
		ForwardSpeed = FMath::Lerp(ForwardSpeed, TargetKick, 0.5f);
	}

	OnBoostStarted.Broadcast(Source, DurationSeconds);
}

void UKartMovementComponent::ApplySpinout(float DurationSeconds)
{
	const float Dur = (DurationSeconds > 0.f) ? DurationSeconds : Tuning.SpinoutDuration;
	if (Dur <= 0.f)
	{
		return;
	}

	if (bDrifting)
	{
		EndDrift(false);
	}

	BoostTimeRemaining = 0.f;
	BoostTimeTotal = 0.f;
	BoostMultiplier = 1.f;

	SpinoutTimeRemaining = FMath::Max(SpinoutTimeRemaining, Dur);
	SpinoutTimeTotal = FMath::Max(SpinoutTimeTotal, SpinoutTimeRemaining);
	ForwardSpeed *= 0.35f;
	Velocity *= 0.35f;

	OnSpinoutStarted.Broadcast();
}

void UKartMovementComponent::ApplyDizzy(float DurationSeconds)
{
	const float Dur = (DurationSeconds > 0.f) ? DurationSeconds : Tuning.DizzyDuration;
	if (Dur > 0.f)
	{
		DizzyTimeRemaining = FMath::Max(DizzyTimeRemaining, Dur);
	}
}

void UKartMovementComponent::ApplySlow(float InSpeedMultiplier, float DurationSeconds)
{
	if (DurationSeconds <= 0.f)
	{
		return;
	}
	SlowMultiplier = FMath::Clamp(InSpeedMultiplier, 0.2f, 1.f);
	SlowTimeRemaining = FMath::Max(SlowTimeRemaining, DurationSeconds);
}

void UKartMovementComponent::ApplyKnockback(FVector Impulse)
{
	if (Impulse.IsNearlyZero())
	{
		return;
	}

	if (bGrounded && Impulse.Z < 200.f)
	{
		Impulse = FVector::VectorPlaneProject(Impulse, SmoothedUp);
	}
	else if (Impulse.Z >= 200.f)
	{
		bGrounded = false;
	}

	Velocity += Impulse;
	ForwardSpeed = FVector::DotProduct(Velocity, ComputeForward());
}

void UKartMovementComponent::GrantInvulnerability(float DurationSeconds)
{
	if (DurationSeconds > 0.f)
	{
		InvulnerabilityTimeRemaining = FMath::Max(InvulnerabilityTimeRemaining, DurationSeconds);
	}
}

void UKartMovementComponent::SetInvulnerabilityLock(FName Source, bool bLocked)
{
	if (Source.IsNone())
	{
		return;
	}
	if (bLocked)
	{
		InvulnerabilityLocks.Add(Source);
	}
	else
	{
		InvulnerabilityLocks.Remove(Source);
	}
}

void UKartMovementComponent::SetExternalSpeedMultiplier(float Multiplier)
{
	ExternalSpeedMultiplier = FMath::Clamp(Multiplier, 0.7f, 1.3f);
}

void UKartMovementComponent::ResetToTransform(const FTransform& NewTransform, float GraceSeconds)
{
	ClearAllEffects();

	Velocity = FVector::ZeroVector;
	ForwardSpeed = 0.f;
	SteerSmoothed = 0.f;
	VisualYawOffsetDeg = 0.f;
	VisualRollDeg = 0.f;
	VisualHopHeight = 0.f;
	VisualHopVelocity = 0.f;
	bHopping = false;
	bGrounded = false;
	bWasGrounded = false;
	AirTime = 0.f;
	PendingSnapOffset = FVector::ZeroVector;

	HeadingYawDeg = NewTransform.Rotator().Yaw;
	SmoothedUp = NewTransform.GetUnitAxis(EAxis::Z).GetSafeNormal();
	if (SmoothedUp.IsNearlyZero())
	{
		SmoothedUp = FVector::UpVector;
	}

	if (UpdatedComponent)
	{
		UpdatedComponent->SetWorldLocationAndRotation(
			NewTransform.GetLocation() + SmoothedUp * Tuning.RideHeight,
			ComputeKartRotation(),
			false,
			nullptr,
			ETeleportType::TeleportPhysics);
	}

	if (GraceSeconds > 0.f)
	{
		GrantInvulnerability(GraceSeconds);
	}
}

void UKartMovementComponent::ClearAllEffects()
{
	if (bDrifting)
	{
		EndDrift(false);
	}
	if (BoostTimeRemaining > 0.f)
	{
		BoostTimeRemaining = 0.f;
		BoostTimeTotal = 0.f;
		BoostMultiplier = 1.f;
		OnBoostEnded.Broadcast();
	}
	if (SpinoutTimeRemaining > 0.f)
	{
		SpinoutTimeRemaining = 0.f;
		SpinoutTimeTotal = 0.f;
		VisualYawOffsetDeg = 0.f;
		OnSpinoutEnded.Broadcast();
	}
	DizzyTimeRemaining = 0.f;
	SlowTimeRemaining = 0.f;
	SlowMultiplier = 1.f;
	InvulnerabilityTimeRemaining = 0.f;
	InvulnerabilityLocks.Reset();
}

// =====================================================================================
//  Queries
// =====================================================================================

bool UKartMovementComponent::IsInvulnerable() const
{
	return InvulnerabilityTimeRemaining > 0.f || InvulnerabilityLocks.Num() > 0;
}

float UKartMovementComponent::GetDriftCharge01() const
{
	if (!bDrifting || Tuning.Tier3Charge <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	return FMath::Clamp(DriftCharge / Tuning.Tier3Charge, 0.f, 1.f);
}

float UKartMovementComponent::GetSpeed01() const
{
	if (Tuning.MaxSpeed <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	return FMath::Abs(ForwardSpeed) / Tuning.MaxSpeed;
}

float UKartMovementComponent::GetBoost01() const
{
	if (BoostTimeRemaining <= 0.f || BoostTimeTotal <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	return FMath::Clamp(BoostTimeRemaining / BoostTimeTotal, 0.f, 1.f);
}

FVector UKartMovementComponent::GetKartForward() const
{
	return ComputeForward();
}

// =====================================================================================
//  Fixed-Step Simulation
// =====================================================================================

void UKartMovementComponent::StepSimulation(float Dt)
{
	UpdateTimers(Dt);
	UpdateGround(Dt);
	UpdateDrift(Dt);
	UpdateSteering(Dt);
	UpdateSpeed(Dt);
	MoveKart(Dt);
	UpdateVisuals(Dt);
	UpdateMovementState();

	bDriftPressedEdge = false;
	bDriftHeldPrev = bDriftHeld;
}

void UKartMovementComponent::UpdateTimers(float Dt)
{
	// Track throttle hold duration even while locked during countdown for StartBoost timing.
	if (ThrottleInput > 0.5f)
	{
		ThrottleHeldTime += Dt;
	}
	else
	{
		ThrottleHeldTime = 0.f;
	}

	if (BoostTimeRemaining > 0.f)
	{
		BoostTimeRemaining -= Dt;
		if (BoostTimeRemaining <= 0.f)
		{
			BoostTimeRemaining = 0.f;
			BoostTimeTotal = 0.f;
			BoostMultiplier = 1.f;
			OnBoostEnded.Broadcast();
		}
	}

	if (SpinoutTimeRemaining > 0.f)
	{
		SpinoutTimeRemaining -= Dt;
		if (SpinoutTimeRemaining <= 0.f)
		{
			EndSpinout();
		}
	}

	if (DizzyTimeRemaining > 0.f)
	{
		DizzyTimeRemaining = FMath::Max(0.f, DizzyTimeRemaining - Dt);
	}

	if (SlowTimeRemaining > 0.f)
	{
		SlowTimeRemaining -= Dt;
		if (SlowTimeRemaining <= 0.f)
		{
			SlowTimeRemaining = 0.f;
			SlowMultiplier = 1.f;
		}
	}

	if (InvulnerabilityTimeRemaining > 0.f)
	{
		InvulnerabilityTimeRemaining = FMath::Max(0.f, InvulnerabilityTimeRemaining - Dt);
	}
}

void UKartMovementComponent::UpdateGround(float Dt)
{
	UWorld* World = GetWorld();
	if (!World || !UpdatedComponent)
	{
		return;
	}

	bWasGrounded = bGrounded;
	PendingSnapOffset = FVector::ZeroVector;

	const FVector Location = UpdatedComponent->GetComponentLocation();
	const FVector Forward = ComputeForward();
	const FVector Right = FVector::CrossProduct(SmoothedUp, Forward).GetSafeNormal();
	const FVector TraceUp = SmoothedUp;

	// 4-corner wheel probes + center probe fallback.
	const FVector CornerOffsets[4] = {
		Forward * Tuning.WheelHalfBase - Right * Tuning.WheelHalfTrack,
		Forward * Tuning.WheelHalfBase + Right * Tuning.WheelHalfTrack,
		-Forward * Tuning.WheelHalfBase - Right * Tuning.WheelHalfTrack,
		-Forward * Tuning.WheelHalfBase + Right * Tuning.WheelHalfTrack
	};

	FCollisionQueryParams Params(SCENE_QUERY_STAT(KartGroundProbe), false, GetOwner());
	Params.bReturnPhysicalMaterial = true;

	const float TraceStartOffset = 25.f;
	const float TraceLength = TraceStartOffset + Tuning.RideHeight + Tuning.GroundTraceExtra;
	const float MinUpDot = FMath::Cos(FMath::DegreesToRadians(Tuning.MaxGroundAngleDeg));

	FVector NormalSum = FVector::ZeroVector;
	FVector PointSum = FVector::ZeroVector;
	int32 ValidHits = 0;
	FHitResult BestCenterHit;
	bool bHaveSurfaceHit = false;

	for (int32 i = 0; i < 4; ++i)
	{
		const FVector Start = Location + CornerOffsets[i] + TraceUp * TraceStartOffset;
		const FVector End = Start - TraceUp * TraceLength;

		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Start, End, GroundTraceChannel, Params))
		{
			if (Hit.ImpactNormal.Z >= MinUpDot)
			{
				NormalSum += Hit.ImpactNormal;
				PointSum += Hit.ImpactPoint;
				++ValidHits;
				if (!bHaveSurfaceHit)
				{
					BestCenterHit = Hit;
					bHaveSurfaceHit = true;
				}
			}
		}
	}

	// Center trace for reliable surface classification (e.g. narrow boost panels).
	{
		const FVector Start = Location + TraceUp * TraceStartOffset;
		const FVector End = Start - TraceUp * TraceLength;
		FHitResult CenterHit;
		if (World->LineTraceSingleByChannel(CenterHit, Start, End, GroundTraceChannel, Params))
		{
			if (CenterHit.ImpactNormal.Z >= MinUpDot)
			{
				BestCenterHit = CenterHit;
				bHaveSurfaceHit = true;
				if (ValidHits == 0)
				{
					NormalSum = CenterHit.ImpactNormal;
					PointSum = CenterHit.ImpactPoint;
					ValidHits = 1;
				}
			}
		}
	}

	const float VerticalVelAlongUp = FVector::DotProduct(Velocity, TraceUp);

	if (ValidHits > 0 && VerticalVelAlongUp <= 250.f)
	{
		const FVector AvgNormal = NormalSum.GetSafeNormal();
		const FVector AvgPoint = PointSum / static_cast<float>(ValidHits);
		const float DistToPlane = FVector::DotProduct(Location - AvgPoint, AvgNormal);

		if (DistToPlane <= Tuning.RideHeight + (bWasGrounded ? Tuning.GroundTraceExtra : 15.f))
		{
			bGrounded = true;
			LastGroundPoint = AvgPoint;
			HeightAboveGround = FMath::Max(0.f, DistToPlane);

			// Smooth chassis normal to terrain slope.
			SmoothedUp = FMath::VInterpTo(SmoothedUp, AvgNormal, Dt, Tuning.AlignSpeed).GetSafeNormal();
			if (SmoothedUp.IsNearlyZero())
			{
				SmoothedUp = FVector::UpVector;
			}

			// Spring-damped snap offset toward target RideHeight.
			const float HeightError = Tuning.RideHeight - DistToPlane;
			PendingSnapOffset = AvgNormal * (HeightError * FMath::Clamp(Dt * 18.f, 0.f, 1.f));

			// Project velocity onto ground plane when landing.
			if (!bWasGrounded)
			{
				const float ImpactSpeed = FMath::Max(0.f, -FVector::DotProduct(Velocity, AvgNormal));
				if (ImpactSpeed > 120.f)
				{
					OnLanded.Broadcast(ImpactSpeed);
				}
			}

			Velocity = FVector::VectorPlaneProject(Velocity, SmoothedUp);
			AirTime = 0.f;

			if (bHaveSurfaceHit)
			{
				const EKartSurface NewSurface = ClassifySurface(BestCenterHit);
				SetSurface(NewSurface);
				if (NewSurface == EKartSurface::BoostPanel)
				{
					ApplyBoost(EKartBoostSource::BoostPanel, Tuning.BoostPanelDuration);
				}
			}
			return;
		}
	}

	// Airborne
	bGrounded = false;
	AirTime += Dt;
	SmoothedUp = FMath::VInterpTo(SmoothedUp, FVector::UpVector, Dt, Tuning.AlignSpeed * 0.35f).GetSafeNormal();
	if (SmoothedUp.IsNearlyZero())
	{
		SmoothedUp = FVector::UpVector;
	}
}

void UKartMovementComponent::UpdateDrift(float Dt)
{
	if (bInputLocked || SpinoutTimeRemaining > 0.f)
	{
		if (bDrifting)
		{
			EndDrift(false);
		}
		return;
	}

	// 1) Hop trigger on drift button press while grounded.
	if (bDriftPressedEdge && bGrounded && !bHopping && !bDrifting)
	{
		BeginHop();
	}

	// 2) Visual hop parabolic arc; when the hop lands, enter drift if drift button is held & steering.
	if (bHopping)
	{
		VisualHopVelocity -= Tuning.Gravity * Dt;
		VisualHopHeight += VisualHopVelocity * Dt;

		if (FMath::Abs(SteerInput) > 0.15f && FMath::IsNearlyZero(PendingDriftDirection))
		{
			PendingDriftDirection = FMath::Sign(SteerInput);
		}

		if (VisualHopHeight <= 0.f)
		{
			VisualHopHeight = 0.f;
			VisualHopVelocity = 0.f;
			bHopping = false;

			const float Dir = !FMath::IsNearlyZero(PendingDriftDirection)
				? PendingDriftDirection
				: (FMath::Abs(SteerInput) > 0.15f ? FMath::Sign(SteerInput) : 0.f);

			if (bDriftHeld && bGrounded && ForwardSpeed >= Tuning.MinDriftSpeed && !FMath::IsNearlyZero(Dir))
			{
				BeginDrift(Dir);
			}
			PendingDriftDirection = 0.f;
		}
	}

	// 3) Active drift maintenance & charge accumulation.
	if (bDrifting)
	{
		if (!bDriftHeld)
		{
			EndDrift(true);
		}
		else if (ForwardSpeed < Tuning.MinDriftSpeed * 0.65f)
		{
			EndDrift(false);
		}
		else if (bGrounded)
		{
			// Tightening into the corner charges faster than counter-steering wide.
			const float SameSide = SteerInput * DriftDirection; // -1 (counter-steer) .. +1 (tighten)
			const float ChargeScale = FMath::Lerp(0.45f, 1.35f, (SameSide + 1.f) * 0.5f);
			DriftCharge += Tuning.DriftChargeRate * ChargeScale * Dt;

			EKartDriftTier NewTier = EKartDriftTier::None;
			if (DriftCharge >= Tuning.Tier3Charge)
			{
				NewTier = EKartDriftTier::Tier3;
			}
			else if (DriftCharge >= Tuning.Tier2Charge)
			{
				NewTier = EKartDriftTier::Tier2;
			}
			else if (DriftCharge >= Tuning.Tier1Charge)
			{
				NewTier = EKartDriftTier::Tier1;
			}
			SetDriftTier(NewTier);
		}
	}
}

void UKartMovementComponent::UpdateSteering(float Dt)
{
	float EffectiveSteer = (bInputLocked || SpinoutTimeRemaining > 0.f) ? 0.f : SteerInput;
	if (DizzyTimeRemaining > 0.f)
	{
		EffectiveSteer = -EffectiveSteer;
	}

	SteerSmoothed = FMath::FInterpTo(SteerSmoothed, EffectiveSteer, Dt, Tuning.SteerResponse);

	if (SpinoutTimeRemaining > 0.f || bInputLocked)
	{
		return;
	}

	const float SpeedRatio = FMath::Clamp(FMath::Abs(ForwardSpeed) / FMath::Max(1.f, Tuning.MaxSpeed), 0.f, 1.f);
	float YawRateDeg = 0.f;

	if (bDrifting)
	{
		// Base turn in drift direction + player widens/tightens with stick.
		YawRateDeg = (DriftDirection * Tuning.DriftBaseTurnRate) + (SteerSmoothed * Tuning.DriftSteerRange);
	}
	else if (FMath::Abs(ForwardSpeed) > 20.f)
	{
		const float TurnRate = FMath::Lerp(Tuning.TurnRateLow, Tuning.TurnRateHigh, SpeedRatio);
		const float ReverseSign = (ForwardSpeed < -10.f) ? -1.f : 1.f;
		// Slight speed ramp so stationary karts don't spin in place.
		const float LowSpeedScale = FMath::Clamp(FMath::Abs(ForwardSpeed) / 300.f, 0.2f, 1.f);
		YawRateDeg = SteerSmoothed * TurnRate * LowSpeedScale * ReverseSign;
	}

	if (!bGrounded)
	{
		YawRateDeg *= 0.35f;
	}

	HeadingYawDeg = FMath::UnwindDegrees(HeadingYawDeg + YawRateDeg * Dt);
}

void UKartMovementComponent::UpdateSpeed(float Dt)
{
	const FVector Forward = ComputeForward();
	const FVector Right = FVector::CrossProduct(SmoothedUp, Forward).GetSafeNormal();

	if (!bGrounded)
	{
		// Ballistic flight under arcade gravity.
		Velocity.Z -= Tuning.Gravity * Dt;
		ForwardSpeed = FVector::DotProduct(Velocity, Forward);
		return;
	}

	// Decompose current planar velocity into forward & lateral components.
	ForwardSpeed = FVector::DotProduct(Velocity, Forward);
	float LateralSpeed = FVector::DotProduct(Velocity, Right);

	const float EffectiveThrottle = (bInputLocked || SpinoutTimeRemaining > 0.f) ? 0.f : ThrottleInput;
	const float EffectiveBrake = (bInputLocked || SpinoutTimeRemaining > 0.f) ? 0.f : BrakeInput;

	const float TargetMaxSpeed = ComputeMaxSpeed();
	const bool bIsBoost = (BoostTimeRemaining > 0.f);

	if (SpinoutTimeRemaining > 0.f)
	{
		// Rapidly bleed speed during spinout.
		ForwardSpeed = FMath::FInterpConstantTo(ForwardSpeed, 0.f, Dt, Tuning.BrakeDeceleration * 0.6f);
	}
	else if (bIsBoost)
	{
		// Boost actively pushes speed up to boosted max even if throttle isn't fully pressed.
		const float Accel = Tuning.Acceleration * Tuning.BoostAccelerationMultiplier;
		if (ForwardSpeed < TargetMaxSpeed)
		{
			ForwardSpeed = FMath::Min(TargetMaxSpeed, ForwardSpeed + Accel * Dt);
		}
		else
		{
			ForwardSpeed = FMath::FInterpConstantTo(ForwardSpeed, TargetMaxSpeed, Dt, Tuning.CoastDeceleration);
		}
	}
	else if (EffectiveThrottle > KINDA_SMALL_NUMBER && EffectiveBrake <= 0.1f)
	{
		if (ForwardSpeed < 0.f)
		{
			ForwardSpeed += Tuning.BrakeDeceleration * EffectiveThrottle * Dt;
		}
		else if (ForwardSpeed < TargetMaxSpeed)
		{
			// Arcade torque curve: strong launch off the line, smooth taper near top speed.
			const float SpeedFrac = FMath::Clamp(ForwardSpeed / FMath::Max(1.f, TargetMaxSpeed), 0.f, 1.f);
			const float Curve = FMath::Lerp(1.35f, 0.45f, SpeedFrac);
			ForwardSpeed = FMath::Min(TargetMaxSpeed, ForwardSpeed + Tuning.Acceleration * Curve * EffectiveThrottle * Dt);
		}
		else
		{
			// Overspeed (e.g. just exited boost or entered off-road): bleed back down smoothly.
			const float OverspeedDrag = (CurrentSurface == EKartSurface::OffRoad || CurrentSurface == EKartSurface::Syrup)
				? Tuning.OffRoadDrag
				: Tuning.CoastDeceleration * 1.5f;
			ForwardSpeed = FMath::FInterpConstantTo(ForwardSpeed, TargetMaxSpeed, Dt, OverspeedDrag);
		}
	}
	else if (EffectiveBrake > KINDA_SMALL_NUMBER)
	{
		if (ForwardSpeed > 25.f)
		{
			ForwardSpeed = FMath::Max(0.f, ForwardSpeed - Tuning.BrakeDeceleration * EffectiveBrake * Dt);
		}
		else
		{
			ForwardSpeed = FMath::Max(-Tuning.MaxReverseSpeed, ForwardSpeed - Tuning.ReverseAcceleration * EffectiveBrake * Dt);
		}
	}
	else
	{
		const float Drag = (CurrentSurface == EKartSurface::OffRoad)
			? (Tuning.CoastDeceleration + Tuning.OffRoadDrag)
			: Tuning.CoastDeceleration;
		ForwardSpeed = FMath::FInterpConstantTo(ForwardSpeed, 0.f, Dt, Drag);
	}

	// Lateral grip (decays side-slip toward zero; lower on ice and while drifting).
	float ActiveGrip = bDrifting ? Tuning.DriftGrip : Tuning.Grip;
	if (CurrentSurface == EKartSurface::Ice)
	{
		ActiveGrip *= Tuning.IceGripMultiplier;
	}
	else if (CurrentSurface == EKartSurface::Syrup)
	{
		ActiveGrip *= 0.6f;
	}

	LateralSpeed = FMath::FInterpTo(LateralSpeed, 0.f, Dt, ActiveGrip);

	Velocity = Forward * ForwardSpeed + Right * LateralSpeed;
}

void UKartMovementComponent::MoveKart(float Dt)
{
	if (!UpdatedComponent)
	{
		return;
	}

	const FQuat TargetRot = ComputeKartRotation();
	const FVector Delta = Velocity * Dt + PendingSnapOffset;

	FHitResult Hit(1.f);
	SafeMoveUpdatedComponent(Delta, TargetRot, true, Hit);

	if (Hit.IsValidBlockingHit())
	{
		const float MinUpDot = FMath::Cos(FMath::DegreesToRadians(Tuning.MaxGroundAngleDeg));
		const bool bIsWall = (Hit.ImpactNormal.Z < MinUpDot);

		if (bIsWall)
		{
			const float ImpactNormalSpeed = -FVector::DotProduct(Velocity, Hit.ImpactNormal);
			if (ImpactNormalSpeed > 150.f)
			{
				OnWallHit.Broadcast(ImpactNormalSpeed);
			}

			// Glancing wall scrape + mild bounce so karts never stick to track walls.
			const float SpeedMag = Velocity.Size();
			const float Incidence = (SpeedMag > 1.f) ? FMath::Clamp(ImpactNormalSpeed / SpeedMag, 0.f, 1.f) : 0.f;
			const float SpeedKeep = 1.f - (Incidence * Tuning.WallScrapeSpeedLoss);

			const FVector Tangential = FVector::VectorPlaneProject(Velocity, Hit.ImpactNormal);
			Velocity = Tangential * SpeedKeep + Hit.ImpactNormal * (FMath::Max(0.f, ImpactNormalSpeed) * Tuning.WallBounce);
			ForwardSpeed = FVector::DotProduct(Velocity, ComputeForward());
		}

		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}
}

void UKartMovementComponent::UpdateVisuals(float Dt)
{
	if (SpinoutTimeRemaining > 0.f && SpinoutTimeTotal > KINDA_SMALL_NUMBER)
	{
		const float Alpha = 1.f - FMath::Clamp(SpinoutTimeRemaining / SpinoutTimeTotal, 0.f, 1.f);
		VisualYawOffsetDeg = Alpha * Tuning.SpinoutRevolutions * 360.f;
	}
	else
	{
		VisualYawOffsetDeg = FMath::FInterpTo(VisualYawOffsetDeg, 0.f, Dt, 12.f);
	}

	const float TargetRoll = bDrifting
		? (DriftDirection * 10.f + SteerSmoothed * 4.f)
		: (SteerSmoothed * 6.f * FMath::Clamp(GetSpeed01(), 0.f, 1.f));
	VisualRollDeg = FMath::FInterpTo(VisualRollDeg, TargetRoll, Dt, 10.f);
}

void UKartMovementComponent::UpdateMovementState()
{
	if (bInputLocked)
	{
		MovementState = EKartMovementState::Disabled;
	}
	else if (SpinoutTimeRemaining > 0.f)
	{
		MovementState = EKartMovementState::Spinout;
	}
	else if (DizzyTimeRemaining > 0.f)
	{
		MovementState = EKartMovementState::Dizzy;
	}
	else if (bDrifting)
	{
		MovementState = EKartMovementState::Drifting;
	}
	else if (bHopping)
	{
		MovementState = EKartMovementState::Hopping;
	}
	else if (!bGrounded)
	{
		MovementState = EKartMovementState::Airborne;
	}
	else
	{
		MovementState = EKartMovementState::Grounded;
	}
}

// =====================================================================================
//  Helpers
// =====================================================================================

void UKartMovementComponent::BeginHop()
{
	bHopping = true;
	VisualHopHeight = 0.f;
	VisualHopVelocity = Tuning.HopVelocity;
	PendingDriftDirection = (FMath::Abs(SteerInput) > 0.15f) ? FMath::Sign(SteerInput) : 0.f;
	OnHopped.Broadcast();
}

void UKartMovementComponent::BeginDrift(float Direction)
{
	bDrifting = true;
	DriftDirection = (Direction >= 0.f) ? 1.f : -1.f;
	DriftCharge = 0.f;
	SetDriftTier(EKartDriftTier::None);
	OnDriftStarted.Broadcast();
}

void UKartMovementComponent::EndDrift(bool bGrantBoost)
{
	const EKartDriftTier AchievedTier = DriftTier;

	bDrifting = false;
	DriftDirection = 0.f;
	DriftCharge = 0.f;
	SetDriftTier(EKartDriftTier::None);
	OnDriftEnded.Broadcast();

	if (bGrantBoost)
	{
		switch (AchievedTier)
		{
		case EKartDriftTier::Tier1:
			ApplyBoost(EKartBoostSource::DriftTier1, Tuning.Tier1BoostTime);
			break;
		case EKartDriftTier::Tier2:
			ApplyBoost(EKartBoostSource::DriftTier2, Tuning.Tier2BoostTime);
			break;
		case EKartDriftTier::Tier3:
			ApplyBoost(EKartBoostSource::DriftTier3, Tuning.Tier3BoostTime);
			break;
		default:
			break;
		}
	}
}

void UKartMovementComponent::SetDriftTier(EKartDriftTier NewTier)
{
	if (DriftTier != NewTier)
	{
		DriftTier = NewTier;
		OnDriftTierChanged.Broadcast(NewTier);
	}
}

void UKartMovementComponent::SetSurface(EKartSurface NewSurface)
{
	if (CurrentSurface != NewSurface)
	{
		CurrentSurface = NewSurface;
		OnSurfaceChanged.Broadcast(NewSurface);
	}
}

void UKartMovementComponent::EndSpinout()
{
	SpinoutTimeRemaining = 0.f;
	SpinoutTimeTotal = 0.f;
	VisualYawOffsetDeg = 0.f;
	GrantInvulnerability(Tuning.PostHitInvulnerability);
	OnSpinoutEnded.Broadcast();
}

float UKartMovementComponent::ComputeMaxSpeed() const
{
	float Speed = Tuning.MaxSpeed * ExternalSpeedMultiplier;

	const bool bIsBoost = (BoostTimeRemaining > 0.f);
	if (bIsBoost)
	{
		// Boosting overrides off-road & syrup drag (classic arcade shortcut mechanic!).
		Speed *= BoostMultiplier;
	}
	else
	{
		if (CurrentSurface == EKartSurface::OffRoad)
		{
			Speed *= Tuning.OffRoadSpeedMultiplier;
		}
		else if (CurrentSurface == EKartSurface::Syrup)
		{
			Speed *= FMath::Min(Tuning.OffRoadSpeedMultiplier, 0.5f);
		}

		if (SlowTimeRemaining > 0.f)
		{
			Speed *= SlowMultiplier;
		}
	}

	return Speed;
}

FVector UKartMovementComponent::ComputeForward() const
{
	const float Rad = FMath::DegreesToRadians(HeadingYawDeg);
	const FVector FlatForward(FMath::Cos(Rad), FMath::Sin(Rad), 0.f);
	FVector Projected = FVector::VectorPlaneProject(FlatForward, SmoothedUp);
	if (Projected.IsNearlyZero())
	{
		Projected = FVector::ForwardVector;
	}
	return Projected.GetSafeNormal();
}

FQuat UKartMovementComponent::ComputeKartRotation() const
{
	const FVector Forward = ComputeForward();
	return FRotationMatrix::MakeFromXZ(Forward, SmoothedUp).ToQuat();
}

EKartSurface UKartMovementComponent::ClassifySurface(const FHitResult& Hit) const
{
	if (const UPhysicalMaterial* PhysMat = Hit.PhysMaterial.Get())
	{
		switch (PhysMat->SurfaceType)
		{
		case SurfaceType1:	return EKartSurface::Road;
		case SurfaceType2:	return EKartSurface::OffRoad;
		case SurfaceType3:	return EKartSurface::BoostPanel;
		case SurfaceType4:	return EKartSurface::Ice;
		case SurfaceType5:	return EKartSurface::Syrup;
		default:			break;
		}
	}
	return EKartSurface::Road;
}
