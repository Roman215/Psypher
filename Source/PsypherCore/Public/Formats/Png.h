#pragma once

#include "Formats/Texture.h"
#include "Foundation/Result.h"

#include <span>
#include <vector>

namespace Psypher
{
	/** A PNG picture of any kind but an interlaced one: greys, colours or a palette, with their transparency or without. A channel
	 * of sixteen bits keeps its upper eight. */
	PSYPHERCORE_API TResult<FTexture> ReadPng(std::span<const uint8> File);

	/** Plain pixels (red, green, blue and alpha, a byte each, in rows from the top left) as a PNG picture. */
	PSYPHERCORE_API std::vector<uint8> WritePng(uint32 Width, uint32 Height, std::span<const uint8> Pixels);
}
