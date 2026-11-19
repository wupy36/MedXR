using UnrealBuildTool;

// MedXRUI: the Med XR Open Suite design system as CommonUI widgets and MVVM viewmodels.
// Depends on MedXRCore (training subsystem, module definitions) and never on a station plugin:
// stations depend on this module and build their screens from its components.
public class MedXRUI : ModuleRules
{
	public MedXRUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"CommonUI",
			"FieldNotification",
			"ModelViewViewModel",
			"MedXRCore",
		});
	}
}
