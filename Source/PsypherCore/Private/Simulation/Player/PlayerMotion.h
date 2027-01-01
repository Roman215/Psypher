#pragma once

#include <algorithm>
#include <cmath>

namespace Psypher::PlayerMotion
{
	/** A speed kept by a share a frame, or zero once it is none. */
	inline float Keep(float Value, float Share)
	{
		return std::fabs(Value) > 0.0f ? Value * Share : 0.0f;
	}

	/** A speed eased toward zero by an amount a frame, never past it, its sign kept (a zero's too). */
	inline float TowardZero(float Value, float Amount)
	{
		const auto AtLeastZero = [](float Left) { return Left < 0.0f ? 0.0f : Left; };
		return Value < 0.0f ? -AtLeastZero(-Value - Amount) : AtLeastZero(Value - Amount);
	}

	/** The magnitude limited to Limit, its sign kept. */
	inline float ClampMagnitude(float Value, float Limit)
	{
		if (std::fabs(Value) <= Limit)
		{
			return Value;
		}
		return Value < 0.0f ? -Limit : Limit;
	}
}
