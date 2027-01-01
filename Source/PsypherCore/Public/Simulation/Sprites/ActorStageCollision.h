#pragma once

#include "Foundation/Types.h"

namespace Psypher { struct FStageCameraLayout; }

namespace Psypher::Simulation
{
	struct FSprite;

	struct FActorStageCollider
	{
		int32 ObjectType = 0, Side = 0;
		int16 Owner = -1;
		uint16 Action = 0;
		uint32 PlatformMask = 0;
		bool InhibitCollision = false, InhibitPose = false, SolidPlatforms = false;
	};

	/** Pose and submit one actor's walls, ceiling edges and two kinds of platform geometry. */
	PSYPHERCORE_API void SubmitActorStageCollision(FStageCameraLayout& Layout, FSprite& Sprite, const FActorStageCollider& Actor);
}
