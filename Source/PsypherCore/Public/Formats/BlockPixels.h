#pragma once

#include "Formats/Texture.h"

#include <span>
#include <vector>

namespace Psypher
{
	/** A texture's first level as plain pixels, in rows from the top left: red, green, blue and alpha, a byte each. */
	PSYPHERCORE_API std::vector<uint8> PlainPixels(const FTexture& Texture);
	/** Whether one of a format's elements has no pixel that is not opaque. */
	PSYPHERCORE_API bool IsElementOpaque(ETextureFormat Format, std::span<const uint8> Element);
}
