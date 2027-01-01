#include "Formats/Ftex.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"
#include "Foundation/Sha1.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace Psypher;

namespace
{
	/** A picture of one texture: the container, its entry and the texture behind its kind's header (four bytes, the
	 * literal's terminator the fourth of "gtf"). */
	std::vector<uint8> Picture(const char* Kind, const std::string& Name, const std::vector<uint8>& Texture)
	{
		std::vector<uint8> Bytes(0xC0 + Texture.size());
		std::copy_n("FTEX", 4, Bytes.begin());
		LittleEndian::WriteU32(Bytes, 4, static_cast<uint32>(0x40 + Texture.size()));
		LittleEndian::WriteU32(Bytes, 8, 0x80);
		LittleEndian::WriteU16(Bytes, 0xC, 1);
		std::copy(Name.begin(), Name.end(), Bytes.begin() + 0x20);
		LittleEndian::WriteU32(Bytes, 0x44, static_cast<uint32>(Texture.size()));
		std::copy_n(Kind, 4, Bytes.begin() + 0x80);
		LittleEndian::WriteU32(Bytes, 0x84, static_cast<uint32>(Texture.size()));
		LittleEndian::WriteU32(Bytes, 0x88, 0x40);
		std::copy(Texture.begin(), Texture.end(), Bytes.begin() + 0xC0);
		return Bytes;
	}

	/** An 8 x 8 DXT5 texture of two mipmap levels, each block's bytes its number. */
	std::vector<uint8> Gtf(uint8 Format = 0x88)
	{
		std::vector<uint8> Bytes(0x80 + 5 * 16);
		BigEndian::WriteU32(Bytes, 0, 0x02010100);
		BigEndian::WriteU32(Bytes, 4, 5 * 16);
		BigEndian::WriteU32(Bytes, 8, 1);
		BigEndian::WriteU32(Bytes, 0x10, 0x80);
		BigEndian::WriteU32(Bytes, 0x14, 5 * 16);
		Bytes[0x18] = Format;
		Bytes[0x19] = 2;
		Bytes[0x1A] = 2;
		BigEndian::WriteU32(Bytes, 0x1C, 0xAAE4);
		BigEndian::WriteU16(Bytes, 0x20, 8);
		BigEndian::WriteU16(Bytes, 0x22, 8);
		BigEndian::WriteU16(Bytes, 0x24, 1);
		for (std::size_t Index = 0; Index < 5 * 16; ++Index)
		{
			Bytes[0x80 + Index] = static_cast<uint8>(Index / 16);
		}
		return Bytes;
	}

	/** A 4 x 2 A8R8G8B8 texture, swizzled: the texel at index I stored alpha 0xA0 + I, red I, green 0x40 + I, blue
	 * 0x80 + I. */
	std::vector<uint8> SwizzledGtf(uint8 Format = 0x85)
	{
		std::vector<uint8> Bytes = Gtf(Format);
		Bytes.resize(0x80 + 8 * 4);
		BigEndian::WriteU32(Bytes, 4, 8 * 4);
		BigEndian::WriteU32(Bytes, 0x14, 8 * 4);
		Bytes[0x19] = 1;
		BigEndian::WriteU16(Bytes, 0x20, 4);
		BigEndian::WriteU16(Bytes, 0x22, 2);
		for (uint8 Index = 0; Index < 8; ++Index)
		{
			const uint8 Texel[] = {static_cast<uint8>(0xA0 + Index), Index, static_cast<uint8>(0x40 + Index), static_cast<uint8>(0x80 + Index)};
			std::copy(std::begin(Texel), std::end(Texel), Bytes.begin() + 0x80 + Index * 4);
		}
		return Bytes;
	}

	/** A 16 x 8 BC3 texture in the thin 1D layout (one micro tile), each tiled block's bytes its place in the tile. */
	std::vector<uint8> Gnf(uint32 TileMode = 13, uint32 DataFormat = 0x25)
	{
		std::vector<uint8> Bytes(0x100 + 64 * 16);
		std::copy_n("GNF ", 4, Bytes.begin());
		LittleEndian::WriteU32(Bytes, 4, 0xF8);
		Bytes[8] = 2;
		Bytes[9] = 1;
		Bytes[10] = 8;
		LittleEndian::WriteU32(Bytes, 0xC, static_cast<uint32>(Bytes.size()));
		LittleEndian::WriteU32(Bytes, 0x14, DataFormat << 20);
		LittleEndian::WriteU32(Bytes, 0x18, (16 - 1) | (8 - 1) << 14);
		LittleEndian::WriteU32(Bytes, 0x1C, 0xFAC | TileMode << 20 | 9u << 28);
		LittleEndian::WriteU32(Bytes, 0x20, (16 - 1) << 13);
		LittleEndian::WriteU32(Bytes, 0x2C, 64 * 16);
		for (std::size_t Index = 0; Index < 64 * 16; ++Index)
		{
			Bytes[0x100 + Index] = static_cast<uint8>(Index / 16);
		}
		return Bytes;
	}
}

