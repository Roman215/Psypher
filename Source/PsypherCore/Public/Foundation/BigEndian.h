#pragma once

#include "Foundation/Types.h"

#include <span>

namespace Psypher::BigEndian
{
	/** Reads big-endian integers from a byte span, as the PS3's Cell keeps them; the caller guarantees the bytes exist. */
	inline uint16 ReadU16(std::span<const uint8> Bytes, std::size_t Offset)
	{
		return static_cast<uint16>(Bytes[Offset] << 8 | Bytes[Offset + 1]);
	}

	inline uint32 ReadU32(std::span<const uint8> Bytes, std::size_t Offset)
	{
		return static_cast<uint32>(Bytes[Offset]) << 24 | static_cast<uint32>(Bytes[Offset + 1]) << 16
			| static_cast<uint32>(Bytes[Offset + 2]) << 8 | static_cast<uint32>(Bytes[Offset + 3]);
	}

	inline uint64 ReadU64(std::span<const uint8> Bytes, std::size_t Offset)
	{
		return static_cast<uint64>(ReadU32(Bytes, Offset)) << 32 | ReadU32(Bytes, Offset + 4);
	}

	inline int16 ReadS16(std::span<const uint8> Bytes, std::size_t Offset)
	{
		return static_cast<int16>(ReadU16(Bytes, Offset));
	}

	inline int32 ReadS32(std::span<const uint8> Bytes, std::size_t Offset)
	{
		return static_cast<int32>(ReadU32(Bytes, Offset));
	}

	/** Writes big-endian integers into a byte span; the caller guarantees the bytes exist. */
	inline void WriteU16(std::span<uint8> Bytes, std::size_t Offset, uint16 Value)
	{
		Bytes[Offset] = static_cast<uint8>(Value >> 8);
		Bytes[Offset + 1] = static_cast<uint8>(Value);
	}

	inline void WriteU32(std::span<uint8> Bytes, std::size_t Offset, uint32 Value)
	{
		WriteU16(Bytes, Offset, static_cast<uint16>(Value >> 16));
		WriteU16(Bytes, Offset + 2, static_cast<uint16>(Value));
	}
}
