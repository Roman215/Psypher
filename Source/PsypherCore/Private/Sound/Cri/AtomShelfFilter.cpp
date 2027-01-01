#include "Sound/Cri/AtomShelfFilter.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <cmath>

namespace Psypher::Cri
{
	using Simulation::FloatBits;

	namespace
	{
		/** X kept within [Low, High] as the library keeps it, by the signs of the differences. */
		float KeepBetween(float X, float Low, float High)
		{
			const bool BelowHigh = (FloatBits(X - High) >> 31) != 0;
			const bool AboveLow = (FloatBits(Low - X) >> 31) != 0;
			return BelowHigh ? (AboveLow ? X : Low) : High;
		}

		/** What both shelves share: the corner's sine and cosine, A, and alpha. */
		struct FShelfTerms
		{
			float Sine = 0.0f;
			float Cosine = 0.0f;
			float A = 0.0f;
			float Alpha = 0.0f;
		};

		FShelfTerms Terms(float Rate, float Frequency, float Quality, float Gain)
		{
			const float Corner = KeepBetween(Frequency, 10.0f, Rate * 0.5f + -100.0f);
			const float Angle = (Corner * 6.2831855f) / Rate;
			FShelfTerms Out;
			Out.Sine = Simulation::Sinf(Angle);
			Out.Cosine = Simulation::Cosf(Angle);
			Out.A = std::sqrt(Gain > 0x1p-16f ? Gain : 0x1p-16f);
			Out.Alpha = Out.Sine / (0.001f < Quality ? Quality + Quality : 0.002f);
			return Out;
		}
	}

	FAtomBiquadCoefficients LowShelf(float Rate, float Frequency, float Quality, float Gain)
	{
		const FShelfTerms T = Terms(Rate, Frequency, Quality, Gain);
		const float AMinus = T.A + -1.0f;
		const float RootA = std::sqrt(T.A);
		const float TwoA = T.A + T.A;
		const float CosAMinus = T.Cosine * AMinus;
		const float Beta = T.Alpha * (RootA + RootA);
		const float APlus = T.A + 1.0f;
		const float Lower = APlus - CosAMinus;
		const float CosAPlus = T.Cosine * APlus;
		const float Upper = APlus + CosAMinus;
		FAtomBiquadCoefficients Out;
		Out.Numerator = {T.A * (Lower + Beta), TwoA * (AMinus - CosAPlus), T.A * (Lower - Beta)};
		Out.Denominator = {Upper + Beta, (AMinus + CosAPlus) * -2.0f, Upper - Beta};
		return Out;
	}

	FAtomBiquadCoefficients HighShelf(float Rate, float Frequency, float Quality, float Gain)
	{
		const FShelfTerms T = Terms(Rate, Frequency, Quality, Gain);
		const float AMinus = T.A + -1.0f;
		const float MinusTwoA = T.A * -2.0f;
		const float RootA = std::sqrt(T.A);
		const float CosAMinus = T.Cosine * AMinus;
		const float Beta = T.Alpha * (RootA + RootA);
		const float APlus = T.A + 1.0f;
		const float Upper = APlus + CosAMinus;
		const float CosAPlus = T.Cosine * APlus;
		const float Lower = APlus - CosAMinus;
		const float Difference = AMinus - CosAPlus;
		FAtomBiquadCoefficients Out;
		Out.Numerator = {T.A * (Upper + Beta), MinusTwoA * (AMinus + CosAPlus), T.A * (Upper - Beta)};
		Out.Denominator = {Lower + Beta, Difference + Difference, Lower - Beta};
		return Out;
	}

	void FAtomBiquadBlock::Set(const FAtomBiquadCoefficients& Coefficients)
	{
		const float A0 = Coefficients.Denominator[0];
		const float B0 = Coefficients.Numerator[0] / A0;
		const float B1 = Coefficients.Numerator[1] / A0;
		const float A1 = Coefficients.Denominator[1] / A0;
		const float B2 = Coefficients.Numerator[2] / A0;
		const float A2 = Coefficients.Denominator[2] / A0;

		// The impulse's first four outputs, for the four inputs' columns.
		const float NA1 = -A1;
		const float H1 = B1 - B0 * A1;
		const float H2 = B2 + (H1 * NA1 - B0 * A2);
		const float H3 = H2 * NA1 - A2 * H1;

		// The four outputs' dependence on the two inputs and outputs before them.
		const float Square = A1 * A1;
		const float Product = A1 * A2;
		const float X2Third = B2 * Square - B2 * A2;
		const float X1Second = B2 - B1 * A1;
		const float X1Third = X1Second * NA1 - B1 * A2;
		const float Y2Third = A2 * A2 - Square * A2;
		const float Y1Second = Square - A2;
		const float Y1Third = Product - Y1Second * A1;

		Matrix = {
			0.0f, 0.0f, 0.0f, B0,
			0.0f, 0.0f, B0, H1,
			0.0f, B0, H1, H2,
			B0, H1, H2, H3,
			B2, B2 * NA1, X2Third, B2 * Product - X2Third * A1,
			B1, X1Second, X1Third, X1Third * NA1 - A2 * X1Second,
			-A2, Product, Y2Third, Y2Third * NA1 - A2 * Product,
			NA1, Y1Second, Y1Third, Y1Third * NA1 - A2 * Y1Second,
		};
	}

	void FAtomBiquadBlock::Process(std::span<std::array<float, 4>> States, uint32 Frames,
		std::span<float* const> Channels) const
	{
		const uint32 Whole = Frames & ~7u;
		const auto M = [this](uint32 Column, uint32 Lane) { return Matrix[Column * 4 + Lane]; };
		for (std::size_t Channel = 0; Channel < States.size(); ++Channel)
		{
			auto& [Input2, Input1, Output2, Output1] = States[Channel];
			float* const Buffer = Channels[Channel];
			for (uint32 Frame = 0; Frame < Whole; Frame += 4)
			{
				const float X0 = Buffer[Frame];
				const float X1 = Buffer[Frame + 1];
				const float X2 = Buffer[Frame + 2];
				const float X3 = Buffer[Frame + 3];
				std::array<float, 4> Y{};
				for (uint32 Lane = 0; Lane < 4; ++Lane)
				{
					float Sum = M(2, Lane) * X1 + M(3, Lane) * X0;
					Sum = M(1, Lane) * X2 + Sum;
					Sum = M(0, Lane) * X3 + Sum;
					Sum = M(4, Lane) * Input2 + Sum;
					Sum = M(5, Lane) * Input1 + Sum;
					Sum = M(6, Lane) * Output2 + Sum;
					Y[Lane] = M(7, Lane) * Output1 + Sum;
				}
				Input2 = X2;
				Input1 = X3;
				Output2 = Y[2];
				Output1 = Y[3];
				for (uint32 Lane = 0; Lane < 4; ++Lane)
				{
					Buffer[Frame + Lane] = Y[Lane];
				}
			}
		}
	}
}
