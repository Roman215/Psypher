#include "Simulation/Effects/PhozonSparkles.h"

#include "Presentation/RefinedViews.h"
#include "Simulation/Math/EasedProgress.h"

#include "../Combat/CombatRandom.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The parameters of the sparkles: the most at once, the frames between two, their rings' start and their time. */
		constexpr std::size_t MostAtOnce = 446, Interval = 447, RadiusStep = 448, StartShift = 449, Time = 450;
		/** A ring's first radius, as its radius' step on a screen 1280 wide. */
		constexpr float FirstRadius = 30.0f, ScreenScale = Presentation::RefinedScreenWidth / 1280.0f;
	}

	bool FPhozonSparkles::Request(std::array<float, 2> Place)
	{
		if (WaitFrames != 0 || Parameters.Int(MostAtOnce) <= static_cast<int32>(Sparkles.size()))
		{
			return false;
		}
		FSparkle Sparkle;
		Sparkle.Place = Place;
		const float Shift = Parameters.Float(StartShift);
		Sparkle.Start = Combat::RandomBetween(Generator, Shift + -0.02f, Shift + 0.02f);
		const int32 Frames = Parameters.Int(Time);
		Sparkle.Frames = Combat::RandomInt(Generator, Frames + -2, Frames + 2);
		Sparkle.Radius = ScreenScale * FirstRadius * Zoom;
		Sparkle.Shift = Sparkle.Start;
		Sparkles.push_back(Sparkle);
		WaitFrames = Parameters.Int(Interval);
		return true;
	}

	void FPhozonSparkles::FirstPass()
	{
		WaitFrames = 0 < WaitFrames ? WaitFrames - 1 : 0;
	}

	void FPhozonSparkles::LogicPass()
	{
		for (FSparkle& Sparkle : Sparkles)
		{
			if (Sparkle.bEnded)
			{
				continue;
			}
			// Its ring spreads over its frames, the picture within it coming back to its place; past them it ends.
			const float Spread = Simulation::EasedProgress(static_cast<float>(Sparkle.Age), 0.0f,
				static_cast<float>(Sparkle.Frames), static_cast<float>(Sparkle.Frames * 2 / 3 - 1),
				static_cast<float>(Sparkle.Frames / 3 - 1));
			Sparkle.Shift = Spread + (1.0f - Spread) * Sparkle.Start;
			Sparkle.Radius = Parameters.Float(RadiusStep) * ScreenScale + Sparkle.Radius;
			if (static_cast<uint32>(Sparkle.Frames) < static_cast<uint32>(Sparkle.Age))
			{
				Sparkle.bEnded = true;
				continue;
			}
			++Sparkle.Age;
		}
	}

	void FPhozonSparkles::Collect()
	{
		std::erase_if(Sparkles, [](const FSparkle& Sparkle) { return Sparkle.bEnded; });
	}
}
