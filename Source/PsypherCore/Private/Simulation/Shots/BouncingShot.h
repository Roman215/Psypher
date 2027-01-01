#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * A shot that bounces, as the original's bouncing shot class flies: each time it touches the ground it springs off
	 * it again (across at its bounce's speed the way it heads, up at its other), until its bounces are spent; then it
	 * lands, or vanishes.
	 */
	class FBouncingShot : public FRefinedShot
	{
	public:
		FBouncingShot(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		bool FlightEnds(uint32 Level) override;
		/** It springs off the ground, or lands or vanishes after its last bounce (a class may do more as it does). */
		virtual void Bounce();

		FShotLook::FBounce Bounces;

	private:
		/** The times it has bounced. */
		int32 Bounced = 0;
	};
}
