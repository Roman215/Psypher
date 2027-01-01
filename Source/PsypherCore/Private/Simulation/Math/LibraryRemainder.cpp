#include "Simulation/Math/LibraryMath.h"

#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Simulation
{
	namespace
	{
		/** A zero with the sign bit given. */
		float SignedZero(uint32 Sign) { return FloatFromBits(Sign); }
	}

	float Fmodf(float X, float Y)
	{
		const uint32 Sign = FloatBits(X) & 0x80000000u;
		int32 Hx = static_cast<int32>(FloatBits(X) ^ Sign);
		int32 Hy = static_cast<int32>(FloatBits(Y) & 0x7FFFFFFFu);

		if (Hy == 0 || Hx >= 0x7F800000 || Hy > 0x7F800000)
		{
			return InvalidOperation(Y, X);
		}
		if (Hx < Hy)
		{
			return X;
		}
		if (Hx == Hy)
		{
			return SignedZero(Sign);
		}

		// Each operand's exponent (neither is zero here), a subnormal's as if it were normal.
		const auto ExponentOf = [](int32 Bits) {
			if (Bits >= 0x00800000)
			{
				return (Bits >> 23) - 127;
			}
			int32 Exponent = -126;
			for (uint32 Shifted = static_cast<uint32>(Bits) << 8; (Shifted & 0x80000000u) == 0; Shifted <<= 1)
			{
				Exponent -= 1;
			}
			return Exponent;
		};
		const int32 Ix = ExponentOf(Hx);
		int32 Iy = ExponentOf(Hy);

		// The significands, aligned as normal numbers.
		Hx = Ix >= -126 ? (0x00800000 | (0x007FFFFF & Hx)) : Hx << (-126 - Ix);
		Hy = Iy >= -126 ? (0x00800000 | (0x007FFFFF & Hy)) : Hy << (-126 - Iy);

		// Fixed-point long division, a bit a step.
		for (int32 Steps = Ix - Iy; Steps > 0; --Steps)
		{
			const int32 Difference = Hx - Hy;
			if (Difference < 0)
			{
				Hx = Hx + Hx;
			}
			else
			{
				if (Difference == 0)
				{
					return SignedZero(Sign);
				}
				Hx = Difference + Difference;
			}
		}
		const int32 Difference = Hx - Hy;
		if (Difference >= 0)
		{
			Hx = Difference;
		}
		if (Hx == 0)
		{
			return SignedZero(Sign);
		}

		// Back to a float with X's sign.
		while (Hx < 0x00800000)
		{
			Hx = Hx + Hx;
			Iy -= 1;
		}
		if (Iy >= -126)
		{
			Hx = (Hx - 0x00800000) | ((Iy + 127) << 23);
		}
		else
		{
			Hx >>= -126 - Iy;
		}
		return FloatFromBits(static_cast<uint32>(Hx) | Sign);
	}

	double Modf(double X, double& IntegralPart)
	{
		const uint64 Bits = DoubleBits(X);
		const uint64 SignBit = Bits & 0x8000000000000000ull;
		const int32 Exponent = static_cast<int32>((Bits >> 52) & 0x7FF) - 1023;
		IntegralPart = X;
		if (Exponent == 1024)
		{
			// A NaN gives itself for both; an infinity a zero of its sign as the fraction.
			return (Bits & 0x000FFFFFFFFFFFFFull) != 0 ? X : DoubleFromBits(SignBit);
		}
		if (Exponent >= 52)
		{
			return DoubleFromBits(SignBit);
		}
		if (Exponent < 0)
		{
			IntegralPart = DoubleFromBits(SignBit);
			return X;
		}
		const uint64 Fraction = 0x000FFFFFFFFFFFFFull >> Exponent;
		if ((Bits & Fraction) == 0)
		{
			return DoubleFromBits(SignBit);
		}
		IntegralPart = DoubleFromBits(Bits & ~Fraction);
		return X - IntegralPart;
	}
}
