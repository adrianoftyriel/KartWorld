// Copyright KartWorld Studio. All Rights Reserved.

#include "KartPawn.h"
#include "KartWorld.h"
#include "KartMovementComponent.h"
#include "KartItemComponent.h"
#include "KartGameState.h"
#include "KartAIController.h"
#include "SplineTrackManager.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"

const FName AKartPawn::NiagaraParam_DriftTier(TEXT("DriftTier"));
const FName AKartPawn::NiagaraParam_Speed01(TEXT("Speed01"));
const FName AKartPawn::NiagaraParam_BoostSource(TEXT("BoostSource"));

namespace KartAssetPaths
{
	static const TCHAR* GetVehiclePath(EKartVehicleId Vehicle)
	{
		switch (Vehicle)
		{
		case EKartVehicleId::MiningCart:			return TEXT("/Game/KartWorld/Meshes/Karts/SK_Kart_MiningCart.SK_Kart_MiningCart");
		case EKartVehicleId::BeaverLogFlume:		return TEXT("/Game/KartWorld/Meshes/Karts/SK_Kart_LogFlume.SK_Kart_LogFlume");
		case EKartVehicleId::BagpipeRocketKart:		return TEXT("/Game/KartWorld/Meshes/Karts/SK_Kart_BagpipeRocket.SK_Kart_BagpipeRocket");
		case EKartVehicleId::ArgyleBuggy:			return TEXT("/Game/KartWorld/Meshes/Karts/SK_Kart_ArgyleBuggy.SK_Kart_ArgyleBuggy");
		case EKartVehicleId::SoccerBallTurboKart:	return TEXT("/Game/KartWorld/Meshes/Karts/SK_Kart_SoccerTurbo.SK_Kart_SoccerTurbo");
		case EKartVehicleId::CocoBuggyV8:			return TEXT("/Game/KartWorld/Meshes/Karts/SK_Kart_CocoBuggy.SK_Kart_CocoBuggy");
		default:									return nullptr;
		}
	}

	static const TCHAR* GetMountPath(EKartMountId Mount)
	{
		switch (Mount)
		{
		case EKartMountId::Moose:			return TEXT("/Game/KartWorld/Meshes/Mounts/SK_Mount_Moose.SK_Mount_Moose");
		case EKartMountId::GrizzlyBear:		return TEXT("/Game/KartWorld/Meshes/Mounts/SK_Mount_GrizzlyBear.SK_Mount_GrizzlyBear");
		case EKartMountId::BlackfaceSheep:	return TEXT("/Game/KartWorld/Meshes/Mounts/SK_Mount_ScottishSheep.SK_Mount_ScottishSheep");
		case EKartMountId::Toucan:			return TEXT("/Game/KartWorld/Meshes/Mounts/SK_Mount_Toucan.SK_Mount_Toucan");
		case EKartMountId::Capybara:		return TEXT("/Game/KartWorld/Meshes/Mounts/SK_Mount_Capybara.SK_Mount_Capybara");
		default:							return nullptr;
		}
	}

	static const TCHAR* GetRacerPath(EKartRacerId Racer)
	{
		switch (Racer)
		{
		case EKartRacerId::Mountie:				return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_Mountie.SK_Char_Mountie");
		case EKartRacerId::Lumberjack:			return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_Lumberjack.SK_Char_Lumberjack");
		case EKartRacerId::Beaver:				return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_Beaver.SK_Char_Beaver");
		case EKartRacerId::HighlandShepherd:	return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_HighlandShepherd.SK_Char_HighlandShepherd");
		case EKartRacerId::Bagpiper:			return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_Bagpiper.SK_Char_Bagpiper");
		case EKartRacerId::ThistleKnight:		return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_ThistleKnight.SK_Char_ThistleKnight");
		case EKartRacerId::CarnivalDancer:		return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_CarnivalDancer.SK_Char_CarnivalDancer");
		case EKartRacerId::BeachFootballer:		return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_BeachFootballer.SK_Char_BeachFootballer");
		case EKartRacerId::JungleExplorer:		return TEXT("/Game/KartWorld/Meshes/Characters/SK_Char_JungleExplorer.SK_Char_JungleExplorer");
		default:								return nullptr;
		}
	}
}

