#include "Text/ClassicText.h"

#include "Formats/MessageSheet.h"
#include "Games/GameFiles.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/ClassicTextCases.h"
#include "Support/ClassicTextDigests.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Text/GameTables.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	void Float(FOutcome& Outcome, float Value)
	{
		Outcome.U32(Simulation::FloatBits(Value));
	}

	/** A Classic text laid out, digested as the oracle's script digests the original's: its result, its glyphs
	 * counted and strokes placed, its width, height, reveal's end and mark, then every counted glyph. A fault's digest
	 * is the fault's. */
	void Digest(FOutcome& Outcome, const FClassicTextLayout& Layout)
	{
		if (Layout.bFaulted)
		{
			for (const char Letter : std::string_view("FAULT"))
			{
				Outcome.U8(static_cast<uint8>(Letter));
			}
			return;
		}
		Outcome.U32(static_cast<uint32>(Layout.Result));
		Outcome.U16(static_cast<uint32>(Layout.Glyphs.size()));
		Outcome.U16(Layout.Strokes);
		Float(Outcome, Layout.Width);
		Float(Outcome, Layout.Height);
		Outcome.U32(static_cast<uint32>(Layout.RevealEnd));
		Outcome.U32(static_cast<uint32>(Layout.Mark));
		for (const FClassicGlyph& Glyph : Layout.Glyphs)
		{
			Outcome.U8(Glyph.Flags);
			Outcome.U8(Glyph.Size);
			Outcome.U8(Glyph.Page);
			Outcome.U16(Glyph.Start);
			Outcome.U16(static_cast<uint16>(Glyph.Fade));
			Float(Outcome, Glyph.X);
			Float(Outcome, Glyph.Width);
			Float(Outcome, Glyph.Y);
			Float(Outcome, Glyph.Height);
			Outcome.U32(static_cast<uint32>(Glyph.Cell));
			for (const uint8 Channel : Glyph.Colour)
			{
				Outcome.U8(Channel);
			}
			Float(Outcome, Glyph.Scale);
			Outcome.U32(static_cast<uint32>(Glyph.Icon));
			Outcome.U16(Glyph.Character);
			Outcome.U8(Glyph.Glyph != nullptr ? 1 : 0);
			Float(Outcome, Glyph.Advance);
		}
	}

	FClassicTextSettings PlayStation4Settings(const FGlyphTable& Font)
	{
		FClassicTextSettings Settings;
		Settings.Font = &Font;
		Settings.Tables = &GameClassicTextTables(EReleaseId::PlayStation4Europe);
		return Settings;
	}
}

// The expected digests are the original's, made by the oracle.
TEST_CASE("Classic's lettering lays text out as the original does", "[Text][ClassicText]")
{
	for (uint32 Index = 0; Index < ClassicTextDigests::Layouts.size(); ++Index)
	{
		const FClassicTextCase Case = MakeClassicTextCase(Index);
		FClassicTextSettings Settings = PlayStation4Settings(Case.Font);
		Settings.WidthFactor = Case.WidthFactor;
		Settings.bSwapConfirm = Case.bSwapConfirm;
		FOutcome Outcome;
		Digest(Outcome, LayOutClassicText(Case.Text, Case.Style, Settings));
		INFO("case " << Index);
		CHECK(Outcome.Digest() == ClassicTextDigests::Layouts[Index]);
	}
}

namespace
{
	/** A frame of a Classic text drawn, digested as the oracle's script digests the original's: its result, whether
	 * its display item was made and, if so, its origin, its scale, its quads and its icons; then its box. */
	void Digest(FOutcome& Outcome, const FClassicTextFrame& Frame, const FClassicTextBox* Box)
	{
		Outcome.U32(static_cast<uint32>(Frame.Result));
		Outcome.U8(Frame.bDrawn ? 1 : 0);
		if (Frame.bDrawn)
		{
			Float(Outcome, Frame.X);
			Float(Outcome, Frame.Y);
			Float(Outcome, Frame.Scale);
			Outcome.U32(static_cast<uint32>(Frame.Quads.size()));
			for (const FClassicQuad& Quad : Frame.Quads)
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
				Outcome.U8(Quad.Page);
			}
			Outcome.U32(static_cast<uint32>(Frame.Icons.size()));
			for (const FClassicIconFrame& Icon : Frame.Icons)
			{
				Outcome.U16(Icon.Animation);
				Float(Outcome, Icon.Time);
				Float(Outcome, Icon.Scale);
				Outcome.U8(Icon.Alpha);
				Outcome.U8(Icon.bPlaced ? 1 : 0);
				if (Icon.bPlaced)
				{
					Float(Outcome, Icon.X);
					Float(Outcome, Icon.Y);
				}
			}
		}
		if (Box != nullptr)
		{
			Outcome.U32(static_cast<uint32>(Box->Clock));
			Outcome.U32(Box->Flags);
			Outcome.U16(Box->FadeLeft);
		}
	}
}

