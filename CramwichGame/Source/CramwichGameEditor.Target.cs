using UnrealBuildTool;

public class CramwichGameEditorTarget : TargetRules
{
	public CramwichGameEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CramwichGame");
	}
}
