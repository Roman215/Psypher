#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"

#include <map>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** How a scene's speech balloon for one message is laid out. */
	struct FBalloonLayout
	{
		int16 Width = 0;
		/** The lines a balloon is raised by over the one shown just before it. */
		int16 Raise = 0;
		/** Its offset across and down; some values across stand for a placement of their own (1000 to 2000, 3000). */
		int16 Across = 0;
		int16 Down = 0;
	};

	/** The balloons' layouts of a mode's scenes: for each sheet of lines, by its name, one layout per message. */
	struct FBalloonLayouts
	{
		std::map<std::string, std::vector<FBalloonLayout>> Sheets;
	};

	/**
	 * Reads the balloons' layouts (EventMsgInfo.bin, each mode its own), in the console's byte order: the sheets'
	 * count, a word of padding, a table of offsets to their records (pointer-wide: four bytes on the PS3, eight on the
	 * PS4), the records sorted by name. A record: the sheet's name (12 bytes), its message count, a pointer the game
	 * fills, then four 16-bit numbers a message. A table or record that runs past the file makes it an error.
	 */
	PSYPHERCORE_API TResult<FBalloonLayouts> ReadBalloonLayouts(std::span<const uint8> Bytes, EPlatform Platform);
}
