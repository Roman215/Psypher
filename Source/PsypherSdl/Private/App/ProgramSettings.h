#pragma once

#include "Simulation/Interface/GameWindow.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace Psypher::Sdl
{
	/** What the program itself remembers of the player's choices; the game's options lie with its saves. */
	struct FProgramSettings
	{
		EWindowMode Mode = EWindowMode::FullScreen;
		/** Of the window in its frame (none yet: empty). */
		FWindowSize Size;
		int32 Display = 0;
		FWindowPace Pace = PaceAsNew();
		/** Where the player has their games, when they have chosen (UTF-8). */
		std::string GamesFolder;

		bool operator==(const FProgramSettings&) const = default;

		/** How often and how fine the window is drawn until the player says: on a phone so that it neither runs hot nor empties its battery. */
		static FWindowPace PaceAsNew();

		/** As a file has them, a line each; what it lacks or says wrongly is as it is without one. */
		static FProgramSettings FromText(std::string_view Text);
		std::string Text() const;

		static FProgramSettings Read(const std::filesystem::path& File);
		/** What cannot be written is told in the log. */
		void Keep(const std::filesystem::path& File) const;
	};
}
