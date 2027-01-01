#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace Psypher
{
	/** A path as text (UTF-8), for a message or to compare, whatever its names are written in: the library's own way ends the
	 * program on a name the system's code page lacks. */
	PSYPHERCORE_API std::string PathText(const std::filesystem::path& Path);
	/** The path a text (UTF-8) writes. */
	PSYPHERCORE_API std::filesystem::path TextPath(std::string_view Text);
	/** The name a path ends with, as text. */
	PSYPHERCORE_API std::string NameText(const std::filesystem::path& Path);
}
