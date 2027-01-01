#include "Simulation/EncounterScore.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	void FEncounterScore::Begin(uint8 Difficulty)
	{
		if (Difficulty < 4) { Tallies[20+Difficulty] = 1.f; }
		Tallies[15] = Tallies[16] = Tallies[18] = 1.f;
		Tallies[19] = 0.f;
	}

	void FEncounterScore::Count(EScoreTally What)
	{
		constexpr float Most = 100000.0f;
		float& Tally = Tallies[static_cast<std::size_t>(What)];
		Tally = std::min(Tally + 1.0f, Most);
	}

	void FEncounterScore::CountChain(int32 Strikes)
	{
		float& Longest = Tallies[static_cast<std::size_t>(EScoreTally::LongestChain)];
		Longest = std::max(Longest, static_cast<float>(Strikes));
		constexpr std::pair<int32, EScoreTally> Marks[] = {{20, EScoreTally::ChainOf20}, {50, EScoreTally::ChainOf50},
			{75, EScoreTally::ChainOf75}, {100, EScoreTally::ChainOf100}, {200, EScoreTally::ChainOf200}};
		for (const auto& [Length, Mark] : Marks)
		{
			if (Strikes == Length)
			{
				Tallies[static_cast<std::size_t>(Mark)] += 1.0f;
			}
		}
	}

	void FEncounterScore::Sample(const FEncounterPerformance& Player, uint32 Ticks, uint32 Limit, const FRefinedParameters& P)
	{
		if (Ticks > Limit)
		{
			const auto Frames = static_cast<uint32>(Simulation::TruncateToInt32(P.Float(6634)*60.f));
			Tallies[18] = std::max(0.f,Tallies[18]-(Frames ? 1.f/static_cast<float>(Frames) : 1.f));
		}
		Tallies[6] = std::max(Tallies[6],static_cast<float>(Player.RecentDamageDealt));
		Tallies[14] = Player.HealthFraction*100.f;
		const float Excess = Simulation::MultiplyAdd(Player.DamageFraction,100.f,-P.Float(6635),Player.Arithmetic);
		Tallies[16] = Excess < 0 ? 1.f : std::max(0.f,1.f-Excess/P.Float(6636));
		Tallies[17] = Player.HealthFraction <= 0.3f ? 1.f : 0.f;
	}

	uint32 FEncounterScore::Reckon(const FEncounterScoreContext& Context, std::array<float,FScoreTable::Tallies>& Into) const
	{
		const auto* Table = Context.Table;
		if (!Context.Scores()) { return 0; }
		float Sum = 0;
		for (std::size_t I = 0; I < Into.size(); ++I)
		{
			Into[I] = std::min(Tallies[I],Table->Weights[FScoreTable::Levels][I]) * Table->Weights[Context.Level][I];
			Sum += Into[I];
		}
		return static_cast<uint32>(Simulation::TruncateToInt64(Sum));
	}

	uint32 FEncounterScore::GradeOf(std::span<const uint32,4> Asked, uint32 Score)
	{
		return static_cast<uint32>(std::find_if(Asked.begin(),Asked.end(),
			[&](uint32 Threshold) { return Score >= Threshold; }) - Asked.begin());
	}

	void FEncounterScore::Tally(const FEncounterScoreContext& Context, uint32 Ticks)
	{
		if (!Context.Scores()) { return; }
		const auto* Table = Context.Table;
		const auto Level = Context.Level;
		Score = Reckon(Context,Parts);
		StageTicks = Ticks;
		Grade = GradeOf(Table->Thresholds[Level],Score);

		const auto& Map = *Context.Map;
		if (Map.Treasures.front().TrItemID == 0) { return; }
		for (std::size_t I = 0; I < 3; ++I)
		{
			const auto& Slot = Map.Treasures[I];
			if (!Slot.TrItemID) { continue; }
			const FActorDropItem Item{Slot.TrItemID,UsesAuthoredDropGrade(Slot.TrItemID) ? Slot.TrItemGrade : 0,Slot.TrItemNum};
			Rewards.push_back(Item);
			Treasures.push_back(Item);
		}
		const uint32 Index = Map.Difficulty >= 0 && Map.Difficulty < 5 ? static_cast<uint32>(Map.Difficulty) : 0;
		const auto& Counts = Table->Rewards[Level*5+Index];
		constexpr std::array ItemNumbers{418,417,415,416,414};
		for (std::size_t I = 0; I < RewardCounts.size(); ++I)
		{
			const uint8 Count = Counts[(4-Grade)*5+I];
			RewardCounts[I] = Count;
			if (Count) { Rewards.push_back({ItemNumbers[I],0,Count}); }
		}
	}
}
