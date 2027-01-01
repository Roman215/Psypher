#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <memory>
#include <utility>
#include <vector>

namespace Psypher
{
	/**
	 * An enemy of a character type and variant, made as the object manager's factory makes it (its constructor's and
	 * the factory's draws taken); none for a type whose class the port does not have.
	 */
	PSYPHERCORE_API std::unique_ptr<FRefinedEnemy> MakeRefinedEnemy(int32 Type, int32 Variant,
		const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random);

	/** The characters (type, variant) an enemy type summons during play, and those they summon in turn, whose bodies the
	 * stage must hold. */
	PSYPHERCORE_API std::vector<std::pair<int32, int32>> SummonedCharacters(int32 Type);
}
