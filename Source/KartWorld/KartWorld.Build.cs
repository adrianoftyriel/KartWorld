// Copyright KartWorld Studio. All Rights Reserved.

using UnrealBuildTool;

public class KartWorld : ModuleRules
{
	public KartWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"Slate",
			"SlateCore",
			"ApplicationCore",
			"RenderCore",
			"Niagara",
			"AIModule",
			"NavigationSystem",
			"GameplayTags",
			"PhysicsCore",
			"DeveloperSettings",
			"OnlineSubsystem",
			"OnlineSubsystemUtils"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
		});

		// Proprietary GDKX / XSX-only dependencies must never leak into Win64/Linux editor or CI header checks.
		// All platform code in this module is wrapped in "#if PLATFORM_XSX" (or the KARTWORLD_PLATFORM_XSX macro below).
		if (Target.Platform.ToString() == "XSX")
		{
			PublicDefinitions.Add("KARTWORLD_PLATFORM_XSX=1");
		}
		else
		{
			PublicDefinitions.Add("KARTWORLD_PLATFORM_XSX=0");
		}
	}
}
