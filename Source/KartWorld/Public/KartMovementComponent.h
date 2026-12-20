// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PawnMovementComponent.h"
#include "KartTypes.h"
#include "KartMovementComponent.generated.h"

/**
 * Deterministic arcade kart movement.
 *
 *  - Simulation runs in FIXED sub-steps (FixedStepSeconds, default 1/120 s) fed by an accumulator, so the result
 *    only depends on the input stream (replay / ghost friendly) and never on the frame rate.
 *  - No Chaos / PhysX vehicle involved: a single planar velocity vector in the ground plane, 4-corner line traces for
 *    terrain alignment (spring-damped snapping), box sweeps for walls.
 *  - Features: hop -> 3-tier drift-boost (mini-turbo), boost panels, start boost, off-road slow-down, spinout, dizzy,
 *    slow (syrup), knockback, invulnerability locks (Moose Antler Ram, post-hit grace), external speed multiplier
 *    (AI rubber-banding).
 *
 * Input contract (used by AKartPlayerController via AKartPawn and by AKartAIController):
 *    SetThrottleInput(0..1)  SetBrakeInput(0..1)  SetSteerInput(-1..1)  SetDriftInput(bHeld)
 *    Drift button: press = hop (+ start drift when landing with steer), hold = charge, release = boost.
 */
UCLASS(ClassGroup = (KartWorld), meta = (BlueprintSpawnableComponent))
class KARTWORLD_API UKartMovementComponent : public UPawnMovementComponent
{
	GENERATED_BODY()

public:
	UKartMovementComponent();

	// ---- UActorComponent / UMovementComponent ----
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual float GetMaxSpeed() const override;
	virtual void BeginPlay() override;

	// =========================== Tuning ===========================
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Tuning")
	FKartMovementTuning Tuning;

	/** Fixed simulation step. Do not change at runtime. */
	UPROPERTY(EditDefaultsOnly, Category = "Kart|Tuning", meta = (ClampMin = "0.002", ClampMax = "0.0333"))
	float FixedStepSeconds = 1.f / 120.f;

	/** Collision channel used for the 4 ground probes (ECC_GameTraceChannel1 = "KartGround", default Block). */
	UPROPERTY(EditDefaultsOnly, Category = "Kart|Tuning")
	TEnumAsByte<ECollisionChannel> GroundTraceChannel = ECC_GameTraceChannel1;

