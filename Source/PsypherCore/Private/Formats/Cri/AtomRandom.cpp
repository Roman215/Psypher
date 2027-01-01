#include "Formats/Cri/AtomRandom.h"

#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Cri
{
	namespace
	{
		constexpr uint32 SeedFactor = 0x6C078965;
		constexpr int32 GreatestDraw = 0x7FFFFFFF;
		/** 2 to the power -31: a draw over the whole positive range made a fraction of one. */
		constexpr float DrawScale = 4.656612873077393e-10f;

		uint32 SeedStep(uint32 Previous, uint32 Index)
		{
			return (Previous ^ (Previous >> 30)) * SeedFactor + Index;
		}
	}

	FAtomRandom FAtomRandom::Seeded(uint32 Seed)
	{
		FAtomRandom Random;
		Random.X = SeedStep(Seed, 0);
		Random.Y = SeedStep(Random.X, 1);
		Random.Z = SeedStep(Random.Y, 2);
		Random.W = SeedStep(Random.Z, 3);
		return Random;
	}

	uint32 FAtomRandom::Next()
	{
		const uint32 T = X ^ (X << 11);
		X = Y;
		Y = Z;
		Z = W;
		W = W ^ (W >> 19) ^ T ^ (T >> 8);
		return W;
	}

	int32 FAtomRandom::Draw(int32 Least, int32 Greatest)
	{
		const int32 Top = Least >= Greatest ? Least : Greatest;
		const uint32 Span = static_cast<uint32>(Top) - static_cast<uint32>(Least) + 1;
		return static_cast<int32>(Next() % Span + static_cast<uint32>(Least));
	}

	float RandomizeParameter(float Base, float Range, float Least, float Greatest, FAtomRandom& Random)
	{
		using Simulation::MaximumOf;
		using Simulation::MinimumOf;

		float Value = Base;
		if (Range != 0.0f)
		{
			const int32 Drawn = Random.Draw(0, GreatestDraw);
			const float Low = MaximumOf(Least, Base - Range);
			const float High = MinimumOf(Greatest, Base + Range);
			Value = Low + (High - Low) * static_cast<float>(Drawn) * DrawScale;
		}
		return MinimumOf(MaximumOf(Value, Least), Greatest);
	}
}
