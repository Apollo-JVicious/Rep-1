using UnrealBuildTool;
using System.Collections.Generic;

public class CrimsonZeroTarget : TargetRules
{
	public CrimsonZeroTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CrimsonZero");
	}
}
