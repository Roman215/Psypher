#include "Simulation/Math/SineCosine.h"

#include "Simulation/Math/SingleFloat.h"

#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		const float TwoOverPi = FloatFromBits(0x3F22F983u);
		const float HalfPiHigh = FloatFromBits(0x3FC90FDAu);
		const float HalfPiLow = FloatFromBits(0x33A22168u);
		const float Cosine0 = FloatFromBits(0xBAB24993u);
		const float Cosine1 = FloatFromBits(0x3D2AA036u);
		const float Cosine2 = FloatFromBits(0xBEFFFFDFu);
		const float Sine0 = FloatFromBits(0xB94C8C6Eu);
		const float Sine1 = FloatFromBits(0x3C088342u);
		const float Sine2 = FloatFromBits(0xBE2AAAA1u);
		constexpr uint32 SignBit = 0x80000000u;
		constexpr uint32 AllOnes = 0xFFFFFFFFu;

		float Negated(float Value) { return FloatFromBits(FloatBits(Value) ^ SignBit); }
	}

	FSineCosine SineCosine(float Angle)
	{
		// The nearest quarter turn: the scaled angle plus a half of its own sign, truncated.
		float Scaled = Angle * TwoOverPi;
		Scaled = Scaled + std::copysign(0.5f, Angle);
		const uint32 Quarter = static_cast<uint32>(TruncateToInt32(Scaled));
		const float Whole = std::trunc(Scaled);

		float Remainder = Angle - Whole * HalfPiHigh;
		Remainder = Remainder - Whole * HalfPiLow;
		const float Square = Remainder * Remainder;

		float Cosine = Square * Cosine0 + Cosine1;
		Cosine = Square * Cosine + Cosine2;
		Cosine = Square * Cosine + 1.0f;

		float Sine = Square * Sine0 + Sine1;
		Sine = Square * Sine + Sine2;
		const float Cube = Remainder * Square;
		Sine = Remainder + Cube * Sine;

		// The sine is the remainder's sine in even quarters, its cosine in odd ones; the cosine the other way about.
		const uint32 Next = (Quarter & 3u) + 1u;
		float SineResult = (Quarter & 1u) == 0 ? Sine : Cosine;
		float CosineResult = (Next & 1u) == 0 ? Sine : Cosine;
		if ((Quarter & 2u) != 0)
		{
			SineResult = Negated(SineResult);
		}
		if ((Next & 2u) != 0)
		{
			CosineResult = Negated(CosineResult);
		}

		if (Angle == 0.0f)
		{
			SineResult = Angle;
		}
		if ((FloatBits(Angle) & ~SignBit) == 0x7F800000u)
		{
			SineResult = FloatFromBits(AllOnes);
			CosineResult = FloatFromBits(AllOnes);
		}
		return FSineCosine{SineResult, CosineResult};
	}
}
