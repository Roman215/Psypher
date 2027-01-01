using UnrealBuildTool;

public class Psypher : ModuleRules
{
	public Psypher(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "AudioExtensions", "Core", "CoreUObject", "Engine", "InputCore", "PsypherCore", "RenderCore", "RHI" });
		PrivateDependencyModuleNames.AddRange(new[] { "ApplicationCore", "HTTP", "InputDevice", "Projects", "Slate", "SlateCore" });
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			// Windows' HID and device setup functions, for the gamepads XInput does not read.
			PublicSystemLibraries.AddRange(new[] { "hid.lib", "setupapi.lib" });
		}
	}
}
