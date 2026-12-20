// Copyright KartWorld Studio. All Rights Reserved.

#include "KartItemComponent.h"

#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "KartGameState.h"
#include "KartItemActors.h"
#include "KartMovementComponent.h"
#include "KartPawn.h"
#include "KartWorld.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

const FName UKartItemComponent::MooseRamInvulnLockName(TEXT("MooseRam"));

FKartItemTuning::FKartItemTuning()
{
	// Place-weighted distribution:
	//   Leader (0.0):       TartanShield, BeaverDam, SyrupSlick (+ light CurlingStone)
	//   Mid-pack (0.5):     HaggisBomb, CurlingStone, SyrupSlick, BeaverDam, TartanShield, BagpipeSonicBlast, SambaRocket, Espresso
	//   Back-of-pack (1.0): SambaRocket, EspressoTripleBoost, MooseAntlerRam, BagpipeSonicBlast (+ light HaggisBomb)
	ItemWeights = {
		FKartItemWeightEntry(EKartItemType::TartanShield,        35.f, 10.f,  0.f),
		FKartItemWeightEntry(EKartItemType::BeaverDam,           30.f, 10.f,  0.f),
		FKartItemWeightEntry(EKartItemType::SyrupSlick,          30.f, 12.f,  0.f),
		FKartItemWeightEntry(EKartItemType::CurlingStone,         5.f, 20.f,  0.f),
		FKartItemWeightEntry(EKartItemType::HaggisBomb,           0.f, 20.f,  4.f),
		FKartItemWeightEntry(EKartItemType::BagpipeSonicBlast,    0.f, 12.f, 18.f),
		FKartItemWeightEntry(EKartItemType::SambaRocket,          0.f, 10.f, 28.f),
		FKartItemWeightEntry(EKartItemType::EspressoTripleBoost,  0.f,  6.f, 26.f),
		FKartItemWeightEntry(EKartItemType::MooseAntlerRam,       0.f,  0.f, 24.f),
	};
}

UKartItemComponent::UKartItemComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;

	ItemActorClasses.Add(EKartItemType::HaggisBomb, AHaggisBomb::StaticClass());
	ItemActorClasses.Add(EKartItemType::BagpipeSonicBlast, ABagpipeSonicBlast::StaticClass());
	ItemActorClasses.Add(EKartItemType::SyrupSlick, ASyrupSlick::StaticClass());
	ItemActorClasses.Add(EKartItemType::SambaRocket, ASambaRocket::StaticClass());
	ItemActorClasses.Add(EKartItemType::CurlingStone, ACurlingStone::StaticClass());
	ItemActorClasses.Add(EKartItemType::TartanShield, ATartanShield::StaticClass());
	ItemActorClasses.Add(EKartItemType::BeaverDam, ABeaverDamBarricade::StaticClass());
	ItemActorClasses.Add(EKartItemType::MooseAntlerRam, AMooseAntlerAura::StaticClass());

	EspressoMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_EspressoBoost.SM_Item_EspressoBoost")));
	RandomStream.Initialize(Tuning.RandomSeedOffset);
}

void UKartItemComponent::BeginPlay()
{
	Super::BeginPlay();

	// Deterministic per-component RNG seed (never global FMath::Rand).
	int32 Seed = Tuning.RandomSeedOffset;
	if (const AKartPawn* Owner = GetOwnerKart())
	{
		const int32 RacerIdx = Owner->GetRaceStateData().RacerIndex;
		if (RacerIdx != INDEX_NONE)
		{
			Seed += (RacerIdx + 1) * 7919;
		}
		else
		{
			Seed += static_cast<int32>(GetTypeHash(Owner->GetFName()));
		}
	}
	else
	{
		Seed += static_cast<int32>(GetUniqueID());
	}

	RandomStream.Initialize(Seed);
}

void UKartItemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DeactivateShield(false);
	DeactivateMooseRam();
	Super::EndPlay(EndPlayReason);
}

void UKartItemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 1. Roulette spin timer & display cycling
	if (bRouletteSpinning)
	{
		RouletteElapsed += DeltaTime;
		RouletteCycleAccum += DeltaTime;

		const float CycleInterval = FMath::Max(Tuning.RouletteCycleInterval, 0.02f);
		if (RouletteCycleAccum >= CycleInterval)
		{
			RouletteCycleAccum = FMath::Fmod(RouletteCycleAccum, CycleInterval);
			RouletteDisplayItem = PickNextRouletteDisplayItem(RouletteDisplayItem);

			if (RouletteTickSound)
			{
				if (const AKartPawn* Owner = GetOwnerKart())
				{
					if (Owner->IsHumanKart())
					{
						UGameplayStatics::PlaySound2D(this, RouletteTickSound);
					}
				}
			}
		}

		if (RouletteElapsed >= Tuning.RouletteDuration)
		{
			bRouletteSpinning = false;
			RouletteElapsed = 0.f;
			RouletteCycleAccum = 0.f;

			const EKartItemType WonItem = RollWeightedItem();
			RouletteDisplayItem = WonItem;
			HeldItem = WonItem;
			HeldCharges = GetDefaultChargesForItem(WonItem);

			if (RouletteFinishSound)
			{
				if (const AKartPawn* Owner = GetOwnerKart())
				{
					if (Owner->IsHumanKart())
					{
						UGameplayStatics::PlaySound2D(this, RouletteFinishSound);
					}
				}
			}

			UE_LOG(LogKartItems, Log, TEXT("%s roulette finished -> Item=%d (Charges=%d)"),
				GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"),
				static_cast<int32>(HeldItem),
				HeldCharges);

			OnRouletteFinished.Broadcast(HeldItem, HeldCharges);
			OnItemChanged.Broadcast(HeldItem, HeldCharges);
		}
	}

	// 2. Tartan Shield duration
	if (bShieldActive)
	{
		ShieldTimeRemaining -= DeltaTime;
		if (ShieldTimeRemaining <= 0.f)
		{
			DeactivateShield(false);
		}
	}

	// 3. Moose Antler Ram duration
	if (bRamActive)
	{
		RamTimeRemaining -= DeltaTime;
		if (RamTimeRemaining <= 0.f)
		{
			DeactivateMooseRam();
		}
	}
}

void UKartItemComponent::StartItemRoulette()
{
	if (bRouletteSpinning || HeldItem != EKartItemType::None)
	{
		return;
	}

	bRouletteSpinning = true;
	RouletteElapsed = 0.f;
	RouletteCycleAccum = 0.f;
	RouletteDisplayItem = PickNextRouletteDisplayItem(EKartItemType::None);

	UE_LOG(LogKartItems, Verbose, TEXT("%s started item roulette (Duration=%.2fs)"),
		GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"),
		Tuning.RouletteDuration);

	OnRouletteStarted.Broadcast();
}

void UKartItemComponent::GrantItem(EKartItemType Item, int32 Charges)
{
	bRouletteSpinning = false;
	RouletteElapsed = 0.f;
	RouletteCycleAccum = 0.f;

	if (Item == EKartItemType::None)
	{
		HeldItem = EKartItemType::None;
		HeldCharges = 0;
		RouletteDisplayItem = EKartItemType::None;
	}
	else
	{
		HeldItem = Item;
		HeldCharges = (Charges < 0) ? GetDefaultChargesForItem(Item) : FMath::Max(1, Charges);
		RouletteDisplayItem = Item;
	}

	OnItemChanged.Broadcast(HeldItem, HeldCharges);
}

