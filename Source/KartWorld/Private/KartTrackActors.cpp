// Copyright KartWorld Studio. All Rights Reserved.

#include "KartTrackActors.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "KartMovementComponent.h"
#include "KartPawn.h"
#include "KartTypes.h"
#include "KartWorld.h"
#include "SplineTrackManager.h"

// =====================================================================================
//  AKartBoostPad
// =====================================================================================

AKartBoostPad::AKartBoostPad()
{
	PrimaryActorTick.bCanEverTick = false;

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	RootComponent = TriggerBox;
	TriggerBox->SetBoxExtent(FVector(200.f, 160.f, 60.f));
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerBox->SetCollisionObjectType(ECC_WorldDynamic);
	TriggerBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerBox->SetCollisionResponseToChannel(KART_CHANNEL_KART, ECR_Overlap);
	TriggerBox->SetGenerateOverlapEvents(true);

	PadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PadMesh"));
	PadMesh->SetupAttachment(TriggerBox);
	PadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PadMesh->SetGenerateOverlapEvents(false);
}

void AKartBoostPad::BeginPlay()
{
	Super::BeginPlay();

	if (TriggerBox)
	{
		TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AKartBoostPad::HandleOverlapBegin);
	}
}

void AKartBoostPad::HandleOverlapBegin(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	AKartPawn* Kart = Cast<AKartPawn>(OtherActor);
	if (!Kart || !Kart->KartMovement)
	{
		return;
	}

	UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	// Prune stale weak keys.
	for (auto It = LastTriggerTimes.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	if (const double* LastTime = LastTriggerTimes.Find(Kart))
	{
		if ((Now - *LastTime) < static_cast<double>(PerKartCooldown))
		{
			return;
		}
	}

	LastTriggerTimes.FindOrAdd(Kart) = Now;

	const float BoostDuration = (BoostDurationOverride > 0.f)
		? BoostDurationOverride
		: Kart->KartMovement->Tuning.BoostPanelDuration;

	Kart->KartMovement->ApplyBoost(EKartBoostSource::BoostPanel, BoostDuration, SpeedMultiplierOverride);
	OnKartBoosted(Kart);

	UE_LOG(LogKartWorld, Verbose, TEXT("KartBoostPad %s boosted %s for %.2fs"),
		*GetName(), *GetNameSafe(Kart), BoostDuration);
}

// =====================================================================================
//  AKartRespawnVolume
// =====================================================================================

AKartRespawnVolume::AKartRespawnVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	RootComponent = TriggerBox;
	TriggerBox->SetBoxExtent(FVector(500.f, 500.f, 200.f));
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerBox->SetCollisionObjectType(ECC_WorldDynamic);
	TriggerBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerBox->SetCollisionResponseToChannel(KART_CHANNEL_KART, ECR_Overlap);
	TriggerBox->SetGenerateOverlapEvents(true);
}

void AKartRespawnVolume::BeginPlay()
{
	Super::BeginPlay();

	if (TriggerBox)
	{
		TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AKartRespawnVolume::HandleOverlapBegin);
	}
}

void AKartRespawnVolume::HandleOverlapBegin(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	AKartPawn* Kart = Cast<AKartPawn>(OtherActor);
	if (!Kart)
	{
		return;
	}

	UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	for (auto It = LastRespawnTimes.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	if (const double* LastTime = LastRespawnTimes.Find(Kart))
	{
		if ((Now - *LastTime) < static_cast<double>(PerKartCooldown))
		{
			return;
		}
	}

	LastRespawnTimes.FindOrAdd(Kart) = Now;

	if (ASplineTrackManager* TrackManager = ASplineTrackManager::Get(this))
	{
		const FTransform RespawnXf = TrackManager->GetRespawnTransform(Kart);
		Kart->RespawnAt(RespawnXf);
		OnKartRespawned(Kart);

		UE_LOG(LogKartWorld, Verbose, TEXT("KartRespawnVolume %s respawned %s"),
			*GetName(), *GetNameSafe(Kart));
	}
	else
	{
		UE_LOG(LogKartWorld, Warning, TEXT("KartRespawnVolume %s triggered by %s but no ASplineTrackManager exists in world"),
			*GetName(), *GetNameSafe(Kart));
	}
}
