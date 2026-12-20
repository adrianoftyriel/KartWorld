// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "KartItemActorBase.h"
#include "KartItemActors.generated.h"

class AKartPawn;
class UBoxComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USoundBase;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

// =====================================================================================
//  1. Haggis Bomb (Scotland) - Parabolic arc lob / rear drop -> explosion + dizzy cloud
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API AHaggisBomb : public AKartItemActorBase
{
	GENERATED_BODY()

public:
	AHaggisBomb();

	virtual void Tick(float DeltaSeconds) override;
	virtual FVector GetVelocity() const override { return bDetonated ? FVector::ZeroVector : ProjectileVelocity; }
	virtual void OnKartHit(AKartPawn* HitKart) override;

	UFUNCTION(BlueprintCallable, Category = "Item|HaggisBomb")
	void Detonate();

	UFUNCTION(BlueprintPure, Category = "Item|HaggisBomb")
	bool HasDetonated() const { return bDetonated; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb")
	float LobForwardSpeed = 1900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb")
	float LobUpSpeed = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb")
	float RearDropSpeed = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb")
	float RearDropUpSpeed = 280.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb")
	float Gravity = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb")
	int32 MaxBounces = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BounceRestitution = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb", meta = (ClampMin = "0.1"))
	float FuseSeconds = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb", meta = (ClampMin = "50.0"))
	float ExplosionRadius = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb")
	float ExplosionImpulse = 950.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb", meta = (ClampMin = "50.0"))
	float DizzyCloudRadius = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb", meta = (ClampMin = "0.5"))
	float DizzyCloudDuration = 4.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb", meta = (ClampMin = "0.5"))
	float DizzyEffectDuration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb|VFX")
	TObjectPtr<UNiagaraSystem> DizzyCloudVFXSystem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|HaggisBomb|Audio")
	TObjectPtr<USoundBase> BounceSound;

protected:
	virtual void OnItemInitialized() override;
	virtual void OnLifetimeExpired() override;

	void UpdateDizzyCloud();

	UPROPERTY(Transient)
	FVector ProjectileVelocity = FVector::ZeroVector;

	UPROPERTY(Transient)
	int32 BouncesRemaining = 1;

	UPROPERTY(Transient)
	bool bDetonated = false;

	UPROPERTY(Transient)
	float DetonationAge = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SpawnedCloudVFX;

	TSet<TWeakObjectPtr<AKartPawn>> DizzyAffectedKarts;
};

// =====================================================================================
//  2. Bagpipe Sonic Blast (Scotland) - Expanding cone + inner ring shockwave
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API ABagpipeSonicBlast : public AKartItemActorBase
{
	GENERATED_BODY()

public:
	ABagpipeSonicBlast();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnKartHit(AKartPawn* HitKart) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BagpipeSonicBlast", meta = (ClampMin = "100.0"))
	float MaxRange = 1400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BagpipeSonicBlast", meta = (ClampMin = "50.0"))
	float StartRadius = 160.f;

	/** Full 360-degree inner blast radius around the kart so adjacent racers are always blasted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BagpipeSonicBlast", meta = (ClampMin = "50.0"))
	float InnerRingRadius = 380.f;

	/** Cone half-angle (degrees) for the forward (or backward) directional shockwave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BagpipeSonicBlast", meta = (ClampMin = "5.0", ClampMax = "180.0"))
	float ConeHalfAngleDeg = 55.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BagpipeSonicBlast", meta = (ClampMin = "0.1"))
	float ExpandDuration = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BagpipeSonicBlast")
	float KnockbackSpeed = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BagpipeSonicBlast")
	float KnockbackUpSpeed = 280.f;

protected:
	virtual void OnItemInitialized() override;

	UPROPERTY(Transient)
	float CurrentRadius = 160.f;

	UPROPERTY(Transient)
	FVector BlastDirection = FVector::ForwardVector;

	UPROPERTY(Transient)
	FVector BaseVisualScale = FVector::OneVector;

	TSet<TWeakObjectPtr<AKartPawn>> BlastedKarts;
};

// =====================================================================================
//  3. Maple Syrup / Poutine Slick (Canada) - Ground-snapped slowing slip hazard
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API ASyrupSlick : public AKartItemActorBase
{
	GENERATED_BODY()

public:
	ASyrupSlick();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnKartHit(AKartPawn* HitKart) override;

	/** If true, drops behind kart even when UseItem(false) is pressed; if false, lobs forward slightly on UseItem(false). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick")
	bool bDropBehindByDefault = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick")
	float RearDropDistance = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick")
	float ForwardLobSpeed = 1350.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick")
	float ForwardLobUpSpeed = 480.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick")
	float Gravity = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick", meta = (ClampMin = "0.2", ClampMax = "0.95"))
	float SlowMultiplier = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick", meta = (ClampMin = "0.2"))
	float SlowDuration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick", meta = (ClampMin = "0.0"))
	float BriefSlipSpinoutDuration = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick", meta = (ClampMin = "1"))
	int32 MaxHits = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SyrupSlick", meta = (ClampMin = "0.1"))
	float PerKartHitCooldown = 1.5f;

protected:
	virtual void OnItemInitialized() override;

	void SettleOnGround(const FVector& TargetLocation);

	UPROPERTY(Transient)
	bool bSettledOnGround = false;

	UPROPERTY(Transient)
	FVector LobVelocity = FVector::ZeroVector;

	UPROPERTY(Transient)
	int32 HitsRemaining = 3;

	TMap<TWeakObjectPtr<AKartPawn>, float> KartCooldowns;
};

// =====================================================================================
//  4. Carnival Samba Rocket (Brazil) - Spline-following homing lane-chaser
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API ASambaRocket : public AKartItemActorBase
{
	GENERATED_BODY()

public:
	ASambaRocket();

	virtual void Tick(float DeltaSeconds) override;
	virtual FVector GetVelocity() const override { return bExploded ? FVector::ZeroVector : MoveDirection * RocketSpeed; }
	virtual void OnKartHit(AKartPawn* HitKart) override;

	UFUNCTION(BlueprintPure, Category = "Item|SambaRocket")
	AKartPawn* GetTargetKart() const { return TargetKart.Get(); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SambaRocket", meta = (ClampMin = "500.0"))
	float RocketSpeed = 3600.f;

	/** Distance to target below which the rocket leaves the spline and homes directly onto the target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SambaRocket", meta = (ClampMin = "200.0"))
	float DirectHomingDistance = 1300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SambaRocket", meta = (ClampMin = "30.0"))
	float HomingTurnRateDeg = 360.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SambaRocket")
	float HoverHeight = 65.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SambaRocket", meta = (ClampMin = "0.0"))
	float SplashRadius = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SambaRocket")
	float ExplosionImpulse = 1050.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|SambaRocket")
	float LateralCenteringSpeed = 4.0f;

protected:
	virtual void OnItemInitialized() override;

	void AcquireTarget();
	void ExplodeAt(const FVector& Location, AKartPawn* DirectHitKart);

	UPROPERTY(Transient)
	TWeakObjectPtr<AKartPawn> TargetKart;

	UPROPERTY(Transient)
	FVector MoveDirection = FVector::ForwardVector;

	UPROPERTY(Transient)
	float CurrentSplineDistance = 0.f;

	UPROPERTY(Transient)
	float CurrentLateralOffset = 0.f;

	UPROPERTY(Transient)
	bool bHasSplineTracking = false;

	UPROPERTY(Transient)
	bool bDirectHoming = false;

	UPROPERTY(Transient)
	bool bExploded = false;
};

// =====================================================================================
//  5. Curling Stone (Canada / Scotland) - Heavy sliding wall-ricochet projectile
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API ACurlingStone : public AKartItemActorBase
{
	GENERATED_BODY()

public:
	ACurlingStone();

	virtual void Tick(float DeltaSeconds) override;
	virtual FVector GetVelocity() const override { return MoveDirection * ActiveSpeed; }
	virtual void OnKartHit(AKartPawn* HitKart) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone", meta = (ClampMin = "400.0"))
	float SlideSpeed = 3200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone", meta = (ClampMin = "0"))
	int32 MaxBounces = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone")
	float HoverHeight = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone")
	float Gravity = 2400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone")
	float SpinRateDegPerSec = 540.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone")
	float KnockbackSpeed = 850.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone")
	float KnockbackUpSpeed = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone|Audio")
	TObjectPtr<USoundBase> WallBounceSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|CurlingStone|VFX")
	TObjectPtr<UNiagaraSystem> WallBounceVFX;

protected:
	virtual void OnItemInitialized() override;

	UPROPERTY(Transient)
	FVector MoveDirection = FVector::ForwardVector;

	UPROPERTY(Transient)
	FVector GroundNormal = FVector::UpVector;

	UPROPERTY(Transient)
	float ActiveSpeed = 3200.f;

	UPROPERTY(Transient)
	float VerticalVelocity = 0.f;

	UPROPERTY(Transient)
	int32 BouncesRemaining = 5;
};

// =====================================================================================
//  6. Tartan Argyle Shield (Scotland) - Orbiting visual shield attached to owner kart
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API ATartanShield : public AKartItemActorBase
{
	GENERATED_BODY()

public:
	ATartanShield();

	virtual void Tick(float DeltaSeconds) override;

	/** Plays shatter VFX/sound when absorbing an incoming hit and destroys this visual actor. */
	UFUNCTION(BlueprintCallable, Category = "Item|TartanShield")
	void PlayAbsorbEffectAndDestroy();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|TartanShield")
	float OrbitSpinRateDeg = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|TartanShield")
	float PulseAmplitude = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|TartanShield")
	float PulseFrequencyHz = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|TartanShield|VFX")
	TObjectPtr<UNiagaraSystem> AbsorbVFXSystem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|TartanShield|Audio")
	TObjectPtr<USoundBase> AbsorbSound;

protected:
	virtual void OnItemInitialized() override;

	UPROPERTY(Transient)
	FVector BaseVisualScale = FVector::OneVector;
};

// =====================================================================================
//  7. Beaver Dam Barricade (Canada) - Solid track barricade dropped perpendicular behind kart
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API ABeaverDamBarricade : public AKartItemActorBase
{
	GENERATED_BODY()

public:
	ABeaverDamBarricade();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnKartHit(AKartPawn* HitKart) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item|BeaverDam")
	TObjectPtr<UBoxComponent> BarricadeBox;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BeaverDam")
	float RearDropDistance = 270.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BeaverDam", meta = (ClampMin = "1"))
	int32 MaxHits = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BeaverDam", meta = (ClampMin = "0.1"))
	float PerKartHitCooldown = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BeaverDam")
	float KnockbackSpeed = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BeaverDam")
	float KnockbackUpSpeed = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BeaverDam|VFX")
	TObjectPtr<UNiagaraSystem> ShatterVFXSystem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|BeaverDam|Audio")
	TObjectPtr<USoundBase> ShatterSound;

protected:
	virtual void OnItemInitialized() override;

	UFUNCTION()
	void HandleBarricadeBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UPROPERTY(Transient)
	int32 HitsRemaining = 2;

	TMap<TWeakObjectPtr<AKartPawn>, float> KartCooldowns;
};

// =====================================================================================
//  9. Moose Antler Ram Aura (Canada) - Golden orbiting aura knocking back opponent karts
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API AMooseAntlerAura : public AKartItemActorBase
{
	GENERATED_BODY()

public:
	AMooseAntlerAura();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnKartHit(AKartPawn* HitKart) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|MooseAntlerRam", meta = (ClampMin = "80.0"))
	float RamOverlapRadius = 185.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|MooseAntlerRam")
	float AuraSpinRateDeg = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|MooseAntlerRam")
	float RamKnockbackSpeed = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|MooseAntlerRam")
	float RamKnockbackUpSpeed = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|MooseAntlerRam", meta = (ClampMin = "0.1"))
	float PerKartRamCooldown = 1.0f;

protected:
	virtual void OnItemInitialized() override;

	TMap<TWeakObjectPtr<AKartPawn>, float> RamCooldowns;
};

// =====================================================================================
//  Mystery Crate Item Box - Track pickup that triggers UKartItemComponent::StartItemRoulette
// =====================================================================================
UCLASS(Blueprintable)
class KARTWORLD_API AKartItemBox : public AActor
{
	GENERATED_BODY()

public:
	AKartItemBox();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Kart|ItemBox")
	bool IsAvailable() const { return bIsAvailable; }

	UFUNCTION(BlueprintCallable, Category = "Kart|ItemBox")
	void ForceRespawn();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ItemBox|Components")
	TObjectPtr<USphereComponent> TriggerSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ItemBox|Components")
	TObjectPtr<UStaticMeshComponent> CrateMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ItemBox|Components")
	TObjectPtr<UNiagaraComponent> IdleVFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|Config", meta = (ClampMin = "0.2"))
	float RespawnSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|Config")
	float RotateSpeedDegPerSec = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|Config")
	float BobAmplitude = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|Config")
	float BobFrequencyHz = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|Visual")
	TSoftObjectPtr<UStaticMesh> CrateMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|Visual")
	TSoftObjectPtr<UStaticMesh> FallbackMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|VFX")
	TObjectPtr<UNiagaraSystem> IdleVFXSystem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|VFX")
	TObjectPtr<UNiagaraSystem> PickupVFXSystem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|Audio")
	TObjectPtr<USoundBase> PickupSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBox|Audio")
	TObjectPtr<USoundBase> RespawnSound;

protected:
	void SetBoxAvailable(bool bAvailable);

	UFUNCTION()
	void HandleTriggerBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UPROPERTY(Transient)
	bool bIsAvailable = true;

	UPROPERTY(Transient)
	float RespawnTimeRemaining = 0.f;

	UPROPERTY(Transient)
	float AnimTime = 0.f;

	UPROPERTY(Transient)
	FVector BaseMeshRelativeLocation = FVector::ZeroVector;
};
