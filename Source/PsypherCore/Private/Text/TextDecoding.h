#pragma once

#include "Foundation/Types.h"
#include "Text/TextLayout.h"

#include <string>

namespace Psypher::TextDecoding
{
	/** The byte at an index of a text, or 0 past its end, where the game reads the string's terminator. */
	inline uint8 ByteAt(const std::string& Text, int64 Index)
	{
		return Index >= 0 && static_cast<std::size_t>(Index) < Text.size() ? static_cast<uint8>(Text[static_cast<std::size_t>(Index)]) : 0;
	}

	/**
	 * Reads the character that starts at Position and leaves Position at its last byte, as the game's text object
	 * reads one. UTF-8 of one to six bytes; a continuation byte missing ends the character there, Position left on
	 * the byte that is not one; a character above U+FFFF becomes its high surrogate alone. Shift-JIS: a lead byte and
	 * its trail through the table (Position left on the lead byte when the pair has no character), any other byte its
	 * own value.
	 */
	uint16 DecodeCharacter(const std::string& Text, int32& Position, ETextDecoding Decoding, const FShiftJisTable* ShiftJis);
}
