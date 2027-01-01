#include "Simulation/Classic/ClassicChain.h"

#include "Simulation/Random/LibraryRandom.h"

#include <algorithm>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr int32 MostBlows = 999, Lasts = 240, LastsAtMost = 300, BrokenLasts = 180, Fades = 120;
		constexpr int32 TellsEvery = 3, Ten = 10, ToldFrom = 2;
		/** Further behind than so many it tells of more than one at once, up to a share of them. */
		constexpr int32 FewBehind = 5, ShareBehind = 5;
	}

	void FClassicChain::Add()
	{
		if (Left == 0) { Blows = Shown = 0; }
		Left = Lasts;
		Blows = std::min(Blows + 1, MostBlows);
	}

	bool FClassicChain::Break()
	{
		if (Blows <= 1) { return false; }
		Blows = Shown = 0;
		Left = BrokenLasts;
		return true;
	}

	FClassicChain::ETells FClassicChain::Step(FLibraryRand& Random)
	{
		if (Left == 0) { return ETells::Nothing; }
		const int32 Behind = Blows - Shown;
		if (Behind == 0)
		{
			--Left;
			return ETells::Nothing;
		}
		if (Wait != 0)
		{
			--Wait;
			return ETells::Nothing;
		}
		const int32 More = Behind <= FewBehind ? 1 : static_cast<int32>(Random.Next() % static_cast<uint32>(Behind / ShareBehind)) + 1;
		Shown += std::min(More, Ten - Shown % Ten);
		Wait = TellsEvery - 1;
		Left = Shown < ToldFrom ? Lasts : std::min(Lasts + Blows, LastsAtMost);
		return Shown < ToldFrom ? ETells::TooFew : Shown % Ten == 0 ? ETells::Ten : ETells::More;
	}

	float FClassicChain::Opacity() const { return std::min(static_cast<float>(Left) / static_cast<float>(Fades), 1.0f); }
}
