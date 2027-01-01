#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>
#include <string>

namespace Psypher
{
	/** SHA-256 (FIPS 180-4), and HMAC (RFC 2104) over it. */
	class FSha256
	{
	public:
		using FDigest = std::array<uint8, 32>;

		PSYPHERCORE_API FSha256();

		PSYPHERCORE_API void Update(std::span<const uint8> Bytes);
		PSYPHERCORE_API FDigest Finish();

		PSYPHERCORE_API static FDigest Hash(std::span<const uint8> Bytes);
		PSYPHERCORE_API static FDigest Hmac(std::span<const uint8> Key, std::span<const uint8> Message);
		PSYPHERCORE_API static std::string ToHex(const FDigest& Digest);

	private:
		PSYPHERCORE_API void ProcessBlock(const uint8* Block);

		std::array<uint32, 8> State;
		std::array<uint8, 64> Buffer{};
		std::size_t Buffered = 0;
		uint64 TotalBytes = 0;
	};
}
