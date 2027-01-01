#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <string_view>
#include <vector>

namespace Psypher::PlayStation3
{
	/**
	 * Files of the PS3's own system out of the update its maker gives out (PS3UPDAT.PUP), each by its path on the console
	 * ("dev_flash/vsh/…"), in the paths' order: the update's packages opened one after another until all are found.
	 */
	PSYPHERCORE_API TResult<std::vector<std::vector<uint8>>> ReadSystemUpdate(const IByteSource& Update,
		std::span<const std::string_view> Paths);
}
