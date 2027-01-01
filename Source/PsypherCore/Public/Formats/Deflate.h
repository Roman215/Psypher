#pragma once

#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Psypher
{
	/** Bytes packed with Deflate (RFC 1951) in zlib's wrapping (RFC 1950), as a PNG picture keeps its own. */
	PSYPHERCORE_API std::vector<uint8> DeflateZlib(std::span<const uint8> Bytes);
}
