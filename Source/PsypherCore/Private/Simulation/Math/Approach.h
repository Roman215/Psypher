#pragma once

#include <array>
#include <cmath>

namespace Psypher::Simulation
{
	/** A value moved toward a goal by a step (its size), landing on the goal rather than passing it; none nearer than a
	 * float's precision, or without a step. */
	inline void Approach(float Goal, float Step, float& Value)
	{
		constexpr float Epsilon = 1.1920929e-07f;
		const float Gap = std::fabs(Value - Goal);
		Step = std::fabs(Step);
		if (Gap < Epsilon || Step == 0.0f)
		{
			return;
		}
		if (Gap <= Step)
		{
			Value = Goal;
			return;
		}
		Value = (Goal < Value ? -Step : Step) + Value;
	}

	/** A value eased toward a goal: a share of the way each time, no more than the most and no less than the least; on the
	 * goal once it is nearer than that, or would pass it. */
	inline void Ease(float Goal, float Share, float Most, float Least, float& Value)
	{
		const float Way = Goal - Value, Gap = std::fabs(Way);
		if (Gap < Least)
		{
			Value = Goal;
			return;
		}
		const float Step = std::fmax(std::fmin(std::fabs(Share * Way), Most), Least);
		Value = Gap <= Step ? Goal : Value + std::copysign(Step, Way);
	}

	/** The same for a place, along the straight way to its goal. */
	inline void Ease(const std::array<float, 2>& Goal, float Share, float Most, float Least, std::array<float, 2>& Place)
	{
		const std::array<float, 2> Way{Goal[0] - Place[0], Goal[1] - Place[1]};
		const float Gap = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		if (Gap < Least)
		{
			Place = Goal;
			return;
		}
		const float Step = Share * Gap;
		const float Of = Most < Step ? Most / Gap : Step < Least ? Least / Gap : Share;
		Place = {Place[0] + Way[0] * Of, Place[1] + Way[1] * Of};
	}
}
