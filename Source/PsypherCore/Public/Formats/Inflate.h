#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <optional>
#include <span>
#include <vector>

namespace Psypher
{
	/** Data compressed with Deflate (RFC 1951), unpacked into Into, which it must fill exactly. Why not, when it does not. */
	PSYPHERCORE_API std::optional<FError> Inflate(std::span<const uint8> Deflated, std::span<uint8> Into);

	/** The same in zlib's wrapping (RFC 1950): its two-byte header first, the unpacked bytes' Adler-32 after. */
	PSYPHERCORE_API std::optional<FError> InflateZlib(std::span<const uint8> Stream, std::span<uint8> Into);

	/** That of a stream that does not say how much it holds: the bytes, at the most as many as are allowed. */
	PSYPHERCORE_API TResult<std::vector<uint8>> InflateZlib(std::span<const uint8> Stream, std::size_t AtMost);
}
