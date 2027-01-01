#include "Play/PlayersProfile.h"

#include "Games/GameLauncher.h"
#include "Games/ProfileFolder.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformProperties.h"
#include "Misc/CommandLine.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PsypherLog.h"

#ifdef UE_SAVED_DIR_OVERRIDE
#include "Windows/WindowsHWrapper.h"
#endif

#include <filesystem>

namespace
{
	// The engine's name for it, within the folder it is told of.
	constexpr const char* WithinOwn = "Saved";

	FString FullPath(const std::filesystem::path& Folder) { return FPaths::ConvertRelativePathToFull(FString(Folder.c_str())); }

	FString FindPlayersProfile()
	{
		if (!FPlatformProperties::RequiresCookedData()) { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()); }
		// A package has the program in Psypher/Binaries/Win64. The engine's own word for its folder is not to be had yet as this is first asked.
		const std::filesystem::path Beside(*FPaths::ConvertRelativePathToFull(FString(FPlatformProcess::BaseDir()) / TEXT("../../..")));
#ifdef UE_SAVED_DIR_OVERRIDE
		// Where the engine is told of another folder, the user's is left alone.
		FString Given;
		if (!FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Given))
		{
			const FString Launchers = FPlatformMisc::GetEnvironmentVariable(ANSI_TO_TCHAR(Psypher::LauncherFolderVariable));
			const Psypher::FProfile Found = Psypher::FindProfile(Beside, FPlatformProcess::UserSettingsDir(), WithinOwn, *Launchers);
			if (!Found.Unmoved.empty()) { UE_LOG(LogPsypher, Warning, TEXT("%s"), UTF8_TO_TCHAR(Found.Unmoved.c_str())); }
			if (!Found.Moved.empty()) { UE_LOG(LogPsypher, Display, TEXT("%s"), UTF8_TO_TCHAR(Found.Moved.c_str())); }
			return FullPath(Found.Folder);
		}
#endif
		return FullPath(Psypher::ProfileFolder(Beside, *FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), WithinOwn));
	}

#ifdef UE_SAVED_DIR_OVERRIDE
	/** The engine keeps its logs, crash reports and caches in the player's folder too, wherever that is. */
	void TellTheEngine()
	{
		const FString Line = FCommandLine::RemoveExeName(::GetCommandLineW());
		FString Given;
		if (FParse::Value(*Line, TEXT("UserDir="), Given)) { return; }
		// It has not taken its command line yet, and will set the same again.
		FCommandLine::Set(*Line);
		const FString Folder = FPaths::GetPath(PlayersProfile());
		// It looks there for a folder once, the first time it is asked, and goes by that from then on.
		FCommandLine::Set(*FString::Printf(TEXT("%s -UserDir=\"%s\""), *Line, *Folder));
		(void)FPaths::ProjectUserDir();
		FCommandLine::Set(*Line);
	}

	// Before it has asked for any folder of its own or opened a file.
	FDelayedAutoRegisterHelper BeforeAnyFile(EDelayedRegisterRunPhase::StartOfEnginePreInit, [] { TellTheEngine(); });
#endif
}

const FString& PlayersProfile()
{
	static const FString Profile = FindPlayersProfile();
	return Profile;
}
