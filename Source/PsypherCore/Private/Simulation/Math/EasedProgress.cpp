#include "Simulation/Math/EasedProgress.h"

#include "Simulation/Math/SingleFloat.h"

#include <algorithm>

namespace Psypher::Simulation
{
	float EasedProgress(float Time, float Start, float End, float EaseIn, float EaseOut)
	{
		if (Time >= End) { return 1; }
		if (Time <= Start) { return 0; }
		const float Span = End - Start;
		if (EaseIn + EaseOut > Span) { return 0; }
		const float Step = Time - Start;
		const float Unit = 1.f / (((Span + Span) - EaseIn) - EaseOut);
		float Lead = 0;
		if (std::abs(EaseIn) >= std::numeric_limits<float>::epsilon())
		{
			if (Step <= EaseIn) { return MinimumOf(1.f, Step * Step * Unit / EaseIn); }
			Lead = EaseIn * Unit;
		}
		if (Step <= Span - EaseOut)
		{
			const float Steady = (Step - EaseIn) * Unit;
			return MinimumOf(1.f, Steady + Steady + Lead);
		}
		const float Steady = ((Span - EaseIn) - EaseOut) * Unit;
		float Progress = Steady + Steady + Lead;
		if (std::abs(EaseOut) >= std::numeric_limits<float>::epsilon())
		{
			Progress += Unit * EaseOut;
			if (Step < Span)
			{
				const float Remaining = Span - Step;
				Progress -= Remaining * Remaining * Unit / EaseOut;
			}
		}
		return MinimumOf(1.f, Progress);
	}

	float EasedProgress(int32 Time, int32 Start, int32 End, int32 EaseIn, int32 EaseOut, EMultiplyAdd Rule)
	{
		if (Time >= End)
		{
			return 1.0f;
		}
		if (Time <= Start)
		{
			return 0.0f;
		}
		const int32 Span = TruncateToInt32(static_cast<float>(End - Start));
		const int32 Easings = EaseOut + EaseIn;
		if (Span < Easings)
		{
			return 0.0f;
		}
		const int32 Step = TruncateToInt32(static_cast<float>(Time - Start));
		// The area under the pace: a steady part counts twice what a part of the easings does.
		const float Unit = 1.0f / static_cast<float>(Span * 2 - Easings);
		float Lead = 0.0f;
		if (EaseIn != 0)
		{
			if (Step <= EaseIn)
			{
				return MinimumOf(1.0f, static_cast<float>(Step * Step) * Unit / static_cast<float>(EaseIn));
			}
			Lead = static_cast<float>(EaseIn) * Unit;
		}
		if (Step <= Span - EaseOut)
		{
			const float Steady = static_cast<float>(Step - EaseIn) * Unit;
			return MinimumOf(1.0f, Steady + Steady + Lead);
		}
		const float Steady = static_cast<float>(Span - Easings) * Unit;
		float Progress = Steady + Steady + Lead;
		if (EaseOut != 0)
		{
			Progress = MultiplyAdd(static_cast<float>(EaseOut), Unit, Progress, Rule);
			if (Span > Step)
			{
				const float Remaining = static_cast<float>(Span - Step);
				Progress = Progress - Remaining * Remaining * Unit / static_cast<float>(EaseOut);
			}
		}
		return MinimumOf(1.0f, Progress);
	}

	void StepToward(float& Value, float Target, float Share, float Most, float Least)
	{
		const float Step = (Target - Value) * Share;
		if (Least <= Step || Step <= -Least)
		{
			Value += std::clamp(Step, -Most, Most);
		}
		else if (0.0f < Step)
		{
			Value = std::min(Value + Least, Target);
		}
		else if (Step < 0.0f)
		{
			Value = std::max(Value - Least, Target);
		}
	}
}
