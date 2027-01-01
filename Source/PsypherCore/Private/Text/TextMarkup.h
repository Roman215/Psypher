#pragma once

#include "Foundation/Types.h"
#include "Text/TextLayout.h"

#include <array>
#include <span>
#include <string>

namespace Psypher::TextMarkup
{
	/** What a code asks the layout to place: an @ as a letter, or an inline icon (its number), or nothing. */
	struct FCode
	{
		bool bLiteralAt = false;
		int32 Icon = -1;
	};

	/**
	 * Reads the markup code whose letter is at Position (the byte after its @) into the style, and leaves Position on
	 * the last byte the code took: its letter, or its arguments' closing parenthesis. A code that wants arguments and
	 * has none leaves Position one past its letter. LineScale keeps the tallest scale a line has had.
	 */
	FCode ReadCode(const std::string& Text, int32& Position, FTextStyle& Style, const FTextStyle& Default, float& LineScale,
		std::span<const std::array<uint8, 4>> Palette, std::span<const FTextIcon> Icons);
}
