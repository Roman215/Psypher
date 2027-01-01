#include "Simulation/Math/LibraryMath.h"

#include "Simulation/Math/PiHalvesReduction.h"
#include "Simulation/Math/SingleFloat.h"

#include <array>

namespace Psypher::Simulation
{
	namespace
	{
		/** The sine's polynomial for |x| up to pi / 4, in double. */
		constexpr double SineS1 = -0x1.5555554cbac77p-3;
		constexpr double SineS2 = 0x1.11110896efbb2p-7;
		constexpr double SineS3 = -0x1.a00f9e2cae774p-13;
		constexpr double SineS4 = 0x1.6cd878c3b46a7p-19;

		/** The cosine's polynomial for |x| up to pi / 4, in double. */
		constexpr double CosineC0 = -0x1.ffffffd0c5e81p-2;
		constexpr double CosineC1 = 0x1.55553e1053a42p-5;
		constexpr double CosineC2 = -0x1.6c087e80f1e27p-10;
		constexpr double CosineC3 = 0x1.99342e0ee5069p-16;

		/** Multiples of pi / 2, each the double nearest. */
		constexpr double PiHalves1 = 0x1.921fb54442d18p+0;
		constexpr double PiHalves2 = 0x1.921fb54442d18p+1;
		constexpr double PiHalves3 = 0x1.2d97c7f3321d2p+2;
		constexpr double PiHalves4 = 0x1.921fb54442d18p+2;

		/** 2 / pi, and pi / 2 in a 33-bit head and its tail, for the single-precision reduction. */
		constexpr double TwoOverPi = 0x1.45f306dc9c883p-1;
		constexpr double FloatPiHalvesHead = 0x1.921fb50000000p+0;
		constexpr double FloatPiHalvesTail = 0x1.110b4611a6263p-26;

		/** Added to a double, leaves it rounded to an integer. */
		constexpr double IntegerRounder = 0x1.8p52;

		/** pi / 2 in three 33-bit heads and their tails, for the double-precision reduction. */
		constexpr double PiHalvesHead1 = 0x1.921fb54400000p+0;
		constexpr double PiHalvesTail1 = 0x1.0b4611a626331p-34;
		constexpr double PiHalvesHead2 = 0x1.0b4611a600000p-34;
		constexpr double PiHalvesTail2 = 0x1.3198a2e037073p-69;
		constexpr double PiHalvesHead3 = 0x1.3198a2e000000p-69;
		constexpr double PiHalvesTail3 = 0x1.b839a252049c1p-104;

		/** The first four multiples of the first head and its tail, as the library keeps them. */
		constexpr std::array<double, 4> PiHalvesHeads = {
			PiHalvesHead1, 0x1.921fb54400000p+1, 0x1.2d97c7f300000p+2, 0x1.921fb54400000p+2};
		constexpr std::array<double, 4> PiHalvesTails = {
			PiHalvesTail1, 0x1.0b4611a626331p-33, 0x1.90e91a79394cap-33, 0x1.0b4611a626331p-32};

		/** The single tangent's polynomial for |x| up to pi / 4, in double. */
		constexpr std::array<double, 6> FloatTangentT = {
			0x1.5554d3418c99fp-2, 0x1.112fd38999f72p-3, 0x1.b54c91d865afep-5, 0x1.91df3908c33cep-6,
			0x1.85dadfcecf44ep-9, 0x1.362b9bf971bcdp-7,
		};

		/** The tangent's polynomial for |x| up to 0.6744, and pi / 4 as a head and its tail. */
		constexpr std::array<double, 13> TangentT = {
			0x1.5555555555563p-2, 0x1.111111110fe7ap-3, 0x1.ba1ba1bb341fep-5, 0x1.664f48406d637p-6,
			0x1.226e3e96e8493p-7, 0x1.d6d22c9560328p-9, 0x1.7dbc8fee08315p-10, 0x1.344d8f2f26501p-11,
			0x1.026f71a8d1068p-12, 0x1.47e88a03792a6p-14, 0x1.2b80f32f0a7e9p-14, -0x1.375cbdb605373p-16,
			0x1.b2a7074bf7ad4p-16,
		};
		constexpr double QuarterPi = 0x1.921fb54442d18p-1;
		constexpr double QuarterPiTail = 0x1.1a62633145c07p-55;

