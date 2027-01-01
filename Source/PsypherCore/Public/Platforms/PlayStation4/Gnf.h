#pragma once

#include "Formats/Texture.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>

namespace Psypher::PlayStation4
{
	/**
	 * Reads a GNF texture, the PS4's form of a picture's texture, little-endian: "GNF ", the size of the header after
	 * these eight bytes, a version (2), the texture count (one), the data's alignment, the file's size, then the GPU's
	 * own description of the texture (its T#, eight words), the data after the header. The game's pictures are plain 2D
	 * BC3 textures in the GPU's thin 1D layout, each mipmap level laid out after the last; read here into rows of blocks.
	 */
	PSYPHERCORE_API TResult<FTexture> ReadGnf(std::span<const uint8> Gnf);
}
