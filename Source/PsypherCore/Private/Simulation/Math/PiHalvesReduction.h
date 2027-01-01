#pragma once

#include "Foundation/Types.h"

namespace Psypher::Simulation
{
	/**
	 * A large argument reduced by its multiples of pi / 2 as the PS4's C library reduces one, to the bit: the argument
	 * given as InputWords doubles of 24 bits each (the first scaled by 2 to the power Exponent, each next 24 bits
	 * below), the remainder written to Output (one double for Precision 0, a head and a tail for 1), the quadrant
	 * returned (0 to 7). The bits of 2 / pi it multiplies by reach any double's exponent.
	 */
	int32 ReducePiHalves(const double* Input, double* Output, int32 Exponent, int32 InputWords, int32 Precision);

	/**
	 * X times 2 to the power Exponent, as the x87's scaling and its store to a double give it: exact whenever the
	 * result is a normal double, as every use here.
	 */
	double ScaleByPowerOfTwo(double X, int32 Exponent);
}
