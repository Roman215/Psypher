#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <string_view>
#include <vector>

namespace Psypher
{
	/** What is kept in a file under a name and a version, with a seal that tells a broken one. */
	PSYPHERCORE_API std::vector<uint8> SealBytes(std::string_view Name, uint32 Version, std::span<const uint8> Body);
	/** What lies under the seal; or why it is not to be read: none of the name's, of another version, or broken. */
	PSYPHERCORE_API TResult<std::span<const uint8>> OpenSealedBytes(std::string_view Name, uint32 Version, std::span<const uint8> Bytes);
}
