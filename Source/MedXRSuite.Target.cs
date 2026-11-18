using UnrealBuildTool;

public class MedXRSuiteTarget : TargetRules
{
	public MedXRSuiteTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MedXRSuite");
	}
}
