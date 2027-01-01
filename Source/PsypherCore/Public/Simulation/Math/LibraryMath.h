#pragma once

#include "Foundation/Types.h"

namespace Psypher::Simulation
{
	/**
	 * The C library's mathematics as the PS4's own library computes it, to the bit: what the game and its sound
	 * library call goes through these, so that every machine computes as the console does. Each is the console's
	 * routine operation for operation, its special values and its NaNs included (an invalid operation gives the
	 * console processor's negative quiet NaN; a NaN argument comes back quieted).
	 */

	/** 2 to the power X. */
	PSYPHERCORE_API float Exp2f(float X);

	/** e to the power X. */
	PSYPHERCORE_API float Expf(float X);

	/** The natural logarithm of X. */
	PSYPHERCORE_API float Logf(float X);

	/** X to the power Y. */
	PSYPHERCORE_API float Powf(float X, float Y);

	/** The sine and cosine of X, in radians. */
	PSYPHERCORE_API float Sinf(float X);
	PSYPHERCORE_API float Cosf(float X);

	/** The tangent of X, in radians. */
	PSYPHERCORE_API float Tanf(float X);

	/** The same in double precision. */
	PSYPHERCORE_API double Tan(double X);

	/** The arc tangent of X, in (-pi / 2, pi / 2). */
	PSYPHERCORE_API float Atanf(float X);

	/** The angle of the point (X, Y) from the X axis, in [-pi, pi]. */
	PSYPHERCORE_API float Atan2f(float Y, float X);

	/** The arc cosine of X, in [0, pi]. */
	PSYPHERCORE_API float Acosf(float X);

	/** The remainder of X divided by Y, truncated toward zero: exact, with X's sign. */
	PSYPHERCORE_API float Fmodf(float X, float Y);

	/** X split into its integral part (IntegralPart, truncated toward zero) and its fraction (returned), each with X's
	 * sign: both exact. */
	PSYPHERCORE_API double Modf(double X, double& IntegralPart);
}