AKartPawn::AKartPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Root collision box (matches DefaultEngine.ini "KartPawn" profile).
	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
	CollisionBox->InitBoxExtent(FVector(105.f, 70.f, 45.f));
	CollisionBox->SetCollisionProfileName(TEXT("KartPawn"));
	CollisionBox->SetGenerateOverlapEvents(true);
	CollisionBox->SetCanEverAffectNavigation(false);
	SetRootComponent(CollisionBox);

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(CollisionBox);
	VisualRoot->SetRelativeLocation(FVector(0.f, 0.f, -40.f));

	VehicleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VehicleMesh"));
	VehicleMesh->SetupAttachment(VisualRoot);
	VehicleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VehicleMesh->SetGenerateOverlapEvents(false);

	WheelMeshFL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelMeshFL"));
	WheelMeshFL->SetupAttachment(VehicleMesh);
	WheelMeshFL->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WheelMeshFR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelMeshFR"));
	WheelMeshFR->SetupAttachment(VehicleMesh);
	WheelMeshFR->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WheelMeshRL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelMeshRL"));
	WheelMeshRL->SetupAttachment(VehicleMesh);
	WheelMeshRL->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WheelMeshRR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelMeshRR"));
	WheelMeshRR->SetupAttachment(VehicleMesh);
	WheelMeshRR->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	MountMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MountMesh"));
	MountMesh->SetupAttachment(VisualRoot);
	MountMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MountMesh->SetVisibility(false);

	RiderMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RiderMesh"));
	RiderMesh->SetupAttachment(VehicleMesh);
	RiderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Trailing arcade camera boom.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(CollisionBox);
	CameraBoom->TargetArmLength = 420.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 150.f);
	CameraBoom->SetRelativeRotation(FRotator(-12.f, 0.f, 0.f));
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 8.f;
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritRoll = false;
	CameraBoom->bInheritYaw = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(FOV_1P);
	Camera->bConstrainAspectRatio = false;

	// Movement & items.
	KartMovement = CreateDefaultSubobject<UKartMovementComponent>(TEXT("KartMovement"));
	KartMovement->UpdatedComponent = CollisionBox;

	ItemComponent = CreateDefaultSubobject<UKartItemComponent>(TEXT("ItemComponent"));

	// Niagara VFX components (systems assigned in BP / DataAsset).
	DriftSparksL = CreateDefaultSubobject<UNiagaraComponent>(TEXT("DriftSparksL"));
	DriftSparksL->SetupAttachment(VehicleMesh);
	DriftSparksL->bAutoActivate = false;

	DriftSparksR = CreateDefaultSubobject<UNiagaraComponent>(TEXT("DriftSparksR"));
	DriftSparksR->SetupAttachment(VehicleMesh);
	DriftSparksR->bAutoActivate = false;

	BoostFlameL = CreateDefaultSubobject<UNiagaraComponent>(TEXT("BoostFlameL"));
	BoostFlameL->SetupAttachment(VehicleMesh);
	BoostFlameL->bAutoActivate = false;

	BoostFlameR = CreateDefaultSubobject<UNiagaraComponent>(TEXT("BoostFlameR"));
	BoostFlameR->SetupAttachment(VehicleMesh);
	BoostFlameR->bAutoActivate = false;

	SpinoutFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SpinoutFX"));
	SpinoutFX->SetupAttachment(VisualRoot);
	SpinoutFX->bAutoActivate = false;

	ShieldFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ShieldFX"));
	ShieldFX->SetupAttachment(VisualRoot);
	ShieldFX->bAutoActivate = false;

	EngineAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudio"));
	EngineAudio->SetupAttachment(CollisionBox);
	EngineAudio->bAutoActivate = false;
}

