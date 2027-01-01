#pragma once

#include "Simulation/Shots/RefinedShot.h"

#include <memory>

namespace Psypher
{
	/** A shot of a kind as the factory makes it: the class its kind has (most kinds the common one). */
	PSYPHERCORE_API std::unique_ptr<FRefinedShot> MakeShot(int32 Kind, FRefinedObject& Owner, const FShotLook& Look,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 Delay);
}
