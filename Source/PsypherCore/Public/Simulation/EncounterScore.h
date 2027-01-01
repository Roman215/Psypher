#pragma once

#include "Formats/RefinedTables.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Math/SingleFloat.h"
#include "Formats/RefinedParameters.h"

#include <span>

namespace Psypher
{
	/** What a battle's score is made of, each by its place in the score's table: how often, or how much. */
	enum class EScoreTally : uint8
	{
		LongestChain = 0,
		/** A chain that has come to just so many strikes. */
		ChainOf20 = 1, ChainOf50 = 2, ChainOf75 = 3, ChainOf100 = 4, ChainOf200 = 5,
		/** The most damage dealt within two seconds. */
		MostDamage = 6,
		Overkills = 7, Potions = 8, Skills = 9, Guards = 10,
		/** Blows evaded at the last moment: the original weighs them and never counts one. */
		Evasions = 11,
		GuardsCrushed = 12,
		/** Bad states she refused. */
		StatesRefused = 13,
		HitPointsLeft = 14, Unhurt = 15, LittleHurt = 16, NearlyFelled = 17, InTime = 18, WithinMinute = 19,
		/** The first of the four difficulties'. */
		Difficulty = 20,
	};

	/** How she fares in the battle, read as it goes. */
	struct FEncounterPerformance
	{
		/** The share of her hit points she has left, and the sum of the shares each blow took. */
		float HealthFraction = 1, DamageFraction = 0;
		/** The damage she has dealt within two seconds. */
		int32 RecentDamageDealt = 0;
		Simulation::EMultiplyAdd Arithmetic = Simulation::EMultiplyAdd::Rounded;
	};

	struct FEncounterScoreContext
	{
		const FScoreTable* Table = nullptr;
		const FMapStageFields* Map = nullptr;
		uint32 Level = 0;
		int32 ScenePlayer = 0;

		/** A battle here is scored. */
		bool Scores() const { return ScenePlayer != 5 && Map != nullptr && Table != nullptr && Level < FScoreTable::Levels; }
	};

	struct FEncounterScore
	{
		std::array<float,FScoreTable::Tallies> Tallies{}, Parts{};
		std::array<uint32,5> RewardCounts{};
		uint32 Grade = 5, Score = 0, StageTicks = 0;
		std::vector<FActorDropItem> Rewards, Treasures;

		PSYPHERCORE_API void Begin(uint8 Difficulty);
		/** One more of a thing she does. */
		PSYPHERCORE_API void Count(EScoreTally What);
		/** Her chain has grown to so many strikes. */
		PSYPHERCORE_API void CountChain(int32 Strikes);
		/** A blow has cost her hit points. */
		void Hurt() { Tallies[static_cast<std::size_t>(EScoreTally::Unhurt)] = 0.0f; }
		PSYPHERCORE_API void Sample(const FEncounterPerformance& Player, uint32 Ticks, uint32 Limit, const FRefinedParameters& Parameters);
		PSYPHERCORE_API void Tally(const FEncounterScoreContext& Context, uint32 Ticks);
		/** What its tallies come to as they stand, each one's part of it given (0 where nothing is scored). */
		uint32 Reckon(const FEncounterScoreContext& Context, std::array<float,FScoreTable::Tallies>& Into) const;
		/** The grade a score has by a level's thresholds, from 0, the best. */
		PSYPHERCORE_API static uint32 GradeOf(std::span<const uint32,4> Asked, uint32 Score);
	};
}
