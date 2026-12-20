// Copyright KartWorld Studio. All Rights Reserved.

#include "KartItemActors.h"

#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "KartGameState.h"
#include "KartItemComponent.h"
#include "KartMovementComponent.h"
#include "KartPawn.h"
#include "KartWorld.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "SplineTrackManager.h"

namespace
{
	void GatherAllKarts(UWorld* World, TArray<AKartPawn*>& OutKarts)
	{
		OutKarts.Reset();
		if (!World)
		{
			return;
		}

		if (const AKartGameState* GS = World->GetGameState<AKartGameState>())
		{
			const TArray<AKartPawn*>& RegisteredKarts = GS->GetAllKarts();
			if (RegisteredKarts.Num() > 0)
			{
				OutKarts.Reserve(RegisteredKarts.Num());
				for (AKartPawn* Kart : RegisteredKarts)
				{
					if (IsValid(Kart))
					{
						OutKarts.Add(Kart);
					}
				}
				return;
			}
		}

		for (TActorIterator<AKartPawn> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				OutKarts.Add(*It);
			}
		}
	}

	void TickCooldownMap(TMap<TWeakObjectPtr<AKartPawn>, float>& Cooldowns, float DeltaSeconds)
	{
		for (auto It = Cooldowns.CreateIterator(); It; ++It)
		{
			It.Value() -= DeltaSeconds;
			if (!It.Key().IsValid() || It.Value() <= 0.f)
			{
				It.RemoveCurrent();
			}
		}
	}
}

// =====================================================================================
//  1. AHaggisBomb
// =====================================================================================

AHaggisBomb::AHaggisBomb()
{
	ItemType = EKartItemType::HaggisBomb;
	LifetimeSeconds = 12.f;
	HazardRadius = 450.f;
	if (CollisionComponent)
	{
		CollisionComponent->InitSphereRadius(42.f);
	}
	ItemMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_HaggisBomb.SM_Item_HaggisBomb")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	FallbackMeshScale = FVector(0.8f);
}

void AHaggisBomb::OnItemInitialized()
{
	BouncesRemaining = MaxBounces;
	bDetonated = false;
	DetonationAge = 0.f;
	DizzyAffectedKarts.Reset();

	const FVector Forward = GetOwnerForward();
	const FVector Up = GetOwnerUp();
	const float OwnerSpeed = FMath::Max(0.f, GetOwnerForwardSpeed());

	if (bLaunchedBackward)
	{
		ProjectileVelocity = (-Forward * RearDropSpeed) + (Up * RearDropUpSpeed);
	}
	else
	{
		ProjectileVelocity = (Forward * (LobForwardSpeed + OwnerSpeed * 0.65f)) + (Up * LobUpSpeed);
	}
}

void AHaggisBomb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}

	if (bDetonated)
	{
		DetonationAge += DeltaSeconds;
		UpdateDizzyCloud();
		if (DetonationAge >= DizzyCloudDuration)
		{
			if (SpawnedCloudVFX)
			{
				SpawnedCloudVFX->Deactivate();
			}
			Destroy();
		}
		return;
	}

	if (Age >= FuseSeconds)
	{
		Detonate();
		return;
	}

	ProjectileVelocity.Z -= Gravity * DeltaSeconds;

	const FVector Delta = ProjectileVelocity * DeltaSeconds;
	FHitResult SweepHit;
	SetActorLocation(GetActorLocation() + Delta, true, &SweepHit);

	if (VisualMesh)
	{
		VisualMesh->AddLocalRotation(FRotator(-260.f * DeltaSeconds, 120.f * DeltaSeconds, 0.f));
	}

	if (SweepHit.bBlockingHit)
	{
		if (AKartPawn* HitKart = Cast<AKartPawn>(SweepHit.GetActor()))
		{
			if (CanAffectKart(HitKart))
			{
				OnKartHit(HitKart);
				return;
			}
		}

		if (BouncesRemaining > 0)
		{
			--BouncesRemaining;
			const FVector Normal = SweepHit.ImpactNormal.GetSafeNormal();
			const float VDotN = FVector::DotProduct(ProjectileVelocity, Normal);
			if (VDotN < 0.f)
			{
				ProjectileVelocity = ProjectileVelocity - (1.f + BounceRestitution) * VDotN * Normal;
				ProjectileVelocity *= 0.8f;
			}
			SetActorLocation(GetActorLocation() + Normal * 5.f, false);
			PlayOneShotVFXAndAudio(nullptr, BounceSound, GetActorLocation());
		}
		else
		{
			Detonate();
		}
	}
}

void AHaggisBomb::OnKartHit(AKartPawn* HitKart)
{
	if (bDetonated || !CanAffectKart(HitKart))
	{
		return;
	}
	Detonate();
}

void AHaggisBomb::OnLifetimeExpired()
{
	if (!bDetonated)
	{
		Detonate();
	}
}

