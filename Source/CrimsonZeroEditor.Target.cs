using UnrealBuildTool;
using System.Collections.Generic;

public class CrimsonZeroEditorTarget : TargetRules
{
	public CrimsonZeroEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CrimsonZero");
	}
}
