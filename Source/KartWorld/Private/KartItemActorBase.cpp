// Copyright KartWorld Studio. All Rights Reserved.

#include "KartItemActorBase.h"

#include "CollisionQueryParams.h"
#include "Components/AudioComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "KartMovementComponent.h"
#include "KartPawn.h"
#include "KartWorld.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

AKartItemActorBase::AKartItemActorBase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	CollisionComponent->InitSphereRadius(45.f);
	CollisionComponent->SetCollisionProfileName(TEXT("KartItemProjectile"));
	CollisionComponent->SetGenerateOverlapEvents(true);
	CollisionComponent->CanCharacterStepUpOn = ECB_No;
	RootComponent = CollisionComponent;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(CollisionComponent);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetGenerateOverlapEvents(false);
	VisualMesh->CastShadow = true;

	ActiveVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ActiveVFX"));
	ActiveVFX->SetupAttachment(VisualMesh);
	ActiveVFX->bAutoActivate = false;

	LoopAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("LoopAudio"));
	LoopAudio->SetupAttachment(CollisionComponent);
	LoopAudio->bAutoActivate = false;

	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
}

void AKartItemActorBase::BeginPlay()
{
	Super::BeginPlay();

	ApplyDefaultVisualMesh();

	if (CollisionComponent)
	{
		CollisionComponent->OnComponentBeginOverlap.AddDynamic(this, &AKartItemActorBase::HandleCollisionBeginOverlap);
	}

	if (ActiveVFX && LoopVFXSystem)
	{
		ActiveVFX->SetAsset(LoopVFXSystem);
		ActiveVFX->Activate(true);
	}

	if (LoopAudio && LoopSound)
	{
		LoopAudio->SetSound(LoopSound);
		LoopAudio->Play();
	}
}

void AKartItemActorBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;

	if (LifetimeSeconds > 0.f && Age >= LifetimeSeconds)
	{
		OnLifetimeExpired();
		if (!IsActorBeingDestroyed())
		{
			Destroy();
		}
	}
}

void AKartItemActorBase::Initialize(AKartPawn* InOwnerKart, EKartItemType InItemType, bool bInBackward)
{
	OwnerKart = InOwnerKart;
	ItemType = InItemType;
	bLaunchedBackward = bInBackward;
	Age = 0.f;
	bInitialized = true;

	if (InOwnerKart)
	{
		SetOwner(InOwnerKart);
		SetInstigator(InOwnerKart);
	}

	OnItemInitialized();
	BP_OnItemInitialized();

	UE_LOG(LogKartItems, Verbose, TEXT("Item actor %s initialized (Type=%d, Backward=%d, Owner=%s)"),
		*GetName(),
		static_cast<int32>(ItemType),
		bLaunchedBackward ? 1 : 0,
		InOwnerKart ? *InOwnerKart->GetName() : TEXT("None"));
}

void AKartItemActorBase::OnKartHit(AKartPawn* HitKart)
{
	if (!CanAffectKart(HitKart))
	{
		return;
	}

	FKartHitInfo HitInfo;
	HitInfo.Type = EKartHitType::Spinout;
	HitInfo.Instigator = OwnerKart.Get();
	HitInfo.SourceItem = ItemType;

	const EKartHitResult Result = HitKart->ReceiveKartHit(HitInfo);
	BP_OnKartHit(HitKart, Result);
	PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, GetActorLocation());
	Destroy();
}

bool AKartItemActorBase::IsOwnerImmune(const AKartPawn* Candidate) const
{
	if (!Candidate || !OwnerKart.IsValid() || Candidate != OwnerKart.Get())
	{
		return false;
	}
	return bAlwaysIgnoreOwner || (Age < OwnerImmunityDuration);
}

void AKartItemActorBase::OnItemInitialized()
{
}

void AKartItemActorBase::OnLifetimeExpired()
{
}

bool AKartItemActorBase::CanAffectKart(const AKartPawn* Candidate) const
{
	if (!IsValid(Candidate) || IsActorBeingDestroyed())
	{
		return false;
	}
	return !IsOwnerImmune(Candidate);
}

void AKartItemActorBase::ApplyDefaultVisualMesh()
{
	if (!VisualMesh || VisualMesh->GetStaticMesh() != nullptr)
	{
		return;
	}

	if (!ItemMeshAsset.IsNull())
	{
		if (UStaticMesh* LoadedItemMesh = ItemMeshAsset.LoadSynchronous())
		{
			VisualMesh->SetStaticMesh(LoadedItemMesh);
			return;
		}
	}

	if (!FallbackMeshAsset.IsNull())
	{
		if (UStaticMesh* FallbackMesh = FallbackMeshAsset.LoadSynchronous())
		{
			VisualMesh->SetStaticMesh(FallbackMesh);
			VisualMesh->SetRelativeScale3D(FallbackMeshScale);
		}
	}
}

bool AKartItemActorBase::SnapToGround(FVector& InOutLocation, FVector& OutNormal, float TraceUp, float TraceDown, float HeightOffset) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		OutNormal = FVector::UpVector;
		return false;
	}

	const FVector Start = InOutLocation + FVector::UpVector * TraceUp;
	const FVector End = InOutLocation - FVector::UpVector * TraceDown;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(KartItemGroundSnap), false, this);
	if (OwnerKart.IsValid())
	{
		Params.AddIgnoredActor(OwnerKart.Get());
	}

	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Start, End, KART_TRACE_GROUND, Params))
	{
		OutNormal = Hit.ImpactNormal.IsNearlyZero() ? FVector::UpVector : Hit.ImpactNormal.GetSafeNormal();
		InOutLocation = Hit.ImpactPoint + OutNormal * HeightOffset;
		return true;
	}

	OutNormal = FVector::UpVector;
	return false;
}

void AKartItemActorBase::PlayOneShotVFXAndAudio(UNiagaraSystem* System, USoundBase* Sound, const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (System)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, Location, GetActorRotation());
	}
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sound, Location);
	}
}

FVector AKartItemActorBase::GetOwnerForward() const
{
	if (const AKartPawn* Kart = OwnerKart.Get())
	{
		if (Kart->KartMovement)
		{
			const FVector Fwd = Kart->KartMovement->GetKartForward();
			if (!Fwd.IsNearlyZero())
			{
				return Fwd.GetSafeNormal();
			}
		}
		return Kart->GetActorForwardVector();
	}
	return GetActorForwardVector();
}

FVector AKartItemActorBase::GetOwnerUp() const
{
	if (const AKartPawn* Kart = OwnerKart.Get())
	{
		if (Kart->KartMovement)
		{
			const FVector Up = Kart->KartMovement->GetGroundNormal();
			if (!Up.IsNearlyZero())
			{
				return Up.GetSafeNormal();
			}
		}
		return Kart->GetActorUpVector();
	}
	return FVector::UpVector;
}

float AKartItemActorBase::GetOwnerForwardSpeed() const
{
	if (const AKartPawn* Kart = OwnerKart.Get())
	{
		if (Kart->KartMovement)
		{
			return Kart->KartMovement->GetForwardSpeed();
		}
	}
	return 0.f;
}

void AKartItemActorBase::HandleCollisionBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (AKartPawn* HitKart = Cast<AKartPawn>(OtherActor))
	{
		if (CanAffectKart(HitKart))
		{
			OnKartHit(HitKart);
		}
	}
}