void AHaggisBomb::Detonate()
{
	if (bDetonated)
	{
		return;
	}

	bDetonated = true;
	DetonationAge = 0.f;
	ProjectileVelocity = FVector::ZeroVector;
	HazardRadius = DizzyCloudRadius;
	LifetimeSeconds = Age + DizzyCloudDuration + 0.25f;

	if (VisualMesh)
	{
		VisualMesh->SetVisibility(false, true);
	}
	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	const FVector BlastOrigin = GetActorLocation();
	PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, BlastOrigin);

	if (DizzyCloudVFXSystem && GetWorld())
	{
		SpawnedCloudVFX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			DizzyCloudVFXSystem,
			BlastOrigin,
			FRotator::ZeroRotator);
	}

	TArray<AKartPawn*> AllKarts;
	GatherAllKarts(GetWorld(), AllKarts);

	const float BlastRadiusSq = FMath::Square(ExplosionRadius);
	for (AKartPawn* Kart : AllKarts)
	{
		if (!CanAffectKart(Kart))
		{
			continue;
		}

		const FVector ToKart = Kart->GetActorLocation() - BlastOrigin;
		const float DistSq = ToKart.SizeSquared();
		if (DistSq <= BlastRadiusSq)
		{
			const FVector Dir = ToKart.IsNearlyZero() ? FVector::ForwardVector : ToKart.GetSafeNormal();
			const float Falloff = 1.f - FMath::Clamp(FMath::Sqrt(DistSq) / FMath::Max(ExplosionRadius, 1.f), 0.f, 0.5f);

			FKartHitInfo HitInfo;
			HitInfo.Type = EKartHitType::Explosion;
			HitInfo.Instigator = OwnerKart.Get();
			HitInfo.SourceItem = EKartItemType::HaggisBomb;
			HitInfo.Impulse = (Dir * ExplosionImpulse * Falloff) + FVector(0.f, 0.f, 260.f);
			HitInfo.bBypassShield = (Kart == OwnerKart.Get());

			const EKartHitResult Result = Kart->ReceiveKartHit(HitInfo);
			BP_OnKartHit(Kart, Result);
		}
	}

	UpdateDizzyCloud();

	UE_LOG(LogKartItems, Verbose, TEXT("AHaggisBomb %s detonated at (%.0f, %.0f, %.0f)"),
		*GetName(), BlastOrigin.X, BlastOrigin.Y, BlastOrigin.Z);
}

void AHaggisBomb::UpdateDizzyCloud()
{
	TArray<AKartPawn*> AllKarts;
	GatherAllKarts(GetWorld(), AllKarts);

	const FVector CloudOrigin = GetActorLocation();
	const float CloudRadiusSq = FMath::Square(DizzyCloudRadius);

	for (AKartPawn* Kart : AllKarts)
	{
		if (!CanAffectKart(Kart) || DizzyAffectedKarts.Contains(Kart))
		{
			continue;
		}

		if (FVector::DistSquared(Kart->GetActorLocation(), CloudOrigin) <= CloudRadiusSq)
		{
			DizzyAffectedKarts.Add(Kart);

			FKartHitInfo DizzyHit;
			DizzyHit.Type = EKartHitType::Dizzy;
			DizzyHit.Instigator = OwnerKart.Get();
			DizzyHit.SourceItem = EKartItemType::HaggisBomb;
			DizzyHit.Duration = DizzyEffectDuration;

			const EKartHitResult Result = Kart->ReceiveKartHit(DizzyHit);
			BP_OnKartHit(Kart, Result);
		}
	}
}

// =====================================================================================
//  2. ABagpipeSonicBlast
// =====================================================================================

ABagpipeSonicBlast::ABagpipeSonicBlast()
{
	ItemType = EKartItemType::BagpipeSonicBlast;
	bAlwaysIgnoreOwner = true;
	bIsHazard = true;
	LifetimeSeconds = 0.9f;
	HazardRadius = 800.f;

	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	ItemMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_BagpipeSonicBlast.SM_Item_BagpipeSonicBlast")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cone.Cone")));
	FallbackMeshScale = FVector(1.2f);
}

void ABagpipeSonicBlast::OnItemInitialized()
{
	CurrentRadius = StartRadius;
	BlastedKarts.Reset();
	LifetimeSeconds = ExpandDuration + 0.1f;

	const FVector OwnerFwd = GetOwnerForward();
	BlastDirection = bLaunchedBackward ? -OwnerFwd : OwnerFwd;

	if (AKartPawn* Owner = OwnerKart.Get())
	{
		AttachToActor(Owner, FAttachmentTransformRules::KeepWorldTransform);
		SetActorLocationAndRotation(Owner->GetActorLocation(), BlastDirection.Rotation());
	}

	if (VisualMesh)
	{
		BaseVisualScale = VisualMesh->GetRelativeScale3D();
	}

	PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, GetActorLocation());
}

void ABagpipeSonicBlast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}

	const float Alpha = FMath::Clamp(Age / FMath::Max(ExpandDuration, 0.05f), 0.f, 1.f);
	CurrentRadius = FMath::Lerp(StartRadius, MaxRange, Alpha);

	if (AKartPawn* Owner = OwnerKart.Get())
	{
		const FVector OwnerFwd = GetOwnerForward();
		BlastDirection = bLaunchedBackward ? -OwnerFwd : OwnerFwd;
		SetActorLocationAndRotation(Owner->GetActorLocation(), BlastDirection.Rotation());
	}

	if (VisualMesh)
	{
		const float ScaleMult = FMath::Lerp(1.f, 3.2f, Alpha);
		VisualMesh->SetRelativeScale3D(BaseVisualScale * ScaleMult);
	}

	TArray<AKartPawn*> AllKarts;
	GatherAllKarts(GetWorld(), AllKarts);

	const FVector Origin = GetActorLocation();
	const float CurrentRadiusSq = FMath::Square(CurrentRadius);
	const float InnerRadiusSq = FMath::Square(InnerRingRadius);
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(ConeHalfAngleDeg));

	for (AKartPawn* Kart : AllKarts)
	{
		if (!CanAffectKart(Kart) || BlastedKarts.Contains(Kart))
		{
			continue;
		}

		const FVector ToKart = Kart->GetActorLocation() - Origin;
		const float DistSq = ToKart.SizeSquared();
		if (DistSq > CurrentRadiusSq)
		{
			continue;
		}

		const FVector Dir = ToKart.GetSafeNormal();
		const bool bInsideInnerRing = (DistSq <= InnerRadiusSq);
		const bool bInsideCone = (FVector::DotProduct(BlastDirection, Dir) >= MinDot);

		if (bInsideInnerRing || bInsideCone)
		{
			BlastedKarts.Add(Kart);
			OnKartHit(Kart);
		}
	}
}

