#pragma once

#include "Simulation/StageCamera.h"

#include <functional>

namespace Psypher
{
	class FStageLayers;
	/** Prepare the camera and collision owner using the bound map's current layer and group state. */
	PSYPHERCORE_API TResult<FStageCameraLayout> BuildStageGeometry(const FStageLayers& Layers,
		std::optional<FStageCameraBounds> WallBounds = {});

	/** Prepare the stage tree's camera lanes, active limit lines and linked collision floors.
	 * The stage owner supplies its current activation state for floor and limit items. */
	PSYPHERCORE_API TResult<FStageCameraLayout> BuildStageGeometry(const FItemTree& Tree,
		const std::function<bool(const FItem&)>& IsActive, std::optional<FStageCameraBounds> WallBounds = {});
}
