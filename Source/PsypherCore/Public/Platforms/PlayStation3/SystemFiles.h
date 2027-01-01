#pragma once

#include "Foundation/Types.h"

#include <filesystem>
#include <optional>
#include <vector>

namespace Psypher::PlayStation3
{
	/** The files of the PS3's own system that its notices are made of: its resources, and its typeface's two files. */
	struct FSystemFiles
	{
		std::vector<uint8> Resource, Letters, MoreLetters;
	};

	/**
	 * Found under a folder, at any depth: as files (a console's `dev_flash`, as emulators keep it), or in the system's
	 * update (a .PUP, or a game's disc image, which brings one), which takes some seconds. None when the player has put neither there.
	 */
	PSYPHERCORE_API std::optional<FSystemFiles> FindSystemFiles(const std::filesystem::path& Folder);
}
