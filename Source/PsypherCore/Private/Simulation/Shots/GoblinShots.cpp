#include "Simulation/Shots/GoblinShots.h"

namespace Psypher
{
	namespace
	{
		/** The frames it is out of play from its making; the frames it falls before it stops gaining speed. */
		constexpr uint32 OutOfPlayFrames = 30, FallFrames = 21;
		constexpr uint32 OutOfPlay = 1u << 16;
	}

	bool FDroppedDagger::FlightEnds(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Age < OutOfPlayFrames)
			{
				ObjectFlags[0] |= OutOfPlay;
			}
			if (Body.Ground.VerticalVelocity < 0.0f)
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			if (Age < FallFrames)
			{
				return false;
			}
			Acceleration = 0.0f;
			Sequence.SetStep(Level, 2);
			return false;
		default:
			return false;
		}
	}
}
