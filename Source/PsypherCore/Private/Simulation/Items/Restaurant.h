#pragma once

#include "Simulation/Data/RestaurantData.h"
#include "Simulation/Items/RestaurantTable.h"

#include <algorithm>
#include <iterator>
#include <optional>

namespace Psypher { struct FRefinedParameters; }

/** The restaurants' dishes: what their recipes cook, and what they give eaten at a table. */
namespace Psypher::Restaurant
{
	/** The first of the recipes' item numbers. */
	inline constexpr int32 FirstRecipe = 643;

	constexpr bool PaidInCoins(ETable Table) { return Table != ETable::Travelling; }
	/** The table a map stage of a town is, by the stage's kind; none for a stage of any other kind. */
	constexpr std::optional<ETable> TableOf(int32 StageType)
	{
		constexpr int32 KitchenStage = 2, CafeStage = 3;
		return StageType == KitchenStage ? std::optional{ETable::Kitchen}
			: StageType == CafeStage ? std::optional{ETable::Cafe} : std::nullopt;
	}
	/** The coins a town's dish is paid in, in the order of a dish's price: Ariel's, Valentinian, commemorative. */
	inline constexpr int32 Coins[] = {415, 417, 418};
	/** A town's table serves a dish of its own list (the kitchen's dishes, the café's desserts) from the dish's chapter of
	 * the story on. */
	constexpr bool Serves(ETable Table, const RestaurantData::FDish& Dish, int32 StoryLevel)
	{
		return PaidInCoins(Table) && Dish.bDessert == (Table == ETable::Cafe) && Dish.Chapter <= StoryLevel;
	}

	/** A recipe's place among those the save counts: not known, known but new to the cook, on his menu. */
	constexpr std::size_t CountOf(int32 Recipe) { return static_cast<std::size_t>(Recipe - 573); }
	inline constexpr int8 Known = 1, OnMenu = 2;

	/** A recipe's dish, or none. */
	inline const RestaurantData::FDish* DishOf(int32 Recipe)
	{
		const auto Found = std::ranges::find(RestaurantData::Dishes, Recipe, &RestaurantData::FDish::Recipe);
		return Found != std::end(RestaurantData::Dishes) ? Found : nullptr;
	}

	/** The experience a dish adds to the meal's own, eaten at the table for the so manieth time from the first on. */
	inline uint32 AddedExperience(int32 Dish, int32 Times)
	{
		const auto Found = std::ranges::find(RestaurantData::FirstTimes, Dish, &RestaurantData::FFirstTimes::Item);
		return Found != std::end(RestaurantData::FirstTimes) && Times <= static_cast<int32>(std::size(Found->Added))
			? Found->Added[Times - 1] : 0;
	}

	/** What a dish gives whoever eats it at a table: the experience, with what the first times add to it at the travelling
	 * cook's, the most hit points and the healing. */
	struct FMealGift
	{
		uint32 Experience = 0, Added = 0;
		int32 MostHitPoints = 0, Healed = 0;
	};
	/** The same for the so manieth time it is eaten at the travelling cook's, from the first on, or at a table paid in
	 * coins, which gives by its own measures and counts no times; nothing that is no meal. In a game played anew the
	 * dishes of the table give by measures of their own. */
	std::optional<FMealGift> MealOf(int32 Dish, int32 Times, bool bSecondGame, const FRefinedParameters& Parameters,
		bool bPaidInCoins = false);

	/** A dish handed over to be taken along rather than eaten at the table: the cakes and the sweets. */
	constexpr bool IsTakenAway(int32 Dish) { return 21 <= Dish && Dish <= 32; }
	/** One that is savoury, of the table's or taken along: a menu tells it in colours of its own. */
	constexpr bool IsSavoury(int32 Dish)
	{
		return (22 <= Dish && Dish <= 24) || Dish == 29 || Dish == 30 || (105 <= Dish && Dish <= 200);
	}
	/** A dish of the travelling cook's table or of a town's kitchen, at any of its helpings; one of a town's café: each
	 * kind is drawn from a sheet of its own. */
	constexpr bool IsServed(int32 Item) { return 105 <= Item && Item <= 200; }
	constexpr bool IsServedInCafe(int32 Item) { return 39 <= Item && Item <= 104; }
}
