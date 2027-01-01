#include "Simulation/Items/Restaurant.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Data/ItemUseData.h"

namespace Psypher::Restaurant
{
	namespace
	{
		/** A game played anew scales a meal by these: each a share and what is added. */
		namespace Parameter
		{
			constexpr std::size_t Experience = 6677, AddedExperience = 6679, MostHitPoints = 6681, Healing = 6683;
		}
	}

	std::optional<FMealGift> MealOf(int32 Dish, int32 Times, bool bSecondGame, const FRefinedParameters& Parameters,
		bool bPaidInCoins)
	{
		const auto* Meal = std::ranges::find(ItemUseData::Meals, Dish, &ItemUseData::FMeal::Item);
		if (Meal == std::end(ItemUseData::Meals))
		{
			return std::nullopt;
		}
		FMealGift Gift = bPaidInCoins ? FMealGift{Meal->PaidExperience, 0, Meal->PaidMostHitPoints, Meal->Heal}
			: FMealGift{Meal->Experience, AddedExperience(Dish, Times), Meal->MostHitPoints, Meal->Heal};
		if (bSecondGame && !IsTakenAway(Dish))
		{
			const auto Scaled = [&Parameters](std::size_t Scale, int32 Value)
			{
				return static_cast<int32>(Parameters.Float(Scale + 1) + Parameters.Float(Scale) * static_cast<float>(Value));
			};
			Gift.Experience = static_cast<uint32>(Scaled(Parameter::Experience, static_cast<int32>(Gift.Experience)));
			Gift.Added = Gift.Added != 0 ? static_cast<uint32>(Scaled(Parameter::AddedExperience, static_cast<int32>(Gift.Added))) : 0;
			Gift.MostHitPoints = Scaled(Parameter::MostHitPoints, Gift.MostHitPoints);
			Gift.Healed = Scaled(Parameter::Healing, Gift.Healed);
		}
		return Gift;
	}
}
