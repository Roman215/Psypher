#include "Simulation/Math/PiHalvesReduction.h"

#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		/** The terms each precision starts with, beyond the input's. */
		constexpr std::array<int32, 4> InitialTerms = {3, 4, 4, 6};

		/** 2 / pi, 24 bits a word. */
		constexpr std::array<int32, 66> TwoOverPi = {
			0xA2F983, 0x6E4E44, 0x1529FC, 0x2757D1, 0xF534DD, 0xC0DB62, 0x95993C, 0x439041, 0xFE5163, 0xABDEBB,
			0xC561B7, 0x246E3A, 0x424DD2, 0xE00649, 0x2EEA09, 0xD1921C, 0xFE1DEB, 0x1CB129, 0xA73EE8, 0x8235F5,
			0x2EBB44, 0x84E99C, 0x7026B4, 0x5F7E41, 0x3991D6, 0x398353, 0x39F49C, 0x845F8B, 0xBDF928, 0x3B1FF8,
			0x97FFDE, 0x05980F, 0xEF2F11, 0x8B5A0A, 0x6D1F6D, 0x367ECF, 0x27CB09, 0xB74F46, 0x3F669E, 0x5FEA2D,
			0x7527BA, 0xC7EBE5, 0xF17B3D, 0x0739F7, 0x8A5292, 0xEA6BFB, 0x5FB11F, 0x8D5D08, 0x560330, 0x46FC7B,
			0x6BABF0, 0xCFBC20, 0x9AF436, 0x1DA9E3, 0x91615E, 0xE61B08, 0x659985, 0x5F14A0, 0x68408D, 0xFFD880,
			0x4D7327, 0x310606, 0x1556CA, 0x73A8C9, 0x60E27B, 0xC08C6B,
		};

		/** pi / 2 in 24-bit pieces. */
		constexpr std::array<double, 8> PiHalves = {
			0x1.921fb4p+0, 0x1.4442d0p-24, 0x1.846988p-48, 0x1.8cc516p-72,
			0x1.01b838p-96, 0x1.a25204p-120, 0x1.382228p-145, 0x1.9f31d0p-169,
		};

		constexpr double TwoTo24 = 0x1p24;
		constexpr double TwoToMinus24 = 0x1p-24;
		constexpr int32 MostTerms = 20;
	}

	double ScaleByPowerOfTwo(double X, int32 Exponent)
	{
		const auto Power = [](int32 Of) { return DoubleFromBits(static_cast<uint64>(Of + 1023) << 52); };
		while (Exponent > 1023)
		{
			X *= Power(1023);
			Exponent -= 1023;
		}
		while (Exponent < -1022)
		{
			X *= Power(-1022);
			Exponent += 1022;
		}
		return X * Power(Exponent);
	}

	int32 ReducePiHalves(const double* Input, double* Output, int32 Exponent, int32 InputWords, int32 Precision)
	{
		std::array<int32, MostTerms> Chunks{};
		std::array<double, MostTerms> Terms{};
		std::array<double, MostTerms> Products{};
		std::array<double, MostTerms> Factors{};

		const int32 Initial = InitialTerms[Precision];
		const int32 LastInput = InputWords - 1;
		const int32 FirstWord = std::max((Exponent - 3) / 24, 0);
		int32 Scale = Exponent - 24 * (FirstWord + 1);

		for (int32 Index = 0, Word = FirstWord - LastInput; Index <= LastInput + Initial; ++Index, ++Word)
		{
			Factors[Index] = Word < 0 ? 0.0 : static_cast<double>(TwoOverPi[Word]);
		}
		const auto Product = [&](int32 Term) {
			double Sum = 0.0;
			for (int32 Word = 0; Word <= LastInput; ++Word)
			{
				Sum += Input[Word] * Factors[LastInput + Term - Word];
			}
			return Sum;
		};
		for (int32 Term = 0; Term <= Initial; ++Term)
		{
			Terms[Term] = Product(Term);
		}

		int32 Last = Initial;
		int32 Quadrant = 0;
		int32 High = 0;
		double Value = 0.0;
		for (;;)
		{
			// The terms distilled into 24-bit chunks, the highest last.
			Value = Terms[Last];
			for (int32 Chunk = 0, Term = Last; Term > 0; ++Chunk, --Term)
			{
				const double Upper = static_cast<double>(static_cast<int32>(TwoToMinus24 * Value));
				Chunks[Chunk] = static_cast<int32>(Value - TwoTo24 * Upper);
				Value = Terms[Term - 1] + Upper;
			}

			// The quadrant, and the fraction left.
			Value = ScaleByPowerOfTwo(Value, Scale);
			Value -= 8.0 * std::floor(Value * 0.125);
			Quadrant = static_cast<int32>(Value);
			Value -= static_cast<double>(Quadrant);
			High = 0;
			if (Scale > 0)
			{
				const int32 Carried = Chunks[Last - 1] >> (24 - Scale);
				Quadrant += Carried;
				Chunks[Last - 1] -= Carried << (24 - Scale);
				High = Chunks[Last - 1] >> (23 - Scale);
			}
			else if (Scale == 0)
			{
				High = Chunks[Last - 1] >> 23;
			}
			else if (Value >= 0.5)
			{
				High = 2;
			}

			if (High > 0)
			{
				// Above a half: the quadrant rounds up and the fraction becomes its complement.
				Quadrant += 1;
				bool Borrowed = false;
				for (int32 Chunk = 0; Chunk < Last; ++Chunk)
				{
					const int32 Word = Chunks[Chunk];
					if (!Borrowed)
					{
						if (Word != 0)
						{
							Borrowed = true;
							Chunks[Chunk] = 0x1000000 - Word;
						}
					}
					else
					{
						Chunks[Chunk] = 0xFFFFFF - Word;
					}
				}
				if (Scale == 1)
				{
					Chunks[Last - 1] &= 0x7FFFFF;
				}
				else if (Scale == 2)
				{
					Chunks[Last - 1] &= 0x3FFFFF;
				}
				if (High == 2)
				{
					Value = 1.0 - Value;
					if (Borrowed)
					{
						Value -= ScaleByPowerOfTwo(1.0, Scale);
					}
				}
			}

			if (Value != 0.0)
			{
				break;
			}
			int32 Lower = 0;
			for (int32 Chunk = Last - 1; Chunk >= Initial; --Chunk)
			{
				Lower |= Chunks[Chunk];
			}
			if (Lower != 0)
			{
				break;
			}
			// Every bit cancelled: more terms of 2 / pi are needed.
			int32 More = 1;
			while (Chunks[Initial - More] == 0)
			{
				++More;
			}
			for (int32 Term = Last + 1; Term <= Last + More; ++Term)
			{
				Factors[LastInput + Term] = static_cast<double>(TwoOverPi[FirstWord + Term]);
				Terms[Term] = Product(Term);
			}
			Last += More;
		}

		// Zero chunks dropped, or the fraction kept as chunks of its own.
		if (Value == 0.0)
		{
			Last -= 1;
			Scale -= 24;
			while (Chunks[Last] == 0)
			{
				Last -= 1;
				Scale -= 24;
			}
		}
		else
		{
			Value = ScaleByPowerOfTwo(Value, -Scale);
			if (Value >= TwoTo24)
			{
				const double Upper = static_cast<double>(static_cast<int32>(TwoToMinus24 * Value));
				Chunks[Last] = static_cast<int32>(Value - TwoTo24 * Upper);
				Last += 1;
				Scale += 24;
				Chunks[Last] = static_cast<int32>(Upper);
			}
			else
			{
				Chunks[Last] = static_cast<int32>(Value);
			}
		}

		// The chunks as doubles, times pi / 2.
		double Weight = ScaleByPowerOfTwo(1.0, Scale);
		for (int32 Chunk = Last; Chunk >= 0; --Chunk)
		{
			Terms[Chunk] = Weight * static_cast<double>(Chunks[Chunk]);
			Weight *= TwoToMinus24;
		}
		for (int32 Chunk = Last; Chunk >= 0; --Chunk)
		{
			double Sum = 0.0;
			for (int32 Piece = 0; Piece <= Initial && Piece <= Last - Chunk; ++Piece)
			{
				Sum += PiHalves[Piece] * Terms[Chunk + Piece];
			}
			Products[Last - Chunk] = Sum;
		}

		double Sum = 0.0;
		for (int32 Term = Last; Term >= 0; --Term)
		{
			Sum += Products[Term];
		}
		Output[0] = High == 0 ? Sum : -Sum;
		if (Precision > 0)
		{
			Sum = Products[0] - Sum;
			for (int32 Term = 1; Term <= Last; ++Term)
			{
				Sum += Products[Term];
			}
			Output[1] = High == 0 ? Sum : -Sum;
		}
		return Quadrant & 7;
	}
}
