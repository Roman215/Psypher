#include "Formats/BlockPixels.h"
#include "Formats/Cri/HcaDecoder.h"
#include "Formats/Cri/PlainWave.h"
#include "Formats/Deflate.h"
#include "Formats/Inflate.h"
#include "Formats/MessageText.h"
#include "Formats/Png.h"
#include "Formats/WaveFile.h"
#include "Formats/ZipArchive.h"
#include "Foundation/ByteSource.h"
#include "Foundation/Crc32.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <cmath>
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
	std::vector<uint8> BytesOf(std::string_view Text) { return {Text.begin(), Text.end()}; }
	std::string TextOf(const std::vector<uint8>& Bytes) { return {Bytes.begin(), Bytes.end()}; }

	/** Bytes that look like chance, the same each time. */
	std::vector<uint8> Noise(std::size_t Count)
	{
		std::vector<uint8> Bytes(Count);
		uint32 State = 0x12345678;
		for (uint8& Byte : Bytes)
		{
			State ^= State << 13;
			State ^= State >> 17;
			State ^= State << 5;
			Byte = static_cast<uint8>(State);
		}
		return Bytes;
	}
}

TEST_CASE("What Deflate packs unpacks as it was, and grows small where it repeats", "[Formats][Mods]")
{
	std::vector<uint8> Repeating;
	for (std::size_t At = 0; At < 300000; ++At) { Repeating.push_back(static_cast<uint8>(At / 700 * 3 + At % 11)); }
	std::vector<uint8> Mixed = Noise(70000);
	Mixed.insert(Mixed.end(), Repeating.begin(), Repeating.end());
	for (const std::vector<uint8>& Bytes : {std::vector<uint8>(), BytesOf("P"), BytesOf("Psypher"), std::vector<uint8>(100000, uint8{7}), Noise(200000), Repeating, Mixed})
	{
		const std::vector<uint8> Packed = DeflateZlib(Bytes);
		std::vector<uint8> Back(Bytes.size());
		REQUIRE_FALSE(InflateZlib(Packed, Back));
		CHECK(Back == Bytes);
		CHECK(Packed.size() <= Bytes.size() + Bytes.size() / 500 + 64);
	}
	CHECK(DeflateZlib(Repeating).size() < Repeating.size() / 20);
	CHECK(DeflateZlib(std::vector<uint8>(100000, uint8{7})).size() < 400);
}

TEST_CASE("The check of PNG and zip files is the usual one", "[Formats][Mods]")
{
	const std::vector<uint8> Digits = BytesOf("123456789");
	CHECK(Crc32(Digits) == 0xCBF43926);
	CHECK(Crc32(std::span(Digits).subspan(4), Crc32(std::span(Digits).first(4))) == 0xCBF43926);
}

TEST_CASE("A PNG picture of any plain kind reads, and what is written reads back", "[Formats][Mods]")
{
	// Four pixels by two, each written by another program: colours by a palette of four at two bits a pixel, one of them half seen
	// through; greys of one bit; and sixteen bits a channel with transparency.
	const auto Palette = ReadPng(FromHex("89504e470d0a1a0a0000000d494844520000000400000002020300000002c695f00000000c504c5445ff000000ff000000fffffffffb00"
		"60f60000000274524e53ff80080fb36a0000000c4944415478da639066780200013901007b9942370000000049454e44ae426082"));
	REQUIRE(Palette);
	CHECK(Palette->Width == 4);
	CHECK(Palette->Height == 2);
	CHECK(std::vector(Palette->Levels[0].begin(), Palette->Levels[0].begin() + 16)
		== std::vector<uint8>{255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 255, 255, 255, 255, 255});
	const auto Greys = ReadPng(FromHex("89504e470d0a1a0a0000000d494844520000000400000002010000000057d340ce0000000c4944415478da630860f8000001e401418def"
		"370a0000000049454e44ae426082"));
	REQUIRE(Greys);
	CHECK(std::vector(Greys->Levels[0].begin(), Greys->Levels[0].begin() + 8) == std::vector<uint8>{0, 0, 0, 255, 255, 255, 255, 255});
	const auto Deep = ReadPng(FromHex("89504e470d0a1a0a0000000d4948445200000001000000021006000000c9116a64000000184944415478da6310326960f8ffbf9e010418"
		"1998fe3300002c69044654c676940000000049454e44ae426082"));
	REQUIRE(Deep);
	CHECK(Deep->Levels[0] == std::vector<uint8>{0x12, 0x80, 0xFF, 0x7F, 0, 0, 0, 0xFF});

	std::vector<uint8> Pixels(std::size_t{300} * 70 * 4);
	for (std::size_t At = 0; At < Pixels.size(); ++At) { Pixels[At] = static_cast<uint8>(At % 4 == 3 ? At / 1200 * 3 : At / 4 % 300 + At % 4 * 40); }
	const std::vector<uint8> File = WritePng(300, 70, Pixels);
	CHECK(File.size() < Pixels.size() / 8);
	const auto Back = ReadPng(File);
	REQUIRE(Back);
	CHECK(Back->Format == ETextureFormat::Rgba8);
	CHECK(Back->Width == 300);
	CHECK(Back->Height == 70);
	REQUIRE(Back->Levels.size() == 1);
	CHECK(Back->Levels[0] == Pixels);
	CHECK_FALSE(ReadPng(std::span(File).first(File.size() / 2)));
	CHECK_FALSE(ReadPng(BytesOf("not a picture at all")));
}

