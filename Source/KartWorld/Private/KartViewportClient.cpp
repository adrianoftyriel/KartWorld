// Copyright KartWorld Studio. All Rights Reserved.

#include "KartViewportClient.h"
#include "KartHUDWidget.h"
#include "KartPawn.h"
#include "KartPlayerController.h"
#include "KartWorld.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace KartViewportCVarHelper
{
	static void SetCVarInt(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			// ECVF_SetByCode (0x09000000) overrides XSXDeviceProfiles.ini (ECVF_SetByDeviceProfile) & SystemSettingsIni.
			CVar->Set(Value, ECVF_SetByCode);
		}
	}

	static void SetCVarFloat(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			// ECVF_SetByCode (0x09000000) overrides XSXDeviceProfiles.ini (ECVF_SetByDeviceProfile) & SystemSettingsIni.
			CVar->Set(Value, ECVF_SetByCode);
		}
	}
}

UKartViewportClient::UKartViewportClient(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

int32 UKartViewportClient::ResolveActivePlayerCount() const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		return FMath::Clamp(GI->GetLocalPlayers().Num(), 1, 4);
	}
	if (GEngine && GetWorld())
	{
		return FMath::Clamp(GEngine->GetNumGamePlayers(GetWorld()), 1, 4);
	}
	return 1;
}

EKartSplitScreenMode UKartViewportClient::PlayerCountToMode(int32 NumPlayers)
{
	switch (FMath::Clamp(NumPlayers, 1, 4))
	{
	case 1:  return EKartSplitScreenMode::Single;
	case 2:  return EKartSplitScreenMode::TwoPlayerHorizontal;
	case 3:  return EKartSplitScreenMode::ThreePlayerFavorTop;
	default: return EKartSplitScreenMode::FourPlayerGrid;
	}
}

EKartSplitScreenMode UKartViewportClient::GetCurrentSplitScreenMode() const
{
	return PlayerCountToMode(ResolveActivePlayerCount());
}

void UKartViewportClient::UpdateActiveSplitscreenType()
{
	if (bDisableSplitScreenOverride)
	{
		ActiveSplitscreenType = ESplitScreenType::None;
		return;
	}

	const int32 NumPlayers = ResolveActivePlayerCount();
	switch (NumPlayers)
	{
	case 1:
		ActiveSplitscreenType = ESplitScreenType::None;
		break;
	case 2:
		ActiveSplitscreenType = ESplitScreenType::TwoPlayer_Horizontal;
		break;
	case 3:
		ActiveSplitscreenType = ESplitScreenType::ThreePlayer_FavorTop;
		break;
	default:
		ActiveSplitscreenType = ESplitScreenType::FourPlayer_Grid;
		break;
	}
}

void UKartViewportClient::LayoutPlayers()
{
	Super::LayoutPlayers();

	const int32 NumPlayers = ResolveActivePlayerCount();
	if (NumPlayers != LastAppliedPlayerCount)
	{
		LastAppliedPlayerCount = NumPlayers;
		ApplySplitScreenCVars(NumPlayers);
		NotifySplitScreenLayoutChanged(PlayerCountToMode(NumPlayers), NumPlayers);
	}
}

void UKartViewportClient::RefreshSplitScreenNotifications()
{
	const int32 NumPlayers = ResolveActivePlayerCount();
	if (NumPlayers != LastAppliedPlayerCount)
	{
		LastAppliedPlayerCount = NumPlayers;
		ApplySplitScreenCVars(NumPlayers);
	}
	NotifySplitScreenLayoutChanged(PlayerCountToMode(NumPlayers), NumPlayers);
}

