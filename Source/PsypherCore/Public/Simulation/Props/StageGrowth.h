#pragma once

#include "Formats/RefinedTables.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <array>
#include <span>

namespace Psypher
{
	struct FMapStageFields;

	/**
	 * What a stage grows of itself as a round first comes to it: its mandragoras, as many of each kind as its record's
	 * draws give (the map stage's own record or its round's), each in the ground at a place drawn on its floors; then,
	 * in the story's rounds, one thing hidden in the ground of a floor drawn from all. In the first character's story each
	 * kind has a stage level it starts to grow at, until which another kind grows in its place.
	 */
	PSYPHERCORE_API void GrowStage(FRefinedObjects& Objects, const FMapStageFields& Map,
		std::span<const std::array<FMandraDraw, 5>> Records, int32 Character);
}
