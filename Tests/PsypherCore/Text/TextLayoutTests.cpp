#include "Text/TextLayout.h"

#include "Formats/MessageSheet.h"
#include "Games/GameFiles.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/TextCases.h"
#include "Support/TextDigests.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	void Float(FOutcome& Outcome, float Value)
	{
		Outcome.U32(Simulation::FloatBits(Value));
	}

	/** A text laid out, digested as the oracle's script digests the original's: the string as left, every quad (an
	 * icon's place's page as zero), each line's width, the widest, the height, the reveal's end and clock. */
	std::string Digest(std::string& Text, const FTextSettings& Settings);

	std::string LayoutDigest(uint32 Index)
	{
		static const std::vector<float> Quarter = MakeTextQuarterSine();
		static const FShiftJisTable ShiftJis = MakeTextShiftJis();
		FTextCase Case = MakeTextCase(Index);
		FTextSettings Settings;
		Settings.Flags = Case.Flags;
		Settings.WrapWidth = Case.WrapWidth;
		Settings.WidthFactor = Case.WidthFactor;
		Settings.Decoding = Case.bUtf8 ? ETextDecoding::Utf8 : ETextDecoding::ShiftJis;
		Settings.Style = Case.Style;
		Settings.Layout = &Case.Layout;
		Settings.Drawing = Case.Drawing ? &*Case.Drawing : nullptr;
		Settings.bTrimCells = Case.bTrimCells;
		Settings.Palette = Case.Palette;
		Settings.Placements = Case.Placements;
		Settings.bPlacementsDown = Case.bPlacementsDown;
		Settings.QuarterSine = Quarter;
		Settings.ShiftJis = &ShiftJis;
		return Digest(Case.Text, Settings);
	}

	std::string Digest(std::string& Text, const FTextSettings& Settings)
	{
		const FTextLayout Layout = LayOutText(Text, Settings);

		FOutcome Outcome;
		Outcome.U32(static_cast<uint32>(Text.size()));
		for (const char Byte : Text)
		{
			Outcome.U8(static_cast<uint8>(Byte));
		}
		Outcome.U32(static_cast<uint32>(Layout.Quads.size()));
		for (const FGlyphQuad& Quad : Layout.Quads)
		{
			for (const float Value : Quad.Corners)
			{
				Float(Outcome, Value);
			}
			for (const float Value : Quad.TexCoords)
			{
				Float(Outcome, Value);
			}
			for (const uint8 Channel : Quad.Colour)
			{
				Outcome.U8(Channel);
			}
			Outcome.U8(Quad.Character == 0xFFFF ? 0 : Quad.Page);
			Outcome.U8(Quad.Kind);
			Outcome.U8(Quad.Mark);
			Float(Outcome, Quad.PenX);
			Float(Outcome, Quad.PenY);
			Float(Outcome, Quad.ScaleX);
			Float(Outcome, Quad.ScaleY);
			Outcome.U16(Quad.Start);
			Outcome.U16(Quad.Fade);
			Outcome.U16(static_cast<uint16>(Quad.Line));
			Outcome.U8(Quad.Reveal);
			Outcome.U8(Quad.IconSlot);
			Outcome.U16(Quad.Character);
		}
		Outcome.U32(static_cast<uint32>(Layout.LineWidths.size()));
		for (const float Width : Layout.LineWidths)
		{
			Float(Outcome, Width);
		}
		Float(Outcome, Layout.Width);
		Float(Outcome, Layout.Height);
		Float(Outcome, Layout.RevealEnd);
		Float(Outcome, Layout.RevealClock);
		return Outcome.Digest();
	}
}

TEST_CASE("Texts lay out as the original's text object lays them out", "[Text][Oracle]")
{
	for (uint32 Index = 0; Index < TextDigests::Layout.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(LayoutDigest(Index) == TextDigests::Layout[Index]);
	}
}

// The game's own messages on its own fonts: the PS4's tables as its start-up leaves them, its quarter sine and
// Shift-JIS table, the settings of the Refined interface's text class (proportional, UTF-8, its width factor).
TEST_CASE("The game's messages lay out on its fonts as the original lays them out", "[Text][Oracle][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	for (uint32 Index = 0; Index < TextMessageCases.size(); ++Index)
	{
		const FTextMessageCase& Case = TextMessageCases[Index];
		INFO("message case " << Index);
		TResult<FGameFiles> Files = FGameFiles::Open(Release, Case.Language);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const TResult<std::vector<uint8>> Bytes = Files->Read(Case.Sheet);
		REQUIRE(Bytes);
		const TResult<FMessageSheet> Sheet = ReadMessageSheet(*Bytes, EPlatform::PlayStation4);
		REQUIRE(Sheet);
		REQUIRE(Case.Message < Sheet->Messages.size());
		std::string Text = Sheet->Messages[Case.Message];

		const FGameFontTables& Font = GameFontTables(EReleaseId::PlayStation4Europe, Case.Font);
		FTextSettings Settings;
		Settings.Flags = ETextFlags::Proportional | ETextFlags::KeepFullStop;
		Settings.WrapWidth = Case.WrapWidth;
		Settings.WidthFactor = Case.Font == EGameFont::C ? 1.0f : 0.9f;
		Settings.Decoding = ETextDecoding::Utf8;
		Settings.Layout = &Font.Layout;
		Settings.Drawing = &Font.Drawing;
		Settings.QuarterSine = GameQuarterSine();
		Settings.ShiftJis = &GameShiftJisTable();
		CHECK(Digest(Text, Settings) == TextDigests::Message[Index]);
	}
}

TEST_CASE("A text's markup sets its letters' style", "[Text]")
{
	FGlyphTable Font;
	Font.CellWidth = 20;
	Font.CellHeight = 24;
	Font.Columns = 16;
	Font.Rows = 16;
	Font.PageOf[0] = 0;
	std::array<FGlyph, 256>& Glyphs = Font.Pages.emplace_back();
	for (uint32 Character = 0; Character < 256; ++Character)
	{
		Glyphs[Character] = {static_cast<uint16>(Character), 10, 1, 0};
	}
	FTextSettings Settings;
	Settings.Flags = ETextFlags::Proportional;
	Settings.Decoding = ETextDecoding::Utf8;
	Settings.Layout = &Font;

	std::string Text = "a@c(1,2,3)b@/c@@";
	const FTextLayout Layout = LayOutText(Text, Settings);
	REQUIRE(Layout.Quads.size() == 3);
	CHECK(Layout.Quads[0].Character == 'a');
	CHECK(Layout.Quads[1].Colour == std::array<uint8, 4>{1, 2, 3, 255});
	CHECK(Layout.Quads[2].Character == '@');
	CHECK(Layout.Quads[2].Colour == std::array<uint8, 4>{255, 255, 255, 255});
	// Each letter's advance is its width and offset, the spacing after it and the kerning less its offset.
	CHECK(Layout.Quads[1].PenX == Layout.Quads[0].PenX + 11.0f + 1.0f - 1.0f);
	CHECK(Layout.Quads[2].Start == 4);

	std::string Wrapped = "one two three";
	Settings.WrapWidth = 20.0f;
	const FTextLayout WrappedLayout = LayOutText(Wrapped, Settings);
	CHECK(Wrapped == "one\ntwo\nthree");
	CHECK(WrappedLayout.LineWidths.size() == 3);
}
