// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogKartWorld, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogKartPhysics, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogKartItems, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogKartPlatform, Log, All);

/** Collision channels used by KartWorld. Must match DefaultEngine.ini [/Script/Engine.CollisionProfile]. */
#define KART_TRACE_GROUND ECC_GameTraceChannel1
#define KART_CHANNEL_KART ECC_GameTraceChannel2
#define KART_CHANNEL_ITEM ECC_GameTraceChannel3
