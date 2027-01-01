#pragma once

#include "Formats/SpriteAnimation.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>

namespace Psypher
{
	/**
	 * Reads an animation file (.mbs): a 0x120-byte header, then its tables, each found by an 8-byte offset in the header
	 * and counted by a field of it. The PS3's files are big-endian, their offsets 32 bits in the slots' first half; the
	 * PS4's little-endian, 64 bits; a header flag says which. A part's flags, blend and texture and a transform's colour
	 * are bytes in both. A table that runs past the file, an index past the table it names, or records in the two
	 * tables no file of the game uses, make the file an error.
	 */
	PSYPHERCORE_API TResult<FSpriteAnimationSet> ReadFmbs(std::span<const uint8> Bytes);
}
