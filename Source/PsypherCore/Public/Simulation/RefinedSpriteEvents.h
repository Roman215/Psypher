#pragma once

#include "Simulation/Sprites/Sprite.h"

namespace Psypher
{
	/** State written by a sounding sprite's keyframe event callback. The movement sampler also uses its last point. */
	struct PSYPHERCORE_API FRefinedSpriteEvents final : Simulation::ISpriteEvents
	{
		uint32 Flags = 0;
		uint16 FirstValue = 0, SecondValue = 0;
		std::array<float, 2> LastPoint{100000,100000};
		/** The last step across the sampler measured that was not nothing (kept through animations). */
		float LastStep = 0.0f;
		void BeginAnimation();
		void OnSpriteEvent(const FSpriteEventValues& Values) override;
	};

	PSYPHERCORE_API bool SetRefinedSpritePose(Simulation::FSprite& Sprite, int32 Number, float Time, FRefinedSpriteEvents* Events);
}
