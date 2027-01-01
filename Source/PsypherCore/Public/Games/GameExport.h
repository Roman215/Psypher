#pragma once

#include "Foundation/Result.h"
#include "Games/GameLibrary.h"
#include "Simulation/Interface/GameMods.h"

#include <cstddef>
#include <filesystem>
#include <functional>

namespace Psypher
{
	/** Asked before each of the game's files, by how many are begun of how many: it goes on as long as the answer is true. Several
	 * threads ask, one at a time. */
	using FExportGoesOn = std::function<bool(std::size_t Done, std::size_t All)>;

	/** How many files were written, and how many of the game's had theirs there already, which stayed as they are. */
	struct FExported
	{
		std::size_t Written = 0, Kept = 0;
	};

	/**
	 * Writes them into a folder as a mod has them (FModFiles): under the release's folder by the game's own paths, what another
	 * language has its own of under that language's within it. Both modes', an update's files in the place of those before it. The
	 * files as they are have a folder "Files" to themselves: what is made of one lies in a folder that is called as it is.
	 */
	PSYPHERCORE_API TResult<FExported> ExportGame(const FFoundRelease& Release, EExport What, const std::filesystem::path& Folder,
		const FExportGoesOn& GoesOn);
}
