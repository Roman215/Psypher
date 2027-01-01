#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	/** Alice's parameters. */
	namespace AliceParameter
	{
		constexpr std::size_t Acceleration = 0x639, Deceleration = 0x63A, TopSpeed = 0x63B, Friction = 0x63C, ComesInTo = 0x63D,
			SlideWait = 0x63E, SearchReach = 0x647, ViewHighest = 0x649, ViewLowest = 0x64A, ViewStep = 0x64B, ShelfX = 0x64E,
			ShelfY = 0x64F, ComeOutFrom = 0x650, ComeOutFrames = 0x651, ComeOutVoice = 0x652;
	}

	/** The poses she asks for beyond every player's. */
	namespace AlicePose
	{
		/** She stirs; sits down from either side, settles with what she holds, sits, dawdles, rises (with what she holds). */
		constexpr int32 LookUp = 20003, LooksUp = 20004, LookDown = 20005;
		constexpr int32 Stir = 0x7531, SitFromLeft = 0x7532, SitFromRight = 0x7533, RiseWith = 0x7534, Settle = 0x7535, Sit = 0x7536,
			Dawdle = 0x7537, DawdleOther = 0x7538, Rise = 0x7539;
		/** Up to the shelf from either side, standing at it, looking up it, and away. */
		constexpr int32 ToShelf = 0x753A, ToShelfTurned = 0x753B, AtShelf = 0x753C, FromShelf = 0x753D, LookUpShelf = 0x753E,
			LooksUpShelf = 0x753F, LookDownShelf = 0x7540;
	}
}
