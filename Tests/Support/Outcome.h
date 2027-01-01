#pragma once

#include "Foundation/Sha1.h"
#include "Foundation/Types.h"

#include <string>
#include <vector>

namespace Psypher::Tests
{
	/**
	 * A case's outcome as a test held to the oracle writes it: little-endian values in the order the oracle's script
	 * writes them, digested as it digests them (the first 16 hex digits of their SHA-1).
	 */
	class FOutcome
	{
	public:
		void U8(uint32 Value) { Bytes.push_back(static_cast<uint8>(Value)); }

		void U16(uint32 Value)
		{
			U8(Value);
			U8(Value >> 8);
		}

		void U32(uint32 Value)
		{
			U16(Value);
			U16(Value >> 16);
		}

		std::string Digest() const { return FSha1::ToHex(FSha1::Hash(Bytes)).substr(0, 16); }

		/** The bytes recorded so far, and those from a point on in hex (to set a frame's beside the oracle's). */
		std::size_t Size() const { return Bytes.size(); }
		std::string HexFrom(std::size_t Start) const
		{
			static constexpr char Digits[] = "0123456789abcdef";
			std::string Out;
			for (std::size_t Index = Start; Index < Bytes.size(); ++Index)
			{
				Out += Digits[Bytes[Index] >> 4];
				Out += Digits[Bytes[Index] & 15];
			}
			return Out;
		}

	private:
		std::vector<uint8> Bytes;
	};
}
