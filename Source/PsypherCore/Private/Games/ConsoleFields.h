#pragma once

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <bit>
#include <cstddef>
#include <span>

namespace Psypher
{
	/** The fields of a console's save data: each console writes the bytes of a number in its own order. Whoever asks for one has
	 * seen that the bytes are there. */
	class FConsoleFields
	{
	public:
		FConsoleFields(std::span<const uint8> InBytes, bool bInHighFirst) : Bytes(InBytes), bHighFirst(bInHighFirst) {}

		/** What lies from a place on. */
		FConsoleFields At(std::size_t Offset) const { return {Bytes.subspan(Offset), bHighFirst}; }
		std::span<const uint8> Raw(std::size_t Offset, std::size_t Count) const { return Bytes.subspan(Offset, Count); }

		uint8 U8(std::size_t Offset) const { return Bytes[Offset]; }
		int8 S8(std::size_t Offset) const { return static_cast<int8>(Bytes[Offset]); }
		uint16 U16(std::size_t Offset) const { return bHighFirst ? BigEndian::ReadU16(Bytes, Offset) : LittleEndian::ReadU16(Bytes, Offset); }
		int16 S16(std::size_t Offset) const { return static_cast<int16>(U16(Offset)); }
		uint32 U32(std::size_t Offset) const { return bHighFirst ? BigEndian::ReadU32(Bytes, Offset) : LittleEndian::ReadU32(Bytes, Offset); }
		int32 S32(std::size_t Offset) const { return static_cast<int32>(U32(Offset)); }
		uint64 U64(std::size_t Offset) const { return bHighFirst ? BigEndian::ReadU64(Bytes, Offset) : LittleEndian::ReadU64(Bytes, Offset); }
		float F32(std::size_t Offset) const { return std::bit_cast<float>(U32(Offset)); }
		/** One of the bits that lie in a row of words. */
		bool Bit(std::size_t Words, std::size_t Number) const { return (U32(Words + Number / 32 * 4) >> Number % 32 & 1) != 0; }

	private:
		std::span<const uint8> Bytes;
		bool bHighFirst;
	};
}
