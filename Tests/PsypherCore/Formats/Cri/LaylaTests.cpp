#include "Formats/Cri/Layla.h"

#include "Foundation/LittleEndian.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;

namespace
{
	/** Bits in the order the unpacker reads them, packed so that it reads them backwards from the stream's end. */
	class FBitWriter
	{
	public:
		void Write(uint32 Value, uint32 Count)
		{
			for (uint32 Bit = Count; Bit-- > 0;)
			{
				Bits.push_back((Value >> Bit) & 1);
			}
		}

		std::vector<uint8> Stream() const
		{
			std::vector<uint8> Bytes((Bits.size() + 7) / 8);
			for (std::size_t Index = 0; Index < Bits.size(); ++Index)
			{
				Bytes[Index / 8] |= static_cast<uint8>(Bits[Index] << (7 - Index % 8));
			}
			std::reverse(Bytes.begin(), Bytes.end());
			return Bytes;
		}

	private:
		std::vector<uint8> Bits;
	};

	std::vector<uint8> Pack(const std::vector<uint8>& Prefix, uint32 Size, const FBitWriter& Bits)
	{
		const std::vector<uint8> Stream = Bits.Stream();
		std::vector<uint8> Packed{'C', 'R', 'I', 'L', 'A', 'Y', 'L', 'A', 0, 0, 0, 0, 0, 0, 0, 0};
		LittleEndian::WriteU32(Packed, 8, Size);
		LittleEndian::WriteU32(Packed, 12, static_cast<uint32>(Stream.size()));
		Packed.insert(Packed.end(), Stream.begin(), Stream.end());
		Packed.insert(Packed.end(), Prefix.begin(), Prefix.end());
		return Packed;
	}

	std::vector<uint8> Prefix()
	{
		std::vector<uint8> Bytes(256);
		for (std::size_t Index = 0; Index < Bytes.size(); ++Index)
		{
			Bytes[Index] = static_cast<uint8>(Index);
		}
		return Bytes;
	}
}

TEST_CASE("CRILAYLA unpacks literals from the end backwards, after the whole first 256 bytes", "[Formats][Cri]")
{
	FBitWriter Bits;
	for (const char Letter : std::string("OLLEH"))
	{
		Bits.Write(0, 1);
		Bits.Write(static_cast<uint8>(Letter), 8);
	}
	TResult<std::vector<uint8>> Unpacked = UnpackLayla(Pack(Prefix(), 5, Bits));
	REQUIRE(Unpacked);
	REQUIRE(Unpacked->size() == 261);
	CHECK(std::equal(Unpacked->begin(), Unpacked->begin() + 256, Prefix().begin()));
	CHECK(std::string(Unpacked->begin() + 256, Unpacked->end()) == "HELLO");
}

TEST_CASE("CRILAYLA copies repeat what was unpacked after them, with lengths in growing fields", "[Formats][Cri]")
{
	FBitWriter Bits;
	for (const char Letter : std::string("CBA"))
	{
		Bits.Write(0, 1);
		Bits.Write(static_cast<uint8>(Letter), 8);
	}
	// A copy from the byte just written, 3 + 3 + 3 = 9 bytes long: the 2-bit field full, the 3-bit field not.
	Bits.Write(1, 1);
	Bits.Write(0, 13);
	Bits.Write(3, 2);
	Bits.Write(3, 3);
	TResult<std::vector<uint8>> Unpacked = UnpackLayla(Pack(Prefix(), 12, Bits));
	REQUIRE(Unpacked);
	CHECK(std::string(Unpacked->begin() + 256, Unpacked->end()) == "ABCABCABCABC");
}

TEST_CASE("CRILAYLA data that ends early or copies from outside the file is refused", "[Formats][Cri]")
{
	FBitWriter Short;
	Short.Write(0, 1);
	Short.Write('A', 8);
	CHECK_FALSE(UnpackLayla(Pack(Prefix(), 4, Short)));

	FBitWriter Outside;
	Outside.Write(1, 1);
	Outside.Write(0, 13);
	Outside.Write(0, 2);
	CHECK_FALSE(UnpackLayla(Pack(Prefix(), 3, Outside)));
	CHECK_FALSE(IsLaylaPacked(std::vector<uint8>{'C', 'R', 'I'}));
}
