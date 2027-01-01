#pragma once

#include "Simulation/ActorStageMotion.h"

namespace Psypher
{
	struct FActorGroundState
	{
		FStageFloorContact Contact;
		FStagePoint SampledPosition{};
		float VerticalVelocity = 0, LastProbeY = 0;
		float FallStartY = 0, LandingSpeed = 0;
		uint32 AirTicks = 0;
		bool PreviouslyGrounded = false;
	};

	struct FActorGroundRules
	{
		float ProbeOffsetY = -32;
		bool DisableStepDown = false, SnapToContact = false, PointProbe = false;
		/** Specialized actors can override the usual grounded-bit predicate. */
		std::optional<bool> GroundedOverride;
		/** The actor can supply a segment predicate before the floor query. */
		bool (*Accept)(const FStageFloorSegment&, const void*) = nullptr;
		const void* Context = nullptr;
	};

	PSYPHERCORE_API void UpdateActorGround(FStageFloorCollision& Floors, FActorStageMotion& Actor,
		FActorGroundState& Ground, const FActorStageMotionRules& Motion, const FActorGroundRules& Rules);

	struct FActorMirrorContact
	{
		float Height = 100000;
		std::optional<int32> Item;
		std::optional<uint8> SpriteAlpha;
		bool PreviouslyBelow = false;
		PSYPHERCORE_API void Update(const FStageCameraLayout& Layout, FActorStageMotion& Actor, float GroundHeight,
			bool IgnoreSurface, bool SkipFloors);
	};
}