void AKartPawn::BeginPlay()
{
	Super::BeginPlay();

	CurrentBaseFOV = FOV_1P;

	if (KartMovement)
	{
		KartMovement->OnDriftTierChanged.AddDynamic(this, &AKartPawn::HandleDriftTierChanged);
		KartMovement->OnBoostStarted.AddDynamic(this, &AKartPawn::HandleBoostStarted);
		KartMovement->OnBoostEnded.AddDynamic(this, &AKartPawn::HandleBoostEnded);
		KartMovement->OnHopped.AddDynamic(this, &AKartPawn::HandleHopped);
		KartMovement->OnSpinoutStarted.AddDynamic(this, &AKartPawn::HandleSpinoutStarted);
		KartMovement->OnSpinoutEnded.AddDynamic(this, &AKartPawn::HandleSpinoutEnded);
		KartMovement->OnWallHit.AddDynamic(this, &AKartPawn::HandleWallHit);
	}

	if (DriftSparksSystem)
	{
		DriftSparksL->SetAsset(DriftSparksSystem);
		DriftSparksR->SetAsset(DriftSparksSystem);
	}
	if (BoostFlameSystem)
	{
		BoostFlameL->SetAsset(BoostFlameSystem);
		BoostFlameR->SetAsset(BoostFlameSystem);
	}
	if (SpinoutSystem)
	{
		SpinoutFX->SetAsset(SpinoutSystem);
	}
	if (ShieldSystem)
	{
		ShieldFX->SetAsset(ShieldSystem);
	}
	if (EngineLoopSound)
	{
		EngineAudio->SetSound(EngineLoopSound);
		EngineAudio->Play();
	}

	RefreshWheelAttachments();

	if (UWorld* World = GetWorld())
	{
		if (AKartGameState* GS = World->GetGameState<AKartGameState>())
		{
			GS->RegisterKart(this);
		}
	}
}

void AKartPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (AKartGameState* GS = World->GetGameState<AKartGameState>())
		{
			GS->UnregisterKart(this);
		}
		if (ASplineTrackManager* TrackMgr = ASplineTrackManager::Get(World))
		{
			TrackMgr->UnregisterRacer(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AKartPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (BumpCooldown > 0.f)
	{
		BumpCooldown = FMath::Max(0.f, BumpCooldown - DeltaSeconds);
	}

	UpdateVisuals(DeltaSeconds);
	UpdateCameraAndAudio(DeltaSeconds);
	UpdateVFX();
}

void AKartPawn::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (UWorld* World = GetWorld())
	{
		if (AKartGameState* GS = World->GetGameState<AKartGameState>())
		{
			ApplySplitScreenLayout(GS->GetSplitScreenMode());
		}
	}
}

void AKartPawn::UnPossessed()
{
	Super::UnPossessed();
}

void AKartPawn::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	if (AKartPawn* OtherKart = Cast<AKartPawn>(OtherActor))
	{
		if (OtherKart != this)
		{
			HandleKartBump(OtherKart);
		}
	}
}

UPawnMovementComponent* AKartPawn::GetMovementComponent() const
{
	return KartMovement;
}

// =====================================================================================
//  Loadout & Sockets
// =====================================================================================

void AKartPawn::ApplyLoadout(const FKartRacerLoadout& InLoadout)
{
	Loadout = InLoadout;

	const bool bUseMount = (Loadout.Mount != EKartMountId::None);

	if (bUseMount)
	{
		VehicleMesh->SetVisibility(false, true);
		MountMesh->SetVisibility(true, false);

		if (const TCHAR* MountPath = KartAssetPaths::GetMountPath(Loadout.Mount))
		{
			if (USkeletalMesh* LoadedMount = LoadObject<USkeletalMesh>(nullptr, MountPath))
			{
				MountMesh->SetSkeletalMeshAsset(LoadedMount);
			}
			else
			{
				UE_LOG(LogKartWorld, Verbose, TEXT("Mount asset not yet imported: %s"), MountPath);
			}
		}
	}
	else
	{
		MountMesh->SetVisibility(false, false);
		VehicleMesh->SetVisibility(true, true);

		if (const TCHAR* VehiclePath = KartAssetPaths::GetVehiclePath(Loadout.Vehicle))
		{
			if (UStaticMesh* LoadedKart = LoadObject<UStaticMesh>(nullptr, VehiclePath))
			{
				VehicleMesh->SetStaticMesh(LoadedKart);
			}
			else
			{
				UE_LOG(LogKartWorld, Verbose, TEXT("Vehicle asset not yet imported: %s"), VehiclePath);
			}
		}
	}

	if (const TCHAR* RacerPath = KartAssetPaths::GetRacerPath(Loadout.Racer))
	{
		if (USkeletalMesh* LoadedRacer = LoadObject<USkeletalMesh>(nullptr, RacerPath))
		{
			RiderMesh->SetSkeletalMeshAsset(LoadedRacer);
		}
		else
		{
			UE_LOG(LogKartWorld, Verbose, TEXT("Racer asset not yet imported: %s"), RacerPath);
		}
	}

	RefreshWheelAttachments();
	OnLoadoutApplied(Loadout);
}

