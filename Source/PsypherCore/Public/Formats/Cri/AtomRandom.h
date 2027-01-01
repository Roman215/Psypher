#pragma once

#include "Foundation/Types.h"

namespace Psypher::Cri
{
	/**
	 * The random generator of CRI's sound library, a xorshift over four words, as the library makes, seeds and draws it:
	 * every chance of its player (a sequence's choice of track, a parameter's random range) is drawn from one. A plain
	 * value, copied with its owner.
	 */
	struct FAtomRandom
	{
		uint32 X = 123456789;
		uint32 Y = 362436069;
		uint32 Z = 521288629;
		uint32 W = 88675123;

		/** A generator seeded as the library seeds each player's from a draw of its own. */
		PSYPHERCORE_API static FAtomRandom Seeded(uint32 Seed);

		PSYPHERCORE_API uint32 Next();

		/** A number from Least to Greatest, both included; a Greatest below Least is taken as Least. */
		PSYPHERCORE_API int32 Draw(int32 Least, int32 Greatest);

		bool operator==(const FAtomRandom&) const = default;
	};

	/**
	 * A parameter's value given a base and a random range, as the library's player draws it: the base itself for a range
	 * of 0, else a draw between the base less and plus the range, inside the parameter's limits; single precision.
	 */
	PSYPHERCORE_API float RandomizeParameter(float Base, float Range, float Least, float Greatest, FAtomRandom& Random);
}
