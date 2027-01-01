#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>

namespace Psypher
{
	/** AES (FIPS 197) with a key of 128 or 256 bits: one 16-byte block at a time. */
	class FAes
	{
	public:
		static constexpr std::size_t BlockSize = 16;

		/** Of 16 bytes, or 32. */
		PSYPHERCORE_API explicit FAes(std::span<const uint8> Key);

		/** In and Out may be the same block. */
		PSYPHERCORE_API void EncryptBlock(const uint8* In, uint8* Out) const;
		PSYPHERCORE_API void DecryptBlock(const uint8* In, uint8* Out) const;

	private:
		friend class FAesXts128;

		static constexpr std::size_t MostKeyWords = 60;

		/** The longer key goes through fourteen rounds, the shorter one through ten. */
		std::size_t Rounds;
		std::array<uint32, MostKeyWords> EncryptKeys{};
		/** The decryption's keys in its own order, mixed for the equivalent inverse cipher. */
		std::array<uint32, MostKeyWords> DecryptKeys{};
	};

	/** AES-128 in XTS mode (IEEE 1619), decrypting whole sectors, each numbered for its tweak. */
	class FAesXts128
	{
	public:
		PSYPHERCORE_API FAesXts128(std::span<const uint8, 16> DataKey, std::span<const uint8, 16> TweakKey);

		/** Sector's size is a multiple of the block size. */
		PSYPHERCORE_API void DecryptSector(std::span<uint8> Sector, uint64 Number) const;

	private:
		FAes Data;
		FAes Tweak;
	};
}