FName AKartPawn::FindKartSocket(FName CanonicalSocketName) const
{
	const USceneComponent* BodyComp = (Loadout.Mount != EKartMountId::None)
		? static_cast<const USceneComponent*>(MountMesh)
		: static_cast<const USceneComponent*>(VehicleMesh);

	if (!BodyComp || CanonicalSocketName.IsNone())
	{
		return NAME_None;
	}

	if (BodyComp->DoesSocketExist(CanonicalSocketName))
	{
		return CanonicalSocketName;
	}

	// UE5 StaticMesh FBX import strips the leading "SOCKET_" prefix from empty socket nodes.
	const FString Raw = CanonicalSocketName.ToString();
	if (Raw.StartsWith(TEXT("SOCKET_")))
	{
		const FName Stripped(*Raw.Mid(7));
		if (BodyComp->DoesSocketExist(Stripped))
		{
			return Stripped;
		}
	}
	else
	{
		const FName Prefixed(*(TEXT("SOCKET_") + Raw));
		if (BodyComp->DoesSocketExist(Prefixed))
		{
			return Prefixed;
		}
	}

	return NAME_None;
}

FTransform AKartPawn::GetKartSocketTransform(FName CanonicalSocketName) const
{
	const USceneComponent* BodyComp = (Loadout.Mount != EKartMountId::None)
		? static_cast<const USceneComponent*>(MountMesh)
		: static_cast<const USceneComponent*>(VehicleMesh);

	if (BodyComp)
	{
		const FName Resolved = FindKartSocket(CanonicalSocketName);
		if (!Resolved.IsNone())
		{
			return BodyComp->GetSocketTransform(Resolved, RTS_World);
		}
	}
	return GetActorTransform();
}

void AKartPawn::RefreshWheelAttachments()
{
	const bool bUseMount = (Loadout.Mount != EKartMountId::None);
	USceneComponent* BodyComp = bUseMount
		? static_cast<USceneComponent*>(MountMesh)
		: static_cast<USceneComponent*>(VehicleMesh);

	if (!BodyComp)
	{
		return;
	}

	const FAttachmentTransformRules SnapRules = FAttachmentTransformRules::SnapToTargetNotIncludingScale;

	if (!bUseMount)
	{
		auto AttachWheel = [&](UStaticMeshComponent* Wheel, FName CanonicalSocket)
		{
			if (!Wheel)
			{
				return;
			}
			const FName Socket = FindKartSocket(CanonicalSocket);
			Wheel->AttachToComponent(VehicleMesh, SnapRules, Socket);
		};

		AttachWheel(WheelMeshFL, KartSockets::WheelFL);
		AttachWheel(WheelMeshFR, KartSockets::WheelFR);
		AttachWheel(WheelMeshRL, KartSockets::WheelRL);
		AttachWheel(WheelMeshRR, KartSockets::WheelRR);
	}

	// Rider attaches to SOCKET_Saddle (on mounts) or SOCKET_RiderSeat (on karts or fallback).
	FName SeatSocket = bUseMount ? FindKartSocket(KartSockets::Saddle) : NAME_None;
	if (SeatSocket.IsNone())
	{
		SeatSocket = FindKartSocket(KartSockets::RiderSeat);
	}
	RiderMesh->AttachToComponent(BodyComp, SnapRules, SeatSocket);

	// Exhaust & drift spark emitters (drift sparks attach to rear wheels per vfx_specs.json, falling back to exhausts).
	const FName ExL = FindKartSocket(KartSockets::ExhaustL);
	const FName ExR = FindKartSocket(KartSockets::ExhaustR);
	const FName RearWheelL = FindKartSocket(KartSockets::WheelRL);
	const FName RearWheelR = FindKartSocket(KartSockets::WheelRR);
	DriftSparksL->AttachToComponent(BodyComp, SnapRules, !RearWheelL.IsNone() ? RearWheelL : ExL);
	DriftSparksR->AttachToComponent(BodyComp, SnapRules, !RearWheelR.IsNone() ? RearWheelR : ExR);
	BoostFlameL->AttachToComponent(BodyComp, SnapRules, ExL);
	BoostFlameR->AttachToComponent(BodyComp, SnapRules, ExR);
}

