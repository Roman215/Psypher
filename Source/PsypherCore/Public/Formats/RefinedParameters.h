#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"

#include <span>
#include <vector>

namespace Psypher
{
	/**
	 * The Refined mode's tuning parameters (DbReg/DbReg.drg): speeds, timings, counts and placements, one number each,
	 * read by its index. Every parameter is stored as a float; the game reads a whole number by truncating it.
	 */
	struct FRefinedParameters
	{
		/** How many there are, whichever release they are read from; a file of a count no release has is refused, so every index below it
		 * is valid. */
		static constexpr std::size_t Count = 6690;

		std::vector<float> Values;

		float Float(std::size_t Index) const { return Values[Index]; }
		int32 Int(std::size_t Index) const { return static_cast<int32>(Values[Index]); }
	};

	/** Reads the parameters: the tag "DRG", then one float per parameter in the console's byte order. The Japanese release's files lack
	 * those added later, among the others: each is given its later number, and one it lacks what leaves the game as it was without it. */
	PSYPHERCORE_API TResult<FRefinedParameters> ReadRefinedParameters(std::span<const uint8> Bytes, EPlatform Platform);
}
