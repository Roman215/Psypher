#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"

#include <array>
#include <span>
#include <utility>
#include <vector>

namespace Psypher
{
	/**
	 * The stage clear's score (Other/ScoreParam.bin), by the stage's level (0 to 7): a score is the sum over 24
	 * tallies of each tally, capped, times its weight; its grade the first threshold it reaches (0 the best, 4 below
	 * them all); the rewards per grade, five counts.
	 */
	struct FScoreTable
	{
		static constexpr std::size_t Tallies = 24;
		static constexpr std::size_t Levels = 8;

		/** Ten rows: the levels' weights, then the caps (row 8), then a row nothing reads. */
		std::vector<std::array<float, Tallies>> Weights;
		/** Per level, the least score of grades 0 to 3. */
		std::vector<std::array<uint32, 4>> Thresholds;
		/** Per level and a second index 0 to 4, five reward counts for each grade 0 to 4. */
		std::vector<std::array<uint8, 25>> Rewards;

		bool operator==(const FScoreTable&) const = default;
	};

	/** One possible reward of a slot drawn at a stage's level. */
	struct FExchangeEntry
	{
		uint32 Item = 0;
		/** Percent: taken when a draw of 100 falls below it, else the next entry is tried (the last if none is taken). */
		uint8 Chance = 0;
		uint8 Grade = 0;
		uint8 Count = 0;

		bool operator==(const FExchangeEntry&) const = default;
	};

	/** The reward slots' draws (Other/ExchangeItem.bin): a list for each level 1 to 7. */
	struct FExchangeTable
	{
		std::vector<std::vector<FExchangeEntry>> Levels;

		bool operator==(const FExchangeTable&) const = default;
	};

	/** One count drawn for a stage's Mandragoras: the base plus each of the tries that falls below the chance. */
	struct FMandraDraw
	{
		uint8 Base = 0;
		uint8 Tries = 0;
		/** Percent. */
		uint8 Chance = 0;

		bool operator==(const FMandraDraw&) const = default;
	};

	/** An entry of the rounds' list: its kind (0, 1 or 2) and two numbers. */
	struct FRoundInfoEntry
	{
		uint32 Kind = 0;
		uint16 First = 0;
		uint16 Second = 0;

		bool operator==(const FRoundInfoEntry&) const = default;
	};

	/** One area of the stage map: its corners around its place, and its rectangle in the map's picture. */
	struct FMapArea
	{
		uint32 Index = 0;
		std::array<float, 4> Corners{};
		std::array<uint16, 4> Picture{};
		uint16 TextureIndex = 0, Orientation = 0;

		bool operator==(const FMapArea&) const = default;
	};

	/**
	 * The relocatable tables (ScoreParam, ExchangeItem) are a record count, a word, the offset of a table of records
	 * (pointer-wide), the record pointers the game fills; each record's entry gives its offset, element count, element
	 * size and whether its elements follow a header of a count and a pointer. Everything is in the console's byte order.
	 */
	PSYPHERCORE_API TResult<FScoreTable> ReadScoreTable(std::span<const uint8> Bytes, EPlatform Platform);
	PSYPHERCORE_API TResult<FExchangeTable> ReadExchangeTable(std::span<const uint8> Bytes, EPlatform Platform);

	/** Pairs of item numbers: an item, and the item it becomes in the second playthrough (Other/SecondGameItem.bin). */
	PSYPHERCORE_API TResult<std::vector<std::pair<uint32, uint32>>> ReadSecondGameItems(std::span<const uint8> Bytes, EPlatform Platform);

	/** Records of five draws, by level (Other/Mandra.mgt); single bytes, the same on both consoles. */
	PSYPHERCORE_API TResult<std::vector<std::array<FMandraDraw, 5>>> ReadMandraTable(std::span<const uint8> Bytes);

	/** Records of nine entries, five characters' nine each (Other/RoundInfoList.ril). */
	PSYPHERCORE_API TResult<std::vector<std::array<FRoundInfoEntry, 9>>> ReadRoundInfo(std::span<const uint8> Bytes, EPlatform Platform);

	/** "MPD": the body's and the header's sizes (little-endian on both consoles), the area count, then the areas. */
	PSYPHERCORE_API TResult<std::vector<FMapArea>> ReadMapAreas(std::span<const uint8> Bytes, EPlatform Platform);
}