	// =========================== Input ===========================
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetThrottleInput(float Value01);
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetBrakeInput(float Value01);
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetSteerInput(float ValueMinus1To1);
	/** true = drift button down. Edge detection (press => hop, release => boost) happens inside the fixed step. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetDriftInput(bool bHeld);

	/** Locks all input (countdown, finished, cutscene). Physics keeps running so the kart coasts / sits on the grid. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetInputLocked(bool bLocked);
	UFUNCTION(BlueprintPure, Category = "Kart|Input")
	bool IsInputLocked() const { return bInputLocked; }

	/** Call when the race goes "GO". If throttle was held for <= StartBoostWindow seconds before GO a start boost is granted. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Boost")
	void NotifyRaceStart();

	// =========================== Effects (low level; gameplay code should go through AKartPawn::ReceiveKartHit) ===========================
	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void ApplyBoost(EKartBoostSource Source, float DurationSeconds, float SpeedMultiplierOverride = 0.f);

	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void ApplySpinout(float DurationSeconds = 0.f);

	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void ApplyDizzy(float DurationSeconds = 0.f);

	/** SpeedMultiplier 0..1 for DurationSeconds (syrup / poutine). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void ApplySlow(float SpeedMultiplier, float DurationSeconds);

	/** Adds a world-space velocity impulse (cm/s), projected to the ground plane when grounded. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void ApplyKnockback(FVector Impulse);

	/** Short grace period (flashing kart). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void GrantInvulnerability(float DurationSeconds);

	/** Indefinite invulnerability held by a named source (e.g. "MooseRam"). Multiple sources stack. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void SetInvulnerabilityLock(FName Source, bool bLocked);

	/** AI rubber-banding / handicap. Clamped to [0.7, 1.3]. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void SetExternalSpeedMultiplier(float Multiplier);

	/** Teleports, zeroes velocity/drift/effects, optionally grants grace invulnerability. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void ResetToTransform(const FTransform& NewTransform, float GraceSeconds = 2.0f);

	/** Cancels boost / drift / hits without moving. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Effects")
	void ClearAllEffects();

	// =========================== Queries ===========================
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	EKartMovementState GetMovementState() const { return MovementState; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	bool IsGrounded() const { return bGrounded; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	bool IsDrifting() const { return bDrifting; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	bool IsBoosting() const { return BoostTimeRemaining > 0.f; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	bool IsSpinningOut() const { return SpinoutTimeRemaining > 0.f; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	bool IsDizzy() const { return DizzyTimeRemaining > 0.f; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	bool IsInvulnerable() const;
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	EKartDriftTier GetDriftTier() const { return DriftTier; }
	/** -1 left, +1 right, 0 none. */
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetDriftDirection() const { return bDrifting ? DriftDirection : 0.f; }
	/** 0..1 towards Tier3. */
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetDriftCharge01() const;
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetForwardSpeed() const { return ForwardSpeed; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetSpeedKph() const { return FMath::Abs(ForwardSpeed) * 0.036f; }
	/** |forward speed| / unboosted max speed. */
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetSpeed01() const;
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetBoostTimeRemaining() const { return BoostTimeRemaining; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetBoost01() const;
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetSteerSmoothed() const { return SteerSmoothed; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	EKartSurface GetSurface() const { return CurrentSurface; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	FVector GetGroundNormal() const { return SmoothedUp; }
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetSlowMultiplier() const { return SlowTimeRemaining > 0.f ? SlowMultiplier : 1.f; }
	/** Cosmetic: extra yaw (deg) applied to the visual mesh during spinouts. */
	UFUNCTION(BlueprintPure, Category = "Kart|Visual")
	float GetVisualYawOffsetDeg() const { return VisualYawOffsetDeg; }
	/** Cosmetic: body roll (deg) from steering / drifting. */
	UFUNCTION(BlueprintPure, Category = "Kart|Visual")
	float GetVisualRollDeg() const { return VisualRollDeg; }
	/** Cosmetic: hop height above the chassis (cm). */
	UFUNCTION(BlueprintPure, Category = "Kart|Visual")
	float GetVisualHopHeight() const { return VisualHopHeight; }
	/** World-space forward vector of the chassis (ground aligned). */
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	FVector GetKartForward() const;
	UFUNCTION(BlueprintPure, Category = "Kart|State")
	float GetExternalSpeedMultiplier() const { return ExternalSpeedMultiplier; }

	// =========================== Events ===========================
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartDriftTierChanged OnDriftTierChanged;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartBoostStarted OnBoostStarted;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSimpleEvent OnBoostEnded;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSimpleEvent OnHopped;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSimpleEvent OnDriftStarted;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSimpleEvent OnDriftEnded;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSimpleEvent OnSpinoutStarted;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSimpleEvent OnSpinoutEnded;
	/** Parameter = impact speed along the surface normal (cm/s). */
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartFloatEvent OnLanded;
	/** Parameter = impact speed (cm/s). */
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartFloatEvent OnWallHit;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartSurfaceChanged OnSurfaceChanged;

protected:
	// ---- fixed-step simulation ----
	void StepSimulation(float Dt);
	void UpdateTimers(float Dt);
	void UpdateGround(float Dt);
	void UpdateDrift(float Dt);
	void UpdateSpeed(float Dt);
	void UpdateSteering(float Dt);
	void MoveKart(float Dt);
	void UpdateVisuals(float Dt);
	void UpdateMovementState();

	void BeginHop();
	void BeginDrift(float Direction);
	void EndDrift(bool bGrantBoost);
	void SetDriftTier(EKartDriftTier NewTier);
	void SetSurface(EKartSurface NewSurface);
	void EndSpinout();
	float ComputeMaxSpeed() const;
	FQuat ComputeKartRotation() const;
	FVector ComputeForward() const;
	EKartSurface ClassifySurface(const FHitResult& Hit) const;

	// ---- state (all deterministic, no RNG) ----
	float AccumulatedTime = 0.f;
	float SimTime = 0.f;

	// inputs
	float ThrottleInput = 0.f;
	float BrakeInput = 0.f;
	float SteerInput = 0.f;
	bool bDriftHeld = false;
	bool bDriftPressedEdge = false;
	bool bDriftHeldPrev = false;
	bool bInputLocked = false;
	float ThrottleHeldTime = 0.f;		// seconds throttle has been held (for start boost)

	// kinematics
	float HeadingYawDeg = 0.f;
	float ForwardSpeed = 0.f;			// along ChassisForward
	FVector SmoothedUp = FVector::UpVector;
	bool bGrounded = false;
	bool bWasGrounded = false;
	float AirTime = 0.f;
	float SteerSmoothed = 0.f;
	EKartSurface CurrentSurface = EKartSurface::Road;
	FVector LastGroundPoint = FVector::ZeroVector;
	float HeightAboveGround = 0.f;
	FVector PendingSnapOffset = FVector::ZeroVector;

	// hop / drift
	bool bHopping = false;
	float PendingDriftDirection = 0.f;
	bool bDrifting = false;
	float DriftDirection = 0.f;
	float DriftCharge = 0.f;
	EKartDriftTier DriftTier = EKartDriftTier::None;

	// boost
	float BoostTimeRemaining = 0.f;
	float BoostTimeTotal = 0.f;
	float BoostMultiplier = 1.f;
	EKartBoostSource LastBoostSource = EKartBoostSource::Other;

	// hits
	float SpinoutTimeRemaining = 0.f;
	float SpinoutTimeTotal = 0.f;
	float DizzyTimeRemaining = 0.f;
	float SlowTimeRemaining = 0.f;
	float SlowMultiplier = 1.f;
	float InvulnerabilityTimeRemaining = 0.f;
	TSet<FName> InvulnerabilityLocks;
	float ExternalSpeedMultiplier = 1.f;

	// cosmetic
	float VisualYawOffsetDeg = 0.f;
	float VisualRollDeg = 0.f;
	float VisualHopHeight = 0.f;
	float VisualHopVelocity = 0.f;

	EKartMovementState MovementState = EKartMovementState::Grounded;
};
