#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>
#include <string>

namespace Psypher
{
	/** SHA-1 (FIPS 180-4), used to recognize known game files, not for security. */
	class FSha1
	{
	public:
		using FDigest = std::array<uint8, 20>;

		PSYPHERCORE_API FSha1();

		PSYPHERCORE_API void Update(std::span<const uint8> Bytes);
		PSYPHERCORE_API FDigest Finish();

		PSYPHERCORE_API static FDigest Hash(std::span<const uint8> Bytes);
		PSYPHERCORE_API static std::string ToHex(const FDigest& Digest);

	private:
		PSYPHERCORE_API void ProcessBlock(const uint8* Block);

		std::array<uint32, 5> State;
		std::array<uint8, 64> Buffer{};
		std::size_t Buffered = 0;
		uint64 TotalBytes = 0;
	};
}