		/** The sine of |X| up to pi / 4. */
		float SineKernel(double X)
		{
			const double Z = X * X;
			const double W = Z * Z;
			const double R = SineS3 + Z * SineS4;
			const double S = Z * X;
			return static_cast<float>((X + S * (SineS1 + Z * SineS2)) + S * W * R);
		}

		/** The cosine of |X| up to pi / 4. */
		float CosineKernel(double X)
		{
			const double Z = X * X;
			const double W = Z * Z;
			const double R = CosineC2 + Z * CosineC3;
			return static_cast<float>(((1.0 + Z * CosineC0) + W * CosineC1) + (W * Z) * R);
		}

		/** A finite float beyond 9 pi / 4 reduced by its multiples of pi / 2: the remainder, and the quadrant. */
		int32 ReduceFloat(float X, double& Remainder)
		{
			const uint32 Bits = FloatBits(X);
			const uint32 Magnitude = Bits & 0x7FFFFFFFu;
			if (Magnitude < 0x4DC90FDBu)
			{
				const double Wide = X;
				const double Nearest = (Wide * TwoOverPi + IntegerRounder) - IntegerRounder;
				Remainder = (Wide - Nearest * FloatPiHalvesHead) - Nearest * FloatPiHalvesTail;
				return static_cast<int32>(Nearest);
			}
			const int32 Exponent = static_cast<int32>(Magnitude >> 23) - 150;
			const double Scaled = FloatFromBits(Magnitude - (static_cast<uint32>(Exponent) << 23));
			double Reduced = 0.0;
			const int32 Quadrant = ReducePiHalves(&Scaled, &Reduced, Exponent, 1, 0);
			if (static_cast<int32>(Bits) < 0)
			{
				Remainder = -Reduced;
				return -Quadrant;
			}
			Remainder = Reduced;
			return Quadrant;
		}

		/** The single tangent of |X| up to pi / 4, or minus its reciprocal. */
		float FloatTangentKernel(double X, bool bReciprocal)
		{
			const double Square = X * X;
			const double Cube = X * Square;
			const double High = FloatTangentT[2] + Square * FloatTangentT[3]
				+ Square * Square * (FloatTangentT[4] + Square * FloatTangentT[5]);
			const double Tangent = X + Cube * (FloatTangentT[0] + Square * FloatTangentT[1]) + Cube * (Square * Square) * High;
			return static_cast<float>(bReciprocal ? -1.0 / Tangent : Tangent);
		}

		/** The tangent of |X| up to pi / 4 plus its tail Y: Sign 1 the tangent, -1 minus its reciprocal. */
		double TangentKernel(double X, double Y, int32 Sign)
		{
			const int32 High = static_cast<int32>(DoubleBits(X) >> 32);
			const int32 Magnitude = High & 0x7FFFFFFF;
			const bool Folded = Magnitude >= 0x3FE59428;
			if (Folded)
			{
				// Near pi / 4 the tangent is taken of pi / 4 less X.
				if (High < 0)
				{
					X = -X;
					Y = -Y;
				}
				X = (QuarterPi - X) + (QuarterPiTail - Y);
				Y = 0.0;
			}
			const auto& T = TangentT;
			double Z = X * X;
			double W = Z * Z;
			double R = T[1] + W * (T[3] + W * (T[5] + W * (T[7] + W * (T[9] + W * T[11]))));
			double V = Z * (T[2] + W * (T[4] + W * (T[6] + W * (T[8] + W * (T[10] + W * T[12])))));
			double S = Z * X;
			R = Y + Z * (S * (R + V) + Y);
			R += T[0] * S;
			W = X + R;
			if (Folded)
			{
				V = static_cast<double>(Sign);
				return static_cast<double>(1 - ((High >> 30) & 2)) * (V - 2.0 * (X - (W * W / (W + V) - R)));
			}
			if (Sign == 1)
			{
				return W;
			}
			// Minus the reciprocal, computed in two parts.
			Z = DoubleFromBits(DoubleBits(W) & 0xFFFFFFFF00000000ull);
			V = R - (Z - X);
			const double A = -1.0 / W;
			const double Head = DoubleFromBits(DoubleBits(A) & 0xFFFFFFFF00000000ull);
			S = 1.0 + Head * Z;
			return Head + A * (S + Head * V);
		}

