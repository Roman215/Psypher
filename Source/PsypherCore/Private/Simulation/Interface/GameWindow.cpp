#include "Simulation/Interface/GameWindow.h"

#include <algorithm>
#include <array>

namespace Psypher
{
	std::vector<FWindowSize> WindowSizes(const FWindowSize& Display, std::vector<FWindowSize> Modes)
	{
		constexpr std::array<FWindowSize, 19> Usual{{{960, 540}, {1280, 720}, {1280, 800}, {1366, 768}, {1600, 900}, {1920, 1080},
			{1920, 1200}, {2560, 1080}, {2560, 1440}, {2560, 1600}, {3200, 1800}, {3440, 1440}, {3840, 1080}, {3840, 1600}, {3840, 2160},
			{5120, 1440}, {5120, 2160}, {5120, 2880}, {7680, 4320}}};
		constexpr FWindowSize Least = Usual.front();
		Modes.insert(Modes.end(), Usual.begin(), Usual.end());
		std::erase_if(Modes, [&](const FWindowSize& Size)
		{
			return Size.Width < Least.Width || Size.Height < Least.Height || !Size.FitsIn(Display);
		});
		std::ranges::sort(Modes);
		const auto Twice = std::ranges::unique(Modes);
		Modes.erase(Twice.begin(), Twice.end());
		return Modes;
	}

	std::vector<FWindowSize> PictureSizes(const FWindowSize& Display, int32 MostLines)
	{
		std::vector Lines{540, 720, 900, 1080, 1440, 2160, MostLines};
		std::erase_if(Lines, [&Display](int32 Each) { return Each <= 0 || Display.Height <= Each; });
		std::ranges::sort(Lines);
		const auto Twice = std::ranges::unique(Lines);
		Lines.erase(Twice.begin(), Twice.end());
		std::vector<FWindowSize> Sizes;
		for (const int32 Each : Lines)
		{
			Sizes.push_back({(Display.Width * Each + Display.Height / 2) / Display.Height, Each});
		}
		Sizes.push_back(Display);
		return Sizes;
	}
}
