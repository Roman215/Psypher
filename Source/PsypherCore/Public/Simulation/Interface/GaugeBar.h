#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	/** A gauge's bar between two values, whose end moves toward what it is to show; after that has gone down it waits
	 * first, and it is made full, at a hundred. */
	struct FGaugeBar
	{
		float Target = 0.0f, Least = 0.0f, Most = 0.0f, Shown = 0.0f, LastTarget = 100.0f;
		int32 Delay = 0;
		/** How many times as fast as the others it moves. */
		float Pace = 1.0f;
		/** A frame of its move. */
		PSYPHERCORE_API void Step();
		/** How much of it is filled, from 0 to 1 (an empty one: 0). */
		PSYPHERCORE_API float ShownShare() const;
	};
}
