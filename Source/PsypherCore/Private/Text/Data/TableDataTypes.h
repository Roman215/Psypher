#pragma once

#include "Foundation/Types.h"

#include <span>

namespace Psypher::GameTableData
{
	/** A glyph of a table that is not all zeros: its character, its cell, width, offset and rise. */
	struct FGlyphEntry
	{
		uint16 Character;
		uint16 Cell;
		uint8 Width;
		int8 Offset;
		int8 Rise;
	};

	/** A glyph table as stored: its grid, the pages it has (every character of which is a glyph, zeros unless listed),
	 * and its glyphs. */
	struct FGlyphTableEntry
	{
		uint8 CellWidth;
		uint8 CellHeight;
		uint8 PadAcross;
		uint8 PadDown;
		uint8 Columns;
		uint8 Rows;
		std::span<const uint8> Pages;
		std::span<const FGlyphEntry> Glyphs;
	};

	/** A step of a Classic letter's pop: its move across and up, and how many steps it lasts. */
	struct FClassicPopStep
	{
		int8 Across;
		int8 Up;
		uint8 Steps;
	};

	/** A Classic inline icon: its animation in the interface's sprite, and its width at the letters' size 11. */
	struct FClassicIconEntry
	{
		uint16 Animation;
		uint8 Width;
	};
}