// =====================================================================================
//  Input Forwarding
// =====================================================================================

void AKartPawn::SetThrottle(float Value01)
{
	if (KartMovement)
	{
		KartMovement->SetThrottleInput(Value01);
	}
}

void AKartPawn::SetBrake(float Value01)
{
	if (KartMovement)
	{
		KartMovement->SetBrakeInput(Value01);
	}
}

void AKartPawn::SetSteer(float ValueMinus1To1)
{
	if (KartMovement)
	{
		KartMovement->SetSteerInput(ValueMinus1To1);
	}
}

void AKartPawn::SetDrift(bool bHeld)
{
	if (KartMovement)
	{
		KartMovement->SetDriftInput(bHeld);
	}
}

void AKartPawn::UseItem(bool bBackward)
{
	if (ItemComponent && (!KartMovement || !KartMovement->IsInputLocked()))
	{
		ItemComponent->UseItem(bBackward);
	}
}

void AKartPawn::SetLookBack(bool bLookBack)
{
	bLookingBack = bLookBack;
}

void AKartPawn::SetDrivingEnabled(bool bEnabled)
{
	if (KartMovement)
	{
		KartMovement->SetInputLocked(!bEnabled);
	}
}

// =====================================================================================
//  Combat
// =====================================================================================

EKartHitResult AKartPawn::ReceiveKartHit(const FKartHitInfo& HitInfo)
{
	if (!KartMovement)
	{
		OnKartHitReceived.Broadcast(HitInfo, EKartHitResult::Ignored);
		return EKartHitResult::Ignored;
	}

	if (!HitInfo.bIgnoreInvulnerability && KartMovement->IsInvulnerable())
	{
		OnKartHitReceived.Broadcast(HitInfo, EKartHitResult::BlockedByInvulnerability);
		return EKartHitResult::BlockedByInvulnerability;
	}

	if (!HitInfo.bBypassShield && ItemComponent && ItemComponent->TryAbsorbHit(HitInfo))
	{
		OnKartHitReceived.Broadcast(HitInfo, EKartHitResult::BlockedByShield);
		return EKartHitResult::BlockedByShield;
	}

	switch (HitInfo.Type)
	{
	case EKartHitType::Spinout:
		KartMovement->ApplySpinout(HitInfo.Duration);
		if (!HitInfo.Impulse.IsNearlyZero())
		{
			KartMovement->ApplyKnockback(HitInfo.Impulse);
		}
		break;

	case EKartHitType::Dizzy:
		KartMovement->ApplyDizzy(HitInfo.Duration);
		break;

	case EKartHitType::Slow:
		KartMovement->ApplySlow(HitInfo.Magnitude, HitInfo.Duration > 0.f ? HitInfo.Duration : 2.5f);
		break;

	case EKartHitType::Knockback:
		KartMovement->ApplyKnockback(HitInfo.Impulse);
		break;

	case EKartHitType::Explosion:
		KartMovement->ApplySpinout(HitInfo.Duration);
		if (!HitInfo.Impulse.IsNearlyZero())
		{
			KartMovement->ApplyKnockback(HitInfo.Impulse);
		}
		break;
	}

	OnKartHitReceived.Broadcast(HitInfo, EKartHitResult::Applied);
	return EKartHitResult::Applied;
}

// =====================================================================================
//  Race State & HUD
// =====================================================================================

