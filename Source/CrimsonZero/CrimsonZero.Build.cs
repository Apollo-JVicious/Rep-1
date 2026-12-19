using UnrealBuildTool;

public class CrimsonZero : ModuleRules
{
	public CrimsonZero(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"Slate",
			"SlateCore",
			"UMG",
			"AudioMixer",
			"Niagara",
			"CrimsonZeroCore",
			"HairPhysics",
			"AdaptiveMusic",
			"DitherOcclusion"
		});
	}
}
