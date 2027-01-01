#include "Simulation/Math/LibraryMath.h"

#include "Simulation/Math/SingleFloat.h"

#include <array>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float Huge = 0x1.93e594p+99f;
		constexpr float Tiny = 0x1.4484c0p-100f;

		/** The arc tangents of 0.5, 1, 1.5 and infinity, each as a head and its tail. */
		constexpr std::array<float, 4> AtanHeads = {0x1.dac670p-2f, 0x1.921fb4p-1f, 0x1.f730bcp-1f, 0x1.921fb4p+0f};
		constexpr std::array<float, 4> AtanTails = {0x1.586ed2p-28f, 0x1.4442d0p-25f, 0x1.281f68p-25f, 0x1.4442d0p-24f};

		/** The arc tangent's polynomial, odd and even terms. */
		constexpr float AtanT0 = 0x1.555552p-2f;
		constexpr float AtanT1 = -0x1.999530p-3f;
		constexpr float AtanT2 = 0x1.23ea1ap-3f;
		constexpr float AtanT3 = -0x1.b4248ep-4f;
		constexpr float AtanT4 = 0x1.f9584ap-5f;

		/** pi and its fractions, each the float nearest, and pi's tail. */
		constexpr float Pi = 0x1.921fb6p+1f;
		constexpr float HalfPi = 0x1.921fb6p+0f;
		constexpr float QuarterPi = 0x1.921fb6p-1f;
		constexpr float ThreeQuartersPi = 0x1.2d97c8p+1f;
		constexpr float PiTail = -0x1.777a5cp-24f;

		/** pi and pi / 2 rounded down, and pi / 2's tail, for the arc cosine. */
		constexpr float PiBelow = 0x1.921fb4p+1f;
		constexpr float HalfPiBelow = 0x1.921fb4p+0f;
		constexpr float HalfPiTail = 0x1.4442d0p-24f;

		/** The arc cosine's rational approximation of asin(x) / x - 1, in x^2. */
		constexpr float AcosP0 = 0x1.5554eap-3f;
		constexpr float AcosP1 = -0x1.5e2774p-5f;
		constexpr float AcosP2 = -0x1.1ba6d6p-7f;
		constexpr float AcosQ1 = -0x1.69cb5cp-1f;
	}

	float Atanf(float X)
	{
		const int32 Hx = static_cast<int32>(FloatBits(X));
		const int32 Ix = Hx & 0x7FFFFFFF;
		if (Ix >= 0x4C800000)
		{
			if (Ix > 0x7F800000)
			{
				return X + X;
			}
			return Hx > 0 ? AtanHeads[3] + AtanTails[3] : -AtanHeads[3] - AtanTails[3];
		}
		int32 Interval = -1;
		if (Ix < 0x3EE00000)
		{
			if (Ix < 0x39800000 && Huge + X > 1.0f)
			{
				return X;
			}
		}
		else
		{
			X = std::fabs(X);
			if (Ix < 0x3F980000)
			{
				if (Ix < 0x3F300000)
				{
					Interval = 0;
					X = (2.0f * X - 1.0f) / (2.0f + X);
				}
				else
				{
					Interval = 1;
					X = (X - 1.0f) / (X + 1.0f);
				}
			}
			else if (Ix < 0x401C0000)
			{
				Interval = 2;
				X = (X - 1.5f) / (1.0f + 1.5f * X);
			}
			else
			{
				Interval = 3;
				X = -1.0f / X;
			}
		}
		const float Z = X * X;
		const float W = Z * Z;
		const float S1 = Z * (AtanT0 + W * (AtanT2 + W * AtanT4));
		const float S2 = W * (AtanT1 + W * AtanT3);
		if (Interval < 0)
		{
			return X - X * (S1 + S2);
		}
		const float Angle = AtanHeads[Interval] - ((X * (S1 + S2) - AtanTails[Interval]) - X);
		return Hx < 0 ? -Angle : Angle;
	}

	float Atan2f(float Y, float X)
	{
		const int32 Hx = static_cast<int32>(FloatBits(X));
		const int32 Ix = Hx & 0x7FFFFFFF;
		const int32 Hy = static_cast<int32>(FloatBits(Y));
		const int32 Iy = Hy & 0x7FFFFFFF;
		if (Iy > 0x7F800000 || Ix > 0x7F800000)
		{
			return Y + X;
		}
		if (Hx == 0x3F800000)
		{
			return Atanf(Y);
		}
		// The quadrant: Y's sign in the low bit, X's in the next.
		int32 Quadrant = ((static_cast<uint32>(Hy) >> 31) & 1) | ((Hx >> 30) & 2);

		if (Iy == 0)
		{
			switch (Quadrant)
			{
			case 0:
			case 1:
				return Y;
			case 2:
				return Tiny + Pi;
			default:
				return -Pi - Tiny;
			}
		}
		if (Ix == 0)
		{
			return Hy < 0 ? -HalfPi - Tiny : Tiny + HalfPi;
		}
		if (Ix == 0x7F800000)
		{
			if (Iy == 0x7F800000)
			{
				switch (Quadrant)
				{
				case 0:
					return Tiny + QuarterPi;
				case 1:
					return -QuarterPi - Tiny;
				case 2:
					return Tiny + ThreeQuartersPi;
				default:
					return -ThreeQuartersPi - Tiny;
				}
			}
			switch (Quadrant)
			{
			case 0:
				return 0.0f;
			case 1:
				return -0.0f;
			case 2:
				return Tiny + Pi;
			default:
				return -Pi - Tiny;
			}
		}
		if (Iy == 0x7F800000)
		{
			return Hy < 0 ? -HalfPi - Tiny : Tiny + HalfPi;
		}

		const int32 Exponents = (Iy - Ix) >> 23;
		float Z = 0.0f;
		if (Exponents > 26)
		{
			Z = PiTail * 0.5f + HalfPi;
			Quadrant &= 1;
		}
		else if (Exponents < -26 && Hx < 0)
		{
			Z = 0.0f;
		}
		else
		{
			Z = Atanf(std::fabs(Y / X));
		}
		switch (Quadrant)
		{
		case 0:
			return Z;
		case 1:
			return -Z;
		case 2:
			return Pi - (Z - PiTail);
		default:
			return (Z - PiTail) - Pi;
		}
	}

	float Acosf(float X)
	{
		const int32 Hx = static_cast<int32>(FloatBits(X));
		const int32 Ix = Hx & 0x7FFFFFFF;
		const auto Ratio = [](float Z) {
			const float P = Z * (AcosP0 + Z * (AcosP1 + Z * AcosP2));
			const float Q = 1.0f + Z * AcosQ1;
			return P / Q;
		};
		if (Ix >= 0x3F800000)
		{
			if (Ix == 0x3F800000)
			{
				return Hx > 0 ? 0.0f : PiBelow + 2.0f * HalfPiTail;
			}
			return InvalidOperation(X);
		}
		if (Ix < 0x3F000000)
		{
			if (Ix <= 0x32800000)
			{
				return HalfPiBelow + HalfPiTail;
			}
			const float R = Ratio(X * X);
			return HalfPiBelow - (X - (HalfPiTail - X * R));
		}
		if (Hx < 0)
		{
			const float Z = (1.0f + X) * 0.5f;
			const float R = Ratio(Z);
			const float S = std::sqrt(Z);
			const float W = R * S - HalfPiTail;
			return PiBelow - 2.0f * (S + W);
		}
		const float Z = (1.0f - X) * 0.5f;
		const float S = std::sqrt(Z);
		const float Head = FloatFromBits(FloatBits(S) & 0xFFFFF000u);
		const float C = (Z - Head * Head) / (S + Head);
		const float R = Ratio(Z);
		const float W = R * S + C;
		return 2.0f * (Head + W);
	}
}
