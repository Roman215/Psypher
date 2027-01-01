using UnrealBuildTool;

public class PsypherTarget : TargetRules
{
	public PsypherTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("Psypher");

		if (Target.Configuration == UnrealTargetConfiguration.Shipping)
		{
			// The player's builds keep their log, so a report can tell what happened.
			BuildEnvironment = TargetBuildEnvironment.Unique;
			bUseLoggingInShipping = true;
			// A single-player game without navigation: neither the engine's server code nor its navigation meshes.
			bWithServerCode = false;
			bCompileRecast = false;
			if (Target.Platform == UnrealTargetPlatform.Win64)
			{
				// Where ProfileFolder.cpp has the player's files; PlayersProfile.cpp tells the engine of a Portable folder's.
				GlobalDefinitions.Add("UE_SAVED_DIR_OVERRIDE=Romasters/Psypher");
			}
		}
	}
}
