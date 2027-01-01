#pragma once

#include "Formats/SpriteAnimation.h"
#include "Text/GlyphTable.h"

#include <array>
#include <string_view>

namespace Psypher::Presentation
{
	/** How the letters the skills are named in are set for the words of a title that the game has no picture of. */
	struct FTitleLetters
	{
		const FGlyphTable& Font;
		/** How much of their size they have across and down, and how far under its cell's middle a capital's own middle is. */
		float Across = 1.0f, Down = 1.0f, CapitalMiddle = 0.0f;

		PSYPHERCORE_API float WidthOf(std::string_view Word) const;
		/** A word about a place: each letter a part of its own behind those there are, as another part is and with its corners in their order,
		 * from the picture of the letters. */
		PSYPHERCORE_API void Write(FSpriteAnimationSet& Into, FSpritePart Like, std::string_view Word, const std::array<float, 2>& Middle) const;
	};
}
