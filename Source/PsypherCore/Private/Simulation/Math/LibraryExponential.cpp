#include "Simulation/Math/LibraryMath.h"

#include "Simulation/Math/SingleFloat.h"

#include <array>
#include <bit>
#include <cmath>
#include <limits>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float Infinity = std::numeric_limits<float>::infinity();
		constexpr float Huge = 0x1.93e594p+99f;
		constexpr float Tiny = 0x1.4484c0p-100f;

		/** 2 to the power (i - 8) / 16, each the double nearest. */
		constexpr std::array<double, 16> Exp2Steps = {
			0x1.6a09e667f3bcdp-1, 0x1.7a11473eb0187p-1, 0x1.8ace5422aa0dbp-1, 0x1.9c49182a3f090p-1,
			0x1.ae89f995ad3adp-1, 0x1.c199bdd85529cp-1, 0x1.d5818dcfba487p-1, 0x1.ea4afa2a490dap-1,
			0x1.0000000000000p+0, 0x1.0b5586cf9890fp+0, 0x1.172b83c7d517bp+0, 0x1.2387a6e756238p+0,
			0x1.306fe0a31b715p+0, 0x1.3dea64c123422p+0, 0x1.4bfdad5362a27p+0, 0x1.5ab07dd485429p+0,
		};

		/** Added to a value, leaves its sixteenths rounded in the float's lowest bits. */
		constexpr float Exp2Rounder = 0x1.8p19f;

		/** The polynomial for 2 to the power z, |z| at most 1/32. */
		constexpr double Exp2P1 = 0x1.62e43p-1;
		constexpr double Exp2P2 = 0x1.ebfbep-3;
		constexpr double Exp2P3 = 0x1.c6b348p-5;
		constexpr double Exp2P4 = 0x1.3b2c9cp-7;

		/** ln 2 in a head of few bits and its tail, by the sign of the argument. */
		constexpr std::array<float, 2> Ln2Head = {0x1.62e400p-1f, -0x1.62e400p-1f};
		constexpr std::array<float, 2> Ln2Tail = {0x1.7f7d1cp-20f, -0x1.7f7d1cp-20f};
		constexpr std::array<float, 2> Halves = {0.5f, -0.5f};
		constexpr float InverseLn2 = 0x1.715476p+0f;
		constexpr float ExpOverflow = 0x1.62e300p+6f;
		constexpr float ExpUnderflow = -0x1.9fe36ap+6f;
		constexpr float Euler = 0x1.5bf0a8p+1f;

		/** The polynomial of the exponential's remainder. */
		constexpr float ExpP1 = 0x1.55551ep-3f;
		constexpr float ExpP2 = -0x1.6aa42ap-9f;

		/** ln 2 in a head and its tail, for the logarithm. */
		constexpr float LogLn2Head = 0x1.62e300p-1f;
		constexpr float LogLn2Tail = 0x1.2fefa2p-17f;

		/** The polynomial of the logarithm's (1 + s) / (1 - s). */
		constexpr float LogLg1 = 0x1.555554p-1f;
		constexpr float LogLg2 = 0x1.999c26p-2f;
		constexpr float LogLg3 = 0x1.23d3dcp-2f;
		constexpr float LogLg4 = 0x1.f13c4cp-3f;
		constexpr float Third = 0x1.555556p-2f;

		/** The power's logarithm to base 2: its intervals (1 and 1.5), their logarithms' heads and tails. */
		constexpr std::array<float, 2> PowIntervals = {1.0f, 1.5f};
		constexpr std::array<float, 2> PowLogHeads = {0.0f, 0x1.2b8000p-1f};
		constexpr std::array<float, 2> PowLogTails = {0.0f, 0x1.a39fb8p-20f};

		/** The power's polynomial of (3/2)(log x - 2s - 2/3 s^3). */
		constexpr float PowL1 = 0x1.333334p-1f;
		constexpr float PowL2 = 0x1.b6db6ep-2f;
		constexpr float PowL3 = 0x1.555556p-2f;
		constexpr float PowL4 = 0x1.17460ap-2f;
		constexpr float PowL5 = 0x1.d864aap-3f;
		constexpr float PowL6 = 0x1.a7e284p-3f;

		/** The power's exponential polynomial. */
		constexpr float PowP1 = 0x1.555556p-3f;
		constexpr float PowP2 = -0x1.6c16c2p-9f;
		constexpr float PowP3 = 0x1.1566aap-14f;
		constexpr float PowP4 = -0x1.bbd41cp-20f;
		constexpr float PowP5 = 0x1.637698p-25f;

		/** ln 2 whole, and in a head and its tail; 2 / (3 ln 2) whole, and in a head and its tail; 1 / ln 2 whole,
		 * and in a head and its tail. */
		constexpr float PowLn2 = 0x1.62e430p-1f;
		constexpr float PowLn2Head = 0x1.62e400p-1f;
		constexpr float PowLn2Tail = 0x1.7f7d18p-20f;
		constexpr float PowCp = 0x1.ec709ep-1f;
		constexpr float PowCpHead = 0x1.ec8000p-1f;
		constexpr float PowCpTail = -0x1.ec478cp-14f;
		constexpr float PowInverseLn2 = 0x1.715476p+0f;
		constexpr float PowInverseLn2Head = 0x1.715400p+0f;
		constexpr float PowInverseLn2Tail = 0x1.d94ae0p-18f;

		/** What 128 less the logarithm to base 2 of the largest float (and half its last place) leaves. */
		constexpr float PowOverflowTail = 0x1.715478p-25f;

		float WithLowBitsCleared(float Value, uint32 Mask) { return FloatFromBits(FloatBits(Value) & Mask); }

		/**
		 * X times 2 to the power Exponent, as the x87's scaling and its store to a float give it: the exact product
		 * rounded once. Beyond 400 either way any float's product is out of range.
		 */
		float ScaleFloatByPowerOfTwo(float X, int32 Exponent)
		{
			const int32 Clamped = Exponent < -400 ? -400 : (Exponent > 400 ? 400 : Exponent);
			const double Power = DoubleFromBits(static_cast<uint64>(Clamped + 1023) << 52);
			return static_cast<float>(static_cast<double>(X) * Power);
		}
	}

	float Exp2f(float X)
	{
		const uint32 Bits = FloatBits(X);
		const uint32 Magnitude = Bits & 0x7FFFFFFFu;
		if (Magnitude >= 0x43000000u)
		{
			if (Magnitude >= 0x7F800000u)
			{
				// Negative infinity gives 0; a NaN, quieted, or positive infinity gives itself.
				return (Bits & 0x807FFFFFu) == 0x80000000u ? 0.0f : X + X;
			}
			if (X >= 128.0f)
			{
				return Infinity;
			}
			if (-150.0f >= X)
			{
				return 0x1p-100f * 0x1p-100f;
			}
		}
		else if (Magnitude <= 0x33000000u)
		{
			return X + 1.0f;
		}

		float Rounded = X + Exp2Rounder;
		uint32 Index = FloatBits(Rounded) + 8;
		const uint32 Scale = (Index & 0xFFFFFFF0u) << 16;
		Index &= 15;
		Rounded = Rounded + -Exp2Rounder;
		const double Z = static_cast<double>(X - Rounded);
		const double Power = std::bit_cast<double>(static_cast<uint64>(0x3FF00000u + Scale) << 32);
		const double Step = Exp2Steps[Index];
		const double U = Step * Z;
		const double Near = Step + U * (Z * Exp2P2 + Exp2P1);
		const double Far = U * (Z * Z) * (Z * Exp2P4 + Exp2P3);
		return static_cast<float>((Far + Near) * Power);
	}

	float Expf(float X)
	{
		const uint32 Bits = FloatBits(X);
		const uint32 Negative = Bits >> 31;
		const uint32 Magnitude = Bits & 0x7FFFFFFFu;
		if (Magnitude >= 0x42B17218u)
		{
			if (Magnitude > 0x7F800000u)
			{
				return X + X;
			}
			if (Magnitude == 0x7F800000u)
			{
				return Negative == 0 ? X : 0.0f;
			}
			if (X > ExpOverflow)
			{
				return Infinity;
			}
			if (X < ExpUnderflow)
			{
				return 0x1p-100f * 0x1p-100f;
			}
		}
		if (X == 1.0f)
		{
			return Euler;
		}

		// X less its nearest multiple K of ln 2, as a head and a tail.
		float Head = 0.0f;
		float Tail = 0.0f;
		int32 K = 0;
		if (Magnitude > 0x3EB17218u)
		{
			if (Magnitude < 0x3F851592u)
			{
				Head = X - Ln2Head[Negative];
				Tail = Ln2Tail[Negative];
				K = 1 - static_cast<int32>(Negative) - static_cast<int32>(Negative);
			}
			else
			{
				K = TruncateToInt32(InverseLn2 * X + Halves[Negative]);
				const float Multiple = static_cast<float>(K);
				Head = X - Multiple * Ln2Head[0];
				Tail = Multiple * Ln2Tail[0];
			}
			X = Head - Tail;
		}
		else if (Magnitude < 0x39000000u && Huge + X > 1.0f)
		{
			return 1.0f + X;
		}

		const float T = X * X;
		const uint32 Biased = K >= -125 ? static_cast<uint32>(0x7F + K) : static_cast<uint32>(0x7F + K + 100);
		const float TwoToK = FloatFromBits(Biased << 23);
		const float C = X - T * (ExpP1 + T * ExpP2);
		if (K == 0)
		{
			return 1.0f - ((X * C) / (C - 2.0f) - X);
		}
		const float Y = 1.0f - ((Tail - (X * C) / (2.0f - C)) - Head);
		if (K >= -125)
		{
			return K == 128 ? Y * 2.0f * 0x1p127f : Y * TwoToK;
		}
		return Y * TwoToK * 0x1p-100f;
	}

	float Logf(float X)
	{
		int32 Bits = static_cast<int32>(FloatBits(X));
		int32 K = 0;
		if (Bits < 0x00800000)
		{
			if ((Bits & 0x7FFFFFFF) == 0)
			{
				return -Infinity;
			}
			if (Bits < 0)
			{
				return InvalidOperation(X);
			}
			// A subnormal, scaled up.
			K -= 25;
			X *= 0x1p25f;
			Bits = static_cast<int32>(FloatBits(X));
		}
		if (Bits >= 0x7F800000)
		{
			return X + X;
		}
		K += (Bits >> 23) - 127;
		Bits &= 0x007FFFFF;
		// X or X / 2 brought within [sqrt(2) / 2, sqrt(2)).
		const int32 Half = (Bits + 0x4AFB20) & 0x800000;
		X = FloatFromBits(static_cast<uint32>(Bits | (Half ^ 0x3F800000)));
		K += Half >> 23;
		const float F = X - 1.0f;
		if ((0x007FFFFF & (0x8000 + Bits)) < 0xC000)
		{
			// |F| below 2^-9.
			if (F == 0.0f)
			{
				if (K == 0)
				{
					return 0.0f;
				}
				const float Dk = static_cast<float>(K);
				return Dk * LogLn2Head + Dk * LogLn2Tail;
			}
			const float R = F * F * (0.5f - Third * F);
			if (K == 0)
			{
				return F - R;
			}
			const float Dk = static_cast<float>(K);
			return Dk * LogLn2Head - ((R - Dk * LogLn2Tail) - F);
		}
		const float S = F / (2.0f + F);
		const float Dk = static_cast<float>(K);
		const float Z = S * S;
		const float W = Z * Z;
		const float T1 = W * (LogLg2 + W * LogLg4);
		const float T2 = Z * (LogLg1 + W * LogLg3);
		const int32 Far = (Bits - 0x30A3D0) | (0x35C288 - Bits);
		const float R = T2 + T1;
		if (Far > 0)
		{
			const float HalfSquare = 0.5f * F * F;
			if (K == 0)
			{
				return F - (HalfSquare - S * (HalfSquare + R));
			}
			return Dk * LogLn2Head - ((HalfSquare - (S * (HalfSquare + R) + Dk * LogLn2Tail)) - F);
		}
		if (K == 0)
		{
			return F - S * (F - R);
		}
		return Dk * LogLn2Head - ((S * (F - R) - Dk * LogLn2Tail) - F);
	}

	float Powf(float X, float Y)
	{
		const int32 Hx = static_cast<int32>(FloatBits(X));
		const int32 Hy = static_cast<int32>(FloatBits(Y));
		int32 Ix = Hx & 0x7FFFFFFF;
		const int32 Iy = Hy & 0x7FFFFFFF;

		if (Iy == 0)
		{
			return 1.0f;
		}
		if (Ix > 0x7F800000 || Iy > 0x7F800000)
		{
			return (X + 0.0f) + (Y + 0.0f);
		}

		// Whether Y is an odd (1) or even (2) integer, when X is negative.
		int32 YInteger = 0;
		if (Hx < 0)
		{
			if (Iy >= 0x4B800000)
			{
				YInteger = 2;
			}
			else if (Iy >= 0x3F800000)
			{
				const int32 Shift = 23 - ((Iy >> 23) - 0x7F);
				const int32 Whole = Iy >> Shift;
				if ((Whole << Shift) == Iy)
				{
					YInteger = 2 - (Whole & 1);
				}
			}
		}

		if (Iy == 0x3F800000)
		{
			return Hy < 0 ? 1.0f / X : X;
		}
		if (Iy == 0x7F800000)
		{
			if (Ix == 0x3F800000)
			{
				return InvalidOperation(Y);
			}
			if (Ix > 0x3F800000)
			{
				return Hy >= 0 ? Y : 0.0f;
			}
			return Hy < 0 ? -Y : 0.0f;
		}
		if (Hy == 0x40000000)
		{
			return X * X;
		}
		if (Hy == 0x3F000000 && Hx >= 0)
		{
			return std::sqrt(X);
		}

		float Ax = FloatFromBits(static_cast<uint32>(Ix));
		if (Ix == 0x7F800000 || Ix == 0 || Ix == 0x3F800000)
		{
			float Z = Hy < 0 ? 1.0f / Ax : Ax;
			if (Hx < 0)
			{
				if (((Ix - 0x3F800000) | YInteger) == 0)
				{
					Z = InvalidOperation(Z);
				}
				else if (YInteger == 1)
				{
					Z = -Z;
				}
			}
			return Z;
		}

		const int32 Positive = static_cast<int32>(static_cast<uint32>(Hx) >> 31) - 1;
		if ((Positive | YInteger) == 0)
		{
			return InvalidOperation(X);
		}
		const float Sign = (Positive | (YInteger - 1)) == 0 ? -1.0f : 1.0f;

		// The logarithm of |X| to base 2 as a head T1 and a tail T2.
		float T1 = 0.0f;
		float T2 = 0.0f;
		if (Iy > 0x4D000000)
		{
			// |Y| beyond 2^27: out of range unless X is within 2^-20 of 1.
			if (Ix < 0x3F7FFFF8)
			{
				return Hy < 0 ? Sign * Huge * Huge : Sign * Tiny * Tiny;
			}
			if (Ix > 0x3F800007)
			{
				return Hy > 0 ? Sign * Huge * Huge : Sign * Tiny * Tiny;
			}
			const float T = Ax - 1.0f;
			const float W = (T * T) * (0.5f - T * (Third - T * 0.25f));
			const float U = PowInverseLn2Head * T;
			const float V = T * PowInverseLn2Tail - W * PowInverseLn2;
			T1 = WithLowBitsCleared(U + V, 0xFFFFF000u);
			T2 = V - (T1 - U);
		}
		else
		{
			int32 N = 0;
			if (Ix < 0x00800000)
			{
				Ax *= 0x1p24f;
				N -= 24;
				Ix = static_cast<int32>(FloatBits(Ax));
			}
			N += (Ix >> 23) - 0x7F;
			const int32 Mantissa = Ix & 0x007FFFFF;
			Ix = Mantissa | 0x3F800000;
			int32 K = 0;
			if (Mantissa <= 0x1CC471)
			{
				K = 0;
			}
			else if (Mantissa < 0x5DB3D7)
			{
				K = 1;
			}
			else
			{
				N += 1;
				Ix -= 0x00800000;
			}
			Ax = FloatFromBits(static_cast<uint32>(Ix));

			// S = (Ax - b) / (Ax + b) as a head and a tail, b being 1 or 1.5.
			float U = Ax - PowIntervals[K];
			float V = 1.0f / (Ax + PowIntervals[K]);
			const float S = U * V;
			const float SHead = WithLowBitsCleared(S, 0xFFFFF000u);
			float THead = FloatFromBits(static_cast<uint32>((((Ix >> 1) & 0xFFFFF000) | 0x20000000) + 0x00400000 +
				(K << 21)));
			float TTail = Ax - (THead - PowIntervals[K]);
			const float STail = V * ((U - SHead * THead) - SHead * TTail);

			// The logarithm of Ax.
			float S2 = S * S;
			float R = S2 * S2 * (PowL1 + S2 * (PowL2 + S2 * (PowL3 + S2 * (PowL4 + S2 * (PowL5 + S2 * PowL6)))));
			R += STail * (SHead + S);
			S2 = SHead * SHead;
			THead = WithLowBitsCleared(3.0f + S2 + R, 0xFFFFF000u);
			TTail = R - ((THead - 3.0f) - S2);
			U = SHead * THead;
			V = STail * THead + TTail * S;
			const float PHead = WithLowBitsCleared(U + V, 0xFFFFF000u);
			const float PTail = V - (PHead - U);
			const float ZHead = PowCpHead * PHead;
			const float ZTail = PowCpTail * PHead + PTail * PowCp + PowLogTails[K];

			// Its logarithm to base 2: N + the interval's + ZHead + ZTail.
			const float T = static_cast<float>(N);
			T1 = WithLowBitsCleared(((ZHead + ZTail) + PowLogHeads[K]) + T, 0xFFFFF000u);
			T2 = ZTail - (((T1 - T) - PowLogHeads[K]) - ZHead);
		}

		// Y times the logarithm, as a head PHead and a tail PTail, and their sum Z.
		const float YHead = WithLowBitsCleared(Y, 0xFFFFF000u);
		float PTail = (Y - YHead) * T1 + Y * T2;
		float PHead = YHead * T1;
		float Z = PTail + PHead;
		int32 J = static_cast<int32>(FloatBits(Z));
		if (J > 0x43000000)
		{
			return Sign * Huge * Huge;
		}
		if (J == 0x43000000)
		{
			if (PTail + PowOverflowTail > Z - PHead)
			{
				return Sign * Huge * Huge;
			}
		}
		else if ((J & 0x7FFFFFFF) > 0x43160000)
		{
			return Sign * Tiny * Tiny;
		}
		else if (static_cast<uint32>(J) == 0xC3160000u)
		{
			if (PTail <= Z - PHead)
			{
				return Sign * Tiny * Tiny;
			}
		}

		// 2 to the power Z: its integer part N apart, the rest through the exponential.
		const int32 I = J & 0x7FFFFFFF;
		int32 K = (I >> 23) - 0x7F;
		int32 N = 0;
		if (I > 0x3F000000)
		{
			N = J + (0x00800000 >> (K + 1));
			K = ((N & 0x7FFFFFFF) >> 23) - 0x7F;
			const float Whole = FloatFromBits(static_cast<uint32>(N & ~(0x007FFFFF >> K)));
			N = ((N & 0x007FFFFF) | 0x00800000) >> (23 - K);
			if (J < 0)
			{
				N = -N;
			}
			PHead -= Whole;
		}
		float T = WithLowBitsCleared(PTail + PHead, 0xFFFF8000u);
		const float U = T * PowLn2Head;
		const float V = (PTail - (T - PHead)) * PowLn2 + T * PowLn2Tail;
		Z = U + V;
		const float W = V - (Z - U);
		T = Z * Z;
		const float T1Poly = Z - T * (PowP1 + T * (PowP2 + T * (PowP3 + T * (PowP4 + T * PowP5))));
		const float R = (Z * T1Poly) / (T1Poly - 2.0f) - (W + Z * W);
		Z = 1.0f - (R - Z);
		J = static_cast<int32>(FloatBits(Z)) + static_cast<int32>(static_cast<uint32>(N) << 23);
		if ((J >> 23) <= 0)
		{
			Z = ScaleFloatByPowerOfTwo(Z, N);
		}
		else
		{
			Z = FloatFromBits(static_cast<uint32>(J));
		}
		return Sign * Z;
	}
}
