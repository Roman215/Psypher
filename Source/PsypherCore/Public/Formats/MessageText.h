#pragma once

#include "Foundation/Result.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher
{
	/** Messages as a text file to edit: each under a line of its own that holds its number in square brackets, [12], an empty line
	 * between two. */
	PSYPHERCORE_API std::string WriteMessageText(std::span<const std::string> Messages);

	/** Those of such a file put in the place of the same numbers'; what it leaves out stays. Lines before the first number are
	 * remarks. Why not, where a number is none of theirs: nothing is changed then. */
	PSYPHERCORE_API std::optional<FError> ReadMessageText(std::string_view Text, std::vector<std::string>& Messages);
}
