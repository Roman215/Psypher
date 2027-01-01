#pragma once

#include "Simulation/Math/LibraryMath.h"

#include <array>
#include <cmath>
#include <numbers>

namespace Psypher::Simulation
{
	/** Ways that things turn from and to. */
	namespace ClassicTurning
	{
		inline constexpr float Pi = std::numbers::pi_v<float>;

		inline std::array<float, 2> Turned(const std::array<float, 2>& Of, float Angle)
		{
			const float Cosine = Cosf(Angle), Sine = Sinf(Angle);
			return {Of[0] * Cosine - Of[1] * Sine, Of[0] * Sine + Of[1] * Cosine};
		}

		/** Turned by no more than a quarter, with the game's own sine and cosine of what flies. */
		inline std::array<float, 2> Swung(const std::array<float, 2>& Of, float Angle)
		{
			constexpr float Quarter = 1.5707963f, QuartersRest = 7.5497894e-08f, PerRadian = 0.63661975f;
			const int32 Quarters = static_cast<int32>(Angle * PerRadian + std::copysign(0.5f, Angle));
			const float Whole = static_cast<float>(Quarters);
			const float Rest = Angle - Whole * Quarter - Whole * QuartersRest, Square = Rest * Rest;
			const float Up = Rest + Rest * Square * (Square * (Square * -0.0001950727f + 0.008332076f) - 0.16666652f);
			const float Along = Square * (Square * (Square * -0.0013602249f + 0.041656695f) - 0.49999902f) + 1.0f;
			const float Sine = Quarters == 0 ? Up : Whole * Along, Cosine = Quarters == 0 ? Along : -Whole * Up;
			return {Of[0] * Cosine + Of[1] * -Sine + 0.0f, Of[1] * Cosine + Of[0] * Sine + 0.0f};
		}

		/** The way it points, from 0 round to the whole. */
		inline float WayOf(const std::array<float, 2>& Of)
		{
			const float Up = Atan2f(-Of[1], Of[0]);
			return (0.0f < Up ? 2.0f * Pi : 0.0f) - Up;
		}

		/** From one way to the other, the shorter way round. */
		inline float Between(const std::array<float, 2>& From, const std::array<float, 2>& To)
		{
			float By = WayOf(To) - WayOf(From);
			if (Pi < By) { By -= 2.0f * Pi; }
			if (By < -Pi) { By += 2.0f * Pi; }
			return By;
		}
	}
}
