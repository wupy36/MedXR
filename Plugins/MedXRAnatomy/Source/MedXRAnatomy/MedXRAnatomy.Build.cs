using UnrealBuildTool;

// MedXRAnatomy: depends on MedXRCore, and on MedXRUI for its guide panel (stations depend on the UI, never the reverse).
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
			"MedXRUI",
			"UMG",
			"CommonUI",
			"ModelViewViewModel",
			"FieldNotification",
		});
	}
}
