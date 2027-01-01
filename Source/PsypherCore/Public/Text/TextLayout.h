#pragma once

#include "Foundation/Types.h"
#include "Text/GlyphTable.h"

#include <array>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** How a text's bytes are read into characters. */
	enum class ETextDecoding : uint8
	{
		ShiftJis,
		Utf8,
	};

	/** What a text's flags ask of its layout. */
	namespace ETextFlags
	{
		/** Each letter as wide as its glyph, not its cell. */
		inline constexpr uint32 Proportional = 0x01;
		/** A new layout is shown whole at once. */
		inline constexpr uint32 StartRevealed = 0x04;
		/** A character below U+0100 a whole cell wide without Proportional, not half of one. */
		inline constexpr uint32 FullCellLatin = 0x80;
		/** No markup: an @ is a letter. */
		inline constexpr uint32 NoMarkup = 0x400;
		/** The full stop kept as it is in full-width letters. */
		inline constexpr uint32 KeepFullStop = 0x2000;
		/** The pen starts at the cell's corner, not its padding's, and a letter is centred on its own advance. */
		inline constexpr uint32 CellPlacement = 0x4000;
	}

	/** What the style's flags do to the letters after them. */
	namespace ETextStyleFlags
	{
		inline constexpr uint8 Bold = 0x01;
		inline constexpr uint8 Italic = 0x02;
		/** Every glyph after it starts at the same moment. */
		inline constexpr uint8 SameStart = 0x04;
		/** Glyphs pop as they appear. */
		inline constexpr uint8 Pop = 0x08;
		/** Set by @a, cleared by @j; nothing reads it. */
		inline constexpr uint8 Marked = 0x10;
		/** Letters from ! to ~ drawn in their full-width forms. */
		inline constexpr uint8 FullWidth = 0x20;
	}

	/** How the letters are drawn at a point of a text; the markup changes it as it goes. */
	struct FTextStyle
	{
		float ScaleX = 1.0f;
		float ScaleY = 1.0f;
		std::array<uint8, 4> Colour = {255, 255, 255, 255};
		/** Added after each letter. */
		float Spacing = 1.0f;
		/** Added between lines. */
		float LineGap = 4.0f;
		/** Added after each letter of a proportional text, less the letter's offset. */
		float Kerning = 0.0f;
		/** Where @/X and @/Y put the pen. */
		float PenX = 0.0f;
		float PenY = 0.0f;
		float IconScale = 1.0f;
		/** When the next glyph starts to appear, how many steps it takes, and how much later the one after starts. */
		uint16 Start = 0;
		uint16 Fade = 6;
		uint16 Step = 2;
		/** The italic's slant, in 65,536ths of a turn. */
		uint16 Slant = 0;
		uint8 BoldStrokes = 0;
		/** Copied to each glyph. */
		uint8 Mark = 0;
		uint8 Flags = 0;
	};

	/** A letter's own place, size and turn, set for some texts by the byte the letter starts at. */
	struct FCharacterPlacement
	{
		float X = 0.0f;
		float Y = 0.0f;
		float ScaleX = 1.0f;
		float ScaleY = 1.0f;
		float TurnDegrees = 0.0f;
	};

	/** The Shift-JIS characters of each lead byte's 256 trail bytes; a lead byte without them has none. */
	struct FShiftJisTable
	{
		std::array<std::vector<uint16>, 256> TrailsOf;
	};

	/** The quarter of a sine wave the game's angles are looked up in: 16,385 values from 0 to a quarter turn. */
	inline constexpr std::size_t QuarterSineSize = 16385;

	/** A picture drawn within a text: where it stands from the pen, its scale, and how wide it is before it (a letter's
	 * cell at least). */
	struct FTextIcon
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Scale = 1.0f;
		float Width = 0.0f;
	};

	/** Everything a text's layout reads besides its string. */
	struct FTextSettings
	{
		uint32 Flags = 0;
		/** A space past this width from the line's start ends the line; 0, never. */
		float WrapWidth = 0.0f;
		/** Every letter's width is multiplied by it. */
		float WidthFactor = 1.0f;
		ETextDecoding Decoding = ETextDecoding::ShiftJis;
		FTextStyle Style;
		/** The table whose metrics place the letters; without one nothing is laid out. */
		const FGlyphTable* Layout = nullptr;
		/** The table whose grid finds the letters in the font's picture; the layout table's when there is none. */
		const FGlyphTable* Drawing = nullptr;
		/** Texture coordinates end two texels short of the cell's far corner. */
		bool bTrimCells = true;
		/** The colours @c(n) chooses from. */
		std::span<const std::array<uint8, 4>> Palette;
		/** The pictures @#(n) places; a number past them leaves an empty cell. */
		std::span<const FTextIcon> Icons;
		std::span<const FCharacterPlacement> Placements;
		/** The pen advances by a placement's Y, not its X. */
		bool bPlacementsDown = false;
		std::span<const float> QuarterSine;
		const FShiftJisTable* ShiftJis = nullptr;
	};

	/** What a glyph quad is: a bold stroke, or an inline icon's place. */
	namespace EGlyphQuadKind
	{
		inline constexpr uint8 Bold = 0x01;
		inline constexpr uint8 Icon = 0x02;
	}

	/** How a glyph quad appears: popping in, or as an inline icon. */
	namespace EGlyphQuadReveal
	{
		inline constexpr uint8 Pop = 0x01;
		inline constexpr uint8 Icon = 0x02;
	}

	/** One letter, or one stroke of a bold letter, placed and found in the font's picture. */
	struct FGlyphQuad
	{
		/** The corners: top left, top right, bottom right, bottom left, x then y. */
		std::array<float, 8> Corners = {};
		/** The same corners' places in the font's picture, in texels. */
		std::array<float, 8> TexCoords = {};
		std::array<uint8, 4> Colour = {};
		/** The page of the font's grid the letter is on. */
		uint8 Page = 0;
		uint8 Kind = 0;
		uint8 Mark = 0;
		float PenX = 0.0f;
		float PenY = 0.0f;
		float ScaleX = 0.0f;
		float ScaleY = 0.0f;
		uint16 Start = 0;
		uint16 Fade = 0;
		int16 Line = 0;
		uint8 Reveal = 0;
		/** Which of the text's icons it is, and the icon's number. */
		uint8 IconSlot = 0;
		uint16 Icon = 0;
		/** 0xFFFF for an inline icon's place. */
		uint16 Character = 0;
	};

	/** A text laid out: its glyphs, each line's width, the widest line and the whole height. */
	struct FTextLayout
	{
		std::vector<FGlyphQuad> Quads;
		std::vector<float> LineWidths;
		float Width = 0.0f;
		float Height = 0.0f;
		/** When the last glyph has fully appeared. */
		float RevealEnd = 0.0f;
		/** The reveal's clock as the layout leaves it: 0, or 65,535 when the text is shown whole at once. */
		float RevealClock = 0.0f;
	};

	/**
	 * Lays a text out as the game's text object does when its string is set: the markup read, the characters decoded
	 * and placed letter by letter on lines. A space past the wrap width becomes a line break in the string itself.
	 */
	PSYPHERCORE_API FTextLayout LayOutText(std::string& Text, const FTextSettings& Settings);
}
