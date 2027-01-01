#include "Input/HeartBeat.h"

#include <array>

namespace Psypher
{
	uint8 FHeartBeat::Step()
	{
		static constexpr std::array<uint8, 32> Beat{6, 14, 17, 21, 22, 24, 26, 30, 29, 27, 25, 19, 10, 7, 5, 4, 1, 0, 2, 63, 234, 236, 232, 226,
			203, 165, 133, 99, 90, 62, 60, 4};
		if (Next == Still) { return 0; }
		const uint8 Now = Beat[static_cast<std::size_t>(Next)];
		if (++Next == static_cast<int32>(Beat.size())) { Next = Still; }
		return Now;
	}

	uint8 FPowHeart::Step(float Power, float Most)
	{
		// The gauge is seldom quite empty here: a skill that asks for more than it holds is not begun.
		constexpr float NearlySpent = 0.1f;
		const bool bComesBack = Last < Power;
		Last = Power;
		if (Most <= Power) { bSpent = false; }
		else if (Power < Most * NearlySpent) { bSpent = true; }
		if (!bSpent) { Risen = 0; }
		else if (bComesBack && Risen++ % FHeartBeat::Every == 0) { Beat.Begin(); }
		return Beat.Step();
	}
}
