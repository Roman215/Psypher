#pragma once

#include "Foundation/Types.h"

#include <string_view>

namespace Psypher
{
	/** A key of the keyboard or a button of the mouse the game can be played with, by its place in the port's own list of
	 * them. Files keep this number: the list only grows, at its end. */
	using FKeyNumber = uint8;
	inline constexpr FKeyNumber NoKey = 0;

	/** One past the last key's number. */
	PSYPHERCORE_API FKeyNumber KeyNumbersEnd();
	/** The key by its name in the engine (none for one the game is not played with). */
	PSYPHERCORE_API FKeyNumber KeyNamed(std::string_view Name);
	PSYPHERCORE_API std::string_view KeyName(FKeyNumber Key);
	/** What its picture shows: capitals and signs, and 'u', 'd', 'l' and 'r' for the arrows. */
	PSYPHERCORE_API std::string_view KeyLabel(FKeyNumber Key);
}