void ABagpipeSonicBlast::OnKartHit(AKartPawn* HitKart)
{
	if (!CanAffectKart(HitKart))
	{
		return;
	}

	const FVector ToKart = (HitKart->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector PushDir = ToKart.IsNearlyZero() ? BlastDirection : ToKart;
	const FVector KnockbackImpulse = (PushDir * KnockbackSpeed) + FVector(0.f, 0.f, KnockbackUpSpeed);

	FKartHitInfo HitInfo;
	HitInfo.Type = EKartHitType::Spinout;
	HitInfo.Instigator = OwnerKart.Get();
	HitInfo.SourceItem = EKartItemType::BagpipeSonicBlast;
	HitInfo.Impulse = KnockbackImpulse;

	const EKartHitResult Result = HitKart->ReceiveKartHit(HitInfo);
	BP_OnKartHit(HitKart, Result);
}

// =====================================================================================
//  3. ASyrupSlick
// =====================================================================================

ASyrupSlick::ASyrupSlick()
{
	ItemType = EKartItemType::SyrupSlick;
	LifetimeSeconds = 25.f;
	OwnerImmunityDuration = 0.6f;
	HazardRadius = 150.f;

	if (CollisionComponent)
	{
		CollisionComponent->InitSphereRadius(130.f);
	}

	ItemMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_MapleSyrupSlick.SM_Item_MapleSyrupSlick")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	FallbackMeshScale = FVector(2.4f, 2.4f, 0.12f);
}

void ASyrupSlick::OnItemInitialized()
{
	HitsRemaining = MaxHits;
	KartCooldowns.Reset();

	const FVector Forward = GetOwnerForward();
	const FVector Up = GetOwnerUp();

	if (bLaunchedBackward || bDropBehindByDefault)
	{
		FVector DropLoc = GetActorLocation();
		if (const AKartPawn* Owner = OwnerKart.Get())
		{
			DropLoc = Owner->GetActorLocation() - Forward * RearDropDistance;
		}
		SettleOnGround(DropLoc);
	}
	else
	{
		bSettledOnGround = false;
		const float OwnerSpeed = FMath::Max(0.f, GetOwnerForwardSpeed());
		LobVelocity = Forward * (ForwardLobSpeed + OwnerSpeed * 0.5f) + Up * ForwardLobUpSpeed;
	}
}

void ASyrupSlick::SettleOnGround(const FVector& TargetLocation)
{
	FVector SnappedLoc = TargetLocation;
	FVector GroundNormal = FVector::UpVector;
	SnapToGround(SnappedLoc, GroundNormal, 180.f, 600.f, 2.f);

	const FVector AlignForward = FVector::VectorPlaneProject(GetActorForwardVector(), GroundNormal).GetSafeNormal();
	const FRotator AlignedRot = AlignForward.IsNearlyZero()
		? FRotationMatrix::MakeFromZ(GroundNormal).Rotator()
		: FRotationMatrix::MakeFromZX(GroundNormal, AlignForward).Rotator();

	SetActorLocationAndRotation(SnappedLoc, AlignedRot, false);
	bSettledOnGround = true;
	LobVelocity = FVector::ZeroVector;
}

void ASyrupSlick::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}

	TickCooldownMap(KartCooldowns, DeltaSeconds);

	if (!bSettledOnGround)
	{
		LobVelocity.Z -= Gravity * DeltaSeconds;
		const FVector NextLoc = GetActorLocation() + LobVelocity * DeltaSeconds;

		FHitResult SweepHit;
		SetActorLocation(NextLoc, true, &SweepHit);

		if (SweepHit.bBlockingHit)
		{
			SettleOnGround(SweepHit.ImpactPoint);
		}
	}
}

void ASyrupSlick::OnKartHit(AKartPawn* HitKart)
{
	if (!CanAffectKart(HitKart))
	{
		return;
	}
	if (KartCooldowns.Contains(HitKart))
	{
		return;
	}

	KartCooldowns.Add(HitKart, PerKartHitCooldown);

	FKartHitInfo HitInfo;
	HitInfo.Type = EKartHitType::Slow;
	HitInfo.Instigator = OwnerKart.Get();
	HitInfo.SourceItem = EKartItemType::SyrupSlick;
	HitInfo.Duration = SlowDuration;
	HitInfo.Magnitude = SlowMultiplier;

	const EKartHitResult Result = HitKart->ReceiveKartHit(HitInfo);
	if (Result == EKartHitResult::Applied && BriefSlipSpinoutDuration > 0.f && HitKart->KartMovement)
	{
		HitKart->KartMovement->ApplySpinout(BriefSlipSpinoutDuration);
	}

	BP_OnKartHit(HitKart, Result);
	PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, HitKart->GetActorLocation());

	--HitsRemaining;
	if (HitsRemaining <= 0)
	{
		Destroy();
	}
}

// =====================================================================================
//  4. ASambaRocket
// =====================================================================================

ASambaRocket::ASambaRocket()
{
	ItemType = EKartItemType::SambaRocket;
	LifetimeSeconds = 12.f;
	OwnerImmunityDuration = 0.5f;
	HazardRadius = 150.f;

	if (CollisionComponent)
	{
		CollisionComponent->InitSphereRadius(48.f);
	}

	ItemMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_SambaRocket.SM_Item_SambaRocket")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cone.Cone")));
	FallbackMeshScale = FVector(0.75f);
}

