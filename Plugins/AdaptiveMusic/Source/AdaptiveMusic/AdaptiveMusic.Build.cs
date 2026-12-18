using UnrealBuildTool;

public class AdaptiveMusic : ModuleRules
{
	public AdaptiveMusic(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AudioMixer",
			"AudioExtensions",
			"MetasoundEngine",
			"Json",
			"JsonUtilities"
		});
	}
}
