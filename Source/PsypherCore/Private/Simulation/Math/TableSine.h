#pragma once

#include "Foundation/Types.h"
#include "Simulation/Math/SingleFloat.h"

#include <array>
#include <span>

namespace Psypher::Simulation
{
	/** The sine of an angle in 65,536ths of a turn, folded into the quarter wave the game keeps. */
	inline float TableSine(std::span<const float> Quarter, uint16 Angle)
	{
		if (static_cast<int16>(Angle) < 0)
		{
			const uint32 Folded = Angle ^ 0x8000u;
			return Folded <= 0x4000 ? -Quarter[Folded] : -Quarter[static_cast<uint16>(-Angle)];
		}
		return Angle <= 0x4000 ? Quarter[Angle] : Quarter[static_cast<uint16>(0x8000 - Angle)];
	}

	inline uint16 TableAngle(float Radians, EMultiplyAdd Rule = EMultiplyAdd::Rounded)
	{
		const float Turns = Radians / 6.2831855f;
		const float WholeTurns = Rule == EMultiplyAdd::Fused ? static_cast<float>(TruncateToInt64(Turns))
			: static_cast<float>(TruncateToInt32(Turns));
		const int32 Units = TruncateToInt32(MultiplyAdd(-WholeTurns,6.2831855f,Radians,Rule) * 10430.378f);
		const int32 Wrapped = Units < -0x8000 ? Units + 0x10000 : Units >= 0x8000 ? Units - 0x10000 : Units;
		return static_cast<uint16>(Wrapped);
	}

	/** The way an angle in radians points (its cosine across, its sine down), looked up in the quarter wave. */
	inline std::array<float, 2> TableWay(std::span<const float> Quarter, float Radians)
	{
		const uint16 Angle = TableAngle(Radians);
		return {TableSine(Quarter, static_cast<uint16>(Angle + 0x4000)), TableSine(Quarter, Angle)};
	}

	/** A point turned about the origin by an angle in radians, its sine and cosine looked up in the quarter wave. */
	inline void TurnPoint(std::span<const float> Quarter, float Radians, float& X, float& Y)
	{
		const uint16 Angle = TableAngle(Radians);
		const float Sine = TableSine(Quarter, Angle);
		const float Cosine = TableSine(Quarter, static_cast<uint16>(Angle + 0x4000));
		const float OldX = X;
		X = Cosine * OldX - Sine * Y;
		Y = Sine * OldX + Cosine * Y;
	}
}