void ASambaRocket::OnItemInitialized()
{
	bExploded = false;
	bDirectHoming = false;
	bHasSplineTracking = false;

	const FVector OwnerFwd = GetOwnerForward();
	MoveDirection = bLaunchedBackward ? -OwnerFwd : OwnerFwd;
	SetActorRotation(MoveDirection.Rotation());

	if (!bLaunchedBackward)
	{
		AcquireTarget();

		if (ASplineTrackManager* TrackManager = ASplineTrackManager::Get(this))
		{
			if (TrackManager->GetTrackLength() > 10.f)
			{
				bHasSplineTracking = true;
				CurrentSplineDistance = TrackManager->GetClosestDistance(GetActorLocation());
				const FTransform SplineXform = TrackManager->GetTransformAtDistance(CurrentSplineDistance);
				const FVector RightVec = TrackManager->GetRightVectorAtDistance(CurrentSplineDistance);
				CurrentLateralOffset = FVector::DotProduct(GetActorLocation() - SplineXform.GetLocation(), RightVec);
			}
		}
	}
}

void ASambaRocket::AcquireTarget()
{
	TargetKart.Reset();

	AKartPawn* Owner = OwnerKart.Get();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Primary lock: kart one place ahead via AKartGameState::GetPawnAtPlace.
	if (const AKartGameState* GS = World->GetGameState<AKartGameState>())
	{
		const int32 OwnerPlace = Owner ? GS->GetPlaceOf(Owner) : 0;
		const int32 ResolvedPlace = (OwnerPlace > 0) ? OwnerPlace : (Owner ? Owner->GetPlace() : 0);

		if (ResolvedPlace > 1)
		{
			AKartPawn* AheadPawn = GS->GetPawnAtPlace(ResolvedPlace - 1);
			if (IsValid(AheadPawn) && AheadPawn != Owner && !AheadPawn->HasFinishedRace())
			{
				TargetKart = AheadPawn;
				return;
			}
		}
	}

	// Fallback: nearest unfinished opponent ahead by race distance (or world proximity).
	TArray<AKartPawn*> AllKarts;
	GatherAllKarts(World, AllKarts);

	const float OwnerRaceDist = Owner ? Owner->GetRaceDistance() : 0.f;
	float BestAheadDelta = FLT_MAX;
	AKartPawn* BestAheadKart = nullptr;
	float BestNearestDistSq = FLT_MAX;
	AKartPawn* BestNearestKart = nullptr;

	for (AKartPawn* Candidate : AllKarts)
	{
		if (!IsValid(Candidate) || Candidate == Owner || Candidate->HasFinishedRace())
		{
			continue;
		}

		const float RaceDelta = Candidate->GetRaceDistance() - OwnerRaceDist;
		if (RaceDelta > 0.f && RaceDelta < BestAheadDelta)
		{
			BestAheadDelta = RaceDelta;
			BestAheadKart = Candidate;
		}

		const float DistSq = FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation());
		if (DistSq < BestNearestDistSq)
		{
			BestNearestDistSq = DistSq;
			BestNearestKart = Candidate;
		}
	}

	TargetKart = BestAheadKart ? BestAheadKart : BestNearestKart;
}

void ASambaRocket::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed() || bExploded)
	{
		return;
	}

	if (!bLaunchedBackward)
	{
		if (!TargetKart.IsValid() || TargetKart->HasFinishedRace())
		{
			AcquireTarget();
		}

		if (TargetKart.IsValid())
		{
			const float DistSqToTarget = FVector::DistSquared(GetActorLocation(), TargetKart->GetActorLocation());
			if (DistSqToTarget <= FMath::Square(DirectHomingDistance))
			{
				bDirectHoming = true;
			}
		}
	}

	FVector DesiredLocation = GetActorLocation();

	if (!bLaunchedBackward && bHasSplineTracking && !bDirectHoming)
	{
		if (ASplineTrackManager* TrackManager = ASplineTrackManager::Get(this))
		{
			const float TrackLen = TrackManager->GetTrackLength();
			if (TrackLen > 10.f)
			{
				CurrentSplineDistance = FMath::Fmod(CurrentSplineDistance + RocketSpeed * DeltaSeconds, TrackLen);
				if (CurrentSplineDistance < 0.f)
				{
					CurrentSplineDistance += TrackLen;
				}

				float DesiredLateral = 0.f;
				if (TargetKart.IsValid())
				{
					const float TargetDist = TrackManager->GetClosestDistance(TargetKart->GetActorLocation());
					const FTransform TargetSplineXform = TrackManager->GetTransformAtDistance(TargetDist);
					const FVector TargetRight = TrackManager->GetRightVectorAtDistance(TargetDist);
					const float TargetLateral = FVector::DotProduct(TargetKart->GetActorLocation() - TargetSplineXform.GetLocation(), TargetRight);
					const float HalfWidth = TrackManager->GetTrackWidthAtDistance(CurrentSplineDistance) * 0.45f;
					DesiredLateral = FMath::Clamp(TargetLateral, -HalfWidth, HalfWidth);
				}

				CurrentLateralOffset = FMath::FInterpTo(CurrentLateralOffset, DesiredLateral, DeltaSeconds, LateralCenteringSpeed);

				const FTransform NextSplineXform = TrackManager->GetTransformAtDistance(CurrentSplineDistance);
				const FVector RightVec = TrackManager->GetRightVectorAtDistance(CurrentSplineDistance);
				DesiredLocation = NextSplineXform.GetLocation() + RightVec * CurrentLateralOffset + FVector(0.f, 0.f, HoverHeight);

				const FVector StepVec = DesiredLocation - GetActorLocation();
				if (!StepVec.IsNearlyZero())
				{
					MoveDirection = StepVec.GetSafeNormal();
				}
			}
		}
	}
	else
	{
		if (!bLaunchedBackward && TargetKart.IsValid())
		{
			const FVector ToTarget = (TargetKart->GetActorLocation() - GetActorLocation()).GetSafeNormal();
			if (!ToTarget.IsNearlyZero())
			{
				const FQuat CurrentQuat = MoveDirection.ToOrientationQuat();
				const FQuat TargetQuat = ToTarget.ToOrientationQuat();
				const float MaxStepRad = FMath::DegreesToRadians(HomingTurnRateDeg * DeltaSeconds);
				const FQuat NewQuat = FQuat::Slerp(CurrentQuat, TargetQuat, FMath::Clamp(MaxStepRad / FMath::Max(CurrentQuat.AngularDistance(TargetQuat), KINDA_SMALL_NUMBER), 0.f, 1.f));
				MoveDirection = NewQuat.GetForwardVector();
			}
		}

		DesiredLocation = GetActorLocation() + MoveDirection * RocketSpeed * DeltaSeconds;
	}

	FVector GroundNormal = FVector::UpVector;
	if (!bDirectHoming)
	{
		SnapToGround(DesiredLocation, GroundNormal, 200.f, 500.f, HoverHeight);
	}

	FHitResult SweepHit;
	SetActorLocation(DesiredLocation, true, &SweepHit);
	SetActorRotation(MoveDirection.Rotation());

	if (SweepHit.bBlockingHit)
	{
		if (AKartPawn* HitKart = Cast<AKartPawn>(SweepHit.GetActor()))
		{
			if (CanAffectKart(HitKart))
			{
				OnKartHit(HitKart);
				return;
			}
		}

		// Steep wall hit detonates the rocket.
		if (SweepHit.ImpactNormal.Z < 0.55f)
		{
			ExplodeAt(SweepHit.ImpactPoint, nullptr);
		}
	}
}

