using UnrealBuildTool;

// Thin game module: hub level, game mode and station selection only.
// All reusable systems live in Plugins/MedXR*.
public class MedXRSuite : ModuleRules
{
	public MedXRSuite(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "MedXRCore", "MedXRUI", "UMG", "CommonUI", "CommonInput", "InputCore", "HeadMountedDisplay" });
	}
}
