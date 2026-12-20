// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "KartTypes.h"
#include "KartPawn.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UAudioComponent;
class USoundBase;
class UKartMovementComponent;
class UKartItemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKartPlaceChanged, int32, NewPlace, int32, OldPlace);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKartLapChanged, int32, NewLap, int32, TotalLaps);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKartPawnFinished, float, TotalTime, int32, FinalPlace);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartWrongWayChanged, bool, bWrongWay);

/**
 * Player / AI kart.  Pure C++ pawn (Blueprint subclass BP_KartPawn only assigns meshes, Niagara and audio assets).
 *
 * Hierarchy:
 *   CollisionBox (root, profile "KartPawn")
 *     VisualRoot   (spinout yaw / drift roll / hop height applied here every tick)
 *       VehicleMesh (UStaticMeshComponent, sockets SOCKET_Wheel_*, SOCKET_RiderSeat, SOCKET_Exhaust_*, SOCKET_ItemMount)
 *         WheelMesh_FL/FR/RL/RR (optional, attached to wheel sockets)
 *         MountMesh (USkeletalMeshComponent, attached to VehicleMesh SOCKET_RiderSeat; optional)
 *           RiderMesh (USkeletalMeshComponent, attached to MountMesh SOCKET_RiderSeat, or VehicleMesh when no mount)
 *         Exhaust VFX / drift VFX (UNiagaraComponent) attached to SOCKET_Exhaust_L/R
 *     CameraBoom -> Camera
 *
 * Input: AKartPlayerController (Enhanced Input) / AKartAIController call SetThrottle/SetBrake/SetSteer/SetDrift/UseItem.
 */
UCLASS(Blueprintable)
class KARTWORLD_API AKartPawn : public APawn
{
	GENERATED_BODY()

public:
	AKartPawn();

	// ---- APawn / AActor ----
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual UPawnMovementComponent* GetMovementComponent() const override;

	// =========================== Components ===========================
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UBoxComponent> CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<USceneComponent> VisualRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UStaticMeshComponent> VehicleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UStaticMeshComponent> WheelMeshFL;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UStaticMeshComponent> WheelMeshFR;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UStaticMeshComponent> WheelMeshRL;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UStaticMeshComponent> WheelMeshRR;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<USkeletalMeshComponent> MountMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<USkeletalMeshComponent> RiderMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UKartMovementComponent> KartMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Components")
	TObjectPtr<UKartItemComponent> ItemComponent;

	/** Drift spark emitters (left/right exhaust). Niagara system assigned in BP (@gemini-neon, NS_DriftSparks). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|VFX")
	TObjectPtr<UNiagaraComponent> DriftSparksL;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|VFX")
	TObjectPtr<UNiagaraComponent> DriftSparksR;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|VFX")
	TObjectPtr<UNiagaraComponent> BoostFlameL;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|VFX")
	TObjectPtr<UNiagaraComponent> BoostFlameR;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|VFX")
	TObjectPtr<UNiagaraComponent> SpinoutFX;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|VFX")
	TObjectPtr<UNiagaraComponent> ShieldFX;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kart|Audio")
	TObjectPtr<UAudioComponent> EngineAudio;

	/** Niagara user-parameter names pushed every tick (documented for @gemini-neon). */
	static const FName NiagaraParam_DriftTier;		// int
	static const FName NiagaraParam_Speed01;		// float
	static const FName NiagaraParam_BoostSource;	// int (EKartBoostSource)

	// =========================== Content hooks (assign in Blueprint / DataAsset) ===========================
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<UNiagaraSystem> DriftSparksSystem;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<UNiagaraSystem> BoostFlameSystem;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<UNiagaraSystem> SpinoutSystem;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<UNiagaraSystem> ShieldSystem;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<USoundBase> EngineLoopSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<USoundBase> HopSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<USoundBase> BoostSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<USoundBase> SpinoutSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Content")
	TObjectPtr<USoundBase> BumpSound;

	// =========================== Loadout ===========================
	/** Applies vehicle/mount/rider by convention: /Game/KartWorld/Meshes/{Karts,Mounts,Characters}/... (see KartAssetPaths in cpp) and fires OnLoadoutApplied. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Loadout")
	void ApplyLoadout(const FKartRacerLoadout& InLoadout);

	UFUNCTION(BlueprintPure, Category = "Kart|Loadout")
	const FKartRacerLoadout& GetLoadout() const { return Loadout; }

	/** Blueprint hook: swap materials / color variants, set mount anim BPs etc. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Kart|Loadout")
	void OnLoadoutApplied(const FKartRacerLoadout& InLoadout);

	/** Resolves a socket name on the vehicle mesh, accepting both "SOCKET_Foo" and "Foo" (UE strips the prefix on FBX import). */
	UFUNCTION(BlueprintPure, Category = "Kart|Loadout")
	FName FindKartSocket(FName CanonicalSocketName) const;

