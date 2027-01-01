#include "Text/GameTables.h"

#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <cstring>
#include <string_view>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** A table digested whole: its grid, then every glyph of its pages by character. */
	std::string TableDigest(const FGlyphTable& Table)
	{
		FOutcome Outcome;
		for (const uint8 Value : {Table.CellWidth, Table.CellHeight, Table.PadAcross, Table.PadDown, Table.Columns, Table.Rows})
		{
			Outcome.U8(Value);
		}
		for (uint32 Character = 0; Character < 0x10000; ++Character)
		{
			if (const FGlyph* Glyph = Table.Find(static_cast<uint16>(Character)))
			{
				Outcome.U16(Character);
				Outcome.U16(Glyph->Cell);
				Outcome.U8(Glyph->Width);
				Outcome.U8(static_cast<uint8>(Glyph->Offset));
				Outcome.U8(static_cast<uint8>(Glyph->Rise));
			}
		}
		return Outcome.Digest();
	}
}

// The expected digests are the original's tables, as each release's program holds them once started.
TEST_CASE("Each release's fonts are its program's glyph tables", "[Text]")
{
	constexpr std::array<std::array<std::string_view, 6>, 2> Expected = {{
		{"cd45929429ad1794", "1796353c8fd318a5", "cf23c0c6d23de574", "db653ab981172f80", "fc4a381970e36c81", "ecc34ef3480428d6"},
		{"8f5f9b25c1b7c1a9", "e391dff49a17dfb5", "7629c4e302d025ea", "0a7cb550d72c8af5", "a6f8ba0a08827909", "9fc8437cdf6c4c7b"},
	}};
	for (const EReleaseId Release : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		for (const EGameFont Font : {EGameFont::A, EGameFont::B, EGameFont::C})
		{
			const FGameFontTables& Tables = GameFontTables(Release, Font);
			const std::size_t Index = static_cast<std::size_t>(Font) * 2;
			INFO("release " << static_cast<int>(Release) << " font " << static_cast<int>(Font));
			CHECK(TableDigest(Tables.Layout) == Expected[static_cast<std::size_t>(Release)][Index]);
			CHECK(TableDigest(Tables.Drawing) == Expected[static_cast<std::size_t>(Release)][Index + 1]);
		}
	}
}

TEST_CASE("The PS4's start-up gives the curly quotes the straight ones' glyphs, but not in font C's layout", "[Text]")
{
	const FGameFontTables& A = GameFontTables(EReleaseId::PlayStation4Europe, EGameFont::A);
	CHECK(A.Layout.Find(0x201C)->Width == A.Layout.Find('"')->Width);
	CHECK(A.Drawing.Find(0x201D)->Cell == A.Drawing.Find('"')->Cell);

	const FGameFontTables& C = GameFontTables(EReleaseId::PlayStation4Europe, EGameFont::C);
	CHECK(C.Drawing.Find(0x201C)->Cell == C.Drawing.Find('"')->Cell);
	CHECK(C.Layout.Find(0x201C)->Width == 30);
	CHECK(C.Layout.Find('"')->Width == 15);

	// The PS3's tables are as its program stores them.
	CHECK(GameFontTables(EReleaseId::PlayStation3America, EGameFont::A).Layout.Find(0x201C)->Width == 30);
}

TEST_CASE("The quarter sine and the Shift-JIS table are the programs'", "[Text]")
{
	const std::span<const float> Quarter = GameQuarterSine();
	REQUIRE(Quarter.size() == QuarterSineSize);
	CHECK(Quarter[0] == 0.0f);
	CHECK(Quarter[0x2000] == 0.707107f);
	CHECK(Quarter[0x4000] == 1.0f);
	FOutcome Sine;
	for (const float Value : Quarter)
	{
		uint32 Bits = 0;
		std::memcpy(&Bits, &Value, sizeof(Bits));
		Sine.U32(Bits);
	}
	CHECK(Sine.Digest() == "c2b0777bdf65b014");

	const FShiftJisTable& ShiftJis = GameShiftJisTable();
	CHECK(ShiftJis.TrailsOf[0x81][0x40] == 0x3000);
	CHECK(ShiftJis.TrailsOf[0x82][0x9F] == 0x3041);
	CHECK(ShiftJis.TrailsOf[0x82][0xA0] == 0x3042);
	CHECK(ShiftJis.TrailsOf[0xFC].empty());
	FOutcome Table;
	for (uint32 Lead = 0; Lead < 256; ++Lead)
	{
		const std::vector<uint16>& Trails = ShiftJis.TrailsOf[Lead];
		if (!Trails.empty())
		{
			Table.U8(Lead);
			for (const uint16 Character : Trails)
			{
				Table.U16(Character);
			}
		}
	}
	CHECK(Table.Digest() == "29e3c6a91f769d4f");
}
