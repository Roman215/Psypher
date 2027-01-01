#include "Simulation/Random/MersenneTwister.h"

namespace Psypher::Simulation
{
	namespace
	{
		constexpr int32 Shift = 397;
		constexpr uint32 UpperBit = 0x80000000u;
		constexpr uint32 LowerBits = 0x7FFFFFFFu;
		constexpr uint32 Twist = 0x9908B0DFu;

		uint32 Twisted(uint32 Word, uint32 NextWord, uint32 Far)
		{
			const uint32 Joined = (Word & UpperBit) | (NextWord & LowerBits);
			return Far ^ (Joined >> 1) ^ ((Joined & 1u) != 0 ? Twist : 0u);
		}
	}

	void FMersenneTwister::Seed(uint32 Value)
	{
		State[0] = Value;
		for (int32 Word = 1; Word < StateWords; ++Word)
		{
			const uint32 Previous = State[Word - 1];
			State[Word] = 1812433253u * (Previous ^ (Previous >> 30)) + static_cast<uint32>(Word);
		}
		Index = StateWords;
	}

	void FMersenneTwister::Regenerate()
	{
		for (int32 Word = 0; Word < StateWords; ++Word)
		{
			State[Word] = Twisted(State[Word], State[(Word + 1) % StateWords], State[(Word + Shift) % StateWords]);
		}
		Index = 0;
	}

	uint32 FMersenneTwister::Next()
	{
		if (Index >= StateWords)
		{
			if (Index > StateWords)
			{
				Seed(SeedWhenUnseeded);
			}
			Regenerate();
		}
		uint32 Word = State[Index++];
		Word ^= Word >> 11;
		Word ^= (Word << 7) & 0x9D2C5680u;
		Word ^= (Word << 15) & 0xEFC60000u;
		Word ^= Word >> 18;
		return Word;
	}
}
