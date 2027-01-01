#include "Simulation/Trophies.h"

#include "Simulation/Data/RestaurantData.h"
#include "Simulation/Enemies/Cauldron.h"
#include "Simulation/Enemies/Galon.h"
#include "Simulation/Enemies/LastDragon.h"
#include "Simulation/Enemies/Onyx.h"
#include "Simulation/Enemies/SixEyedBeast.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/PlayerInventory.h"
#include "Simulation/Story/Story.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

namespace Psypher
{
	namespace
	{
		/** Each character's foe among the last battles', by the character. */
		struct FLastFoe { int32 Type, Variant, Number; };
		constexpr std::array<FLastFoe, 5> LastFoes{{{FLastDragon::Type, 0, Trophy::Serpent},
			{FSixEyedBeast::Type, 1, Trophy::Beast}, {FOnyx::Type, 0, Trophy::Fire}, {FGalon::Type, 0, Trophy::King},
			{FCauldron::Type, 0, Trophy::Cauldron}}};

		/** The chapters turned to that a trophy is for, and the end of the last. */
		constexpr std::array<int32, Trophy::TaleParts> TurnsToldOf{1, 4, 7, FStory::LastChapter + 1};

		constexpr int32 SkillsOfEach = 22, AbilitiesOfEach = 16, FirstAbility = 5 * SkillsOfEach;

		constexpr int32 GradeAsked = 8, ChainAsked = 200;
		constexpr int32 BlowsAsked = 5, MostBlows = 100, PhozonsAsked = 1000, MostPhozons = 3000;
		constexpr std::array<int32, Trophy::TextSteps> TextsAsked{1, 10, 30, 50, 116};
	}

	FTrophySet FTrophyAsks::Take()
	{
		return std::exchange(Asked, {});
	}

	void FTrophyAsks::TurnChapter(int32 Character, int32 Chapter, bool bOver)
	{
		const auto Turn = std::ranges::find(TurnsToldOf, Chapter == FStory::LastChapter && bOver ? Chapter + 1 : Chapter);
		if (Turn != TurnsToldOf.end() && 0 <= Character && static_cast<std::size_t>(Character) < LastFoes.size())
		{
			Ask(Trophy::FirstTale + Character * Trophy::TaleParts + static_cast<int32>(Turn - TurnsToldOf.begin()));
		}
	}

	void FTrophyAsks::TellEnding(int32 Ending)
	{
		Ask(Trophy::Rebirth);
		if (Ending == 1)
		{
			Ask(Trophy::Future);
		}
		Ask(Trophy::Armageddon);
	}

	void FTrophyAsks::FellFoe(int32 Round, int32 Character, int32 Type, int32 Variant)
	{
		if (Round == FStory::Rift)
		{
			if (Type == FLastDragon::Type && Variant == 0)
			{
				Ask(Trophy::Rift);
			}
			return;
		}
		if (0 <= Character && static_cast<std::size_t>(Character) < LastFoes.size())
		{
			const FLastFoe& Foe = LastFoes[static_cast<std::size_t>(Character)];
			if (Type == Foe.Type && Variant == Foe.Variant)
			{
				Ask(Foe.Number);
			}
		}
	}

	void FTrophyAsks::Learn(int32 Character, bool bAbility, const FInventoryProgress& Progress)
	{
		const int32 Count = bAbility ? AbilitiesOfEach : SkillsOfEach;
		const auto First = Progress.Acquired.Indexed.begin() + (bAbility ? FirstAbility : 0) + Character * Count;
		if (std::all_of(First, First + Count, [](uint8 Level) { return Level != 0; }))
		{
			Ask(bAbility ? Trophy::Abilities : Trophy::FirstSkills + Character);
		}
	}

	void FTrophyAsks::Mix(int32 Grade)
	{
		if (Grade == GradeAsked)
		{
			Ask(Trophy::BestGrade);
		}
	}

	void FTrophyAsks::Strike(int32 Chain)
	{
		if (ChainAsked <= Chain)
		{
			Ask(Trophy::LongChain);
		}
	}

	void FTrophyAsks::Eat(const FInventoryProgress& Progress)
	{
		// What is sold to be taken away is eaten at no table.
		if (std::ranges::all_of(RestaurantData::Dishes, [&](const RestaurantData::FDish& Dish)
		{
			const auto Place = static_cast<std::size_t>(Dish.Recipe - Restaurant::FirstRecipe);
			return Restaurant::IsTakenAway(Dish.Dish) || Progress.DishesEaten[Place] != 0 || EatenByOthers.test(Place);
		}))
		{
			Ask(Trophy::EveryDish);
		}
	}

	void FTrophyAsks::StruckByMandragora(FInventoryProgress& Progress)
	{
		Progress.MandragoraBlows = std::min(Progress.MandragoraBlows + 1, MostBlows);
		if (BlowsAsked <= Progress.MandragoraBlows)
		{
			Ask(Trophy::Mandragoras);
		}
	}

	void FTrophyAsks::TakePhozon(FInventoryProgress& Progress)
	{
		Progress.PhozonsTaken = std::min(Progress.PhozonsTaken + 1, MostPhozons);
		if (PhozonsAsked <= Progress.PhozonsTaken)
		{
			Ask(Trophy::Phozons);
		}
	}

	void FTrophyAsks::FindText(int32 Found)
	{
		for (std::size_t Step = 0; Step < TextsAsked.size(); ++Step)
		{
			if (TextsAsked[Step] <= Found)
			{
				Ask(Trophy::FirstText + static_cast<int32>(Step));
			}
		}
	}
}
