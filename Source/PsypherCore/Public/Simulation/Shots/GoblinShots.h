#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * The dagger a goblin drops as it is knocked down (0xDA): out of play for its first thirty frames as it rises; come
	 * down a while, it no longer gains speed.
	 */
	class FDroppedDagger final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};
}
