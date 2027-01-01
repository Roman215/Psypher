#pragma once

#include "Simulation/Random/MersenneTwister.h"

namespace Psypher
{
	struct FRefinedParameters;
	enum class ECameraShakeAxis { Horizontal, Vertical };

	struct FCameraShakeWave
	{
		float Position = 0, Limit = 0, Speed = 0, Decay = 0;
		int32 Ticks = 0;

		PSYPHERCORE_API void Step();
	};

	class PSYPHERCORE_API FStageCameraShake
	{
	public:
		void Queue(ECameraShakeAxis Axis, FCameraShakeWave Wave);
		void QueuePreset(ECameraShakeAxis Axis, int32 Strength);
		void QueueSkill(int32 Kind, float Direction, const FRefinedParameters& Parameters);
		/** Stage entry clears the wave slots and keeps the last published displacement. */
		void ClearWaves();
		void Advance(Simulation::FMersenneTwister& Random);
		const std::array<float, 2>& Offset() const { return Published; }

		bool PatternActive = false;
		int32 RandomTicks = 0;

	private:
		struct FSlot
		{
			FCameraShakeWave X, Y;
			bool Active() const { return X.Ticks > 0 || Y.Ticks > 0; }
		};
		std::array<FSlot, 8> Slots{};
		int32 PatternTick = 0;
		std::array<float, 2> Pattern{}, Published{};
	};
}
