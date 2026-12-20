// Copyright KartWorld Studio. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class KartWorldEditorTarget : TargetRules
{
	public KartWorldEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_4;
		ExtraModuleNames.Add("KartWorld");
	}
}
