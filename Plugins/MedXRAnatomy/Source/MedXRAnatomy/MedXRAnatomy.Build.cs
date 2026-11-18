using UnrealBuildTool;

// MedXRAnatomy: depends on MedXRCore only.
public class MedXRAnatomy : ModuleRules
{
	public MedXRAnatomy(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"MedXRCore",
		});
	}
}
