#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * A troll's rolling snowball (0x1E3): it grows as it rolls along the ground, its strike and what it takes before it
	 * is spent growing with it. Struck down once it has grown big enough, it is knocked back the other way, on the other
	 * side, going on through what it strikes and striking its troll too; smaller, it is spent. A second sprite rolls over
	 * its body's from its flight on.
	 */
	class FRollingSnowball final : public FRefinedShot
	{
	public:
		FRollingSnowball(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		bool FlightEnds(uint32 Level) override;
		bool Reflect() override;
	};
}
