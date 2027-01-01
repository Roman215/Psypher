#pragma once

#include "Simulation/StageCamera.h"
#include "Simulation/StageCameraSequence.h"
#include "Simulation/StageCameraTask.h"
#include "Simulation/Math/Matrix44.h"
#include "Simulation/PlayerCameraTracking.h"

namespace Psypher::Presentation
{
	class FDisplayList;

	/** The lane views and the views shared with the character lane, from a confined pose, its drawing offset (across held
	 * within 16) and the player's place. */
	PSYPHERCORE_API void PublishStageCameraViews(FDisplayList& List, const FStageCameraLayout& Layout,
		const FStageCameraViews& Views);

	/** Advance one camera tick and carry the confined pose into the next tick. */
	PSYPHERCORE_API void AdvanceStageCamera(FDisplayList& List, const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, Simulation::FMersenneTwister& Random, const FStageCameraInputs& Inputs,
		std::array<float, 2> DrawOffset = {},
		bool StageActive = true, bool HorizontalWall = false);

	/** The two opposite screen corners in lane coordinates, in their original order. */
	PSYPHERCORE_API FStageCameraBounds StageLaneBounds(const Simulation::FMatrix44& InversePixels,
		float ScreenWidth, float ScreenHeight);
}
