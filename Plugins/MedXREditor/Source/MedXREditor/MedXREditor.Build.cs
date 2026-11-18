using UnrealBuildTool;

public class MedXREditor : ModuleRules
{
	public MedXREditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"UnrealEd",
			"Slate",
			"SlateCore",
			"ToolMenus",
			"DesktopPlatform",
			"PythonScriptPlugin",
			"MedXRAnatomy",
		});
	}
}
