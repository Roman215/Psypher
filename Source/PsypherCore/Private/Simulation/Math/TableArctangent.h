#pragma once

#include "Foundation/Types.h"
#include "Simulation/Math/Data/ArctangentData.h"

#include <array>
#include <cmath>

namespace Psypher::Simulation
{
	/**
	 * The angle of a vector in 65,536ths of a turn, from the right toward down (the screen's y), as the game looks it up:
	 * the smaller component over the larger, in 1024ths, indexes its eighth-turn table, and the octant places it. A
	 * component smaller than a float's precision counts as zero.
	 */
	inline int16 TableArctangent(float Y, float X)
	{
		constexpr float Precision = 1.1920929e-07f;
		const auto Eighth = [](float Ratio)
		{
			return static_cast<int32>(GameTableData::EighthArctangent[static_cast<int32>(Ratio * 1024.0f)]);
		};
		if (std::fabs(Y) < Precision)
		{
			return static_cast<int16>(X < 0.0f ? -0x8000 : 0);
		}
		if (std::fabs(X) < Precision)
		{
			return static_cast<int16>(Y >= 0.0f ? 0x4000 : -0x4000);
		}
		if (Y < 0.0f)
		{
			if (X >= 0.0f)
			{
				const float Up = -Y;
				return static_cast<int16>(X < Up ? Eighth(X / Up) - 0x4000 : -Eighth(Up / X));
			}
			if (X <= Y)
			{
				return static_cast<int16>(Eighth(-Y / -X) ^ 0x8000);
			}
			return static_cast<int16>(-0x4000 - Eighth(-X / -Y));
		}
		if (X >= 0.0f)
		{
			return static_cast<int16>(Y <= X ? Eighth(Y / X) : 0x4000 - Eighth(X / Y));
		}
		const float Left = -X;
		return static_cast<int16>(Left < Y ? Eighth(Left / Y) + 0x4000 : -0x8000 - Eighth(Y / Left));
	}

	/**
	 * The angle a vector makes (from the right, toward down) in radians as the game turns its sprites, measured the other
	 * way round for a body facing left; the angle it had for a vector too short to have one.
	 */
	inline float VectorAngle(std::array<float, 2> Vector, float Facing, float Otherwise)
	{
		if (Vector[0] * Vector[0] + Vector[1] * Vector[1] < 1.1920929e-07f)
		{
			return Otherwise;
		}
		if (Facing < 0.0f)
		{
			Vector = {-Vector[0], -Vector[1]};
		}
		return static_cast<float>(TableArctangent(Vector[1], Vector[0])) * 9.58738e-05f;
	}
}
