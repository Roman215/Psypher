using UnrealBuildTool;

/// <summary>Editor-only code: headless tools that exercise the game without a window. Never shipped.</summary>
public class PsypherEditor : ModuleRules
{
	public PsypherEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Each file keeps its helpers in an anonymous namespace of its own.
		bUseUnity = false;
		PrivateDependencyModuleNames.AddRange(new[] { "ApplicationCore", "AudioMixer", "AudioMixerCore", "Core", "CoreUObject", "Engine", "InputCore", "NonRealtimeAudioRenderer", "Psypher", "PsypherCore", "RenderCore", "RHI", "Slate", "SlateCore", "UnrealEd" });
	}
}
