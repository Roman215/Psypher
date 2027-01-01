#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"

#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** A message sheet: the game's messages of one kind, found by their numbers. Each message is UTF-8. */
	struct FMessageSheet
	{
		std::vector<std::string> Messages;
	};

	/**
	 * Reads a message sheet (.fms). Little-endian on both consoles: "FMSB", the size of what follows the header, the
	 * header's size (0x20), two zero words, the message count, the encoding (3: strings of bytes). Then a table of one
	 * pointer per message, which the game fills as it loads the file: four bytes wide on the PS3, eight on the PS4, so
	 * the platform the file came from is needed to find where the strings start. The strings follow in order, each
	 * ended by a zero byte.
	 */
	PSYPHERCORE_API TResult<FMessageSheet> ReadMessageSheet(std::span<const uint8> Bytes, EPlatform Platform);

	/**
	 * Reads a Classic mode's message sheet (.txt: a scene's lines, the interface's words), the same bytes on both
	 * consoles: a 0x40-byte header holding the message count at 0x10, then the strings in order, each ended by a zero
	 * byte. Its strings are kept as stored: UTF-8, as the mode's lettering decodes them.
	 */
	PSYPHERCORE_API TResult<FMessageSheet> ReadClassicMessageSheet(std::span<const uint8> Bytes);
}
