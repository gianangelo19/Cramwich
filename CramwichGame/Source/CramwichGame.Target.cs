using UnrealBuildTool;

public class CramwichGameTarget : TargetRules
{
	public CramwichGameTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CramwichGame");
	}
}
