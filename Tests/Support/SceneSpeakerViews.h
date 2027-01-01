#pragma once

#include "Simulation/Math/Matrix44.h"

namespace Psypher::Tests
{
	inline constexpr Simulation::FMatrix44 SpeechPixels{{{{1.75f,-0.125f,0.25f,0.0625f},
		{0.375f,-1.5f,0.375f,-0.03125f}, {0,0,1,0}, {-35.75f,110.5f,4,1}}}};
	inline constexpr Simulation::FMatrix44 ActorInversePixels{{{{0.625f,0.125f,0,0},
		{-0.0625f,0.75f,0,0}, {0.5f,-0.25f,1,0}, {15,-10,0,1}}}};
}
