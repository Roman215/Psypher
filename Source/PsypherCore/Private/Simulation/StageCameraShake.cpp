#include "Simulation/StageCameraShake.h"

#include "Formats/RefinedParameters.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	void FCameraShakeWave::Step()
	{
		if (Ticks == 0)
		{
			Position = 0;
			return;
		}
		Position += Speed;
		const bool bBelow = Position < -Limit;
		if (bBelow || Position > Limit)
		{
			Limit *= Decay;
			Speed = std::abs(Speed) * Decay;
			Position = bBelow ? -Limit : Limit;
			if (!bBelow) { Speed = -Speed; }
		}
		if (Ticks > 0) { --Ticks; }
		if (std::abs(Speed) < 0.1f) { Speed = Position = 0; }
	}

	void FStageCameraShake::Queue(ECameraShakeAxis Axis, FCameraShakeWave Wave)
	{
		const auto Free = std::find_if(Slots.begin(), Slots.end(), [](const FSlot& Slot) { return !Slot.Active(); });
		if (Free != Slots.end()) { (Axis == ECameraShakeAxis::Horizontal ? Free->X : Free->Y) = Wave; }
	}

	void FStageCameraShake::QueuePreset(ECameraShakeAxis Axis, int32 Strength)
	{
		constexpr std::array Presets{FCameraShakeWave{0, 4, 4, 0.8f, 8},
			FCameraShakeWave{0, 8, 8, 0.9f, 60}, FCameraShakeWave{0, 16, 16, 0.9f, 120}};
		if (Strength >= 0 && Strength < static_cast<int32>(Presets.size())) { Queue(Axis, Presets[Strength]); }
	}

	void FStageCameraShake::QueueSkill(int32 Kind, float Direction, const FRefinedParameters& P)
	{
		using enum ECameraShakeAxis;
		switch (Kind)
		{
		case 1: Queue(Horizontal, {P.Float(1585), P.Float(1586), P.Float(1587), P.Float(1588), P.Int(1589)}); break;
		case 2: Queue(Horizontal, {-8 * Direction, 8, 16, 0.8f, 4}); break;
		case 3: Queue(Horizontal, {-8 * Direction, 8, 16, 0.9f, 12}); break;
		case 4: Queue(Vertical, {4, 4, 8, 0.8f, 4}); break;
		case 5: Queue(Vertical, {8, 8, 16, 0.8f, 4}); break;
		case 6: Queue(Vertical, {8, 8, 16, 0.9f, 12}); break;
		}
	}

	void FStageCameraShake::ClearWaves()
	{
		Slots = {};
	}

	void FStageCameraShake::Advance(Simulation::FMersenneTwister& Random)
	{
		if (RandomTicks > 0)
		{
			// Both random signs are consumed before the fixed pattern overwrites their displacement.
			if ((RandomTicks & 1) == 0) { Random.Next(); Random.Next(); }
			--RandomTicks;
		}
		std::array<float, 2> Overlay{};
		if (PatternActive)
		{
			if (PatternTick < 2) { Pattern[0] = Pattern[0] * 0.5f - 3; }
			else if (PatternTick < 4) { Pattern[1] = Pattern[1] * 0.5f - 6; }
			else if (PatternTick < 6) { Pattern[0] = Pattern[0] * 0.5f + 3; }
			else if (PatternTick < 10) { Pattern[1] = Pattern[1] * 0.5f + 6; }
			else { Pattern = {}; PatternActive = false; }
			PatternTick = PatternActive ? PatternTick + 1 : 0;
			Overlay = Pattern;
		}
		Published = {};
		for (auto& Slot : Slots)
		{
			Slot.X.Step();
			Slot.Y.Step();
			if (!Slot.Active()) { continue; }
			if (std::abs(Slot.X.Position) > std::abs(Published[0])) { Published[0] = Slot.X.Position; }
			if (std::abs(Slot.Y.Position) > std::abs(Published[1])) { Published[1] = Slot.Y.Position; }
		}
		Published[0] += Overlay[0];
		Published[1] += Overlay[1];
	}
}