		/** A finite double beyond pi / 4 reduced by its multiples of pi / 2: the remainder as a head and a tail, and
		 * the quadrant. */
		int32 ReduceDouble(double X, double& Head, double& Tail)
		{
			const uint64 Bits = DoubleBits(X);
			const int32 High = static_cast<int32>(Bits >> 32);
			const int32 Magnitude = High & 0x7FFFFFFF;
			const auto Near = [&](int32 Multiple) {
				// Within a few quarters: one head and its tail subtracted.
				const double Step = PiHalvesHeads[Multiple - 1];
				const double StepTail = PiHalvesTails[Multiple - 1];
				if (High > 0)
				{
					const double Z = X - Step;
					Head = Z - StepTail;
					Tail = (Z - Head) - StepTail;
					return Multiple;
				}
				const double Z = X + Step;
				Head = Z + StepTail;
				Tail = (Z - Head) + StepTail;
				return -Multiple;
			};
			bool Medium = false;
			if (Magnitude <= 0x400F6A7A)
			{
				if ((Magnitude & 0xFFFFF) == 0x921FB)
				{
					Medium = true;
				}
				else
				{
					return Near(Magnitude <= 0x4002D97C ? 1 : 2);
				}
			}
			else if (Magnitude <= 0x401C463B)
			{
				if (Magnitude <= 0x4015FDBC)
				{
					if (Magnitude != 0x4012D97C)
					{
						return Near(3);
					}
				}
				else if (Magnitude != 0x401921FB)
				{
					return Near(4);
				}
				Medium = true;
			}
			else if (Magnitude < 0x413921FB)
			{
				Medium = true;
			}

			if (Medium)
			{
				// The nearest multiple subtracted in up to three rounds, each with 33 more bits of pi / 2.
				const double Nearest = (X * TwoOverPi + IntegerRounder) - IntegerRounder;
				const int32 Quadrant = static_cast<int32>(Nearest);
				double R = X - Nearest * PiHalvesHead1;
				double W = Nearest * PiHalvesTail1;
				const int32 Exponent = Magnitude >> 20;
				const auto LostBits = [&] {
					return Exponent - static_cast<int32>((DoubleBits(Head) >> 52) & 0x7FF);
				};
				Head = R - W;
				if (LostBits() > 16)
				{
					double T = R;
					W = Nearest * PiHalvesHead2;
					R = T - W;
					W = Nearest * PiHalvesTail2 - ((T - R) - W);
					Head = R - W;
					if (LostBits() > 49)
					{
						T = R;
						W = Nearest * PiHalvesHead3;
						R = T - W;
						W = Nearest * PiHalvesTail3 - ((T - R) - W);
						Head = R - W;
					}
				}
				Tail = (R - Head) - W;
				return Quadrant;
			}

			// Large: the argument in three 24-bit words for the full reduction.
			const int32 Exponent = (Magnitude >> 20) - 1046;
			const uint64 ScaledHigh = static_cast<uint32>(Magnitude - (Exponent << 20));
			double Z = DoubleFromBits((ScaledHigh << 32) | (Bits & 0xFFFFFFFFull));
			std::array<double, 3> Words{};
			for (int32 Word = 0; Word < 2; ++Word)
			{
				Words[Word] = static_cast<double>(static_cast<int32>(Z));
				Z = (Z - Words[Word]) * 0x1p24;
			}
			Words[2] = Z;
			int32 Count = 3;
			while (Words[Count - 1] == 0.0)
			{
				--Count;
			}
			std::array<double, 2> Reduced{};
			const int32 Quadrant = ReducePiHalves(Words.data(), Reduced.data(), Exponent, Count, 1);
			if (High < 0)
			{
				Head = -Reduced[0];
				Tail = -Reduced[1];
				return -Quadrant;
			}
			Head = Reduced[0];
			Tail = Reduced[1];
			return Quadrant;
		}
	}

	float Sinf(float X)
	{
		const uint32 Bits = FloatBits(X);
		const uint32 Magnitude = Bits & 0x7FFFFFFFu;
		const bool Positive = static_cast<int32>(Bits) > 0;
		const double Wide = X;
		if (Magnitude <= 0x3F490FDAu)
		{
			if (Magnitude < 0x39800000u && TruncateToInt32(X) == 0)
			{
				return X;
			}
			return SineKernel(Wide);
		}
		if (Magnitude <= 0x407B53D1u)
		{
			if (Magnitude <= 0x4016CBE3u)
			{
				return Positive ? CosineKernel(Wide - PiHalves1) : -CosineKernel(Wide + PiHalves1);
			}
			return SineKernel((Positive ? PiHalves2 : -PiHalves2) - Wide);
		}
		if (Magnitude <= 0x40E231D5u)
		{
			if (Magnitude <= 0x40AFEDDFu)
			{
				return Positive ? -CosineKernel(Wide - PiHalves3) : CosineKernel(Wide + PiHalves3);
			}
			return SineKernel(Wide + (Positive ? -PiHalves4 : PiHalves4));
		}
		if (Magnitude >= 0x7F800000u)
		{
			return InvalidOperation(X);
		}
		double Remainder = 0.0;
		switch (ReduceFloat(X, Remainder) & 3)
		{
		case 0:
			return SineKernel(Remainder);
		case 1:
			return CosineKernel(Remainder);
		case 2:
			return SineKernel(-Remainder);
		default:
			return -CosineKernel(Remainder);
		}
	}