TEST_CASE("Block pictures become plain pixels", "[Formats][Mods]")
{
	FTexture Picture;
	Picture.Width = 5;
	Picture.Height = 4;
	// Two blocks: red and blue with the two between, a row each; then green over a hole, its last colour unseen.
	Picture.Levels = {FromHex("00f81f0000000000") };
	Picture.Levels[0] = FromHex("00f81f0000" "55aaff" "e007ffff" "00000000");
	const std::vector<uint8> Plain = PlainPixels(Picture);
	REQUIRE(Plain.size() == std::size_t{5} * 4 * 4);
	const auto At = [&Plain](std::size_t X, std::size_t Y) { return std::vector(Plain.begin() + static_cast<std::ptrdiff_t>((Y * 5 + X) * 4), Plain.begin() + static_cast<std::ptrdiff_t>((Y * 5 + X) * 4 + 4)); };
	CHECK(At(0, 0) == std::vector<uint8>{255, 0, 0, 255});
	CHECK(At(3, 1) == std::vector<uint8>{0, 0, 255, 255});
	CHECK(At(0, 2) == std::vector<uint8>{170, 0, 85, 255});
	CHECK(At(0, 3) == std::vector<uint8>{85, 0, 170, 255});
	CHECK(At(4, 0) == std::vector<uint8>{0, 255, 0, 255});

	// Alpha of its own by eight steps between two.
	Picture.Format = ETextureFormat::Bc3;
	Picture.Width = 4;
	Picture.Levels[0] = FromHex("ff00" "0100000000" "00" "ffffffff" "00000000");
	const std::vector<uint8> Clear = PlainPixels(Picture);
	CHECK(Clear[3] == 0);
	CHECK(Clear[7] == 255);
	CHECK(Clear[0] == 255);
}

TEST_CASE("A zip file's files are listed and unpacked, stored or packed", "[Formats][Mods]")
{
	// Made by Python's zipfile: Folder/a.txt packed, b.txt stored.
	const std::vector<uint8> File = FromHex("504b03041400000008004208985dc360e2ce0d000000a00000000c000000466f6c6465722f612e7478740b28ae2cc8482d520818a43400"
		"504b03041400000000004208985d0bf94356060000000600000005000000622e74787473746f726564504b010214001400000008004208"
		"985dc360e2ce0d000000a00000000c0000000000000000000000800100000000466f6c6465722f612e747874504b010214001400000000"
		"004208985d0bf943560600000006000000050000000000000000000000800137000000622e747874504b050600000000020002006d0000"
		"00600000000000");
	const auto Zip = FZipArchive::Open(MakeHeldSource(File));
	REQUIRE(Zip);
	REQUIRE(Zip->Entries().size() == 2);
	CHECK(Zip->Entries()[0].Path == "Folder/a.txt");
	CHECK(Zip->Entries()[1].Path == "b.txt");
	const auto First = Zip->Read(Zip->Entries()[0]), Second = Zip->Read(Zip->Entries()[1]);
	REQUIRE(First);
	REQUIRE(Second);
	std::string Wanted;
	for (int32 Each = 0; Each < 20; ++Each) { Wanted += "Psypher "; }
	CHECK(TextOf(*First) == Wanted);
	CHECK(TextOf(*Second) == "stored");

	// One byte wrong: the check tells it.
	std::vector<uint8> Damaged = File;
	const std::string Text = TextOf(File);
	Damaged[Text.find("stored")] = 'x';
	const auto Broken = FZipArchive::Open(MakeHeldSource(Damaged));
	REQUIRE(Broken);
	CHECK_FALSE(Broken->Read(Broken->Entries()[1]));
	CHECK_FALSE(FZipArchive::Open(MakeHeldSource(BytesOf("no zip file, whatever it is called"))));
}

