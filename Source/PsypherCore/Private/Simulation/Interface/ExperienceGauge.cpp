#include "Simulation/Interface/ExperienceGauge.h"

#include "Simulation/Data/GrowthData.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <iterator>

namespace Psypher
{
	namespace
	{
		/** The window shows whatever the bar does. */
		constexpr std::size_t AlwaysShown = 5979;
		constexpr int32 StaysFrames = 120, FadesInOver = 20, FadesOutOver = 10;
		constexpr int32 LastLevel = static_cast<int32>(std::size(GrowthData::ExperienceToReach)) - 1;

		float Reached(int32 Level)
		{
			return static_cast<float>(GrowthData::ExperienceToReach[std::clamp(Level, 0, LastLevel)]);
		}
	}

	int32 FExperienceGauge::ShownToNext() const
	{
		// Whole numbers, as they are written.
		const uint32 Most = static_cast<uint32>(Bar.Most), Shown = static_cast<uint32>(Bar.Shown);
		return Most < Shown ? 0 : static_cast<int32>(Most - Shown);
	}

	bool FExperienceGauge::BarMoved()
	{
		if (Level == TargetLevel)
		{
			if (SeenValue == Bar.Shown)
			{
				return false;
			}
			SeenValue = Bar.Shown;
		}
		return true;
	}

	void FExperienceGauge::BeginFade(int32 To, int32 Frames)
	{
		FadesTo = To;
		FadeLeft = Frames;
		if (Frames == 0)
		{
			Alpha = To;
		}
	}

	void FExperienceGauge::UpdateWindow(const FRefinedPlayer& Player, const FRefinedParameters& Parameters, bool bKeptAway)
	{
		if (!bBegun)
		{
			// As a stage begins the bar shows what she has.
			bBegun = true;
			Level = TargetLevel = Player.Level();
			Bar.Shown = static_cast<float>(static_cast<uint32>(Player.Experience));
		}
		if (bWindowHeld)
		{
			return;
		}
		if (Player.AtRestaurant() && !Player.SitsAtTable())
		{
			Stays = 0;
			BeginFade(0, 0);
			return;
		}
		bool bShown = Parameters.Float(AlwaysShown) != 0.0f;
		if (!bShown && !bKeptAway)
		{
			if (BarMoved())
			{
				Stays = StaysFrames;
			}
			bShown = Stays != 0;
		}
		if (bShown)
		{
			if (!bFadesIn && Alpha != Opaque)
			{
				bFadesIn = true;
				BeginFade(Opaque, FadesInOver);
			}
		}
		else if (FadeLeft == 0 && !bFadesOut && Alpha != 0)
		{
			bFadesOut = true;
			BeginFade(0, FadesOutOver);
		}
	}

	void FExperienceGauge::FadeWindow()
	{
		if (bWindowHeld)
		{
			return;
		}
		Stays = std::max(Stays - 1, 0);
		if (FadeLeft != 0)
		{
			Alpha += (FadesTo - Alpha) / FadeLeft;
			--FadeLeft;
		}
		if (FadeLeft == 0)
		{
			bFadesIn = bFadesOut = false;
		}
	}

	void FExperienceGauge::WhileRunning(FScreenFrame& Frame)
	{
		TargetLevel = Frame.Player.Level();
		if (1 < TargetLevel - Level)
		{
			Level = TargetLevel;
			Frame.Screens.LevelUp.Show();
		}
		Level = std::min(Level, LastLevel);
		Bar.Target = static_cast<float>(static_cast<uint32>(Frame.Player.Experience));
		Bar.Least = Reached(Level);
		Bar.Most = Reached(Level + 1);
		// The bar is full: on to the next level.
		if (Level != TargetLevel && Bar.Most <= Bar.Shown)
		{
			++Level;
			Frame.Screens.LevelUp.Show();
		}
	}

	void FExperienceGauge::FinishPictures()
	{
		Bar.Step();
	}
}
