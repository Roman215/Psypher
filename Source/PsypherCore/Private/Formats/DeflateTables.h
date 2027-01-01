#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>

/** What Deflate (RFC 1951) fixes for whoever packs and whoever unpacks. */
namespace Psypher::DeflateTables
{
	inline constexpr int32 EndOfBlock = 256;
	inline constexpr int32 FirstLength = 257;
	/** The codes of the lengths a copy may have and of how far back it may reach: each the least it stands for, and the bits added to it. */
	inline constexpr std::array<uint16, 29> LengthBase{3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131,
		163, 195, 227, 258};
	inline constexpr std::array<uint8, 29> LengthExtra{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
	inline constexpr std::array<uint16, 30> DistanceBase{1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537,
		2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
	inline constexpr std::array<uint8, 30> DistanceExtra{0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12,
		13, 13};
	/** The order a dynamic block lists the code lengths of its code lengths. */
	inline constexpr std::array<uint8, 19> LengthOrder{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

	/** A code's bits as they are written, the last first. */
	constexpr uint32 Reverse(uint32 Code, int32 Length)
	{
		uint32 Reversed = 0;
		for (int32 Bit = 0; Bit < Length; ++Bit)
		{
			Reversed = Reversed << 1 | (Code >> Bit & 1);
		}
		return Reversed;
	}

	/** The sum zlib's wrapping (RFC 1950) ends with. */
	uint32 Adler32(std::span<const uint8> Bytes);
}
