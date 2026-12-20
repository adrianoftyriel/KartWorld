// Copyright KartWorld Studio. All Rights Reserved.

#include "KartWorld.h"
#include "Misc/Paths.h"
#include "ShaderCore.h"

DEFINE_LOG_CATEGORY(LogKartWorld);
DEFINE_LOG_CATEGORY(LogKartPhysics);
DEFINE_LOG_CATEGORY(LogKartItems);
DEFINE_LOG_CATEGORY(LogKartPlatform);

class FKartWorldModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();

		// Register /Project/KartWorld virtual shader directory so Custom HLSL nodes
		// (Shaders/KartWorld/KartWorld_*.ush) resolve cleanly in UE 5.4+.
		const FString VirtualShaderPath(TEXT("/Project/KartWorld"));
		const FString PhysicalShaderDir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders/KartWorld"));
		if (FPaths::DirectoryExists(PhysicalShaderDir) && !AllShaderSourceDirectoryMappings().Contains(VirtualShaderPath))
		{
			AddShaderSourceDirectoryMapping(VirtualShaderPath, PhysicalShaderDir);
		}
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FKartWorldModule, KartWorld, "KartWorld");
