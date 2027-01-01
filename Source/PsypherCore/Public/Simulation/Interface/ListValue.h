#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	/** What an item of a list shows beside its line. */
	struct FListValue
	{
		/** Nothing; a bar; words between two arrows; the same with a speech balloon in its colours; a button's words; words
		 * that tell of the item and cannot be changed. */
		enum class EShown : uint8 { Nothing, Bar, Words, Balloon, Button, Told };
		EShown Shown = EShown::Nothing;
		/** Which of its values it has, from 0, and how many there are. */
		int32 Value = 0, Count = 0;
		/** The value's line, or the bar's animation. */
		int32 Line = -1;
		/** It may not be changed now. */
		bool bHeld = false;
		/** It clashes with another's. */
		bool bClashes = false;

		/** Another of its words is there on this side. */
		bool HasOn(int32 Side) const { return Shown == EShown::Words && 0 <= Value + Side && Value + Side < Count; }
	};
}
