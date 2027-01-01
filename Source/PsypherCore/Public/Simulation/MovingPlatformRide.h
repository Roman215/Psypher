#pragma once

#include "Simulation/ActorGround.h"
#include "Simulation/Math/SingleFloat.h"

namespace Psypher
{
	struct FMovingPlatformRide
	{
		FStagePoint Drift{};
		uint32 DriftTicks = 0;

		/** Follow the saved contact on the new pose, or carry its drift after takeoff. */
		PSYPHERCORE_API void Advance(const FStageFloorCollision& Floors, FStagePoint& Position,
			const FActorGroundState& Ground, bool Grounded, float Drag, Simulation::EMultiplyAdd Arithmetic);
	};
}
