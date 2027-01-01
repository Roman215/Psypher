#include "Formats/Cri/HcaDecoder.h"

#include "Foundation/BigEndian.h"
#include "Support/HcaDigests.h"
#include "Support/Outcome.h"
#include "Support/SoundBanks.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <bit>
#include <string_view>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;

namespace
{
	/** A header as the game's encoder writes them: version 2.0, mono, a looping wave of 40 blocks of 256 bytes, its
	 * high bands in groups of 4, chunk names masked or not. */
	std::vector<uint8> HeaderBytes(bool bMasked)
	{
		std::vector<uint8> Bytes(0x60);
		const auto Chunk = [&](std::size_t At, std::string_view Name)
		{
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				Bytes[At + Index] = static_cast<uint8>((Index < Name.size() ? Name[Index] : 0) | (bMasked ? 0x80 : 0));
			}
		};
		Chunk(0, "HCA");
		BigEndian::WriteU16(Bytes, 4, 0x200);
		BigEndian::WriteU16(Bytes, 6, 0x60);
		Chunk(8, "fmt");
		Bytes[0xC] = 1;
		Bytes[0xD] = 0x00;
		Bytes[0xE] = 0x69;
		Bytes[0xF] = 0x78;
		BigEndian::WriteU32(Bytes, 0x10, 40);
		BigEndian::WriteU16(Bytes, 0x14, 2383);
		BigEndian::WriteU16(Bytes, 0x16, 300);
		Chunk(0x18, "comp");
		BigEndian::WriteU16(Bytes, 0x1C, 256);
		const uint8 Compression[] = {1, 15, 1, 1, 128, 96, 0, 4};
		std::copy(std::begin(Compression), std::end(Compression), Bytes.begin() + 0x1E);
		Chunk(0x28, "loop");
		BigEndian::WriteU32(Bytes, 0x2C, 7);
		BigEndian::WriteU32(Bytes, 0x30, 38);
		BigEndian::WriteU16(Bytes, 0x34, 128);
		BigEndian::WriteU16(Bytes, 0x36, 700);
		Chunk(0x38, "ciph");
		Chunk(0x3E, "pad");
		return Bytes;
	}
}

TEST_CASE("An HCA header reads as the game's decoder reads it, its chunk names masked or not", "[Formats][Hca]")
{
	for (const bool bMasked : {false, true})
	{
		const TResult<FHcaHeader> Header = FHcaHeader::Parse(HeaderBytes(bMasked));
		REQUIRE(Header);
		CHECK(Header->Channels == 1);
		CHECK(Header->Rate == 27000);
		CHECK(Header->BlockSize == 256);
		CHECK(Header->HighGroups() == 8);
		CHECK(Header->Samples() == 40 * 1024 - 2383 - 300);
		CHECK(Header->Loops());
		CHECK(Header->LoopStartSample() == 7 * 1024 - 2383 + 128);
		CHECK(Header->LoopEndSample() == 39 * 1024 - 700 - 2383);
		CHECK(Header->Volume == 1.0f);
	}
}

TEST_CASE("A header the game's decoder refuses is refused", "[Formats][Hca]")
{
	const auto Changed = [](std::size_t At, uint8 Value)
	{
		std::vector<uint8> Bytes = HeaderBytes(false);
		Bytes[At] = Value;
		return FHcaHeader::Parse(Bytes);
	};
	REQUIRE(FHcaHeader::Parse(HeaderBytes(false)));
	CHECK_FALSE(Changed(0, 'X'));
	CHECK_FALSE(Changed(4, 0x03));       // version 3.0
	CHECK_FALSE(Changed(0xC, 0));        // no channels
	CHECK_FALSE(Changed(0xC, 17));       // more than the decoder takes
	CHECK_FALSE(Changed(0x1F, 0));       // greatest resolution below the least
	CHECK_FALSE(Changed(0x33, 40));      // a loop ending past the last block
	CHECK_FALSE(Changed(0x3D, 2));       // an unknown cipher
	const std::vector<uint8> Whole = HeaderBytes(false);
	CHECK_FALSE(FHcaHeader::Parse(std::span(Whole).first(0x20)));
}

