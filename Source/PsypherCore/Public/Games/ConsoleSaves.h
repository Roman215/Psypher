#pragma once

#include "Games/GameSaves.h"

#include <array>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace Psypher
{
	/** The saved games of one of the consoles' releases, read from what the original wrote: it keeps the games of both its modes,
	 * and what has been done in any of them, in a single file. */
	struct FConsoleSave
	{
		static constexpr std::size_t Size = 0x11A400;

		/** The games in their places (none: nothing lies there, or no whole game). */
		std::array<std::unique_ptr<FGameSave>, ISavePlaces::OfOriginal> Refined;
		std::array<std::unique_ptr<Simulation::FClassicSave>, FClassicSaves::OfOriginal> Classic;
		FGamesRecord Record;

		/** The save data in a file's bytes, or why they are none. */
		PSYPHERCORE_API static TResult<FConsoleSave> Read(std::span<const uint8> Bytes);
	};

	/** The consoles' save data in a folder and in those within it, told by what they hold rather than by their names. */
	struct FConsoleSaveSearch
	{
		std::vector<FConsoleSave> Found;
		/** By its name one is there that cannot be read: as a console gives it away, it is encrypted. */
		bool bLocked = false;
	};
	PSYPHERCORE_API FConsoleSaveSearch FindConsoleSaves(const std::filesystem::path& Folder);
	/** The same among files the player has picked. */
	PSYPHERCORE_API FConsoleSaveSearch FindConsoleSaves(std::span<const FGivenFile> Picked);
}