// The expected digests are the original's, made by the oracle.
TEST_CASE("Classic's lettering draws text as the original does", "[Text][ClassicText]")
{
	for (uint32 Index = 0; Index < ClassicTextDigests::Draws.size(); ++Index)
	{
		FClassicDrawCase Case = MakeClassicDrawCase(Index);
		const FClassicTextCase Text = MakeClassicTextCase(Case.Layout);
		FClassicTextSettings Settings = PlayStation4Settings(Text.Font);
		Settings.WidthFactor = Text.WidthFactor;
		Settings.bSwapConfirm = Text.bSwapConfirm;
		const FClassicTextLayout Layout = LayOutClassicText(Text.Text, Text.Style, Settings);
		FOutcome Outcome;
		if (Layout.bFaulted)
		{
			Digest(Outcome, Layout);
		}
		else
		{
			FClassicTextBox* const Box = Case.bBoxed ? &Case.Box : nullptr;
			for (const auto& [Kind, Value] : Case.Frames)
			{
				if (Kind == EClassicFrame::FadeOut)
				{
					Case.Box.Flags |= EClassicTextBoxFlags::FadingOut;
					Case.Box.FadeLeft = static_cast<uint16>(Value);
				}
				Case.Drawing.Copy = static_cast<uint8>(Kind == EClassicFrame::Copy ? Value : 0);
				Digest(Outcome, DrawClassicText(Layout, Case.Placement, Box, Case.Drawing, Settings), Box);
			}
		}
		INFO("case " << Index);
		CHECK(Outcome.Digest() == ClassicTextDigests::Draws[Index]);
	}
}

TEST_CASE("Classic's lettering counts letters through its markup", "[Text][ClassicText]")
{
	CHECK(CountClassicLetters("", false) == 0);
	CHECK(CountClassicLetters("ab\ncd\r", false) == 4);
	CHECK(CountClassicLetters("ab\ncd\r", true) == 5);
	// Written out, a code's parentheses are skipped and an icon counts; as bytes, a code's bytes are skipped.
	CHECK(CountClassicLetters("@c(1,2,3)a@#(5)@/c", false) == 2);
	CHECK(CountClassicLetters("*c\x01\x02\x03" "a*X\x05" "b", false) == 2);
	CHECK(CountClassicLetters("@@**", false) == 2);
	// Once an @ has come, the counting reads every code written out: a code it knows only as bytes is unknown.
	CHECK(CountClassicLetters("*C", false) == EClassicTextResult::UnknownCode);
	CHECK(CountClassicLetters("@C*C", false) == 0);
	CHECK(CountClassicLetters("@q", false) == EClassicTextResult::UnknownCode);
	// A backslash and an n count as two letters, though the layout makes a line break of them.
	CHECK(CountClassicLetters("a\\nb", false) == 4);
	// An argument list never closed is read past the text's end, where the original faults.
	CHECK_FALSE(CountClassicLetters("@w(", false));
}

TEST_CASE("Classic's lettering's tables are each release's own", "[Text][ClassicText]")
{
	const FClassicTextTables& PlayStation3 = GameClassicTextTables(EReleaseId::PlayStation3America);
	const FClassicTextTables& PlayStation4 = GameClassicTextTables(EReleaseId::PlayStation4Europe);
	REQUIRE(PlayStation3.Icons.size() == 45);
	REQUIRE(PlayStation4.Icons.size() == 45);
	CHECK(PlayStation4.Icons[0].Animation == 6);
	CHECK(PlayStation3.Icons[0].Animation == 5);
	CHECK(PlayStation4.Icons[9].Width == 42.0f);
	CHECK(PlayStation3.Icons[9].Width == 37.0f);
	CHECK(PlayStation4.Sizes.size() == 10);
	CHECK(PlayStation4.Sizes[2] == 11);
	CHECK(ClassicPopLength(PlayStation4.Pop) == 11);
	CHECK(PlayStation3.Palette.size() == PlayStation4.Palette.size());
}

TEST_CASE("Classic's lettering lays out every message of its sheets as the original does", "[Text][ClassicText][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Classic));
	const FGameFontTables& Fonts = GameFontTables(EReleaseId::PlayStation4Europe, EGameFont::B);
	const FClassicTextSettings Settings = PlayStation4Settings(Fonts.Drawing);
	FClassicTextStyle Style;
	Style.Step = 1;
	Style.Fade = 18;
	for (const auto& [Name, Expected] : ClassicTextDigests::Sheets)
	{
		const TResult<std::vector<uint8>> Bytes = Files->Read(Name);
		REQUIRE(Bytes);
		const TResult<FMessageSheet> Sheet = ReadClassicMessageSheet(*Bytes);
		REQUIRE(Sheet);
		FOutcome Outcome;
		for (const std::string& Message : Sheet->Messages)
		{
			const FClassicTextLayout Layout = LayOutClassicText(Message, Style, Settings);
			Digest(Outcome, Layout);
			// Every message laid out has as many glyphs placed as counted: none is drawn short (the original stops
			// drawing at a glyph never placed).
			if (!Layout.bFaulted && Layout.Result >= 0)
			{
				INFO(Name << ": " << Message);
				CHECK(std::all_of(Layout.Glyphs.begin(), Layout.Glyphs.end(),
					[](const FClassicGlyph& Glyph) { return Glyph.Glyph != nullptr; }));
			}
		}
		INFO(Name);
		CHECK(Outcome.Digest() == Expected);
	}
}
