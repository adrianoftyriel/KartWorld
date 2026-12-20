// Copyright KartWorld Studio. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

/// <summary>
/// Game target. Used for Win64 (dev/test) and Xbox Series X (XSX / GDKX) packaged builds.
/// </summary>
public class KartWorldTarget : TargetRules
{
	public KartWorldTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_4;
		ExtraModuleNames.Add("KartWorld");
	}
}