void ASambaRocket::OnKartHit(AKartPawn* HitKart)
{
	if (bExploded || !CanAffectKart(HitKart))
	{
		return;
	}
	ExplodeAt(HitKart->GetActorLocation(), HitKart);
}

void ASambaRocket::ExplodeAt(const FVector& Location, AKartPawn* DirectHitKart)
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;

	PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, Location);

	auto ApplyRocketExplosion = [this, &Location](AKartPawn* Victim)
	{
		if (!CanAffectKart(Victim))
		{
			return;
		}
		const FVector OutDir = (Victim->GetActorLocation() - Location).GetSafeNormal2D();
		const FVector PushDir = OutDir.IsNearlyZero() ? MoveDirection : OutDir;

		FKartHitInfo HitInfo;
		HitInfo.Type = EKartHitType::Explosion;
		HitInfo.Instigator = OwnerKart.Get();
		HitInfo.SourceItem = EKartItemType::SambaRocket;
		HitInfo.Impulse = (PushDir * ExplosionImpulse) + FVector(0.f, 0.f, 300.f);

		const EKartHitResult Result = Victim->ReceiveKartHit(HitInfo);
		BP_OnKartHit(Victim, Result);
	};

	if (DirectHitKart)
	{
		ApplyRocketExplosion(DirectHitKart);
	}

	if (SplashRadius > 0.f)
	{
		TArray<AKartPawn*> AllKarts;
		GatherAllKarts(GetWorld(), AllKarts);
		const float SplashRadiusSq = FMath::Square(SplashRadius);
		for (AKartPawn* Kart : AllKarts)
		{
			if (Kart != DirectHitKart && FVector::DistSquared(Kart->GetActorLocation(), Location) <= SplashRadiusSq)
			{
				ApplyRocketExplosion(Kart);
			}
		}
	}

	Destroy();
}

// =====================================================================================
//  5. ACurlingStone
// =====================================================================================

ACurlingStone::ACurlingStone()
{
	ItemType = EKartItemType::CurlingStone;
	LifetimeSeconds = 12.f;
	OwnerImmunityDuration = 0.5f;
	HazardRadius = 130.f;

	if (CollisionComponent)
	{
		CollisionComponent->InitSphereRadius(45.f);
	}

	ItemMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_CurlingStone.SM_Item_CurlingStone")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	FallbackMeshScale = FVector(0.9f, 0.9f, 0.55f);
}

void ACurlingStone::OnItemInitialized()
{
	BouncesRemaining = MaxBounces;
	VerticalVelocity = 0.f;
	GroundNormal = GetOwnerUp();

	const FVector OwnerFwd = GetOwnerForward();
	MoveDirection = bLaunchedBackward ? -OwnerFwd : OwnerFwd;
	MoveDirection = FVector::VectorPlaneProject(MoveDirection, GroundNormal).GetSafeNormal();
	if (MoveDirection.IsNearlyZero())
	{
		MoveDirection = OwnerFwd;
	}

	const float OwnerSpeed = FMath::Max(0.f, GetOwnerForwardSpeed());
	ActiveSpeed = bLaunchedBackward ? SlideSpeed : FMath::Max(SlideSpeed, OwnerSpeed + 900.f);

	FVector SnappedLoc = GetActorLocation();
	SnapToGround(SnappedLoc, GroundNormal, 150.f, 400.f, HoverHeight);
	SetActorLocation(SnappedLoc, false);
}

