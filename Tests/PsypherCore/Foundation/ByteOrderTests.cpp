#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <catch_amalgamated.hpp>

#include <array>

using namespace Psypher;

TEST_CASE("Big-endian values read and write most significant byte first", "[Foundation]")
{
	std::array<uint8, 6> Bytes{0x12, 0x34, 0x56, 0x78, 0xFF, 0xFE};
	CHECK(BigEndian::ReadU16(Bytes, 0) == 0x1234);
	CHECK(BigEndian::ReadU32(Bytes, 0) == 0x12345678);
	CHECK(BigEndian::ReadS16(Bytes, 4) == -2);
	CHECK(BigEndian::ReadS32(Bytes, 2) == 0x5678FFFE);

	BigEndian::WriteU32(Bytes, 1, 0xA1B2C3D4);
	CHECK(Bytes == std::array<uint8, 6>{0x12, 0xA1, 0xB2, 0xC3, 0xD4, 0xFE});
	BigEndian::WriteU16(Bytes, 4, 0x0102);
	CHECK(BigEndian::ReadU16(Bytes, 4) == 0x0102);
}

TEST_CASE("Little-endian values read and write least significant byte first", "[Foundation]")
{
	std::array<uint8, 4> Bytes{0x78, 0x56, 0x34, 0x12};
	CHECK(LittleEndian::ReadU32(Bytes, 0) == 0x12345678);
	CHECK(LittleEndian::ReadU16(Bytes, 2) == 0x1234);
	LittleEndian::WriteU16(Bytes, 0, 0xBEEF);
	CHECK(Bytes[0] == 0xEF);
	CHECK(Bytes[1] == 0xBE);
}
