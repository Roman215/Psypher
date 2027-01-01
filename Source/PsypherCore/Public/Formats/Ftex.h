#pragma once

#include "Formats/Texture.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Psypher
{
	/**
	 * Reads a picture (.ftx): a container of textures, each in its console's own form, the PS3's GTF or the PS4's GNF.
	 * The container's words are little-endian on both consoles: "FTEX", the size of what follows the header, the first
	 * texture's offset, the texture count (16 bits). From 0x20 an entry of 0x30 bytes per texture: its name (32 bytes,
	 * unterminated when full), a word, its size, and when it was built. Then each texture behind a header of its own:
	 * its kind ("gtf" or "FTX0"), its size and the header's size. The textures are found as the game finds them, each
	 * after the last by these headers' sizes; the entries give only their names.
	 */
	PSYPHERCORE_API TResult<std::vector<FTexture>> ReadFtex(std::span<const uint8> Bytes);
}
