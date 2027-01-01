#pragma once

#include "Foundation/Types.h"

#include <span>

namespace Psypher
{
	/** The cyclic check PNG pictures and zip files keep of their bytes (0xEDB88320), gone on with from another's where one is given. */
	PSYPHERCORE_API uint32 Crc32(std::span<const uint8> Bytes, uint32 Before = 0);
}
