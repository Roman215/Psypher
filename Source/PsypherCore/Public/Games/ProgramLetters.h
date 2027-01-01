#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"
#include "Text/GameTables.h"

#include <span>

namespace Psypher
{
	/**
	 * The letters a PS4 release draws with, read from its program ("eboot.bin"): its fonts' glyph tables, known by their grids and by
	 * what they hold, and Classic's inline icons, known by the first of them, the same in every release.
	 */
	PSYPHERCORE_API TResult<FLettering> ReadProgramLetters(std::span<const uint8> File, EReleaseId Release);

	/** Whether cross takes in a PS4 release's menus and circle cancels: its program says so as it starts, beside its language. */
	PSYPHERCORE_API bool ProgramTakesByCross(std::span<const uint8> File);
}
