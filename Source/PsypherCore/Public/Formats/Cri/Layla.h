#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Psypher::Cri
{
	/** Whether the bytes are CRILAYLA-packed: how CRI's archives store a file smaller than it is. */
	PSYPHERCORE_API bool IsLaylaPacked(std::span<const uint8> Bytes);

	/**
	 * Unpacks CRILAYLA: the unpacked size, the file's first 256 bytes kept whole after the packed rest, and the packed
	 * rest, read backwards a bit at a time from each byte's high bit and unpacked backwards from the file's end. A 0 bit
	 * is a literal byte; a 1 bit a copy from 3 to 8194 bytes further on, its length 3 plus fields of 2, 3, 5 and 8 bits,
	 * each read only while the one before was all ones, then bytes while they are 255.
	 */
	PSYPHERCORE_API TResult<std::vector<uint8>> UnpackLayla(std::span<const uint8> Packed);
}
