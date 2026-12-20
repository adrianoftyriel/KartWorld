// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UObject/SoftObjectPtr.h"
#include "KartItemActorBase.h"
#include "KartTypes.h"
#include "KartItemComponent.generated.h"

class AKartPawn;
class AMooseAntlerAura;
class ATartanShield;
class UNiagaraSystem;
class USoundBase;
class UStaticMesh;

/** Place-scaled roulette weight entry for a single item type. */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartItemWeightEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items")
	EKartItemType Item = EKartItemType::None;

	/** Relative weight in 1st place (normalized place = 0.0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items", meta = (ClampMin = "0.0"))
	float LeaderWeight = 0.f;

	/** Relative weight in mid-pack (normalized place = 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items", meta = (ClampMin = "0.0"))
	float MidPackWeight = 10.f;

	/** Relative weight in last place (normalized place = 1.0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items", meta = (ClampMin = "0.0"))
	float BackPackWeight = 0.f;

	FKartItemWeightEntry() = default;

	FKartItemWeightEntry(EKartItemType InItem, float InLeader, float InMid, float InBack)
		: Item(InItem)
		, LeaderWeight(InLeader)
		, MidPackWeight(InMid)
		, BackPackWeight(InBack)
	{
	}
};

/** Designer-tunable roulette timing, place-weighted probability table, and per-item parameters. */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartItemTuning
{
	GENERATED_BODY()

	FKartItemTuning();

	// --- Roulette ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roulette", meta = (ClampMin = "0.2"))
	float RouletteDuration = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roulette", meta = (ClampMin = "0.02"))
	float RouletteCycleInterval = 0.1f;

	/** Base seed mixed with per-kart deterministic identity for FRandomStream. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roulette")
	int32 RandomSeedOffset = 1337;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roulette")
	TArray<FKartItemWeightEntry> ItemWeights;

	// --- Espresso Triple Boost ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|Espresso", meta = (ClampMin = "1"))
	int32 DefaultEspressoCharges = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|Espresso", meta = (ClampMin = "0.2"))
	float EspressoBoostDuration = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|Espresso", meta = (ClampMin = "1.0"))
	float EspressoSpeedMultiplier = 1.40f;

	// --- Tartan Shield ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|TartanShield", meta = (ClampMin = "0.5"))
	float TartanShieldDuration = 10.0f;

	// --- Moose Antler Ram ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|MooseRam", meta = (ClampMin = "0.5"))
	float MooseRamDuration = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|MooseRam", meta = (ClampMin = "1.0"))
	float MooseRamSpeedMultiplier = 1.38f;

	// --- Spawn Offsets ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|Spawn")
	float ForwardSpawnOffset = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|Spawn")
	float BackwardSpawnOffset = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items|Spawn")
	float SpawnHeightOffset = 45.f;
};

/**
 * Manages held power-ups, deterministic place-weighted item roulette, active Tartan Shield
 * absorption, Moose Antler Ram invulnerability/boost state, Espresso Triple Boost charges,
 * and spawning all power-up actors for an AKartPawn.
 */
UCLASS(ClassGroup = (KartWorld), meta = (BlueprintSpawnableComponent))
class KARTWORLD_API UKartItemComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKartItemComponent();

	// ---- UActorComponent ----
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// =========================== Public API (KartCoreContract) ===========================
	/** Item box pickup: spins roulette for Tuning.RouletteDuration then grants a place-weighted item. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Items")
	void StartItemRoulette();

	/** Directly grants an item. Charges < 0 uses the item default (Espresso = 3, all others = 1). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Items")
	void GrantItem(EKartItemType Item, int32 Charges = -1);

	/** Uses the held item (or one charge). Returns false if empty or roulette is still spinning. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Items")
	bool UseItem(bool bBackward = false);

	/** Called by AKartPawn::ReceiveKartHit. Returns true if Tartan Shield absorbed the hit. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Items")
	bool TryAbsorbHit(const FKartHitInfo& Hit);

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	EKartItemType GetHeldItem() const { return HeldItem; }

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	int32 GetHeldCharges() const { return HeldCharges; }

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	bool IsRouletteSpinning() const { return bRouletteSpinning; }

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	EKartItemType GetRouletteDisplayItem() const { return RouletteDisplayItem; }

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	bool IsShieldActive() const { return bShieldActive; }

	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	bool IsRamActive() const { return bRamActive; }

	/** Clears held items, cancels roulette, and ends active shield / ram states. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Items")
	void ClearItems();

	/** Overrides the deterministic random stream seed for reproducible testing / replays. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Items")
	void SetRandomSeed(int32 NewSeed);

	/** Returns default charge count for an item type (Espresso = 3, others = 1, None = 0). */
	UFUNCTION(BlueprintPure, Category = "Kart|Items")
	int32 GetDefaultChargesForItem(EKartItemType Item) const;

	// =========================== Delegates ===========================
	UPROPERTY(BlueprintAssignable, Category = "Kart|Items|Events")
	FKartItemChanged OnItemChanged;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Items|Events")
	FKartSimpleEvent OnRouletteStarted;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Items|Events")
	FKartItemChanged OnRouletteFinished;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Items|Events")
	FKartItemUsed OnItemUsed;

	UPROPERTY(BlueprintAssignable, Category = "Kart|Items|Events")
	FKartBoolEvent OnShieldChanged;

	// =========================== Configuration ===========================
	/** Actor subclasses spawned per item type (defaults populated in C++ constructor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items")
	TMap<EKartItemType, TSubclassOf<AKartItemActorBase>> ItemActorClasses;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items")
	FKartItemTuning Tuning;

	// =========================== Optional VFX / Audio Content Hooks ===========================
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items|Content")
	TObjectPtr<UNiagaraSystem> EspressoBoostVFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items|Content")
	TObjectPtr<USoundBase> EspressoBoostSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items|Content")
	TObjectPtr<USoundBase> RouletteTickSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items|Content")
	TObjectPtr<USoundBase> RouletteFinishSound;

	/** Reference to the Espresso Boost static mesh from asset_manifest.json for UI / VFX hooks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart|Items|Content")
	TSoftObjectPtr<UStaticMesh> EspressoMeshAsset;

protected:
	AKartPawn* GetOwnerKart() const;
	EKartItemType RollWeightedItem();
	EKartItemType PickNextRouletteDisplayItem(EKartItemType PreviousItem);
	FTransform ComputeItemSpawnTransform(EKartItemType Item, bool bBackward) const;
	AKartItemActorBase* SpawnItemActor(EKartItemType Item, bool bBackward);

	void ActivateShield(float DurationSeconds);
	void DeactivateShield(bool bPlayAbsorbEffect);
	void ActivateMooseRam(float DurationSeconds);
	void DeactivateMooseRam();

	static const FName MooseRamInvulnLockName;

	UPROPERTY(Transient)
	EKartItemType HeldItem = EKartItemType::None;

	UPROPERTY(Transient)
	int32 HeldCharges = 0;

	UPROPERTY(Transient)
	bool bRouletteSpinning = false;

	UPROPERTY(Transient)
	float RouletteElapsed = 0.f;

	UPROPERTY(Transient)
	float RouletteCycleAccum = 0.f;

	UPROPERTY(Transient)
	EKartItemType RouletteDisplayItem = EKartItemType::None;

	UPROPERTY(Transient)
	bool bShieldActive = false;

	UPROPERTY(Transient)
	float ShieldTimeRemaining = 0.f;

	UPROPERTY(Transient)
	TWeakObjectPtr<ATartanShield> ActiveShieldActor;

	UPROPERTY(Transient)
	bool bRamActive = false;

	UPROPERTY(Transient)
	float RamTimeRemaining = 0.f;

	UPROPERTY(Transient)
	TWeakObjectPtr<AMooseAntlerAura> ActiveRamAuraActor;

	FRandomStream RandomStream;
};