void AKartPawn::SetRaceStateData(const FKartRacerState& NewState)
{
	const int32 OldPlace = RaceStateData.Place;
	const int32 OldLap = RaceStateData.CurrentLap;
	const bool bWasFinished = RaceStateData.bFinished;
	const bool bWasWrongWay = RaceStateData.bWrongWay;

	RaceStateData = NewState;

	if (OldPlace != NewState.Place && NewState.Place > 0)
	{
		OnPlaceChanged.Broadcast(NewState.Place, OldPlace);
	}

	if (OldLap != NewState.CurrentLap)
	{
		int32 TotalLaps = 3;
		if (UWorld* World = GetWorld())
		{
			if (const AKartGameState* GS = World->GetGameState<AKartGameState>())
			{
				TotalLaps = GS->GetTotalLaps();
			}
		}
		OnLapChanged.Broadcast(NewState.CurrentLap, TotalLaps);
	}

	if (!bWasFinished && NewState.bFinished)
	{
		OnRaceFinishedLocal();
		OnPawnFinished.Broadcast(NewState.FinishTime, NewState.Place);
	}

	if (bWasWrongWay != NewState.bWrongWay)
	{
		OnWrongWayChanged.Broadcast(NewState.bWrongWay);
	}
}

bool AKartPawn::IsHumanKart() const
{
	return Cast<APlayerController>(GetController()) != nullptr || RaceStateData.bIsHuman;
}

int32 AKartPawn::GetLocalPlayerIndex() const
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (const ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			return LP->GetLocalPlayerIndex();
		}
	}
	return RaceStateData.LocalPlayerIndex;
}

void AKartPawn::BuildHUDData(FKartHUDData& OutData) const
{
	if (KartMovement)
	{
		OutData.SpeedKph = KartMovement->GetSpeedKph();
		OutData.Speed01 = KartMovement->GetSpeed01();
		OutData.DriftTier = KartMovement->GetDriftTier();
		OutData.DriftCharge01 = KartMovement->GetDriftCharge01();
		OutData.bBoosting = KartMovement->IsBoosting();
		OutData.Boost01 = KartMovement->GetBoost01();
	}

	if (ItemComponent)
	{
		OutData.HeldItem = ItemComponent->GetHeldItem();
		OutData.HeldItemCharges = ItemComponent->GetHeldCharges();
		OutData.bItemRouletteSpinning = ItemComponent->IsRouletteSpinning();
		OutData.RouletteDisplayItem = ItemComponent->GetRouletteDisplayItem();
	}

	OutData.Lap = RaceStateData.CurrentLap;
	OutData.Place = RaceStateData.Place;
	OutData.bWrongWay = RaceStateData.bWrongWay;
	OutData.LapTime = RaceStateData.CurrentLapTime;
	OutData.BestLapTime = RaceStateData.BestLapTime;
}

