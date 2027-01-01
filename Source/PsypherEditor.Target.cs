using UnrealBuildTool;

public class PsypherEditorTarget : TargetRules
{
	public PsypherEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.AddRange(new[] { "Psypher", "PsypherEditor" });
	}
}
