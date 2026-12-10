using UnrealBuildTool;

public class CramwichGame : ModuleRules
{
	public CramwichGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "UMG"
		});
		// the reviewer feature: Gemini over HTTP, JSON, the system file picker, and Google sign-in (a loopback socket)
		PrivateDependencyModuleNames.AddRange(new string[] { "HTTP", "Json", "ApplicationCore", "Sockets" });
		if (Target.Platform == UnrealTargetPlatform.Mac)
		{
			PublicFrameworks.Add("AppKit");
			PublicFrameworks.Add("UniformTypeIdentifiers");
		}
		else if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.Add("comdlg32.lib");
		}
	}
}
