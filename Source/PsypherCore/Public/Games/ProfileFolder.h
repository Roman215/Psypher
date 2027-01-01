#pragma once

#include "Foundation/Types.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace Psypher
{
	/** The name of the folder beside the program that the player makes to have their own files there. */
	inline constexpr std::string_view PortableName = "Portable";
	/** The SDL version's own settings, beside the saved games. */
	inline constexpr std::string_view ProgramSettingsName = "Program.txt";

	/**
	 * Where the player's own files are kept: in `Portable` beside the program, or a folder Within that, where there is one, or else in the
	 * usual place. The first time, copies of the saved games and settings there come along, all of them or none; what `Portable` holds
	 * already stays. Where they cannot be copied, the usual place goes on being the one, and the next start tries again.
	 */
	PSYPHERCORE_API std::filesystem::path ProfileFolder(const std::filesystem::path& Beside, const std::filesystem::path& Usual,
		const std::filesystem::path& Within = {});

	/** The folder of the player's own files, as it was found. */
	struct FProfile
	{
		std::filesystem::path Folder;
		/** For the log: that an earlier version's files were moved there, or why files stay where they are (empty: neither). */
		std::string Moved, Unmoved;
	};

	/**
	 * ProfileFolder's for a program beside which `Portable` may be. The usual place is in the folder that Romasters' ports share among those
	 * the system keeps programs' files in (Programs), and there in the port's own, or the folder Within that. An earlier version had the port's
	 * own beside the shared one: it is moved, whole or not at all, unless saved games are in the new place already; where it cannot
	 * be, its files are used where they are. The folder a launcher keeps for the game (Launchers, empty: none) goes before all of
	 * these, which are then left alone: it carries the files it knows there itself.
	 */
	PSYPHERCORE_API FProfile FindProfile(const std::filesystem::path& Beside, const std::filesystem::path& Programs,
		const std::filesystem::path& Within = {}, const std::filesystem::path& Launchers = {});
}
