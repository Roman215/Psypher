#pragma once

#include "Formats/Texture.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>

namespace Psypher::PlayStation3
{
	/**
	 * Reads a GTF texture, the PS3's form of a picture's texture: the RSX's own description of it and its data,
	 * big-endian. A version (2.1.1), the data's size and the texture count (one), the texture's id, offset and size, then
	 * the description: its format, mipmap count, dimension, cube map flag, channel remap, width, height, depth, location,
	 * pitch and offset. The game's pictures are plain 2D textures, their levels one after another: DXT textures in rows
	 * of 4 x 4 blocks, and one uncompressed texture (A8R8G8B8) in the RSX's swizzled order, read here into rows.
	 */
	PSYPHERCORE_API TResult<FTexture> ReadGtf(std::span<const uint8> Gtf);
}
