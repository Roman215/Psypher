#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher
{
	/** A message sheet's lines as a release's file has them, whatever it is written in: Classic's own (.txt) or the other kind, by the
	 * path. Each line is UTF-8. */
	PSYPHERCORE_API TResult<std::vector<std::string>> ReadSheetLines(EReleaseId Release, std::string_view Path, std::span<const uint8> Bytes);

	/**
	 * Gives the lines the numbers the game asks for them by. The Japanese game as it first came out has fewer than every later one in
	 * three of its sheets, those after a gap numbered lower: each is moved to its later number, the ones it has not got are empty.
	 * Lines numbered as they are asked for already stay as they are.
	 */
	PSYPHERCORE_API void GiveLaterNumbers(EReleaseId Release, std::string_view Path, std::vector<std::string>& Lines);
}