TEST_CASE("A PS3 picture's texture reads with each mipmap level's blocks", "[Formats][Ftex]")
{
	const TResult<std::vector<FTexture>> Textures = ReadFtex(Picture("gtf", "Sample.dds", Gtf()));
	REQUIRE(Textures);
	REQUIRE(Textures->size() == 1);
	const FTexture& Texture = Textures->front();
	CHECK(Texture.Name == "Sample.dds");
	CHECK(Texture.Format == ETextureFormat::Bc3);
	CHECK(Texture.Width == 8);
	CHECK(Texture.Height == 8);
	REQUIRE(Texture.Levels.size() == 2);
	REQUIRE(Texture.Levels[0].size() == 4 * 16);
	REQUIRE(Texture.Levels[1].size() == 16);
	CHECK(Texture.Levels[0][3 * 16] == 3);
	CHECK(Texture.Levels[1][15] == 4);
}

TEST_CASE("A PS3 picture's uncompressed texture reads unswizzled into rows of RGBA", "[Formats][Ftex]")
{
	const TResult<std::vector<FTexture>> Textures = ReadFtex(Picture("gtf", "Sample.dds", SwizzledGtf()));
	REQUIRE(Textures);
	const FTexture& Texture = Textures->front();
	CHECK(Texture.Format == ETextureFormat::Rgba8);
	REQUIRE(Texture.Levels.size() == 1);
	REQUIRE(Texture.Levels[0].size() == 8 * 4);
	// The index interleaves x0, y0, x1: x 3, y 1 is texel 7, x 2, y 0 texel 4.
	const auto Texel = [&](uint32 X, uint32 Y) { return std::vector<uint8>(Texture.Levels[0].begin() + (Y * 4 + X) * 4, Texture.Levels[0].begin() + (Y * 4 + X) * 4 + 4); };
	CHECK(Texel(3, 1) == std::vector<uint8>{7, 0x47, 0x87, 0xA7});
	CHECK(Texel(2, 0) == std::vector<uint8>{4, 0x44, 0x84, 0xA4});
	CHECK(Texel(0, 1) == std::vector<uint8>{2, 0x42, 0x82, 0xA2});
	// The RSX's linear form of the format is not one the game's pictures use.
	CHECK_FALSE(ReadFtex(Picture("gtf", "Sample.dds", SwizzledGtf(0x85 | 0x20))));
}

TEST_CASE("A PS4 picture's texture reads untiled into rows of blocks", "[Formats][Ftex]")
{
	const TResult<std::vector<FTexture>> Textures = ReadFtex(Picture("FTX0", "Sample.gnf", Gnf()));
	REQUIRE(Textures);
	const FTexture& Texture = Textures->front();
	CHECK(Texture.Format == ETextureFormat::Bc3);
	CHECK(Texture.Width == 16);
	CHECK(Texture.Height == 8);
	REQUIRE(Texture.Levels.size() == 1);
	REQUIRE(Texture.Levels[0].size() == 4 * 2 * 16);
	const auto Block = [&](uint32 X, uint32 Y) { return Texture.Levels[0][(Y * 4 + X) * 16]; };
	CHECK(Block(1, 0) == 1);
	CHECK(Block(2, 0) == 4);
	CHECK(Block(3, 0) == 5);
	CHECK(Block(0, 1) == 2);
	CHECK(Block(3, 1) == 7);
}

TEST_CASE("A picture's name fills its whole field when it is long", "[Formats][Ftex]")
{
	const std::string Name = "HD_ArchiveFrame01_arranged022.dd";
	const TResult<std::vector<FTexture>> Textures = ReadFtex(Picture("gtf", Name, Gtf()));
	REQUIRE(Textures);
	CHECK(Textures->front().Name == Name);
}