void ACurlingStone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}

	if (VisualMesh)
	{
		VisualMesh->AddLocalRotation(FRotator(0.f, SpinRateDegPerSec * DeltaSeconds, 0.f));
	}

	FVector StepDelta = MoveDirection * ActiveSpeed * DeltaSeconds;
	FHitResult SweepHit;
	SetActorLocation(GetActorLocation() + StepDelta, true, &SweepHit);

	if (SweepHit.bBlockingHit)
	{
		if (AKartPawn* HitKart = Cast<AKartPawn>(SweepHit.GetActor()))
		{
			if (CanAffectKart(HitKart))
			{
				OnKartHit(HitKart);
				return;
			}
		}

		const FVector HitNormal = SweepHit.ImpactNormal.GetSafeNormal();
		if (FMath::Abs(HitNormal.Z) < 0.65f)
		{
			// Wall ricochet: preserve slide speed and reflect along the ground plane.
			--BouncesRemaining;
			if (BouncesRemaining < 0)
			{
				PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, SweepHit.ImpactPoint);
				Destroy();
				return;
			}

			const FVector FlatWallNormal = FVector::VectorPlaneProject(HitNormal, GroundNormal).GetSafeNormal();
			const FVector ReflectNormal = FlatWallNormal.IsNearlyZero() ? HitNormal : FlatWallNormal;
			MoveDirection = MoveDirection - 2.f * FVector::DotProduct(MoveDirection, ReflectNormal) * ReflectNormal;
			MoveDirection = FVector::VectorPlaneProject(MoveDirection, GroundNormal).GetSafeNormal();
			if (MoveDirection.IsNearlyZero())
			{
				MoveDirection = ReflectNormal;
			}

			SetActorLocation(GetActorLocation() + ReflectNormal * 6.f, false);
			PlayOneShotVFXAndAudio(WallBounceVFX, WallBounceSound, SweepHit.ImpactPoint);
		}
		else
		{
			// Ramp / slope normal: follow terrain without consuming a bounce.
			GroundNormal = HitNormal;
			MoveDirection = FVector::VectorPlaneProject(MoveDirection, GroundNormal).GetSafeNormal();
		}
	}

	// Ground hugging with gravity fallback over ledges.
	FVector GroundPoint = GetActorLocation();
	FVector DetectedNormal = FVector::UpVector;
	if (SnapToGround(GroundPoint, DetectedNormal, 90.f, 180.f, HoverHeight))
	{
		GroundNormal = FMath::VInterpTo(GroundNormal, DetectedNormal, DeltaSeconds, 14.f).GetSafeNormal();
		VerticalVelocity = 0.f;
		const FVector CurrentLoc = GetActorLocation();
		SetActorLocation(FVector(CurrentLoc.X, CurrentLoc.Y, GroundPoint.Z), false);
		MoveDirection = FVector::VectorPlaneProject(MoveDirection, GroundNormal).GetSafeNormal();
	}
	else
	{
		VerticalVelocity -= Gravity * DeltaSeconds;
		SetActorLocation(GetActorLocation() + FVector(0.f, 0.f, VerticalVelocity * DeltaSeconds), false);
	}

	if (!MoveDirection.IsNearlyZero())
	{
		const FRotator AlignedRot = FRotationMatrix::MakeFromZX(GroundNormal, MoveDirection).Rotator();
		SetActorRotation(AlignedRot);
	}
}

void ACurlingStone::OnKartHit(AKartPawn* HitKart)
{
	if (!CanAffectKart(HitKart))
	{
		return;
	}

	const FVector KnockbackImpulse = (MoveDirection * KnockbackSpeed) + FVector(0.f, 0.f, KnockbackUpSpeed);

	FKartHitInfo HitInfo;
	HitInfo.Type = EKartHitType::Spinout;
	HitInfo.Instigator = OwnerKart.Get();
	HitInfo.SourceItem = EKartItemType::CurlingStone;
	HitInfo.Impulse = KnockbackImpulse;

	const EKartHitResult Result = HitKart->ReceiveKartHit(HitInfo);
	BP_OnKartHit(HitKart, Result);
	PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, HitKart->GetActorLocation());
	Destroy();
}

// =====================================================================================
//  6. ATartanShield
// =====================================================================================

ATartanShield::ATartanShield()
{
	ItemType = EKartItemType::TartanShield;
	bAlwaysIgnoreOwner = true;
	bIsHazard = false;
	LifetimeSeconds = 0.f; // Managed by UKartItemComponent

	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CollisionComponent->SetGenerateOverlapEvents(false);
	}

	ItemMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_TartanShield.SM_Item_TartanShield")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	FallbackMeshScale = FVector(2.4f);
}

void ATartanShield::OnItemInitialized()
{
	if (AKartPawn* Owner = OwnerKart.Get())
	{
		USceneComponent* AttachParent = Owner->VisualRoot ? Owner->VisualRoot.Get() : Owner->GetRootComponent();
		AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		SetActorRelativeLocation(FVector::ZeroVector);
	}

	if (VisualMesh)
	{
		BaseVisualScale = VisualMesh->GetRelativeScale3D();
	}
}

void ATartanShield::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}

	if (VisualMesh)
	{
		VisualMesh->AddLocalRotation(FRotator(0.f, OrbitSpinRateDeg * DeltaSeconds, 0.f));
		const float Pulse = 1.f + PulseAmplitude * FMath::Sin(Age * PulseFrequencyHz * UE_TWO_PI);
		VisualMesh->SetRelativeScale3D(BaseVisualScale * Pulse);
	}
}

void ATartanShield::PlayAbsorbEffectAndDestroy()
{
	PlayOneShotVFXAndAudio(AbsorbVFXSystem ? AbsorbVFXSystem.Get() : ImpactVFXSystem.Get(),
		AbsorbSound ? AbsorbSound.Get() : ImpactSound.Get(),
		GetActorLocation());
	Destroy();
}

// =====================================================================================
//  7. ABeaverDamBarricade
// =====================================================================================

ABeaverDamBarricade::ABeaverDamBarricade()
{
	ItemType = EKartItemType::BeaverDam;
	LifetimeSeconds = 30.f;
	OwnerImmunityDuration = 0.6f;
	HazardRadius = 180.f;

	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CollisionComponent->SetGenerateOverlapEvents(false);
	}

	BarricadeBox = CreateDefaultSubobject<UBoxComponent>(TEXT("BarricadeBox"));
	BarricadeBox->SetupAttachment(RootComponent);
	BarricadeBox->InitBoxExtent(FVector(35.f, 145.f, 65.f));
	BarricadeBox->SetRelativeLocation(FVector(0.f, 0.f, 65.f));
	BarricadeBox->SetCollisionProfileName(TEXT("KartItemProjectile"));
	BarricadeBox->SetGenerateOverlapEvents(true);
	BarricadeBox->CanCharacterStepUpOn = ECB_No;

	ItemMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_BeaverDam.SM_Item_BeaverDam")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
	FallbackMeshScale = FVector(0.6f, 2.85f, 1.25f);
}

