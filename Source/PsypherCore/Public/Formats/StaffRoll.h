#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/**
	 * Reads the staff roll's lines (the `.txt` files of `StaffRoll`) as the game splits them: from the fourth byte (its byte-order
	 * mark is skipped unread), a line ends at a line feed, a carriage return or a zero byte; an empty line is dropped
	 * but for one ended by a carriage return, which becomes a single space; each line is kept to its first 254 bytes.
	 * The game reads each line as a `printf` format, so a file with a `%` in a line is refused.
	 */
	PSYPHERCORE_API TResult<std::vector<std::string>> ReadStaffRollLines(std::span<const uint8> Bytes);
}
