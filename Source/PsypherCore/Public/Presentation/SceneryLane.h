#pragma once

#include "Presentation/StageScenery.h"
#include "Simulation/StageCamera.h"

namespace Psypher::Presentation
{
	struct FSceneryCopies
	{
		uint8 Visible = 0;
		uint8 Draws = 0;
		std::array<float, 12> TranslationX{};
		bool Step = false;
	};

	struct FSceneryPlayback
	{
		bool Inactive = false;
		bool ExternallyDriven = false;
		bool StepOffscreen = false;
		/** Every copy that is in view: the original leaves out a seventh, and one whose place is laps away from its picture. */
		bool EveryCopy = false;
	};

	/** Per-lane state retained when the stage changes horizontal laps. */
	struct FSceneryLane
	{
		int32 Lap = 0;
		float OriginX = 0;

		PSYPHERCORE_API void Wrap(const FLaneFields& Lane, float Displacement);
		/** Select the ordered draw copies and the animation step for one lane-owned scenery record. */
		PSYPHERCORE_API FSceneryCopies Select(const FLaneFields& Lane, const FStageCameraBounds& View,
			const FStageScenerySprite& Scenery, FSceneryPlayback Playback = {}, const FStageLayers* Layers = nullptr) const;
	};
}
