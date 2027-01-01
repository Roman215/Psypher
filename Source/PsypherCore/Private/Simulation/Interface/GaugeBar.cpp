#include "Simulation/Interface/GaugeBar.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		/** How long the bar waits once its target has gone down. */
		constexpr int32 MoveDelay = 29;
		constexpr float Parts = 100.0f, NearShare = 0.02f, SlowestShare = 0.25f;
	}

	void FGaugeBar::Step()
	{
		if (Target < LastTarget)
		{
			LastTarget = Target;
			Delay = MoveDelay;
			return;
		}
		if (Delay != 0 && --Delay != 0)
		{
			return;
		}
		Target = std::min(std::max(Target, Least), Most);
		Shown = std::min(std::max(Shown, Least), Most);
		if (Shown == Target)
		{
			return;
		}
		// A hundredth of the bar a frame, less as it comes near.
		const float Part = (Most - Least) / Parts;
		const float Moved = std::max(std::min(Part, std::abs(Target - Shown) * NearShare), Part * SlowestShare) * Pace;
		Shown = Target < Shown ? std::max(Shown - Moved, Target) : std::min(Shown + Moved, Target);
	}

	float FGaugeBar::ShownShare() const
	{
		const float Span = Most - Least;
		return std::numeric_limits<float>::epsilon() <= std::abs(Span) ? (Shown - Least) / Span : 0.0f;
	}
}
