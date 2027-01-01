#pragma once

#include "Simulation/StageWalls.h"

#include <cmath>
#include <limits>

namespace Psypher
{
	inline FStagePoint StageLineNormal(FStagePoint A, FStagePoint B)
	{
		const float X = B[0]-A[0], Y = B[1]-A[1];
		const float Length = std::sqrt(X*X+Y*Y);
		if (!(Length >= std::numeric_limits<float>::epsilon())) { return {0.f,-0.f}; }
		const float Inv = 1.f/Length;
		return {Y*Inv,-(X*Inv)};
	}

	std::vector<FLinkedStageFloor> LinkStageWallItems(std::span<const FStageFloorItem> Floors, bool Loop,
		std::optional<float> LaneWidth, float Period);
}
