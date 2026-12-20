// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/SoftObjectPtr.h"
#include "KartTypes.h"
#include "KartItemActorBase.generated.h"

class AKartPawn;
class UAudioComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USoundBase;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Base class for all spawned KartWorld power-up actors (projectiles, track hazards,
 * shockwaves, shields, and auras).
 *
 * Subclasses configure their default visual mesh (soft path from asset_manifest.json with
 * engine basic-shape fallback), collision profile ("KartItemProjectile"), owner immunity,
 * lifetime, and kart-hit payload via AKartPawn::ReceiveKartHit().
 */
UCLASS(Abstract, Blueprintable)
class KARTWORLD_API AKartItemActorBase : public AActor
{
	GENERATED_BODY()

public:
	AKartItemActorBase();

	// ---- AActor ----
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Called immediately after SpawnActor by UKartItemComponent. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Items")
	virtual void Initialize(AKartPawn* InOwnerKart, EKartItemType InItemType, bool bInBackward);

	/** Called when this item contacts or hits a kart. Override in subclasses for item-specific effects. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Items")
	virtual void OnKartHit(AKartPawn* HitKart);

	/** Blueprint hook invoked after C++ Initialize completes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|Items")
	void BP_OnItemInitialized();

	/** Blueprint hook invoked whenever a kart hit is processed. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|Items")
	void BP_OnKartHit(AKartPawn* HitKart, EKartHitResult HitResult);

	// =========================== Queries ===========================
	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	EKartItemType GetItemType() const { return ItemType; }

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	AKartPawn* GetOwnerKart() const { return OwnerKart.Get(); }

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	bool WasLaunchedBackward() const { return bLaunchedBackward; }

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	float GetAge() const { return Age; }

	/** True if this item is a track hazard / projectile that AI should steer around. */
	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	bool IsHazard() const { return bIsHazard; }

	/** Approximate avoidance radius for AI hazard steering (cm). */
	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	float GetHazardRadius() const { return HazardRadius; }

	/** True if Candidate is the owner and still protected by owner immunity (or always immune). */
	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	bool IsOwnerImmune(const AKartPawn* Candidate) const;

	// =========================== Components ===========================
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item|Components")
	TObjectPtr<USphereComponent> CollisionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item|Components")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item|Components")
	TObjectPtr<UNiagaraComponent> ActiveVFX;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item|Components")
	TObjectPtr<UAudioComponent> LoopAudio;

	// =========================== Config ===========================
	/** Seconds after spawn during which the owning kart cannot be hit by this item. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Config", meta = (ClampMin = "0.0"))
	float OwnerImmunityDuration = 0.5f;

	/** If true, the owning kart can never be hit by this item (e.g. shield, sonic blast, ram aura). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Config")
	bool bAlwaysIgnoreOwner = false;

	/** Auto-destroy timeout (seconds). 0 = no automatic timeout. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Config", meta = (ClampMin = "0.0"))
	float LifetimeSeconds = 10.f;

	/** Whether AI controllers should treat this actor as a hazard to avoid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Config")
	bool bIsHazard = true;

	/** Nominal avoidance radius used by AI (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Config", meta = (ClampMin = "10.0"))
	float HazardRadius = 120.f;

	// =========================== Visual & Audio Assets ===========================
	/** Primary static mesh path from Content/KartWorld/Meshes/asset_manifest.json. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Visual")
	TSoftObjectPtr<UStaticMesh> ItemMeshAsset;

	/** Engine fallback shape if ItemMeshAsset is not yet imported or assigned in BP. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Visual")
	TSoftObjectPtr<UStaticMesh> FallbackMeshAsset;

	/** Scale applied to VisualMesh ONLY when the engine fallback shape is used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Visual")
	FVector FallbackMeshScale = FVector(0.8f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|VFX")
	TObjectPtr<UNiagaraSystem> LoopVFXSystem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|VFX")
	TObjectPtr<UNiagaraSystem> ImpactVFXSystem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Audio")
	TObjectPtr<USoundBase> LoopSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Audio")
	TObjectPtr<USoundBase> ImpactSound;

protected:
	/** Subclass hook called at the end of Initialize(). */
	virtual void OnItemInitialized();

	/** Subclass hook called just before lifetime expiration destroys the actor. */
	virtual void OnLifetimeExpired();

	/** Returns true if Candidate is a valid kart that can be affected by this item right now. */
	bool CanAffectKart(const AKartPawn* Candidate) const;

	/** Loads ItemMeshAsset (if present) or FallbackMeshAsset onto VisualMesh when unset. */
	void ApplyDefaultVisualMesh();

	/** Ground probe helper using KART_TRACE_GROUND (ECC_GameTraceChannel1). */
	bool SnapToGround(FVector& InOutLocation, FVector& OutNormal, float TraceUp = 150.f, float TraceDown = 500.f, float HeightOffset = 0.f) const;

	/** Spawns optional one-shot impact VFX and plays optional one-shot sound at Location. */
	void PlayOneShotVFXAndAudio(UNiagaraSystem* System, USoundBase* Sound, const FVector& Location) const;

	/** Returns the owner kart's forward vector (or actor forward as fallback). */
	FVector GetOwnerForward() const;

	/** Returns the owner kart's ground up vector (or UpVector as fallback). */
	FVector GetOwnerUp() const;

	/** Returns the owner kart's current forward speed in cm/s (or 0 if unavailable). */
	float GetOwnerForwardSpeed() const;

	UFUNCTION()
	void HandleCollisionBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UPROPERTY(Transient)
	TWeakObjectPtr<AKartPawn> OwnerKart;

	UPROPERTY(Transient)
	EKartItemType ItemType = EKartItemType::None;

	UPROPERTY(Transient)
	bool bLaunchedBackward = false;

	UPROPERTY(Transient)
	bool bInitialized = false;

	UPROPERTY(Transient)
	float Age = 0.f;
};