bool UKartItemComponent::UseItem(bool bBackward)
{
	if (bRouletteSpinning || HeldItem == EKartItemType::None || HeldCharges <= 0)
	{
		return false;
	}

	AKartPawn* Owner = GetOwnerKart();
	if (!Owner)
	{
		return false;
	}

	const EKartItemType UsedItem = HeldItem;

	switch (UsedItem)
	{
	case EKartItemType::EspressoTripleBoost:
		if (Owner->KartMovement)
		{
			Owner->KartMovement->ApplyBoost(
				EKartBoostSource::Espresso,
				Tuning.EspressoBoostDuration,
				Tuning.EspressoSpeedMultiplier);
		}
		if (UWorld* World = GetWorld())
		{
			if (EspressoBoostVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAttached(
					EspressoBoostVFX,
					Owner->VisualRoot ? Owner->VisualRoot.Get() : Owner->GetRootComponent(),
					NAME_None,
					FVector::ZeroVector,
					FRotator::ZeroRotator,
					EAttachLocation::SnapToTarget,
					true);
			}
			if (EspressoBoostSound)
			{
				UGameplayStatics::PlaySoundAtLocation(World, EspressoBoostSound, Owner->GetActorLocation());
			}
		}
		break;

	case EKartItemType::TartanShield:
		ActivateShield(Tuning.TartanShieldDuration);
		break;

	case EKartItemType::MooseAntlerRam:
		ActivateMooseRam(Tuning.MooseRamDuration);
		break;

	case EKartItemType::HaggisBomb:
	case EKartItemType::BagpipeSonicBlast:
	case EKartItemType::SyrupSlick:
	case EKartItemType::SambaRocket:
	case EKartItemType::CurlingStone:
	case EKartItemType::BeaverDam:
		SpawnItemActor(UsedItem, bBackward);
		break;

	default:
		return false;
	}

	--HeldCharges;
	if (HeldCharges <= 0)
	{
		HeldCharges = 0;
		HeldItem = EKartItemType::None;
		RouletteDisplayItem = EKartItemType::None;
	}

	UE_LOG(LogKartItems, Verbose, TEXT("%s used item %d (Backward=%d, RemainingCharges=%d)"),
		*Owner->GetName(),
		static_cast<int32>(UsedItem),
		bBackward ? 1 : 0,
		HeldCharges);

	OnItemUsed.Broadcast(UsedItem);
	OnItemChanged.Broadcast(HeldItem, HeldCharges);
	return true;
}

bool UKartItemComponent::TryAbsorbHit(const FKartHitInfo& Hit)
{
	if (!bShieldActive || Hit.bBypassShield)
	{
		return false;
	}

	UE_LOG(LogKartItems, Verbose, TEXT("%s Tartan Shield absorbed hit (SourceItem=%d, Type=%d)"),
		GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"),
		static_cast<int32>(Hit.SourceItem),
		static_cast<int32>(Hit.Type));

	DeactivateShield(true);
	return true;
}

void UKartItemComponent::ClearItems()
{
	const bool bHadHeld = (HeldItem != EKartItemType::None || HeldCharges > 0);
	bRouletteSpinning = false;
	RouletteElapsed = 0.f;
	RouletteCycleAccum = 0.f;
	RouletteDisplayItem = EKartItemType::None;
	HeldItem = EKartItemType::None;
	HeldCharges = 0;

	DeactivateShield(false);
	DeactivateMooseRam();

	if (bHadHeld)
	{
		OnItemChanged.Broadcast(EKartItemType::None, 0);
	}
}

void UKartItemComponent::SetRandomSeed(int32 NewSeed)
{
	RandomStream.Initialize(NewSeed);
}

int32 UKartItemComponent::GetDefaultChargesForItem(EKartItemType Item) const
{
	switch (Item)
	{
	case EKartItemType::None:
		return 0;
	case EKartItemType::EspressoTripleBoost:
		return FMath::Max(1, Tuning.DefaultEspressoCharges);
	default:
		return 1;
	}
}

AKartPawn* UKartItemComponent::GetOwnerKart() const
{
	return Cast<AKartPawn>(GetOwner());
}

