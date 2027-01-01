#pragma once

#include "Foundation/Types.h"

#include <array>
#include <vector>

namespace Psypher
{
	/** A letter of a font: its cell in the font's grid, its width, how far it sits right of its place, how far down. */
	struct FGlyph
	{
		uint16 Cell = 0;
		uint8 Width = 0;
		int8 Offset = 0;
		int8 Rise = 0;
	};

	/**
	 * A font's glyph table: the size of its grid's cells and their padding, the cells in a row of the grid and the
	 * rows in a page of it, and the glyphs, in pages of 256 characters by their high byte. Every character of a page
	 * the table has is a glyph, its letter drawn or not; a character of a page it lacks has none.
	 */
	struct FGlyphTable
	{
		static constexpr int16 NoPage = -1;

		uint8 CellWidth = 0;
		uint8 CellHeight = 0;
		uint8 PadAcross = 0;
		uint8 PadDown = 0;
		uint8 Columns = 0;
		uint8 Rows = 0;
		std::array<int16, 256> PageOf;
		std::vector<std::array<FGlyph, 256>> Pages;

		FGlyphTable() { PageOf.fill(NoPage); }

		const FGlyph* Find(uint16 Character) const
		{
			const int16 Page = PageOf[Character >> 8];
			return Page == NoPage ? nullptr : &Pages[static_cast<std::size_t>(Page)][Character & 0xFF];
		}

		FGlyph* Find(uint16 Character)
		{
			return const_cast<FGlyph*>(static_cast<const FGlyphTable&>(*this).Find(Character));
		}
	};
}