	float Cosf(float X)
	{
		const uint32 Bits = FloatBits(X);
		const uint32 Magnitude = Bits & 0x7FFFFFFFu;
		const bool Positive = static_cast<int32>(Bits) > 0;
		const double Wide = X;
		if (Magnitude <= 0x3F490FDAu)
		{
			if (Magnitude < 0x39800000u && TruncateToInt32(X) == 0)
			{
				return 1.0f;
			}
			return CosineKernel(Wide);
		}
		if (Magnitude <= 0x407B53D1u)
		{
			if (Magnitude > 0x4016CBE3u)
			{
				return -CosineKernel(Wide + (Positive ? -PiHalves2 : PiHalves2));
			}
			return Positive ? SineKernel(PiHalves1 - Wide) : SineKernel(Wide + PiHalves1);
		}
		if (Magnitude <= 0x40E231D5u)
		{
			if (Magnitude > 0x40AFEDDFu)
			{
				return CosineKernel(Wide + (Positive ? -PiHalves4 : PiHalves4));
			}
			return Positive ? SineKernel(Wide - PiHalves3) : SineKernel(-PiHalves3 - Wide);
		}
		if (Magnitude >= 0x7F800000u)
		{
			return InvalidOperation(X);
		}
		double Remainder = 0.0;
		switch (ReduceFloat(X, Remainder) & 3)
		{
		case 0:
			return CosineKernel(Remainder);
		case 1:
			return SineKernel(-Remainder);
		case 2:
			return -CosineKernel(Remainder);
		default:
			return SineKernel(Remainder);
		}
	}

	float Tanf(float X)
	{
		const uint32 Bits = FloatBits(X);
		const uint32 Magnitude = Bits & 0x7FFFFFFFu;
		const bool Positive = static_cast<int32>(Bits) > 0;
		const double Wide = X;
		if (Magnitude <= 0x3F490FDAu)
		{
			return Magnitude < 0x39800000u && TruncateToInt32(X) == 0 ? X : FloatTangentKernel(Wide, false);
		}
		if (Magnitude <= 0x407B53D1u)
		{
			const bool bOdd = Magnitude <= 0x4016CBE3u;
			const double Multiple = bOdd ? PiHalves1 : PiHalves2;
			return FloatTangentKernel(Wide + (Positive ? -Multiple : Multiple), bOdd);
		}
		if (Magnitude <= 0x40E231D5u)
		{
			const bool bOdd = Magnitude <= 0x40AFEDDFu;
			const double Multiple = bOdd ? PiHalves3 : PiHalves4;
			return FloatTangentKernel(Wide + (Positive ? -Multiple : Multiple), bOdd);
		}
		if (Magnitude >= 0x7F800000u)
		{
			return InvalidOperation(X);
		}
		double Remainder = 0.0;
		const int32 Quadrant = ReduceFloat(X, Remainder);
		return FloatTangentKernel(Remainder, (Quadrant & 1) != 0);
	}

	double Tan(double X)
	{
		const uint32 Magnitude = static_cast<uint32>(DoubleBits(X) >> 32) & 0x7FFFFFFFu;
		if (Magnitude <= 0x3FE921FBu)
		{
			if (Magnitude < 0x3E400000u && static_cast<int32>(X) == 0)
			{
				return X;
			}
			return TangentKernel(X, 0.0, 1);
		}
		if (Magnitude >= 0x7FF00000u)
		{
			return InvalidOperation(X);
		}
		double Head = 0.0;
		double Tail = 0.0;
		const int32 Quadrant = ReduceDouble(X, Head, Tail);
		return TangentKernel(Head, Tail, 1 - ((Quadrant & 1) << 1));
	}
}