EKartItemType UKartItemComponent::RollWeightedItem()
{
	const AKartPawn* Owner = GetOwnerKart();
	int32 Place = Owner ? Owner->GetPlace() : 1;
	int32 NumRacers = 8;

	if (const UWorld* World = GetWorld())
	{
		if (const AKartGameState* GS = World->GetGameState<AKartGameState>())
		{
			const int32 GSNumRacers = GS->GetNumRacers();
			if (GSNumRacers > 0)
			{
				NumRacers = GSNumRacers;
			}
			if (Owner)
			{
				const int32 GSPlace = GS->GetPlaceOf(Owner);
				if (GSPlace > 0)
				{
					Place = GSPlace;
				}
			}
		}
	}

	if (Place <= 0)
	{
		Place = FMath::Max(1, NumRacers / 2);
	}

	const float PlaceAlpha = (NumRacers > 1)
		? FMath::Clamp(static_cast<float>(Place - 1) / static_cast<float>(NumRacers - 1), 0.f, 1.f)
		: 0.5f;

	TArray<TPair<EKartItemType, float>> ComputedWeights;
	ComputedWeights.Reserve(Tuning.ItemWeights.Num());

	float TotalWeight = 0.f;
	for (const FKartItemWeightEntry& Entry : Tuning.ItemWeights)
	{
		if (Entry.Item == EKartItemType::None)
		{
			continue;
		}

		float Weight = 0.f;
		if (PlaceAlpha <= 0.5f)
		{
			Weight = FMath::Lerp(Entry.LeaderWeight, Entry.MidPackWeight, PlaceAlpha * 2.f);
		}
		else
		{
			Weight = FMath::Lerp(Entry.MidPackWeight, Entry.BackPackWeight, (PlaceAlpha - 0.5f) * 2.f);
		}

		if (Weight > 0.f)
		{
			ComputedWeights.Emplace(Entry.Item, Weight);
			TotalWeight += Weight;
		}
	}

	if (TotalWeight <= 0.f || ComputedWeights.IsEmpty())
	{
		const int32 FallbackIndex = RandomStream.RandRange(1, KartNumItemTypes);
		return static_cast<EKartItemType>(FallbackIndex);
	}

	const float Roll = RandomStream.FRandRange(0.f, TotalWeight);
	float Running = 0.f;
	for (const TPair<EKartItemType, float>& Pair : ComputedWeights)
	{
		Running += Pair.Value;
		if (Roll <= Running)
		{
			return Pair.Key;
		}
	}

	return ComputedWeights.Last().Key;
}

EKartItemType UKartItemComponent::PickNextRouletteDisplayItem(EKartItemType PreviousItem)
{
	int32 Candidate = RandomStream.RandRange(1, KartNumItemTypes);
	if (static_cast<EKartItemType>(Candidate) == PreviousItem && KartNumItemTypes > 1)
	{
		Candidate = (Candidate % KartNumItemTypes) + 1;
	}
	return static_cast<EKartItemType>(Candidate);
}

FTransform UKartItemComponent::ComputeItemSpawnTransform(EKartItemType Item, bool bBackward) const
{
	const AKartPawn* Owner = GetOwnerKart();
	if (!Owner)
	{
		return FTransform::Identity;
	}

	FVector Forward = Owner->GetActorForwardVector();
	FVector Up = Owner->GetActorUpVector();
	if (Owner->KartMovement)
	{
		const FVector MoveFwd = Owner->KartMovement->GetKartForward();
		if (!MoveFwd.IsNearlyZero())
		{
			Forward = MoveFwd.GetSafeNormal();
		}
		const FVector GroundUp = Owner->KartMovement->GetGroundNormal();
		if (!GroundUp.IsNearlyZero())
		{
			Up = GroundUp.GetSafeNormal();
		}
	}

	if (bBackward)
	{
		const FVector SpawnLoc = Owner->GetActorLocation() - (Forward * Tuning.BackwardSpawnOffset) + (Up * Tuning.SpawnHeightOffset);
		return FTransform((-Forward).Rotation(), SpawnLoc);
	}

	const FTransform MountTransform = Owner->GetKartSocketTransform(KartSockets::ItemMount);
	const FVector SpawnLoc = MountTransform.GetLocation() + (Forward * Tuning.ForwardSpawnOffset);
	return FTransform(Forward.Rotation(), SpawnLoc);
}

