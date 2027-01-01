#pragma once

#include "Foundation/Types.h"

#include <vector>

/** What the stage's merchants sell, what they ask for it, and what they give for her own things. */
namespace Psypher
{
	struct FCombatSettings;
	struct FInventoryItem;
	struct FRefinedParameters;
	struct FStageProgress;
	class FRefinedPlayer;

	/** A line of a merchant's wares as offered. */
	struct FShopLine
	{
		int32 Item = 0;
		/** The price the shop gives it in the first game and in the second (0: the item's own). */
		int32 Price = 0, SecondPrice = 0;
		/** Its grade, counted from 1. */
		int32 Grade = 1;
		/** The save's flag raised once it is sold, after which it is offered no more (-1: always offered). */
		int32 Flag = -1;

		/** The grade as a bag's record holds it. */
		PSYPHERCORE_API int8 HeldGrade() const;
	};

	namespace Shop
	{
		/** The shops there are. One keeps wares by the stage's level: its number is the first of a row of them. */
		PSYPHERCORE_API int32 Count();
		PSYPHERCORE_API int32 OfLevel(int32 Shop, int32 StageLevel);

		/** The lines a shop offers her now. Things sold once are gone after it; some accessories wait until she has come
		 * across one; in the second game nothing is offered that she has for good, and the rest are its better kinds. */
		PSYPHERCORE_API std::vector<FShopLine> Lines(int32 Shop, const FRefinedPlayer& Player, const FStageProgress& Story,
			const FCombatSettings& Settings, const FRefinedParameters& Parameters);

		/** What she pays for one piece of a line, her character's haggling counted. */
		PSYPHERCORE_API int32 BuyingPrice(const FShopLine& Line, const FRefinedPlayer& Player, const FCombatSettings& Settings);

		/** What she is given for one of a record, its grade and the points mixed into it counted at a quarter. */
		PSYPHERCORE_API int32 SellingPrice(const FInventoryItem& Record);
	}
}
