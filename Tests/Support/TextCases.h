#pragma once

#include "Foundation/Types.h"
#include "Games/GameId.h"
#include "Support/XorShift32.h"
#include "Text/GameTables.h"
#include "Text/GlyphTable.h"
#include "Text/TextLayout.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Tests
{
	/**
	 * A text layout test's case: a font of its own, a text object's settings and a string, drawn from the case's numbers
	 * in the order the oracle's script draws them, so both sides build the same case.
	 */
	struct FTextCase
	{
		FGlyphTable Layout;
		std::optional<FGlyphTable> Drawing;
		uint32 Flags = 0;
		float WrapWidth = 0.0f;
		float WidthFactor = 1.0f;
		bool bUtf8 = false;
		FTextStyle Style;
		bool bTrimCells = true;
		std::vector<std::array<uint8, 4>> Palette;
		std::vector<FCharacterPlacement> Placements;
		bool bPlacementsDown = false;
		std::string Text;
	};

	namespace TextCaseDetail
	{
		constexpr uint32 Seed = 0x54455854u;
		constexpr uint32 SineSeed = 0x51534E45u;
		constexpr uint32 ShiftJisSeed = 0x534A4953u;
		constexpr std::array<uint8, 4> ShiftJisLeads = {0x81, 0x82, 0x88, 0xE0};
		constexpr std::array<uint8, 5> OptionalPages = {0x01, 0x20, 0x30, 0x4E, 0xFF};

		inline int32 Signed(FXorShift32& Random, uint32 Span)
		{
			return static_cast<int32>(Random.Below(Span)) - static_cast<int32>(Span / 2);
		}

		inline FGlyphTable MakeTable(FXorShift32& Random)
		{
			FGlyphTable Table;
			Table.CellWidth = static_cast<uint8>(8 + Random.Below(80));
			Table.CellHeight = static_cast<uint8>(8 + Random.Below(80));
			Table.PadAcross = static_cast<uint8>(Random.Below(6));
			Table.PadDown = static_cast<uint8>(Random.Below(6));
			Table.Columns = static_cast<uint8>(1 + Random.Below(31));
			Table.Rows = static_cast<uint8>(1 + Random.Below(31));
			std::vector<uint8> Pages = {0};
			for (const uint8 Page : OptionalPages)
			{
				if (Random.Below(2) != 0)
				{
					Pages.push_back(Page);
				}
			}
			for (const uint8 Page : Pages)
			{
				Table.PageOf[Page] = static_cast<int16>(Table.Pages.size());
				std::array<FGlyph, 256>& Glyphs = Table.Pages.emplace_back();
				for (FGlyph& Glyph : Glyphs)
				{
					Glyph.Cell = static_cast<uint16>(Random.Below(2048));
					Glyph.Width = static_cast<uint8>(Random.Below(64));
					Glyph.Offset = static_cast<int8>(Signed(Random, 16));
					Glyph.Rise = static_cast<int8>(Signed(Random, 16));
				}
			}
			return Table;
		}

		inline std::string Number(FXorShift32& Random, bool bFloat)
		{
			if (bFloat)
			{
				constexpr std::array<const char*, 8> Floats = {"1.5", "0.75", "-2", "+3.25", ".5", "2", "0.125", "1."};
				return Floats[Random.Below(8)];
			}
			return std::to_string(static_cast<int32>(Random.Below(61)) - 20);
		}

		inline std::string Arguments(FXorShift32& Random, uint32 Count, bool bFloat)
		{
			std::string Out = "(";
			for (uint32 Index = 0; Index < Count; ++Index)
			{
				Out += (Index ? "," : "") + Number(Random, bFloat);
			}
			return Out + ")";
		}

		inline std::string Code(FXorShift32& Random)
		{
			const uint32 Kind = Random.Below(27);
			if (Kind == 0) return "@@";
			if (Kind == 1) return "@#" + Arguments(Random, 1, false);
			if (Kind == 2) return "@s" + Arguments(Random, 1 + Random.Below(2), true);
			if (Kind == 3) return "@c" + Arguments(Random, 3, false);
			if (Kind == 4) return "@c" + Arguments(Random, 1, false);
			if (Kind <= 11) return std::string("@") + "xyXYwtf"[Kind - 5] + Arguments(Random, 1, false);
			if (Kind == 12) return "@i";
			if (Kind == 13) return "@i" + Arguments(Random, 1, true);
			if (Kind == 14) return "@b";
			if (Kind == 15) return "@b" + Arguments(Random, 1, false);
			if (Kind <= 20) return std::string("@") + "FvajZ"[Kind - 16];
			if (Kind <= 23) return std::string("@/") + "FXYZabcfijstvxyq"[Random.Below(16)];
			if (Kind == 24) return "@q";
			if (Kind == 25) return std::string("@") + "xs"[Random.Below(2)];
			return "@c" + Arguments(Random, 2, false);
		}

		inline std::string Utf8(uint32 Character)
		{
			std::string Out;
			if (Character < 0x800)
			{
				Out += static_cast<char>(0xC0 | Character >> 6);
			}
			else
			{
				Out += static_cast<char>(0xE0 | Character >> 12);
				Out += static_cast<char>(0x80 | (Character >> 6 & 0x3F));
			}
			Out += static_cast<char>(0x80 | (Character & 0x3F));
			return Out;
		}

		inline std::string Piece(FXorShift32& Random)
		{
			const uint32 Kind = Random.Below(20);
			if (Kind <= 6)
			{
				const uint32 Byte = 0x21 + Random.Below(94);
				return std::string(1, static_cast<char>(Byte == '@' ? 'A' : Byte));
			}
			if (Kind == 7) return " ";
			if (Kind == 8) return "\n";
			if (Kind == 9) return "\r";
			if (Kind == 10) return Utf8(0xA0 + Random.Below(0xE0));
			if (Kind == 11)
			{
				constexpr std::array<uint32, 7> Characters = {0x2014, 0x2190, 0x3000, 0xFF21, 0x25A1, 0x4E00, 0x300A};
				return Utf8(Characters[Random.Below(7)]);
			}
			if (Kind == 12)
			{
				constexpr std::array<const char*, 5> Malformed = {"\x80", "\xC3" "A", "\xF0\x9F\x98\x80", "\xFE", "\xE3\x80"};
				return Malformed[Random.Below(5)];
			}
			if (Kind == 13)
			{
				const uint8 Lead = Random.Below(4) != 0 ? ShiftJisLeads[Random.Below(4)] : uint8{0x9F};
				return {static_cast<char>(Lead), static_cast<char>(0x40 + Random.Below(0xBD))};
			}
			return Code(Random);
		}
	}

	inline FTextCase MakeTextCase(uint32 Index)
	{
		using namespace TextCaseDetail;
		FXorShift32 Random(Seed + Index);
		FTextCase Case;
		Case.Layout = MakeTable(Random);
		if (Random.Below(4) != 0)
		{
			Case.Drawing = MakeTable(Random);
		}
		constexpr std::array<std::array<uint32, 2>, 6> Odds = {{{0x01, 2}, {0x04, 4}, {0x80, 4}, {0x400, 8}, {0x2000, 4}, {0x4000, 4}}};
		for (const std::array<uint32, 2>& Bit : Odds)
		{
			if (Random.Below(Bit[1]) == 0)
			{
				Case.Flags |= Bit[0];
			}
		}
		Case.WrapWidth = Random.Below(2) != 0 ? 0.0f : static_cast<float>(50 + Random.Below(400));
		constexpr std::array<float, 3> Factors = {1.0f, 0.9f, 0.8f};
		Case.WidthFactor = Factors[Random.Below(3)];
		Case.bUtf8 = Random.Below(2) == 1;
		if (Random.Below(3) == 0)
		{
			FTextStyle& Style = Case.Style;
			Style.ScaleX = static_cast<float>(Random.Below(16)) / 8.0f + 0.25f;
			Style.ScaleY = static_cast<float>(Random.Below(16)) / 8.0f + 0.25f;
			for (uint8& Channel : Style.Colour)
			{
				Channel = static_cast<uint8>(Random.Below(256));
			}
			Style.Spacing = static_cast<float>(Signed(Random, 8));
			Style.LineGap = static_cast<float>(Signed(Random, 16));
			Style.Kerning = static_cast<float>(Signed(Random, 4));
			Style.Start = static_cast<uint16>(Random.Below(11));
			Style.Fade = static_cast<uint16>(Random.Below(13));
			Style.Step = static_cast<uint16>(Random.Below(5));
			Style.Slant = static_cast<uint16>(Random.Below(0x10000));
			Style.BoldStrokes = static_cast<uint8>(Random.Below(4));
			Style.Mark = static_cast<uint8>(Random.Below(256));
			Style.Flags = static_cast<uint8>(Random.Below(64));
		}
		Case.bTrimCells = Random.Below(4) != 0;
		Case.Palette.resize(Random.Below(19));
		for (std::array<uint8, 4>& Colour : Case.Palette)
		{
			for (uint8& Channel : Colour)
			{
				Channel = static_cast<uint8>(Random.Below(256));
			}
		}
		const uint32 Pieces = Random.Below(48);
		for (uint32 Piece = 0; Piece < Pieces; ++Piece)
		{
			Case.Text += TextCaseDetail::Piece(Random);
		}
		if (Random.Below(2) != 0)
		{
			Case.Placements.resize(Random.Below(static_cast<uint32>(Case.Text.size()) + 1));
			for (FCharacterPlacement& Placement : Case.Placements)
			{
				Placement.X = static_cast<float>(Signed(Random, 64)) / 4.0f;
				Placement.Y = static_cast<float>(Signed(Random, 64)) / 4.0f;
				Placement.ScaleX = static_cast<float>(Random.Below(16)) / 8.0f + 0.25f;
				Placement.ScaleY = static_cast<float>(Random.Below(16)) / 8.0f + 0.25f;
				Placement.TurnDegrees = static_cast<float>(Signed(Random, 720));
			}
		}
		Case.bPlacementsDown = Random.Below(2) == 1;
		return Case;
	}

	/** The synthetic quarter wave every case's program holds in place of its own. */
	inline std::vector<float> MakeTextQuarterSine()
	{
		FXorShift32 Random(TextCaseDetail::SineSeed);
		std::vector<float> Quarter(QuarterSineSize);
		for (float& Value : Quarter)
		{
			Value = static_cast<float>(static_cast<int32>(Random.Below(65536)) - 32768) / 32768.0f;
		}
		return Quarter;
	}

	/** The synthetic Shift-JIS table: four lead bytes' trails, a few without a character. */
	inline FShiftJisTable MakeTextShiftJis()
	{
		FXorShift32 Random(TextCaseDetail::ShiftJisSeed);
		FShiftJisTable Table;
		for (const uint8 Lead : TextCaseDetail::ShiftJisLeads)
		{
			std::vector<uint16>& Trails = Table.TrailsOf[Lead];
			Trails.resize(256);
			for (uint16& Character : Trails)
			{
				Character = Random.Below(8) == 0 ? uint16{0} : static_cast<uint16>(Random.Below(0x10000));
			}
		}
		return Table;
	}

	/** A message of the game's Refined sheets laid out on one of its fonts, as the oracle's script lays it out. */
	struct FTextMessageCase
	{
		ELanguage Language;
		std::string_view Sheet;
		uint32 Message;
		EGameFont Font;
		float WrapWidth;
	};

	/** The codes, characters and fonts the game's text uses: colours, scale and a lowered word, waits, the pop, the
	 * accented letters, arrows and shapes, a trademark, German quotes on fonts A and C, and wrapped lines. */
	inline constexpr std::array<FTextMessageCase, 16> TextMessageCases = {{
		{ELanguage::English, "msgsheet/SystemMsg.fms", 34, EGameFont::A, 0.0f},
		{ELanguage::English, "msgsheet/SystemMsg.fms", 159, EGameFont::A, 0.0f},
		{ELanguage::English, "msgsheet/BattleScore.fms", 0, EGameFont::B, 0.0f},
		{ELanguage::English, "msgsheet/ItemList.fms", 99, EGameFont::A, 0.0f},
		{ELanguage::English, "msgsheet/Ability.fms", 2017, EGameFont::C, 0.0f},
		{ELanguage::English, "msgsheet/InteriTips.fms", 33, EGameFont::A, 0.0f},
		{ELanguage::English, "msgsheet/DramaMsg_COR1.fms", 8, EGameFont::A, 0.0f},
		{ELanguage::English, "msgsheet/DramaMsg_GWE2.fms", 9, EGameFont::B, 0.0f},
		{ELanguage::English, "msgsheet/SystemMsg.fms", 274, EGameFont::A, 300.0f},
		{ELanguage::English, "msgsheet/SystemMsg.fms", 760, EGameFont::C, 0.0f},
		{ELanguage::English, "msgsheet/SystemMsg.fms", 561, EGameFont::B, 0.0f},
		{ELanguage::German, "msgsheet/DramaMsg_MER4.fms", 0, EGameFont::A, 0.0f},
		{ELanguage::German, "msgsheet/DramaMsg_MER4.fms", 0, EGameFont::C, 0.0f},
		{ELanguage::German, "msgsheet/InteriTips.fms", 0, EGameFont::B, 0.0f},
		{ELanguage::English, "msgsheet/SystemMsg.fms", 411, EGameFont::A, 500.0f},
		{ELanguage::English, "msgsheet/DramaMsg_COR2.fms", 10, EGameFont::C, 0.0f},
	}};
}