AKartItemActorBase* UKartItemComponent::SpawnItemActor(EKartItemType Item, bool bBackward)
{
	UWorld* World = GetWorld();
	AKartPawn* Owner = GetOwnerKart();
	if (!World || !Owner)
	{
		return nullptr;
	}

	TSubclassOf<AKartItemActorBase> ActorClass = ItemActorClasses.FindRef(Item);
	if (!ActorClass)
	{
		UE_LOG(LogKartItems, Warning, TEXT("No ItemActorClass configured for item %d"), static_cast<int32>(Item));
		return nullptr;
	}

	const FTransform SpawnTransform = ComputeItemSpawnTransform(Item, bBackward);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Owner;
	SpawnParams.Instigator = Owner;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AKartItemActorBase* Spawned = World->SpawnActor<AKartItemActorBase>(ActorClass, SpawnTransform, SpawnParams);
	if (Spawned)
	{
		Spawned->Initialize(Owner, Item, bBackward);
	}
	return Spawned;
}

void UKartItemComponent::ActivateShield(float DurationSeconds)
{
	const bool bWasActive = bShieldActive;

	if (ActiveShieldActor.IsValid())
	{
		ActiveShieldActor->Destroy();
		ActiveShieldActor.Reset();
	}

	bShieldActive = true;
	ShieldTimeRemaining = FMath::Max(DurationSeconds, 0.5f);

	AKartItemActorBase* Spawned = SpawnItemActor(EKartItemType::TartanShield, false);
	ActiveShieldActor = Cast<ATartanShield>(Spawned);

	if (!bWasActive)
	{
		OnShieldChanged.Broadcast(true);
	}
}

void UKartItemComponent::DeactivateShield(bool bPlayAbsorbEffect)
{
	if (ATartanShield* ShieldActor = ActiveShieldActor.Get())
	{
		if (bPlayAbsorbEffect)
		{
			ShieldActor->PlayAbsorbEffectAndDestroy();
		}
		else
		{
			ShieldActor->Destroy();
		}
	}
	ActiveShieldActor.Reset();

	const bool bWasActive = bShieldActive;
	bShieldActive = false;
	ShieldTimeRemaining = 0.f;

	if (bWasActive)
	{
		OnShieldChanged.Broadcast(false);
	}
}

void UKartItemComponent::ActivateMooseRam(float DurationSeconds)
{
	AKartPawn* Owner = GetOwnerKart();
	if (!Owner)
	{
		return;
	}

	if (ActiveRamAuraActor.IsValid())
	{
		ActiveRamAuraActor->Destroy();
		ActiveRamAuraActor.Reset();
	}

	const float ClampedDuration = FMath::Max(DurationSeconds, 0.5f);
	bRamActive = true;
	RamTimeRemaining = ClampedDuration;

	if (Owner->KartMovement)
	{
		Owner->KartMovement->SetInvulnerabilityLock(MooseRamInvulnLockName, true);
		Owner->KartMovement->ApplyBoost(
			EKartBoostSource::MooseRam,
			ClampedDuration,
			Tuning.MooseRamSpeedMultiplier);
	}

	AKartItemActorBase* Spawned = SpawnItemActor(EKartItemType::MooseAntlerRam, false);
	ActiveRamAuraActor = Cast<AMooseAntlerAura>(Spawned);
}

void UKartItemComponent::DeactivateMooseRam()
{
	if (AMooseAntlerAura* AuraActor = ActiveRamAuraActor.Get())
	{
		AuraActor->Destroy();
	}
	ActiveRamAuraActor.Reset();

	if (bRamActive)
	{
		if (AKartPawn* Owner = GetOwnerKart())
		{
			if (Owner->KartMovement)
			{
				Owner->KartMovement->SetInvulnerabilityLock(MooseRamInvulnLockName, false);
			}
		}
	}

	bRamActive = false;
	RamTimeRemaining = 0.f;
}
