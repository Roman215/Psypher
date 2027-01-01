#pragma once

#include <array>
#include <cstddef>

#include "Foundation/Types.h"

namespace Psypher
{
	/** A thing left on a map stage, as the round keeps it until the stage is come to again. */
	struct FLeftThing
	{
		/** The map stage it was left on, by its place in the round. */
		std::size_t Stage = 0;
		int32 Type = 0;
		/** A hidden thing's or a mandragora's variant; the phozons an item has taken (a rosemile: it has left to give); the
		 * seeds a chicken has eaten. */
		int32 Amount = 0;
		std::array<float, 2> Place{};
		float Facing = 1.0f;
		/** An item's number, grade and the times it has been used. */
		int32 Item = 0;
		int8 Grade = 0;
		int32 Uses = 0;
		/** An item in the ground with its plant; a chicken not yet grown; a mandragora still in the ground. */
		bool bPlanted = false, bYoung = false, bInGround = false;
	};
}
