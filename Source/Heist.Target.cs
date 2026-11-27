using UnrealBuildTool;
using System.Collections.Generic;

public class HeistTarget : TargetRules
{
	public HeistTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Heist");
	}
}
