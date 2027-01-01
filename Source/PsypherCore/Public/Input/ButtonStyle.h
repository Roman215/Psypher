#pragma once

#include "Foundation/Types.h"

#include <string_view>

namespace Psypher
{
	/** Whose buttons the game's pictures of them show: the pads' families, or the keyboard's keys. */
	enum class EButtonStyle : uint8 { PlayStation, Xbox, Nintendo, Keyboard, Count };

	/** A pad's from the name its driver gives it: PlayStation's and Nintendo's by name, any other as Xbox's, whose letters
	 * most pads for a PC carry. */
	PSYPHERCORE_API EButtonStyle StyleOfPad(std::string_view Name);
}