TEST_CASE("A damaged or foreign picture is refused", "[Formats][Ftex]")
{
	std::vector<uint8> Good = Picture("gtf", "Sample.dds", Gtf());
	CHECK_FALSE(ReadFtex(std::vector<uint8>(Good.begin(), Good.end() - 1)));
	CHECK_FALSE(ReadFtex(std::vector<uint8>(Good.begin(), Good.begin() + 0x90)));
	CHECK_FALSE(ReadFtex(Picture("PNG ", "Sample.png", Gtf())));
	CHECK_FALSE(ReadFtex(Picture("gtf", "Sample.dds", Gtf(0x81))));
	CHECK_FALSE(ReadFtex(Picture("FTX0", "Sample.gnf", Gnf(14))));
	CHECK_FALSE(ReadFtex(Picture("FTX0", "Sample.gnf", Gnf(13, 0x23))));
	Good[0] = 'X';
	CHECK_FALSE(ReadFtex(Good));
}

namespace
{
	std::vector<FTexture> RefinedPicture(EReleaseId Id, std::string_view Path)
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const TResult<std::vector<uint8>> Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		TResult<std::vector<FTexture>> Textures = ReadFtex(*Bytes);
		REQUIRE(Textures);
		return std::move(*Textures);
	}

	std::string Sha1Of(const std::vector<uint8>& Bytes)
	{
		return FSha1::ToHex(FSha1::Hash(Bytes));
	}
}

// The expected blocks are those the original's pictures hold, untiled on the PS4 by the GPU's own layout; the two
// consoles' copies are the same art, each compressed apart, so their blocks differ.
TEST_CASE("The PS3's pictures read as the game stores them", "[Formats][Ftex][GameData]")
{
	const std::vector<FTexture> Oswald = RefinedPicture(EReleaseId::PlayStation3America, "DramaObj/HD_Oswald_NPC.ftx");
	REQUIRE(Oswald.size() == 1);
	CHECK(Oswald[0].Name == "HD_Oswald_NPC_arranged000.dds");
	CHECK(Oswald[0].Format == ETextureFormat::Bc3);
	CHECK(Oswald[0].Width == 1024);
	CHECK(Oswald[0].Height == 512);
	REQUIRE(Oswald[0].Levels.size() == 1);
	CHECK(Sha1Of(Oswald[0].Levels[0]) == "dba2009b2dbf2e611ca54df96fa79b5679b0d182");

	const std::vector<FTexture> Frame = RefinedPicture(EReleaseId::PlayStation3America, "GUI/HD_ArchiveFrame01_02.ftx");
	REQUIRE(Frame.size() == 60);
	CHECK(Frame[0].Name == "ArchiveFrame01_Dummy.dds");
	CHECK(Frame[0].Width == 4);
	CHECK(Frame[2].Name == "HD_ArchiveFrame01_arranged022.dd");
	CHECK(Frame[2].Width == 512);
	CHECK(Frame[2].Height == 256);
	CHECK(Sha1Of(Frame[2].Levels[0]) == "57233737d6adc9610dbc86abc1c60234b3e063c5");

	// The PS3's one uncompressed picture (the PS4 has it compressed).
	const std::vector<FTexture> Cook = RefinedPicture(EReleaseId::PlayStation3America, "Character/HD_Cook03.ftx");
	REQUIRE(Cook.size() == 3);
	CHECK(Cook[0].Format == ETextureFormat::Rgba8);
	CHECK(Cook[0].Width == 1024);
	CHECK(Cook[0].Height == 1024);
	CHECK(Sha1Of(Cook[0].Levels[0]) == "1df779e0dba634932f8fce0f6f9a08e7e9bcb352");
	CHECK(Sha1Of(Cook[2].Levels[0]) == "4d47f4cb76e544fb40c8bbc1c5039d7edf814bb3");
}

TEST_CASE("The PS4's pictures read untiled", "[Formats][Ftex][GameData]")
{
	const std::vector<FTexture> Oswald = RefinedPicture(EReleaseId::PlayStation4Europe, "DramaObj/HD_Oswald_NPC.ftx");
	REQUIRE(Oswald.size() == 1);
	CHECK(Oswald[0].Name == "HD_Oswald_NPC_arranged000.gnf");
	CHECK(Oswald[0].Format == ETextureFormat::Bc3);
	CHECK(Oswald[0].Width == 1024);
	CHECK(Oswald[0].Height == 512);
	REQUIRE(Oswald[0].Levels.size() == 1);
	CHECK(Sha1Of(Oswald[0].Levels[0]) == "84b611fc25eb7913f48c0aeb381a9a789ac4a55b");

	const std::vector<FTexture> Frame = RefinedPicture(EReleaseId::PlayStation4Europe, "GUI/HD_ArchiveFrame01_02.ftx");
	REQUIRE(Frame.size() == 60);
	CHECK(Frame[2].Width == 512);
	CHECK(Sha1Of(Frame[2].Levels[0]) == "49b9a865ae0d85fb7b86f73d8c835a9e81d1daaf");
}