TEST_CASE("The decoder takes only whole blocks with their sync, and needs room for a subframe", "[Formats][Hca]")
{
	const TResult<FHcaHeader> Header = FHcaHeader::Parse(HeaderBytes(false));
	REQUIRE(Header);
	TResult<FHcaDecoder> Decoder = FHcaDecoder::Create(*Header);
	REQUIRE(Decoder);
	std::vector<float> Out(HcaSubframeSamples);
	CHECK(Decoder->WantsBlock());
	const TResult<uint32> Nothing = Decoder->Decode(Out);
	REQUIRE(Nothing);
	CHECK(*Nothing == 0);
	std::vector<uint8> Block(256, 0);
	CHECK(Decoder->Feed(Block));
	CHECK(Decoder->Feed(std::span(Block).first(255)));
	Block[0] = Block[1] = 0xFF;
	CHECK_FALSE(Decoder->Feed(Block));
	CHECK_FALSE(Decoder->WantsBlock());
	CHECK_FALSE(Decoder->Decode(std::span(Out).first(HcaSubframeSamples - 1)));
}

namespace
{
	/** Every decode step's count and samples, a channel at a time, as the oracle digests them. */
	std::string DecodeDigest(std::span<const uint8> Wave, uint32 BlockLimit)
	{
		const TResult<FHcaHeader> Header = FHcaHeader::Parse(Wave);
		REQUIRE(Header);
		TResult<FHcaDecoder> Decoder = FHcaDecoder::Create(*Header);
		REQUIRE(Decoder);
		Decoder->SetRange(Header->Delay, Header->Samples());
		std::vector<float> Out(Header->Channels * HcaSubframeSamples);
		const uint32 Blocks = BlockLimit == 0 ? Header->Blocks : std::min(BlockLimit, Header->Blocks);
		Tests::FOutcome Outcome;
		for (uint32 Block = 0; Block < Blocks; ++Block)
		{
			const std::size_t At = Header->HeaderSize + std::size_t{Block} * Header->BlockSize;
			REQUIRE(At + Header->BlockSize <= Wave.size());
			REQUIRE_FALSE(Decoder->Feed(Wave.subspan(At, Header->BlockSize)));
			for (int32 Step = 0; Step < 8; ++Step)
			{
				const TResult<uint32> Made = Decoder->Decode(Out);
				REQUIRE(Made);
				Outcome.U32(*Made);
				for (uint32 Channel = 0; Channel < Header->Channels; ++Channel)
				{
					for (uint32 Sample = 0; Sample < *Made; ++Sample)
					{
						Outcome.U32(std::bit_cast<uint32>(Out[Channel * HcaSubframeSamples + Sample]));
					}
				}
			}
		}
		return Outcome.Digest();
	}
}

TEST_CASE("The game's waves decode to the original's samples, from their first", "[Formats][Hca][GameData]")
{
	const FFoundRelease Release = Tests::RequireSoundRelease();
	for (const Tests::FHcaCase& Case : Tests::HcaCases)
	{
		INFO(Case.Bank << " wave " << Case.Wave);
		const Tests::FTestBank Bank = Tests::OpenTestBank(Release, Case.Bank);
		const auto& Waveforms = Bank.Sheet.Waveforms();
		const auto Waveform = std::find_if(Waveforms.begin(), Waveforms.end(), [&](const FWaveform& Each)
			{ return Each.bStreamed == Case.bStreamed && (Each.bStreamed ? Each.StreamId : Each.MemoryId) == Case.Wave; });
		REQUIRE(Waveform != Waveforms.end());
		CHECK(DecodeDigest(Bank.Wave(*Waveform), Case.Blocks) == Case.Digest);
	}
}
