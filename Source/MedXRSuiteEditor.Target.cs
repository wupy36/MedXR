using UnrealBuildTool;

public class MedXRSuiteEditorTarget : TargetRules
{
	public MedXRSuiteEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MedXRSuite");
	}
}
