using UnrealBuildTool;

// MedXRVentilator: depends on MedXRCore only. The lung model (Public/Sim) is plain C++ with no UObject or
// rendering includes, so it can be unit-tested and reused outside Unreal.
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
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"UMG",
			"CableComponent",
		});
	}
}
