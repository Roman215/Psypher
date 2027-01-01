#pragma once

#include "Foundation/Types.h"

namespace Psypher::Simulation
{
	struct FSineCosine
	{
		float Sine = 0.0f;
		float Cosine = 1.0f;
	};

	/**
	 * An angle's sine and cosine in single precision as the game's sprites compute them: the angle reduced by its
	 * quarter turns (pi / 2 in two parts), each function a short polynomial of the remainder, chosen and signed by the
	 * quarter. An infinite angle gives NaNs; a zero angle its own zero as the sine.
	 */
	PSYPHERCORE_API FSineCosine SineCosine(float Angle);
}
