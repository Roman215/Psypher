#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher
{
	/** How much of each pixel of a picture is covered, row by row from the top: 0 none of it, 1 all. */
	struct FCoverage
	{
		FCoverage(int32 InWidth, int32 InHeight) : Width(InWidth), Height(InHeight),
			Pixels(static_cast<std::size_t>(InWidth) * static_cast<std::size_t>(InHeight)) {}

		int32 Width, Height;
		std::vector<float> Pixels;
	};

	/** A TrueType font's letters as outlines, drawn at any size without its hints. */
	class FTrueTypeFont
	{
	public:
		PSYPHERCORE_API static TResult<FTrueTypeFont> Open(std::vector<uint8> File);

		bool Has(char32_t Letter) const { return GlyphOf(Letter) != 0; }
		/** How far a letter's end is from its beginning, with the letters' em of a size in pixels. */
		PSYPHERCORE_API float Advance(char32_t Letter, float Size) const;
		/** How far the letters reach above the line they stand on, and below it. */
		float Ascent(float Size) const { return Size * static_cast<float>(AscentUnits) / static_cast<float>(UnitsPerEm); }
		float Descent(float Size) const { return Size * static_cast<float>(-DescentUnits) / static_cast<float>(UnitsPerEm); }
		/** A letter drawn over what is there, from X on the line at Y. */
		PSYPHERCORE_API void Draw(char32_t Letter, float Size, float X, float Y, FCoverage& Into) const;

	private:
		struct FTable { std::size_t At = 0, Size = 0; };
		using FPoint = std::array<float, 2>;
		using FLine = std::array<FPoint, 2>;

		PSYPHERCORE_API uint16 GlyphOf(char32_t Letter) const;
		std::span<const uint8> GlyphBytes(uint16 Glyph) const;
		/** A glyph's outline as lines, in the font's units, its parts placed by it; parts within parts no deeper than fonts go. */
		void Outline(uint16 Glyph, const std::array<float, 6>& Placed, int32 Depth, std::vector<FLine>& Into) const;

		std::vector<uint8> Bytes;
		FTable Letters, Outlines, Places, Advances;
		uint32 UnitsPerEm = 1000;
		int32 AscentUnits = 0, DescentUnits = 0;
		uint32 GlyphCount = 0, AdvanceCount = 0;
		bool bLongPlaces = false;
	};
}
