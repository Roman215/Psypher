#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	/** Reduce a coordinate by the stage's signed remainder and displacement. */
	PSYPHERCORE_API float StageLapX(float X, float Period);

	/** Horizontal placement on a Refined stage, shared by sound and drawing. */
	struct FRefinedView
	{
		float X = 0.0f;
		bool bStageLoops = false;
		float StageWidth = 0.0f;
		float StageReach = 0.0f;

		/** Bring a place on a looping stage into its first lap. */
		PSYPHERCORE_API float WrappedX(float Place) const;

		/** Choose the adjacent lap when a place is farther than the stage's reach from the camera. */
		PSYPHERCORE_API float NearerX(float Place) const;
	};
}