void AKartPawn::RespawnAt(const FTransform& RespawnTransform)
{
	if (KartMovement)
	{
		KartMovement->ResetToTransform(RespawnTransform, 2.0f);
	}
	else
	{
		SetActorTransform(RespawnTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}
	UE_LOG(LogKartWorld, Verbose, TEXT("Respawned kart %s at %s"), *GetName(), *RespawnTransform.GetLocation().ToCompactString());
}

void AKartPawn::OnRaceFinishedLocal()
{
	if (AKartAIController* AIC = Cast<AKartAIController>(GetController()))
	{
		AIC->SetAutopilot(true);
	}
	else if (KartMovement)
	{
		// Human karts lock input and coast smoothly across the finish line.
		KartMovement->SetInputLocked(true);
	}
}

void AKartPawn::ApplySplitScreenLayout(EKartSplitScreenMode Mode)
{
	CurrentLayout = Mode;
	switch (Mode)
	{
	case EKartSplitScreenMode::Single:
		CurrentBaseFOV = FOV_1P;
		break;
	case EKartSplitScreenMode::TwoPlayerHorizontal:
		CurrentBaseFOV = FOV_2P;
		break;
	case EKartSplitScreenMode::ThreePlayerFavorTop:
	case EKartSplitScreenMode::FourPlayerGrid:
		CurrentBaseFOV = FOV_4P;
		break;
	}

	if (Camera)
	{
		Camera->SetFieldOfView(CurrentBaseFOV);
	}
}

// =====================================================================================
//  Visuals, Camera, Audio, VFX, Bump
// =====================================================================================

void AKartPawn::UpdateVisuals(float DeltaSeconds)
{
	if (!KartMovement || !VisualRoot)
	{
		return;
	}

	const float HopZ = KartMovement->GetVisualHopHeight();
	VisualRoot->SetRelativeLocation(FVector(0.f, 0.f, -KartMovement->Tuning.RideHeight + HopZ));

	// Combine spinout yaw + subtle drift slide angle + steering body roll.
	const float DriftSlipYaw = KartMovement->IsDrifting() ? (KartMovement->GetDriftDirection() * 14.f) : 0.f;
	const float TargetYaw = KartMovement->GetVisualYawOffsetDeg() + DriftSlipYaw;
	const float TargetRoll = KartMovement->GetVisualRollDeg();
	VisualRoot->SetRelativeRotation(FRotator(0.f, TargetYaw, TargetRoll));

	// Spin wheels & steer front wheels when driving a kart.
	if (Loadout.Mount == EKartMountId::None)
	{
		const float WheelRadius = 31.f; // matches asset_manifest wheel Z=31 cm
		const float AngularDeg = (KartMovement->GetForwardSpeed() / WheelRadius) * (180.f / UE_PI) * DeltaSeconds;
		WheelSpinDeg = FMath::Fmod(WheelSpinDeg + AngularDeg, 360.f);
		const float FrontSteerDeg = KartMovement->GetSteerSmoothed() * 28.f;

		if (WheelMeshFL) { WheelMeshFL->SetRelativeRotation(FRotator(-WheelSpinDeg, FrontSteerDeg, 0.f)); }
		if (WheelMeshFR) { WheelMeshFR->SetRelativeRotation(FRotator(-WheelSpinDeg, FrontSteerDeg, 0.f)); }
		if (WheelMeshRL) { WheelMeshRL->SetRelativeRotation(FRotator(-WheelSpinDeg, 0.f, 0.f)); }
		if (WheelMeshRR) { WheelMeshRR->SetRelativeRotation(FRotator(-WheelSpinDeg, 0.f, 0.f)); }
	}
}

void AKartPawn::UpdateCameraAndAudio(float DeltaSeconds)
{
	if (!KartMovement)
	{
		return;
	}

	if (Camera && CameraBoom)
	{
		const float TargetFOV = CurrentBaseFOV + (KartMovement->IsBoosting() ? BoostFOVKick : 0.f);
		Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaSeconds, 8.f));

		const FRotator TargetBoomRot = bLookingBack ? FRotator(-12.f, 180.f, 0.f) : FRotator(-12.f, 0.f, 0.f);
		CameraBoom->SetRelativeRotation(TargetBoomRot);
	}

	if (EngineAudio && EngineAudio->IsPlaying())
	{
		const float Speed01 = FMath::Clamp(KartMovement->GetSpeed01(), 0.f, 1.4f);
		EngineAudio->SetPitchMultiplier(FMath::Lerp(0.75f, 1.65f, Speed01));
	}
}

void AKartPawn::UpdateVFX()
{
	if (!KartMovement)
	{
		return;
	}

	const float Speed01 = KartMovement->GetSpeed01();
	const int32 DriftTierInt = static_cast<int32>(KartMovement->GetDriftTier());

	if (DriftSparksL && DriftSparksL->IsActive())
	{
		DriftSparksL->SetVariableInt(NiagaraParam_DriftTier, DriftTierInt);
		DriftSparksL->SetVariableFloat(NiagaraParam_Speed01, Speed01);
	}
	if (DriftSparksR && DriftSparksR->IsActive())
	{
		DriftSparksR->SetVariableInt(NiagaraParam_DriftTier, DriftTierInt);
		DriftSparksR->SetVariableFloat(NiagaraParam_Speed01, Speed01);
	}
	if (BoostFlameL && BoostFlameL->IsActive())
	{
		BoostFlameL->SetVariableFloat(NiagaraParam_Speed01, Speed01);
	}
	if (BoostFlameR && BoostFlameR->IsActive())
	{
		BoostFlameR->SetVariableFloat(NiagaraParam_Speed01, Speed01);
	}
	if (ShieldFX && ItemComponent)
	{
		const bool bShield = ItemComponent->IsShieldActive();
		if (bShield && !ShieldFX->IsActive())
		{
			ShieldFX->Activate(true);
		}
		else if (!bShield && ShieldFX->IsActive())
		{
			ShieldFX->Deactivate();
		}
	}
}

