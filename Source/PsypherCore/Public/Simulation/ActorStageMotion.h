#pragma once

#include "Simulation/StageCamera.h"

namespace Psypher
{
	struct FActorStageMotion
	{
		FStagePoint Position{}, Previous{};
		uint32 ContactFlags = 0;
	};

	struct FActorStageMotionRules
	{
		int32 Side = 0, ObjectType = 0;
		bool Player = false, SmallCollider = false;
		bool SkipMotion = false, IgnoreCameraWalls = false, IgnorePushingWalls = false, IgnoreCeilings = false;
		bool SkipFloors = false, IgnoreRideThrough = false, IgnoreMovingFloors = false, IgnoreSolidFloors = false;
		bool LimitPlayerBottom = false;
		std::optional<float> ColliderRadius;
		std::optional<FStageSupportPlane> Support;
		/** Bounds supplied by the camera when the player is confined to its view. */
		std::optional<FStageCameraBounds> PlayerView;
	};

	PSYPHERCORE_API bool ActorPathBlocked(const FStageCameraLayout& Stage, FStagePoint From, FStagePoint To, int32 Side);
	PSYPHERCORE_API void ResolveActorStageMotion(const FStageCameraLayout& Stage, FActorStageMotion& Actor, const FActorStageMotionRules& Rules);
}