TEST_CASE("A zip file that is written reads back", "[Formats][Mods]")
{
	const std::vector<FZippedFile> Files{{"Folder/a.txt", BytesOf("one")}, {"Empty.txt", {}}, {"b.bin", std::vector<uint8>(70000, uint8{0x5A})}};
	const auto Zip = FZipArchive::Open(MakeHeldSource(WriteZip(Files)));
	REQUIRE(Zip);
	REQUIRE(Zip->Entries().size() == Files.size());
	for (std::size_t Each = 0; Each < Files.size(); ++Each)
	{
		CHECK(Zip->Entries()[Each].Path == Files[Each].Path);
		const auto Bytes = Zip->Read(Zip->Entries()[Each]);
		REQUIRE(Bytes);
		CHECK(*Bytes == Files[Each].Bytes);
	}
	const auto None = FZipArchive::Open(MakeHeldSource(WriteZip({})));
	REQUIRE(None);
	CHECK(None->Entries().empty());
}

TEST_CASE("A WAV file keeps its samples and the part that plays again", "[Formats][Mods]")
{
	FWaveFile Wave{2, 44100, {}, std::pair{3u, 9u}};
	for (int16 Each = 0; Each < 20; ++Each) { Wave.Samples.push_back(static_cast<int16>(Each * 1000 - 9000)); }
	const auto Back = ReadWaveFile(WriteWaveFile(Wave));
	REQUIRE(Back);
	CHECK(Back->Channels == 2);
	CHECK(Back->Rate == 44100);
	CHECK(Back->Samples == Wave.Samples);
	CHECK(Back->Loop == Wave.Loop);
	Wave.Loop.reset();
	CHECK_FALSE(ReadWaveFile(WriteWaveFile(Wave))->Loop);

	// Another program's: eight bits a sample, one channel; and floating point.
	const auto Eight = ReadWaveFile(FromHex("524946462700000057415645666d74201000000001000100401f0000401f00000100080064617461030000000080ff00"));
	REQUIRE(Eight);
	CHECK(Eight->Samples == std::vector<int16>{-32768, 0, 32512});
	const auto Floating = ReadWaveFile(FromHex("524946462c00000057415645666d74201000000003000100401f0000007d00000400200064617461080000000000803f000000bf"));
	REQUIRE(Floating);
	CHECK(Floating->Samples == std::vector<int16>{32767, -16384});
	CHECK_FALSE(ReadWaveFile(BytesOf("RIFF....WAVE")));
}

TEST_CASE("Messages go into a text file and come back out of an edited one", "[Formats][Mods]")
{
	const std::vector<std::string> Messages{"Yes", "Two\nlines", "", "Fr\xC3\xA8re"};
	std::vector<std::string> Read(4);
	REQUIRE_FALSE(ReadMessageText(WriteMessageText(Messages), Read));
	CHECK(Read == Messages);

	// What an editor makes of it: its own line ends, a mark at the start, a remark, only what was changed.
	Read = Messages;
	REQUIRE_FALSE(ReadMessageText("\xEF\xBB\xBFmy remark\r\n[1]\r\nThree\r\nmore\r\nlines\r\n\r\n[0]\r\nNo", Read));
	CHECK(Read == std::vector<std::string>{"No", "Three\nmore\nlines", "", "Fr\xC3\xA8re"});
	CHECK(ReadMessageText("[4]\nThere is none", Read));
	CHECK(Read[0] == "No");
}

