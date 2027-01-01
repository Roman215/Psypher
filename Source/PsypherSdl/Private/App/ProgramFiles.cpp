#include "App/ProgramFiles.h"

#include "Foundation/PathText.h"
#include "Games/GameLauncher.h"
#include "Games/ProfileFolder.h"
#include "Kit/ProgramFolders.h"

#include <SDL3/SDL_platform_defines.h>
#include <SDL3/SDL_stdinc.h>

#include <optional>
#include <string_view>

namespace Psypher::Sdl
{
	namespace
	{
		std::optional<std::filesystem::path> Given(std::string_view Option, int Count, const char* const* Arguments)
		{
			for (int Index = 1; Index < Count; ++Index)
			{
				if (const std::string_view Argument = Arguments[Index]; Argument.starts_with(Option))
				{
					return TextPath(Argument.substr(Option.size()));
				}
			}
			return std::nullopt;
		}

		/** The folder that a variable of the environment names; empty where none does. Nobody names an Android app any. */
		[[maybe_unused]] std::filesystem::path FolderNamed(const char* Variable)
		{
			const char* const Folder = SDL_getenv(Variable);
			return Folder != nullptr ? TextPath(Folder) : std::filesystem::path();
		}

		/** The player's, where a launcher keeps it, beside the program or in the folder the system has for programs' files. */
		FProfile OwnProfile(const std::filesystem::path& Beside)
		{
#if defined(SDL_PLATFORM_WINDOWS)
			// Within it as the engine has it for the Unreal version.
			return FindProfile(Beside, SdlKit::UserFolder(), "Saved", FolderNamed(LauncherFolderVariable));
#elif defined(SDL_PLATFORM_APPLE)
			return FindProfile(Beside, SdlKit::UserFolder() / "Library" / "Application Support", "", FolderNamed(LauncherFolderVariable));
#elif defined(SDL_PLATFORM_ANDROID)
			// The app has one folder, for all of its own.
			return {Beside / "Saved", {}, {}};
#else
			const std::filesystem::path Data = FolderNamed("XDG_DATA_HOME");
			return FindProfile(Beside, !Data.empty() ? Data : SdlKit::UserFolder() / ".local" / "share", "", FolderNamed(LauncherFolderVariable));
#endif
		}
	}

	FProgramFiles FProgramFiles::Of(int ArgumentCount, const char* const* Arguments)
	{
		const std::filesystem::path Beside = SdlKit::ProgramFolder();
		FProgramFiles Files;
		const std::optional<std::filesystem::path> Profile = Given("-Profile=", ArgumentCount, Arguments);
		Files.Profile = Profile ? FProfile{*Profile, {}, {}} : OwnProfile(Beside);
		const std::optional<std::filesystem::path> Games = Given("-Games=", ArgumentCount, Arguments);
		Files.Folders.Games = Games.value_or(Beside / "Games");
		Files.bGamesGiven = Games.has_value();
		Files.Folders.Mods = Beside / "Mods";
		Files.Folders.Exports = Beside / "Exports";
		Files.Folders.Saves = Files.Profile.Folder / "SaveGames";
		return Files;
	}
}