	/** World transform of a canonical kart socket (falls back to the actor transform). */
	UFUNCTION(BlueprintPure, Category = "Kart|Loadout")
	FTransform GetKartSocketTransform(FName CanonicalSocketName) const;

	// =========================== Input entry points ===========================
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetThrottle(float Value01);
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetBrake(float Value01);
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetSteer(float ValueMinus1To1);
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetDrift(bool bHeld);
	/** bBackward = aim/drop behind the kart (stick pulled back). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void UseItem(bool bBackward = false);
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetLookBack(bool bLookBack);

	/** Locks/unlocks driving input (countdown, finish). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Input")
	void SetDrivingEnabled(bool bEnabled);

	// =========================== Combat ===========================
	/** Single entry point for every hit (items, hazards, ram, barricade). Handles invulnerability, shield, then movement effects. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Combat")
	EKartHitResult ReceiveKartHit(const FKartHitInfo& HitInfo);

	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartHitReceived OnKartHitReceived;

	// =========================== Race state ===========================
	/** Written by ASplineTrackManager only. Broadcasts Place/Lap/Finished/WrongWay delegates when values change. */
	void SetRaceStateData(const FKartRacerState& NewState);

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	const FKartRacerState& GetRaceStateData() const { return RaceStateData; }
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	int32 GetPlace() const { return RaceStateData.Place; }
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	int32 GetLap() const { return RaceStateData.CurrentLap; }
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	bool HasFinishedRace() const { return RaceStateData.bFinished; }
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	float GetRaceDistance() const { return RaceStateData.RaceDistance; }

	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	bool IsHumanKart() const;
	/** 0..3 for local humans, INDEX_NONE for AI. */
	UFUNCTION(BlueprintPure, Category = "Kart|Race")
	int32 GetLocalPlayerIndex() const;

	/** Fills the pawn-derived part of the HUD snapshot (speed, drift, boost, item, place, lap). Lap totals/race time come from AKartGameState. */
	UFUNCTION(BlueprintCallable, Category = "Kart|HUD")
	void BuildHUDData(FKartHUDData& OutData) const;

	/** Teleports to a safe transform (fall-off, wrong-way timeout, stuck). Grants grace invulnerability. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void RespawnAt(const FTransform& RespawnTransform);

	/** After finishing, humans coast and AI keeps driving via AKartAIController::SetAutopilot. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Race")
	void OnRaceFinishedLocal();

	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartPlaceChanged OnPlaceChanged;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartLapChanged OnLapChanged;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartPawnFinished OnPawnFinished;
	UPROPERTY(BlueprintAssignable, Category = "Kart|Events")
	FKartWrongWayChanged OnWrongWayChanged;

	// =========================== Camera / split-screen ===========================
	/** Adjusts camera FOV / boom for the current split-screen layout (1P 90, 2P 80, 3-4P 92 by default). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Camera")
	void ApplySplitScreenLayout(EKartSplitScreenMode Mode);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Camera")
	float FOV_1P = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Camera")
	float FOV_2P = 80.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Camera")
	float FOV_4P = 92.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Camera")
	float BoostFOVKick = 8.f;

protected:
	void RefreshWheelAttachments();
	void UpdateVisuals(float DeltaSeconds);
	void UpdateCameraAndAudio(float DeltaSeconds);
	void UpdateVFX();
	void HandleKartBump(AKartPawn* Other);

	UFUNCTION()
	void HandleDriftTierChanged(EKartDriftTier NewTier);
	UFUNCTION()
	void HandleBoostStarted(EKartBoostSource Source, float Duration);
	UFUNCTION()
	void HandleBoostEnded();
	UFUNCTION()
	void HandleHopped();
	UFUNCTION()
	void HandleSpinoutStarted();
	UFUNCTION()
	void HandleSpinoutEnded();
	UFUNCTION()
	void HandleWallHit(float ImpactSpeed);

	UPROPERTY(Transient)
	FKartRacerState RaceStateData;

	UPROPERTY(Transient)
	FKartRacerLoadout Loadout;

	UPROPERTY(Transient)
	EKartSplitScreenMode CurrentLayout = EKartSplitScreenMode::Single;

	UPROPERTY(Transient)
	float CurrentBaseFOV = 90.f;

	UPROPERTY(Transient)
	float BumpCooldown = 0.f;

	UPROPERTY(Transient)
	bool bLookingBack = false;

	UPROPERTY(Transient)
	float WheelSpinDeg = 0.f;
};