void ABeaverDamBarricade::BeginPlay()
{
	Super::BeginPlay();

	if (BarricadeBox)
	{
		BarricadeBox->OnComponentBeginOverlap.AddDynamic(this, &ABeaverDamBarricade::HandleBarricadeBeginOverlap);
	}
}

void ABeaverDamBarricade::OnItemInitialized()
{
	HitsRemaining = MaxHits;
	KartCooldowns.Reset();

	const FVector OwnerFwd = GetOwnerForward();
	FVector DropLoc = GetActorLocation();
	if (const AKartPawn* Owner = OwnerKart.Get())
	{
		DropLoc = Owner->GetActorLocation() - OwnerFwd * RearDropDistance;
	}

	FVector GroundNormal = FVector::UpVector;
	SnapToGround(DropLoc, GroundNormal, 180.f, 600.f, 0.f);

	// Align forward along kart forward so the wide Y-axis barricade spans perpendicular across the track.
	const FVector FlatFwd = FVector::VectorPlaneProject(OwnerFwd, GroundNormal).GetSafeNormal();
	const FRotator AlignedRot = FlatFwd.IsNearlyZero()
		? FRotationMatrix::MakeFromZ(GroundNormal).Rotator()
		: FRotationMatrix::MakeFromZX(GroundNormal, FlatFwd).Rotator();

	SetActorLocationAndRotation(DropLoc, AlignedRot, false);
}

void ABeaverDamBarricade::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}

	TickCooldownMap(KartCooldowns, DeltaSeconds);
}

void ABeaverDamBarricade::HandleBarricadeBeginOverlap(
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

void ABeaverDamBarricade::OnKartHit(AKartPawn* HitKart)
{
	if (!CanAffectKart(HitKart) || KartCooldowns.Contains(HitKart))
	{
		return;
	}

	KartCooldowns.Add(HitKart, PerKartHitCooldown);

	// Bounce colliding kart back off the barricade face.
	const FVector ToKart = (HitKart->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector WallAxis = GetActorForwardVector().GetSafeNormal2D();
	const float Sign = (FVector::DotProduct(ToKart, WallAxis) >= 0.f) ? 1.f : -1.f;
	const FVector BounceDir = WallAxis.IsNearlyZero() ? ToKart : (WallAxis * Sign);
	const FVector KnockbackImpulse = (BounceDir * KnockbackSpeed) + FVector(0.f, 0.f, KnockbackUpSpeed);

	FKartHitInfo HitInfo;
	HitInfo.Type = EKartHitType::Spinout;
	HitInfo.Instigator = OwnerKart.Get();
	HitInfo.SourceItem = EKartItemType::BeaverDam;
	HitInfo.Impulse = KnockbackImpulse;

	const EKartHitResult Result = HitKart->ReceiveKartHit(HitInfo);
	BP_OnKartHit(HitKart, Result);
	PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, GetActorLocation());

	--HitsRemaining;
	if (HitsRemaining <= 0)
	{
		PlayOneShotVFXAndAudio(ShatterVFXSystem, ShatterSound, GetActorLocation());
		Destroy();
	}
}

// =====================================================================================
//  9. AMooseAntlerAura
// =====================================================================================

AMooseAntlerAura::AMooseAntlerAura()
{
	ItemType = EKartItemType::MooseAntlerRam;
	bAlwaysIgnoreOwner = true;
	bIsHazard = false;
	LifetimeSeconds = 0.f; // Managed by UKartItemComponent

	if (CollisionComponent)
	{
		CollisionComponent->InitSphereRadius(RamOverlapRadius);
		CollisionComponent->SetCollisionProfileName(TEXT("KartItemProjectile"));
		CollisionComponent->SetGenerateOverlapEvents(true);
	}

	ItemMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_MooseAntlerAura.SM_Item_MooseAntlerAura")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	FallbackMeshScale = FVector(2.2f, 2.2f, 1.4f);
}

void AMooseAntlerAura::OnItemInitialized()
{
	RamCooldowns.Reset();

	if (CollisionComponent)
	{
		CollisionComponent->SetSphereRadius(RamOverlapRadius);
	}

	if (AKartPawn* Owner = OwnerKart.Get())
	{
		USceneComponent* AttachParent = Owner->VisualRoot ? Owner->VisualRoot.Get() : Owner->GetRootComponent();
		AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		SetActorRelativeLocation(FVector::ZeroVector);
	}
}

void AMooseAntlerAura::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}

	TickCooldownMap(RamCooldowns, DeltaSeconds);

	if (VisualMesh)
	{
		VisualMesh->AddLocalRotation(FRotator(0.f, AuraSpinRateDeg * DeltaSeconds, 0.f));
	}

	// Proximity check ensures opponents already adjacent on activation are also rammed.
	TArray<AKartPawn*> AllKarts;
	GatherAllKarts(GetWorld(), AllKarts);

	const FVector Origin = GetActorLocation();
	const float RamRadiusSq = FMath::Square(RamOverlapRadius);

	for (AKartPawn* Kart : AllKarts)
	{
		if (!CanAffectKart(Kart) || RamCooldowns.Contains(Kart))
		{
			continue;
		}
		if (FVector::DistSquared(Kart->GetActorLocation(), Origin) <= RamRadiusSq)
		{
			OnKartHit(Kart);
		}
	}
}

