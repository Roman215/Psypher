#include "Foundation/Aes.h"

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

	std::span<const uint8, 16> Key(const std::vector<uint8>& Bytes)
	{
		return std::span<const uint8, 16>(Bytes.data(), 16);
	}
}

TEST_CASE("AES gives FIPS 197's blocks both ways, with either length of key", "[Foundation]")
{
	struct FCase
	{
		std::string_view Key;
		std::string_view Plain;
		std::string_view Cipher;
	};
	for (const FCase& Case : {FCase{"2b7e151628aed2a6abf7158809cf4f3c", "3243f6a8885a308d313198a2e0370734", "3925841d02dc09fbdc118597196a0b32"},
			 FCase{"000102030405060708090a0b0c0d0e0f", "00112233445566778899aabbccddeeff", "69c4e0d86a7b0430d8cdb78070b4c55a"},
			 FCase{"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f", "00112233445566778899aabbccddeeff",
				 "8ea2b7ca516745bfeafc49904b496089"}})
	{
		const std::vector<uint8> KeyBytes = FromHex(Case.Key);
		const FAes Aes(KeyBytes);
		std::vector<uint8> Block = FromHex(Case.Plain);
		Aes.EncryptBlock(Block.data(), Block.data());
		CHECK(Block == FromHex(Case.Cipher));
		Aes.DecryptBlock(Block.data(), Block.data());
		CHECK(Block == FromHex(Case.Plain));
	}
}

TEST_CASE("AES-XTS decrypts a long sector as its blocks one by one", "[Foundation]")
{
	constexpr std::size_t Blocks = 257;
	const std::vector<uint8> DataKey = FromHex("2b7e151628aed2a6abf7158809cf4f3c");
	const std::vector<uint8> TweakKey = FromHex("000102030405060708090a0b0c0d0e0f");
	std::vector<uint8> Sector(Blocks * FAes::BlockSize);
	for (std::size_t Index = 0; Index < Sector.size(); ++Index)
	{
		Sector[Index] = static_cast<uint8>(Index * 167 >> 3);
	}

	std::vector<uint8> Expected = Sector;
	std::vector<uint8> Mask(FAes::BlockSize);
	Mask[0] = 5;
	FAes(TweakKey).EncryptBlock(Mask.data(), Mask.data());
	const FAes Cipher(DataKey);
	for (std::size_t Block = 0; Block < Blocks; ++Block)
	{
		uint8* At = &Expected[Block * FAes::BlockSize];
		const auto PutMask = [&]
		{
			for (std::size_t Index = 0; Index < FAes::BlockSize; ++Index)
			{
				At[Index] ^= Mask[Index];
			}
		};
		PutMask();
		Cipher.DecryptBlock(At, At);
		PutMask();
		const bool bCarry = (Mask.back() & 0x80) != 0;
		for (std::size_t Index = FAes::BlockSize - 1; Index > 0; --Index)
		{
			Mask[Index] = static_cast<uint8>(Mask[Index] << 1 | Mask[Index - 1] >> 7);
		}
		Mask[0] = static_cast<uint8>(Mask[0] << 1 ^ (bCarry ? 0x87 : 0));
	}

	FAesXts128(Key(DataKey), Key(TweakKey)).DecryptSector(Sector, 5);
	CHECK(Sector == Expected);
}

TEST_CASE("AES-XTS decrypts IEEE 1619's sectors", "[Foundation]")
{
	struct FCase
	{
		std::string_view DataKey;
		std::string_view TweakKey;
		uint64 Sector;
		std::string_view Plain;
		std::string_view Cipher;
	};
	const std::string Zeros(64, '0');
	const std::string Fours(64, '4');
	for (const FCase& Case : {
			 FCase{"00000000000000000000000000000000", "00000000000000000000000000000000", 0, Zeros,
				 "917cf69ebd68b2ec9b9fe9a3eadda692cd43d2f59598ed858c02c2652fbf922e"},
			 FCase{"11111111111111111111111111111111", "22222222222222222222222222222222", 0x3333333333, Fours,
				 "c454185e6a16936e39334038acef838bfb186fff7480adc4289382ecd6d394f0"},
			 FCase{"fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0", "22222222222222222222222222222222", 0x3333333333, Fours,
				 "af85336b597afc1a900b2eb21ec949d292df4c047e0b21532186a5971a227a89"},
		 })
	{
		const std::vector<uint8> DataKey = FromHex(Case.DataKey);
		const std::vector<uint8> TweakKey = FromHex(Case.TweakKey);
		const FAesXts128 Xts(Key(DataKey), Key(TweakKey));
		std::vector<uint8> Sector = FromHex(Case.Cipher);
		Xts.DecryptSector(Sector, Case.Sector);
		CHECK(Sector == FromHex(Case.Plain));
	}
}
