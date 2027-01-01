#include "Foundation/Crc32.h"

#include <array>

namespace Psypher
{
	namespace
	{
		constexpr std::array<uint32, 256> Table = []
		{
			std::array<uint32, 256> Made{};
			for (uint32 Index = 0; Index < Made.size(); ++Index)
			{
				uint32 Value = Index;
				for (int32 Bit = 0; Bit < 8; ++Bit)
				{
					Value = Value >> 1 ^ ((Value & 1) != 0 ? 0xEDB88320u : 0u);
				}
				Made[Index] = Value;
			}
			return Made;
		}();
	}

	uint32 Crc32(std::span<const uint8> Bytes, uint32 Before)
	{
		uint32 Sum = ~Before;
		for (const uint8 Byte : Bytes)
		{
			Sum = Sum >> 8 ^ Table[(Sum ^ Byte) & 0xFF];
		}
		return ~Sum;
	}
}