void UKartViewportClient::ApplySplitScreenCVars(int32 NumPlayers)
{
	const int32 ClampedPlayers = FMath::Clamp(NumPlayers, 1, 4);

	// Common baseline across all split-screen counts (TSR + Dynamic Resolution targeting 15.5ms GPU budget,
	// baked lightmaps + CSM stylized toon lighting, no Lumen/VSM).
	KartViewportCVarHelper::SetCVarInt(TEXT("r.AntiAliasingMethod"), 4);
	KartViewportCVarHelper::SetCVarInt(TEXT("r.DynamicRes.OperationMode"), 2);
	KartViewportCVarHelper::SetCVarFloat(TEXT("r.DynamicRes.FrameTimeBudget"), 15.5f);
	KartViewportCVarHelper::SetCVarInt(TEXT("r.DynamicGlobalIlluminationMethod"), 0);
	KartViewportCVarHelper::SetCVarInt(TEXT("r.Shadow.Virtual.Enable"), 0);

	if (ClampedPlayers == 1)
	{
		// 1P (4K UHD)
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.DynamicRes.MinScreenPercentage"), 65.0f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.DynamicRes.MaxScreenPercentage"), 100.0f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.ReflectionMethod"), 2);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.SSR.Quality"), 2);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.Shadow.CSM.MaxCascades"), 3);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.Shadow.MaxResolution"), 2048);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.Shadow.DistanceScale"), 1.0f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.Shadow.RadiusThreshold"), 0.03f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.AmbientOcclusionLevels"), 2);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.VolumetricFog"), 1);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.ViewDistanceScale"), 1.0f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.StaticMeshLODDistanceScale"), 1.0f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.SkeletalMeshLODBias"), 0);
		KartViewportCVarHelper::SetCVarFloat(TEXT("foliage.LODDistanceScale"), 1.0f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("foliage.CullDistanceScale"), 1.0f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.ParticleLightQuality"), 1);
		KartViewportCVarHelper::SetCVarInt(TEXT("fx.MaxCPUParticlesPerEmitter"), 500);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.MinScreenRadiusForLights"), 0.02f);
	}
	else if (ClampedPlayers == 2)
	{
		// 2P Horizontal Split-Screen
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.DynamicRes.MinScreenPercentage"), 55.0f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.DynamicRes.MaxScreenPercentage"), 85.0f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.ReflectionMethod"), 2);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.SSR.Quality"), 1);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.Shadow.CSM.MaxCascades"), 2);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.Shadow.MaxResolution"), 1024);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.Shadow.DistanceScale"), 0.8f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.Shadow.RadiusThreshold"), 0.04f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.AmbientOcclusionLevels"), 1);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.VolumetricFog"), 0);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.ViewDistanceScale"), 0.8f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.StaticMeshLODDistanceScale"), 1.25f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.SkeletalMeshLODBias"), 0);
		KartViewportCVarHelper::SetCVarFloat(TEXT("foliage.LODDistanceScale"), 0.8f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("foliage.CullDistanceScale"), 0.75f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.ParticleLightQuality"), 0);
		KartViewportCVarHelper::SetCVarInt(TEXT("fx.MaxCPUParticlesPerEmitter"), 300);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.MinScreenRadiusForLights"), 0.03f);
	}
	else
	{
		// 3P FavorTop / 4P 2x2 Grid Split-Screen
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.DynamicRes.MinScreenPercentage"), 50.0f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.DynamicRes.MaxScreenPercentage"), 75.0f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.ReflectionMethod"), 0);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.SSR.Quality"), 0);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.Shadow.CSM.MaxCascades"), 2);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.Shadow.MaxResolution"), 1024);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.Shadow.DistanceScale"), 0.65f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.Shadow.RadiusThreshold"), 0.05f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.AmbientOcclusionLevels"), 0);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.VolumetricFog"), 0);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.ViewDistanceScale"), 0.55f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.StaticMeshLODDistanceScale"), 1.5f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.SkeletalMeshLODBias"), 1);
		KartViewportCVarHelper::SetCVarFloat(TEXT("foliage.LODDistanceScale"), 0.6f);
		KartViewportCVarHelper::SetCVarFloat(TEXT("foliage.CullDistanceScale"), 0.55f);
		KartViewportCVarHelper::SetCVarInt(TEXT("r.ParticleLightQuality"), 0);
		KartViewportCVarHelper::SetCVarInt(TEXT("fx.MaxCPUParticlesPerEmitter"), 200);
		KartViewportCVarHelper::SetCVarFloat(TEXT("r.MinScreenRadiusForLights"), 0.05f);
	}

	UE_LOG(LogKartPlatform, Log, TEXT("KartViewportClient: Applied %dP split-screen performance CVar budget."), ClampedPlayers);
}

void UKartViewportClient::NotifySplitScreenLayoutChanged(EKartSplitScreenMode Mode, int32 NumPlayers)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AKartPawn> It(World); It; ++It)
	{
		if (AKartPawn* Pawn = *It)
		{
			Pawn->ApplySplitScreenLayout(Mode);
		}
	}

	if (const UGameInstance* GI = GetGameInstance())
	{
		const TArray<ULocalPlayer*>& Players = GI->GetLocalPlayers();
		for (int32 Index = 0; Index < Players.Num(); ++Index)
		{
			if (const ULocalPlayer* LP = Players[Index])
			{
				if (AKartPlayerController* PC = Cast<AKartPlayerController>(LP->GetPlayerController(World)))
				{
					if (UKartHUDWidget* HUD = PC->GetHUDWidget())
					{
						HUD->SetSplitScreenLayout(Mode, NumPlayers, Index);
					}
				}
			}
		}
	}
}

void UKartViewportClient::PostRender(UCanvas* Canvas)
{
	Super::PostRender(Canvas);

	if (!Canvas || ActiveSplitscreenType == ESplitScreenType::None)
	{
		return;
	}

	const float Width = Canvas->ClipX;
	const float Height = Canvas->ClipY;
	if (Width <= 0.f || Height <= 0.f)
	{
		return;
	}

	const float Thickness = FMath::Max(1.0f, DividerThicknessPx);
	const float HalfThickness = Thickness * 0.5f;
	const FLinearColor DividerColor = FLinearColor::FromSRGBColor(FColor(0x0D, 0x11, 0x17, 0xFF));

	auto DrawBar = [Canvas, &DividerColor](float X, float Y, float BarW, float BarH)
	{
		FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(BarW, BarH), DividerColor);
		Tile.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Tile);
	};

	switch (ActiveSplitscreenType)
	{
	case ESplitScreenType::TwoPlayer_Horizontal:
		DrawBar(0.f, Height * 0.5f - HalfThickness, Width, Thickness);
		break;

	case ESplitScreenType::ThreePlayer_FavorTop:
		// Full horizontal divider + lower-half vertical divider between P2 (BL) and P3 (BR).
		DrawBar(0.f, Height * 0.5f - HalfThickness, Width, Thickness);
		DrawBar(Width * 0.5f - HalfThickness, Height * 0.5f, Thickness, Height * 0.5f);
		break;

	case ESplitScreenType::FourPlayer_Grid:
		// Full 2x2 cross divider.
		DrawBar(0.f, Height * 0.5f - HalfThickness, Width, Thickness);
		DrawBar(Width * 0.5f - HalfThickness, 0.f, Thickness, Height);
		break;

	default:
		break;
	}
}
