#pragma once

#include "Formats/RefinedTables.h"
#include "Formats/RefinedParameters.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Simulation/StageClearRecord.h"

#include <optional>

namespace Psypher
{
	struct FMapTreasureRules
	{
		const FExchangeTable& Exchange;
		const FRefinedParameters& Parameters;
		std::span<const std::pair<uint32,uint32>> SecondGameItems;
		const FEncounterAcquisitions* Acquisitions = nullptr;
		/** The story's progress, by which what is given in exchange is drawn (the round's own level is its foes'). */
		int32 Level = 0;
		int32 Round = 0, PreviousGrade = -1;
		bool Expanded = false;
	};

	/** The map item's extra state for its first three runtime treasure slots. */
	struct FMapTreasureState
	{
		int32 OriginalFirstItem = 0;
		bool FirstExchanged = false;
		std::array<uint8,3> SlotFlags{};
		/** Run on round entry, in map order, with one shared random generator. */
		PSYPHERCORE_API std::optional<FError> Prepare(FMapStageFields& Map, const FMapTreasureRules& Rules,
			Simulation::FMersenneTwister& Random);
	};

	struct FRoundRewardMap
	{
		std::string Label;
		FStageClearLocation Location;
		FMapStageFields Map;
		FMapTreasureState Treasure;
	};

	/** Bind a round's maps and prepare their runtime rewards in tree order with the player's saved grades. */
	PSYPHERCORE_API TResult<std::vector<FRoundRewardMap>> PrepareRoundRewardMaps(const FItemTree& Round,
		int32 Player, const FStageGrades& Grades, FMapTreasureRules Rules, Simulation::FMersenneTwister& Random);
}
