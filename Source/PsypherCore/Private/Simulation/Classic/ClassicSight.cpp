#include "Simulation/Classic/ClassicSight.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	void FClassicGlide::Step(float Place, float Width, float Zoom, bool bGlides)
	{
		/** On the screen: what is no more than this is how the view goes, and what is more than that is another place. */
		constexpr float Leap = 8.0f, Farthest = 400.0f;
		/** A spring that does not swing, and all but there after 0.4 seconds; what is left then is not seen. */
		constexpr float Quickness = 14.0f / 60.0f, Unseen = 0.05f;
		const float Was = std::exchange(Last, Place).value_or(Place);
		const float Gone = 0.0f < Width ? std::remainder(Place - Was, Width) : Place - Was, Now = Gone * Zoom;
		const auto IsFar = [](float From) { return Leap < std::fabs(From); };
		// What it does twice running is how it goes.
		if (IsFar(Now) && IsFar(Now - Goes) && IsFar(Now - Went))
		{
			Behind -= Gone - Goes / Zoom;
			if (!bGlides || Farthest < std::fabs(Behind * Zoom)) { Behind = Pace = 0.0f; }
		}
		else { Goes = Now; }
		Went = Now;
		if (Behind == 0.0f && Pace == 0.0f) { return; }
		const float Pull = Pace + Quickness * Behind, Fades = std::exp(-Quickness);
		Behind = (Behind + Pull) * Fades;
		Pace = (Pace - Quickness * Pull) * Fades;
		if (std::fabs(Behind * Zoom) < Unseen && std::fabs(Pace * Zoom) < Unseen) { Behind = Pace = 0.0f; }
	}
}
