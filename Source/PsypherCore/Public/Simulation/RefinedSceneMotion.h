#pragma once

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/RefinedScene.h"
#include "Simulation/RefinedView.h"

namespace Psypher
{
	struct FSceneActorMotion
	{
		std::array<float, 2> Position{}, Velocity{};
	};

	struct FSceneMoveEntry
	{
		uint32 Layer;
		float Facing;
		bool EnterSceneAction;
	};

	/** Accept one of the four movement keys. Its first spatial update runs on the same tick. */
	PSYPHERCORE_API std::optional<FSceneMoveEntry> BeginRefinedSceneMove(const FSceneTrack& Data, uint16 KeyIndex,
		FSceneTrackPlayback& Track, FSceneActorMotion& Actor, const FSceneCommandContext& Context);

	/** Approach writes velocity for the actor's movement pass. The other moves write position directly. */
	PSYPHERCORE_API void AdvanceRefinedSceneMove(const FSceneTrack& Data, FSceneTrackPlayback& Track,
		FSceneActorMotion& Actor, FRefinedView Stage, Simulation::EMultiplyAdd Rule);
}
