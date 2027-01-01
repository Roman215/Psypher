#include "Simulation/Random/LibraryRandom.h"

namespace Psypher::Simulation
{
	namespace
	{
		constexpr int32 WarmUpSteps = 8;
	}

	uint32 FShuffledCongruentialRandom::Step()
	{
		Seed = Seed * 1664525u + 1013904223u;
		return Seed;
	}

	uint32 FShuffledCongruentialRandom::Next()
	{
		if (!bWarmedUp)
		{
			for (int32 Warm = 0; Warm < WarmUpSteps; ++Warm)
			{
				Step();
			}
			for (uint32& Slot : Table)
			{
				Slot = Step();
			}
			Last = Table[TableSize - 1];
			bWarmedUp = true;
		}
		const uint32 Fresh = Step();
		uint32& Slot = Table[Last & (TableSize - 1)];
		Last = Slot;
		Slot = Fresh;
		return Last & Largest;
	}

	uint32 FCongruentialRandom64::Next()
	{
		State = State * 6364136223846793005ull + 1u;
		return static_cast<uint32>(State >> 32) & Largest;
	}
}
