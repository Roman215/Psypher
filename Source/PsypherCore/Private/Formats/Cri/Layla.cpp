#include "Formats/Cri/Layla.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>

namespace Psypher::Cri
{
	namespace
	{
		constexpr std::array<uint8, 8> Signature = {'C', 'R', 'I', 'L', 'A', 'Y', 'L', 'A'};
		constexpr std::size_t HeaderSize = 0x10;
		constexpr std::size_t PrefixSize = 0x100;
		constexpr std::array<uint32, 4> LengthFields = {2, 3, 5, 8};

		/** Reads the packed stream backwards from its last byte, each byte from its high bit. */
		class FBackwardBits
		{
		public:
			FBackwardBits(std::span<const uint8> InBytes) : Bytes(InBytes), Next(InBytes.size()) {}

			bool Read(uint32 Count, uint32& Value)
			{
				if (Left < Count)
				{
					Fill();
				}
				if (Left < Count)
				{
					return false;
				}
				Left -= Count;
				Value = static_cast<uint32>(Pool >> Left) & ((1u << Count) - 1);
				return true;
			}

		private:
			/** Called with less than half the pool left. */
			void Fill()
			{
				if (Next >= sizeof(uint32))
				{
					Next -= sizeof(uint32);
					Pool = Pool << 32 | LittleEndian::ReadU32(Bytes, Next);
					Left += 32;
					return;
				}
				for (; Next > 0; Left += 8)
				{
					Pool = Pool << 8 | Bytes[--Next];
				}
			}

			std::span<const uint8> Bytes;
			std::size_t Next;
			/** Its lowest Left bits are still to be read. */
			uint64 Pool = 0;
			uint32 Left = 0;
		};
	}

	bool IsLaylaPacked(std::span<const uint8> Bytes)
	{
		return Bytes.size() >= HeaderSize && std::equal(Signature.begin(), Signature.end(), Bytes.begin());
	}

	TResult<std::vector<uint8>> UnpackLayla(std::span<const uint8> Packed)
	{
		if (!IsLaylaPacked(Packed))
		{
			return MakeError("not CRILAYLA data");
		}
		const std::size_t Size = LittleEndian::ReadU32(Packed, 8);
		const std::size_t PrefixAt = HeaderSize + LittleEndian::ReadU32(Packed, 12);
		if (PrefixAt + PrefixSize > Packed.size())
		{
			return MakeError("CRILAYLA data cut short");
		}
		std::vector<uint8> Out(PrefixSize + Size);
		std::copy_n(Packed.begin() + static_cast<std::ptrdiff_t>(PrefixAt), PrefixSize, Out.begin());

		FBackwardBits Bits(Packed.subspan(HeaderSize, PrefixAt - HeaderSize));
		std::size_t Written = 0;
		const std::size_t End = Out.size() - 1;
		uint32 Flag = 0;
		while (Written < Size)
		{
			if (!Bits.Read(1, Flag))
			{
				return MakeError("CRILAYLA data ends early");
			}
			if (Flag == 0)
			{
				uint32 Literal = 0;
				if (!Bits.Read(8, Literal))
				{
					return MakeError("CRILAYLA data ends early");
				}
				Out[End - Written++] = static_cast<uint8>(Literal);
				continue;
			}
			uint32 Distance = 0;
			if (!Bits.Read(13, Distance))
			{
				return MakeError("CRILAYLA data ends early");
			}
			const std::size_t Back = std::size_t{Distance} + 3;
			std::size_t Length = 3;
			bool bLonger = true;
			for (const uint32 Width : LengthFields)
			{
				uint32 Field = 0;
				if (!Bits.Read(Width, Field))
				{
					return MakeError("CRILAYLA data ends early");
				}
				Length += Field;
				if (Field != (1u << Width) - 1)
				{
					bLonger = false;
					break;
				}
			}
			for (uint32 Field = 255; bLonger && Field == 255;)
			{
				if (!Bits.Read(8, Field))
				{
					return MakeError("CRILAYLA data ends early");
				}
				Length += Field;
			}
			if (Back > Written || Length > Size - Written)
			{
				return MakeError("CRILAYLA copy outside the file");
			}
			uint8* To = &Out[End - Written];
			Written += Length;
			for (; Length > 0; --Length, --To)
			{
				*To = To[Back];
			}
		}
		return Out;
	}
}