void AMooseAntlerAura::OnKartHit(AKartPawn* HitKart)
{
	if (!CanAffectKart(HitKart) || RamCooldowns.Contains(HitKart))
	{
		return;
	}

	RamCooldowns.Add(HitKart, PerKartRamCooldown);

	const FVector OutDir = (HitKart->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector OwnerFwd = GetOwnerForward().GetSafeNormal2D();
	const FVector PushDir = (OutDir * 0.7f + OwnerFwd * 0.3f).GetSafeNormal();
	const FVector KnockbackImpulse = (PushDir * RamKnockbackSpeed) + FVector(0.f, 0.f, RamKnockbackUpSpeed);

	FKartHitInfo HitInfo;
	HitInfo.Type = EKartHitType::Spinout;
	HitInfo.Instigator = OwnerKart.Get();
	HitInfo.SourceItem = EKartItemType::MooseAntlerRam;
	HitInfo.Impulse = KnockbackImpulse;

	const EKartHitResult Result = HitKart->ReceiveKartHit(HitInfo);
	BP_OnKartHit(HitKart, Result);
	PlayOneShotVFXAndAudio(ImpactVFXSystem, ImpactSound, HitKart->GetActorLocation());
}

// =====================================================================================
//  AKartItemBox (Mystery Crate)
// =====================================================================================

AKartItemBox::AKartItemBox()
{
	PrimaryActorTick.bCanEverTick = true;

	TriggerSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TriggerSphere"));
	TriggerSphere->InitSphereRadius(110.f);
	TriggerSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerSphere->SetCollisionObjectType(KART_CHANNEL_ITEM);
	TriggerSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerSphere->SetCollisionResponseToChannel(KART_CHANNEL_KART, ECR_Overlap);
	TriggerSphere->SetGenerateOverlapEvents(true);
	TriggerSphere->CanCharacterStepUpOn = ECB_No;
	RootComponent = TriggerSphere;

	CrateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrateMesh"));
	CrateMesh->SetupAttachment(TriggerSphere);
	CrateMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrateMesh->SetGenerateOverlapEvents(false);
	CrateMesh->CastShadow = true;

	IdleVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("IdleVFX"));
	IdleVFX->SetupAttachment(CrateMesh);
	IdleVFX->bAutoActivate = false;

	CrateMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/KartWorld/Meshes/Items/SM_Item_MysteryCrate.SM_Item_MysteryCrate")));
	FallbackMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
}

void AKartItemBox::BeginPlay()
{
	Super::BeginPlay();

	if (CrateMesh)
	{
		BaseMeshRelativeLocation = CrateMesh->GetRelativeLocation();

		if (CrateMesh->GetStaticMesh() == nullptr)
		{
			UStaticMesh* LoadedMesh = !CrateMeshAsset.IsNull() ? CrateMeshAsset.LoadSynchronous() : nullptr;
			if (!LoadedMesh && !FallbackMeshAsset.IsNull())
			{
				LoadedMesh = FallbackMeshAsset.LoadSynchronous();
			}
			if (LoadedMesh)
			{
				CrateMesh->SetStaticMesh(LoadedMesh);
			}
		}
	}

	if (TriggerSphere)
	{
		TriggerSphere->OnComponentBeginOverlap.AddDynamic(this, &AKartItemBox::HandleTriggerBeginOverlap);
	}

	if (IdleVFX && IdleVFXSystem)
	{
		IdleVFX->SetAsset(IdleVFXSystem);
		IdleVFX->Activate(true);
	}

	SetBoxAvailable(true);
}

void AKartItemBox::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bIsAvailable)
	{
		RespawnTimeRemaining -= DeltaSeconds;
		if (RespawnTimeRemaining <= 0.f)
		{
			SetBoxAvailable(true);
			if (RespawnSound && GetWorld())
			{
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), RespawnSound, GetActorLocation());
			}
		}
		return;
	}

	AnimTime += DeltaSeconds;
	if (CrateMesh)
	{
		CrateMesh->AddLocalRotation(FRotator(0.f, RotateSpeedDegPerSec * DeltaSeconds, 0.f));
		const float BobZ = BobAmplitude * FMath::Sin(AnimTime * BobFrequencyHz * UE_TWO_PI);
		CrateMesh->SetRelativeLocation(BaseMeshRelativeLocation + FVector(0.f, 0.f, BobZ));
	}
}

void AKartItemBox::ForceRespawn()
{
	RespawnTimeRemaining = 0.f;
	SetBoxAvailable(true);
}

void AKartItemBox::SetBoxAvailable(bool bAvailable)
{
	bIsAvailable = bAvailable;

	if (CrateMesh)
	{
		CrateMesh->SetVisibility(bAvailable, true);
	}
	if (TriggerSphere)
	{
		TriggerSphere->SetCollisionEnabled(bAvailable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
	if (IdleVFX)
	{
		if (bAvailable && IdleVFXSystem)
		{
			IdleVFX->Activate(true);
		}
		else
		{
			IdleVFX->Deactivate();
		}
	}
}

void AKartItemBox::HandleTriggerBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!bIsAvailable)
	{
		return;
	}

	AKartPawn* Kart = Cast<AKartPawn>(OtherActor);
	if (!Kart || !Kart->ItemComponent)
	{
		return;
	}

	if (Kart->ItemComponent->GetHeldItem() == EKartItemType::None && !Kart->ItemComponent->IsRouletteSpinning())
	{
		Kart->ItemComponent->StartItemRoulette();
	}

	if (UWorld* World = GetWorld())
	{
		if (PickupVFXSystem)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, PickupVFXSystem, GetActorLocation(), GetActorRotation());
		}
		if (PickupSound)
		{
			UGameplayStatics::PlaySoundAtLocation(World, PickupSound, GetActorLocation());
		}
	}

	RespawnTimeRemaining = RespawnSeconds;
	SetBoxAvailable(false);
}
