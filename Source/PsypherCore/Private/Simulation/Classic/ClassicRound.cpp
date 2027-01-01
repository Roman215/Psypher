#include "Simulation/Classic/ClassicRound.h"

#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicGrowthData.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <array>
#include <iterator>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr int32 StepsToSecond = 60, MostOfEach = 500;
		/** The least score of each rank but the last. */
		constexpr std::array<int32, 4> RankFrom{1000, 900, 700, 400};
		/** A generator stands so high over the ground. */
		constexpr float GeneratorY = -200.0f;

		int32 Within(float Score)
		{
			return static_cast<int32>(std::min(std::max(1.0f, static_cast<float>(TruncateToInt32(Score))), static_cast<float>(MostOfEach)));
		}

		int32 ForTimeOf(const FClassicScore::FOf& Battle)
		{
			constexpr float Most = 550.0f, Steeper = 1.6f;
			const float Time = static_cast<float>(Battle.Time);
			const float Taken = Powf(static_cast<float>(Battle.Steps / StepsToSecond), Steeper);
			const float Weight = static_cast<float>(Battle.Strength + 1) / (Battle.ZoneLevel * 10.0f) + 4.0f;
			return Within(Most - Weight * Taken * (Most / (Time * Time)));
		}

		int32 ForWoundsOf(const FClassicScore::FOf& Battle)
		{
			constexpr float Unhurt = 12650.0f, Softer = 23.0f;
			constexpr int32 Last = static_cast<int32>(std::size(ClassicGrowthData::Life)) - 1;
			const int32 Level = std::clamp(TruncateToInt32(Battle.ZoneLevel * 5.0f) - 2, 0, Last);
			return Within(Unhurt / (static_cast<float>(Battle.Lost) * 100.0f / static_cast<float>(ClassicGrowthData::Life[Level]) + Softer));
		}
	}

	FClassicScore FClassicScore::Of(const FOf& Battle)
	{
		constexpr int32 TakesNothing = 3;
		FClassicScore Made;
		Made.ForTime = ForTimeOf(Battle);
		Made.ForWounds = ForWoundsOf(Battle);
		Made.FromBefore = Battle.Over;
		Made.Whole = Made.ForTime + Made.ForWounds + Made.FromBefore;
		const auto Reached = std::ranges::find_if(RankFrom, [&Made](int32 From) { return From <= Made.Whole; });
		Made.Rank = static_cast<int32>(Reached - RankFrom.begin());
		const int32 More = Reached == RankFrom.end() ? Made.Whole : Made.Whole - *Reached;
		Made.GoesOver = Battle.Difficulty == TakesNothing ? 0 : More;
		return Made;
	}

	void FClassicRound::Add(const FClassicComing& Coming)
	{
		if (Waves.empty()) { BeginWave(); }
		Waves.back().push_back(Coming);
	}

	void FClassicRound::Choose(int32 Asked) { Next = ChooseClassicWave(World, Asked, Waves.size()); }

	std::span<const FClassicComing> FClassicRound::Chosen() const
	{
		return Next < Waves.size() ? std::span<const FClassicComing>(Waves[Next]) : std::span<const FClassicComing>();
	}

	void FClassicRound::Send()
	{
		const std::span<const FClassicComing> Wave = Chosen();
		bBossCame = std::ranges::any_of(Wave, [](const FClassicComing& Coming) { return Coming.Rank == FClassicComing::ERank::Boss; });
		SendClassicWave(World, Flags, Wave);
	}

	void FClassicRound::EndGenerator()
	{
		if (!Told) { return; }
		FClassicActor& Made = World.Add(std::make_unique<FClassicGenerator>(World, Flags, Told->Sending));
		Made.Name = Told->Name;
		Made.Place = {Told->X, GeneratorY};
		Told.reset();
	}
}
