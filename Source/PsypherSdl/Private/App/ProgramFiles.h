#pragma once

#include "Games/GamePlay.h"
#include "Games/ProfileFolder.h"

#include <filesystem>

namespace Psypher::Sdl
{
	/** Where the program finds what is the player's, and keeps what is kept for them. */
	struct FProgramFiles
	{
		/** The games, mods and exports beside the program, or the games where -Games= says; the saved games within the profile. */
		FPlayersFolders Folders;
		/** The folder of the player's own files: where -Profile= says, or as FindProfile finds it. On Windows it is the Unreal version's too. */
		FProfile Profile;
		/** Told where the games are as it was started, whatever the player has chosen before. */
		bool bGamesGiven = false;

		std::filesystem::path Settings() const { return Profile.Folder / ProgramSettingsName; }
		std::filesystem::path Picked() const { return Profile.Folder / "PickedFiles.txt"; }
		std::filesystem::path Log() const { return Profile.Folder / "Logs" / "Psypher-SDL.log"; }

		static FProgramFiles Of(int ArgumentCount, const char* const* Arguments);
	};
}
