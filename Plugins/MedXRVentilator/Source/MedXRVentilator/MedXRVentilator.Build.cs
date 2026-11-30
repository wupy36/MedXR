using UnrealBuildTool;

// MedXRVentilator: depends on MedXRCore and MedXRUI (stations depend on the UI, never the other way round).
// The lung model (Public/Sim) is plain C++ with no UObject or rendering includes, so it can be unit-tested and
// reused outside Unreal.
public class MedXRVentilator : ModuleRules
{
	public MedXRVentilator(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"MedXRCore",
			// Public headers (UI/VentScreen*.h) derive from MedXRUI views and viewmodels.
			"MedXRUI",
			"UMG",
			"CommonUI",
			"ModelViewViewModel",
			"FieldNotification",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"CableComponent",
			// Tests: render the screen to a PNG (WidgetRenderer, FlushRenderingCommands, image export).
			"RenderCore",
			"ImageCore",
		});
	}
}
