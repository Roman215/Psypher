#include "Formats/Inflate.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <string_view>
#include <vector>

using namespace Psypher;

namespace
{
	std::vector<uint8> FromHex(std::string_view Hex)
	{
		std::vector<uint8> Bytes;
		for (std::size_t At = 0; At + 1 < Hex.size(); At += 2)
		{
			Bytes.push_back(static_cast<uint8>(std::stoi(std::string(Hex.substr(At, 2)), nullptr, 16)));
		}
		return Bytes;
	}

	std::string Unpacked(const std::vector<uint8>& Stream, std::size_t Size)
	{
		std::string Text(Size, '\0');
		if (InflateZlib(Stream, std::span<uint8>(reinterpret_cast<uint8*>(Text.data()), Size)))
		{
			return "(refused)";
		}
		return Text;
	}
}

TEST_CASE("zlib's streams unpack, whatever kind of blocks they hold", "[Formats]")
{
	// Made by zlib: a stored block, a block of the fixed code, and one with a code of its own over a repeated text.
	CHECK(Unpacked(FromHex("7801010700f8ff507379706865720b7a02ec"), 7) == "Psypher");
	CHECK(Unpacked(FromHex("78da0b28ae2cc8482d02000b7a02ec"), 7) == "Psypher");

	std::string Repeated;
	for (int32 Times = 0; Times < 40; ++Times)
	{
		Repeated += "Odin Sphere: the Pooka village, the Ringford fairies, the Valentine kingdom. ";
	}
	const std::vector<uint8> Dynamic = FromHex(
		"78daedccd10980300c45d155328038804b5414fc0f346d436b23b538bfa25308eff75e38ce6ba5f548d264a29e8466b3cc7469291c6578d3a235066b9e026b5339bf"
		"ba7191dab50ae5e77bdb4772c0800103060c183060c08001fb037603632f4715");
	REQUIRE((Dynamic[2] >> 1 & 3) == 2);
	CHECK(Unpacked(Dynamic, Repeated.size()) == Repeated);
	// Unpacked without being told how long it is.
	const auto Found = InflateZlib(Dynamic, Repeated.size());
	REQUIRE(Found);
	CHECK(std::string(Found->begin(), Found->end()) == Repeated);
	CHECK(!InflateZlib(Dynamic, Repeated.size() - 1));
}

TEST_CASE("A damaged zlib stream is refused", "[Formats]")
{
	// The checksum after the data, one bit off.
	CHECK(Unpacked(FromHex("78da0b28ae2cc8482d02000b7a02ed"), 7) == "(refused)");
	// A header that is not zlib's.
	CHECK(Unpacked(FromHex("79da0b28ae2cc8482d02000b7a02ec"), 7) == "(refused)");
	// The data cut short, and data longer or shorter than the room for it.
	CHECK(Unpacked(FromHex("78da0b28ae2cc848"), 7) == "(refused)");
	CHECK(Unpacked(FromHex("78da0b28ae2cc8482d02000b7a02ec"), 6) == "(refused)");
	CHECK(Unpacked(FromHex("78da0b28ae2cc8482d02000b7a02ec"), 8) == "(refused)");
}