void AKartPawn::HandleKartBump(AKartPawn* Other)
{
	if (!Other || BumpCooldown > 0.f || !KartMovement)
	{
		return;
	}
	BumpCooldown = 0.25f;

	const FVector AwayFromMe = (Other->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();

	// Moose Antler Ram knocks back and spins out opponents on contact.
	if (ItemComponent && ItemComponent->IsRamActive())
	{
		FKartHitInfo RamHit;
		RamHit.Type = EKartHitType::Explosion;
		RamHit.Instigator = this;
		RamHit.SourceItem = EKartItemType::MooseAntlerRam;
		RamHit.Impulse = AwayFromMe * 950.f + FVector(0.f, 0.f, 260.f);
		Other->ReceiveKartHit(RamHit);
		return;
	}

	// Standard playful kart-to-kart bump impulse.
	FKartHitInfo Bump;
	Bump.Type = EKartHitType::Knockback;
	Bump.Instigator = this;
	Bump.Impulse = AwayFromMe * 420.f;
	Bump.bBypassShield = true;
	Other->ReceiveKartHit(Bump);

	KartMovement->ApplyKnockback(-AwayFromMe * 320.f);

	if (BumpSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BumpSound, GetActorLocation());
	}
}

void AKartPawn::HandleDriftTierChanged(EKartDriftTier NewTier)
{
	const bool bActive = (NewTier != EKartDriftTier::None);
	if (DriftSparksL)
	{
		DriftSparksL->SetVariableInt(NiagaraParam_DriftTier, static_cast<int32>(NewTier));
		if (bActive && !DriftSparksL->IsActive()) { DriftSparksL->Activate(true); }
		else if (!bActive && DriftSparksL->IsActive()) { DriftSparksL->Deactivate(); }
	}
	if (DriftSparksR)
	{
		DriftSparksR->SetVariableInt(NiagaraParam_DriftTier, static_cast<int32>(NewTier));
		if (bActive && !DriftSparksR->IsActive()) { DriftSparksR->Activate(true); }
		else if (!bActive && DriftSparksR->IsActive()) { DriftSparksR->Deactivate(); }
	}
}

void AKartPawn::HandleBoostStarted(EKartBoostSource Source, float Duration)
{
	const int32 SourceInt = static_cast<int32>(Source);
	if (BoostFlameL)
	{
		BoostFlameL->SetVariableInt(NiagaraParam_BoostSource, SourceInt);
		BoostFlameL->Activate(true);
	}
	if (BoostFlameR)
	{
		BoostFlameR->SetVariableInt(NiagaraParam_BoostSource, SourceInt);
		BoostFlameR->Activate(true);
	}
	if (BoostSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BoostSound, GetActorLocation());
	}
}

void AKartPawn::HandleBoostEnded()
{
	if (BoostFlameL) { BoostFlameL->Deactivate(); }
	if (BoostFlameR) { BoostFlameR->Deactivate(); }
}

void AKartPawn::HandleHopped()
{
	if (HopSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HopSound, GetActorLocation());
	}
}

void AKartPawn::HandleSpinoutStarted()
{
	if (SpinoutFX) { SpinoutFX->Activate(true); }
	if (SpinoutSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SpinoutSound, GetActorLocation());
	}
}

void AKartPawn::HandleSpinoutEnded()
{
	if (SpinoutFX) { SpinoutFX->Deactivate(); }
}

void AKartPawn::HandleWallHit(float ImpactSpeed)
{
	if (BumpSound && ImpactSpeed > 250.f)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BumpSound, GetActorLocation());
	}
}
