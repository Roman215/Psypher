#pragma once

#include "Foundation/Result.h"

#include <filesystem>
#include <optional>

namespace Psypher
{
	/**
	 * A folder moved on its drive, whole or, told why, not at all: what had moved by then is put back. Where To is there already,
	 * From's files join it; none there is replaced, and one whose name is taken stays in From. A folder with a relative link in it,
	 * which would lead elsewhere from the new place, is not moved.
	 */
	PSYPHERCORE_API std::optional<FError> MoveFolder(const std::filesystem::path& From, const std::filesystem::path& To);
}