TEST_CASE("A recording becomes a wave the sound library plays, its samples unchanged", "[Formats][Hca][Mods]")
{
	using namespace Cri;
	FWaveFile Wave{2, 48000, {}, std::nullopt};
	for (std::size_t Frame = 0; Frame < 5000; ++Frame)
	{
		Wave.Samples.push_back(static_cast<int16>(std::lrint(12000.0 * std::sin(static_cast<double>(Frame) * 0.05))));
		Wave.Samples.push_back(static_cast<int16>(static_cast<int32>(Frame) * 7 - 17000));
	}
	const auto Decoded = [](const std::vector<uint8>& Bytes, uint64 Skip) -> std::vector<std::vector<int16>>
	{
		const auto Header = FHcaHeader::Parse(Bytes);
		REQUIRE(Header);
		auto Decoder = FHcaDecoder::Create(*Header);
		REQUIRE(Decoder);
		std::vector<std::vector<int16>> Channels(Header->Channels);
		// The player begins with the block the first sample is in, and skips what stands before it there.
		std::size_t At = Header->HeaderSize + static_cast<std::size_t>(Skip / HcaBlockSamples) * Header->BlockSize;
		Decoder->SetRange(Skip % HcaBlockSamples, Header->Samples() - Skip);
		std::vector<float> Samples(std::size_t{Header->Channels} * HcaSubframeSamples);
		while (!Decoder->IsEnded())
		{
			if (Decoder->WantsBlock())
			{
				REQUIRE_FALSE(Decoder->Feed(std::span(Bytes).subspan(At, Header->BlockSize)));
				At += Header->BlockSize;
			}
			const auto Made = Decoder->Decode(Samples);
			REQUIRE(Made);
			for (std::size_t Channel = 0; Channel < Channels.size(); ++Channel)
			{
				for (std::size_t Each = 0; Each < *Made; ++Each)
				{
					Channels[Channel].push_back(static_cast<int16>(Samples[Channel * HcaSubframeSamples + Each] * 32768.0f));
				}
			}
		}
		return Channels;
	};
	const auto Whole = Decoded(MakePlainWave(Wave, 2, 48000, false), 0);
	REQUIRE(Whole[0].size() == 5000);
	bool bSame = true;
	for (std::size_t Frame = 0; Frame < 5000; ++Frame) { bSame = bSame && Whole[0][Frame] == Wave.Samples[Frame * 2] && Whole[1][Frame] == Wave.Samples[Frame * 2 + 1]; }
	CHECK(bSame);
	const auto Later = Decoded(MakePlainWave(Wave, 2, 48000, false), 1500);
	REQUIRE(Later[1].size() == 3500);
	CHECK(Later[1].front() == Wave.Samples[1500 * 2 + 1]);
	CHECK(Later[1].back() == Wave.Samples.back());

	// One that loops: as a whole, or where it names its loop.
	const auto LoopOf = [](const std::vector<uint8>& Bytes)
	{
		const auto Header = FHcaHeader::Parse(Bytes);
		REQUIRE(Header);
		CHECK(Header->Loops());
		return std::pair{Header->LoopStartSample(), Header->LoopEndSample()};
	};
	CHECK(LoopOf(MakePlainWave(Wave, 2, 48000, true)) == std::pair{uint64{0}, uint64{5000}});
	Wave.Loop = {1234, 4096};
	CHECK(LoopOf(MakePlainWave(Wave, 2, 48000, true)) == std::pair{uint64{1234}, uint64{4096}});
	CHECK_FALSE(FHcaHeader::Parse(MakePlainWave(Wave, 2, 48000, false))->Loops());

	// For a voice of one channel both are laid together; and more frames a second than it takes become fewer, as loud as before.
	const auto Alone = Decoded(MakePlainWave(Wave, 1, 48000, false), 0);
	REQUIRE(Alone.size() == 1);
	CHECK(Alone[0][100] == (Wave.Samples[200] + Wave.Samples[201]) / 2);
	Wave.Rate = 96000;
	const std::vector<uint8> Slow = MakePlainWave(Wave, 2, 48000, true);
	CHECK(FHcaHeader::Parse(Slow)->Rate == 48000);
	CHECK(LoopOf(Slow) == std::pair{uint64{617}, uint64{2048}});
	const auto Half = Decoded(Slow, 0);
	REQUIRE(Half[0].size() == 2500);
	CHECK(std::abs(Half[0][1000] - Wave.Samples[4000]) < 40);
	CHECK(std::abs(Half[1][1200] - Wave.Samples[4801]) < 40);
}
