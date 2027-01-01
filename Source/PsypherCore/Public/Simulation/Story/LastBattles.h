#pragma once

#include "Foundation/Types.h"

#include <algorithm>
#include <array>

namespace Psypher
{
	/** The book past the five stories, as a game has brought it on: its five battles, to each of which one of the five
	 * characters is sent, none of them twice. */
	struct FLastBattles
	{
		static constexpr int32 Count = 5;

		/** The battle that comes next or is being fought, from 1 (0: the book has yet to begin). */
		int32 Battle = 0;
		/** Who has been sent to each (none: -1). */
		std::array<int32, Count> Sent{-1, -1, -1, -1, -1};
		/** The act of the last title shown. */
		int32 ActShown = 0;
		/** The time spent in it, in frames. */
		uint64 Frames = 0;

		bool HasSent(int32 Character) const { return std::ranges::find(Sent, Character) != Sent.end(); }
		/** Each has been sent to the battle that is theirs by the prophecy. */
		bool InRightOrder() const { return Sent == std::array<int32, Count>{1, 3, 2, 4, 0}; }
		/** Begun anew. */
		void Empty()
		{
			Battle = 0;
			Sent.fill(-1);
		}
	};
}
