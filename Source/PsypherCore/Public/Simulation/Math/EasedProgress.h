#pragma once

#include "Foundation/Types.h"
#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Simulation
{
	/**
	 * How far a move from Start to End has come at Time, from 0 to 1, as the game's framework eases its moves: speeding
	 * up over its first EaseIn steps, at a steady pace, then slowing over its last EaseOut steps. 0 up to Start, and when
	 * the easings are longer than the move; 1 from End. Single precision, in the framework's order; the slowing's whole
	 * added to the steady part as the build adds a product.
	 */
	PSYPHERCORE_API float EasedProgress(int32 Time, int32 Start, int32 End, int32 EaseIn, int32 EaseOut,
		EMultiplyAdd Rule);

	/** A value brought a share of the way to its target, by at most so much at once and by at least so much until it is there. */
	PSYPHERCORE_API void StepToward(float& Value, float Target, float Share, float Most, float Least);

	/** Refined's continuous movement curve. Its time and both easing intervals can be fractional. */
	PSYPHERCORE_API float EasedProgress(float Time, float Start, float End, float EaseIn, float EaseOut);
}
