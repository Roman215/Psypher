#include "Formats/RefinedParameters.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"
#include "Foundation/Sha256.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <bit>
#include <vector>

using namespace Psypher;

namespace
{
	std::vector<uint8> MadeFile(EPlatform Platform)
	{
		std::vector<uint8> Bytes(4 + FRefinedParameters::Count * 4);
		Bytes[0] = 'D';
		Bytes[1] = 'R';
		Bytes[2] = 'G';
		for (std::size_t Index = 0; Index < FRefinedParameters::Count; ++Index)
		{
			const uint32 Bits = std::bit_cast<uint32>(static_cast<float>(Index) * -0.75f);
			Platform == EPlatform::PlayStation3 ? BigEndian::WriteU32(Bytes, 4 + Index * 4, Bits)
												: LittleEndian::WriteU32(Bytes, 4 + Index * 4, Bits);
		}
		return Bytes;
	}

	/** The parameters' bits, each big-endian, hashed: the same digest for both consoles' files when their values are. */
	std::string ValuesDigest(const FRefinedParameters& Parameters)
	{
		std::vector<uint8> Bits(Parameters.Values.size() * 4);
		for (std::size_t Index = 0; Index < Parameters.Values.size(); ++Index)
		{
			BigEndian::WriteU32(Bits, Index * 4, std::bit_cast<uint32>(Parameters.Values[Index]));
		}
		return FSha256::ToHex(FSha256::Hash(Bits)).substr(0, 16);
	}
}

TEST_CASE("The Refined parameters read in either byte order, and a damaged file is refused", "[Formats][RefinedParameters]")
{
	for (const EPlatform Platform : {EPlatform::PlayStation3, EPlatform::PlayStation4})
	{
		const std::vector<uint8> Bytes = MadeFile(Platform);
		const TResult<FRefinedParameters> Parameters = ReadRefinedParameters(Bytes, Platform);
		REQUIRE(Parameters);
		REQUIRE(Parameters->Values.size() == FRefinedParameters::Count);
		CHECK(Parameters->Float(0) == 0.0f);
		CHECK(Parameters->Float(3) == -2.25f);
		// Whole numbers are read by truncating, toward zero.
		CHECK(Parameters->Int(3) == -2);
		CHECK(Parameters->Int(FRefinedParameters::Count - 1) == static_cast<int32>((FRefinedParameters::Count - 1) * -0.75f));

		CHECK_FALSE(ReadRefinedParameters(std::vector<uint8>(Bytes.begin(), Bytes.end() - 4), Platform));
		CHECK_FALSE(ReadRefinedParameters(std::vector<uint8>(Bytes.begin(), Bytes.begin() + 3), Platform));
		std::vector<uint8> Untagged = Bytes;
		Untagged[1] = 'X';
		CHECK_FALSE(ReadRefinedParameters(Untagged, Platform));
	}
}

// Both releases ship the same parameters, each in its console's byte order.
TEST_CASE("Both releases' Refined parameters read, and are the same", "[Formats][RefinedParameters][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const TResult<std::vector<uint8>> Bytes = Files->Read("DbReg/DbReg.drg");
		REQUIRE(Bytes);
		const TResult<FRefinedParameters> Parameters = ReadRefinedParameters(*Bytes, ReleasePlatform(Id));
		REQUIRE(Parameters);
		CHECK(ValuesDigest(*Parameters) == "e81f62a9cb44f6a2");
		// The most bulbs Alrune keeps out, and its count on the expert difficulties.
		CHECK(Parameters->Int(0xA42) == 3);
		CHECK(Parameters->Int(0xA44) == 5);
	}
}
