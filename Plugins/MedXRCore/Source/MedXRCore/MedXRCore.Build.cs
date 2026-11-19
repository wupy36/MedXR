using UnrealBuildTool;

// MedXRCore: input abstraction, interaction, snap, haptics, telemetry.
// Rule: no dependency on any other MedXR plugin and no vendor XR SDK. OpenXR is reached only through
// the engine's generic XR function library, so swapping headsets never touches this module.
public class MedXRCore : ModuleRules
{
	public MedXRCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"DeveloperSettings",
			"HeadMountedDisplay",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"XRBase",
			"EnhancedInput",
			"Json",
			"JsonUtilities",
			"UMG",
			"Slate",
			"SlateCore",
		});
	}
}
