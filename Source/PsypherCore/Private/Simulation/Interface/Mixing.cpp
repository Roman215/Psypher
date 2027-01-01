#include "Simulation/Interface/MagicMix.h"

#include "Simulation/Items/WorldItem.h"
#include "Simulation/Player/RefinedPlayer.h"

#include "../Data/MixingData.h"

#include <algorithm>

namespace Psypher::Mixing
{
	namespace
	{
		using FData = MixingData::FRecipe;

		constexpr int32 PotionKind = 6, MaterialKind = 3, NoKind = 16;
		/** The material, which any potion's recipe takes for its potion. */
		constexpr int32 Material = 0xF4;
		/** The numbers past the items that stand for any item of a kind, and the mushrooms' of their own. */
		constexpr int32 FirstGroup = 0x344, AnyPotion = 0x349, AnyMushroom = 0x34C, GroupCount = 8;
		constexpr int32 GroupKinds[GroupCount] = {0, 1, 2, PotionKind, 4, PotionKind, 14, 15};
		/** The two ingredients with recipes of their own, which no kind's stands for. */
		constexpr int32 LoneMeat = 0xD9, LoneSeed = 0xEB;
		/** The potions no kind's recipe takes. */
		constexpr int32 FirstKept = 0x191, LastKept = 0x193;
		/** Gwendolyn's lesson, among the tutorials done. */
		constexpr std::size_t MixingLesson = 3;
		/** The recipes she has found, among the texts' counts. */
		constexpr std::size_t FirstRecipeText = 10;

		/** The kind a group stands for, or none for an item's number. */
		int32 GroupKind(int32 Number)
		{
			const int32 Group = Number - FirstGroup;
			return 0 <= Group && Group < GroupCount ? GroupKinds[Group] : NoKind;
		}

		bool IsMushroom(int32 Item)
		{
			return (Item & ~3) == 0x10;
		}

		bool TakesOneItem(const FData& Recipe)
		{
			return Recipe.Added[1] == 0 && Recipe.Added[2] == 0;
		}

		/** The result of the first recipe of one item that holds, or 0. */
		template<class FHolds>
		int32 FirstResult(FHolds&& Holds)
		{
			for (const FData& Recipe : MixingData::Recipes)
			{
				if (TakesOneItem(Recipe) && Holds(Recipe))
				{
					return Recipe.Result;
				}
			}
			return 0;
		}

		const MixingData::FIngredient* IngredientOf(int32 Item)
		{
			const auto Found = std::ranges::lower_bound(MixingData::Ingredients, Item, {},
				&MixingData::FIngredient::Item);
			return Found != std::end(MixingData::Ingredients) && Found->Item == Item ? &*Found : nullptr;
		}
	}

	std::vector<FRecipe> RecipesOf(int32 Result)
	{
		std::vector<FRecipe> Found;
		for (const FData& Recipe : MixingData::Recipes)
		{
			if (Recipe.Result != Result)
			{
				continue;
			}
			FRecipe& Kept = Found.emplace_back();
			Kept.Items = {Recipe.Base, Recipe.Added[0], Recipe.Added[1], Recipe.Added[2]};
			Kept.Result = Recipe.Result;
			std::ranges::copy(Recipe.LeftOut, Kept.LeftOut.begin());
		}
		return Found;
	}

	int32 ResultOf(int32 Added, int32 Mixture)
	{
		const int32 Kind = ItemKind(Added), MixtureKind = ItemKind(Mixture);
		// The recipe of these two; of the mixture with any item of this kind; of any potion with this item; and last,
		// whatever the mixture, the first recipe that takes an item of this kind.
		if (const int32 Result = FirstResult([=](const FData& Recipe)
			{
				return Recipe.Added[0] == Added
					&& (Recipe.Base == Mixture || (Mixture == Material && Recipe.Base == AnyPotion));
			}))
		{
			return Result;
		}
		if (const int32 Result = FirstResult([=](const FData& Recipe)
			{
				return Recipe.Base == Mixture && Added != LoneMeat && Added != LoneSeed
					&& GroupKind(Recipe.Added[0]) != NoKind && GroupKind(Recipe.Added[0]) == Kind;
			}))
		{
			return Result;
		}
		if (const int32 Result = FirstResult([=](const FData& Recipe)
			{
				return GroupKind(Recipe.Base) == MixtureKind && Recipe.Added[0] == Added;
			}))
		{
			return Result;
		}
		if (const int32 Result = FirstResult([=](const FData& Recipe)
			{
				const int32 Group = GroupKind(Recipe.Added[0]);
				return (Group != NoKind && Group == Kind) || (Recipe.Added[0] == AnyMushroom && IsMushroom(Added));
			}))
		{
			return Result;
		}
		return Mixture;
	}

	int32 PointsThrough(int32 Grade)
	{
		int32 Total = 0;
		for (int32 Step = 0; Step <= Grade; ++Step)
		{
			Total += Step < static_cast<int32>(std::size(MixingData::GradePoints)) ? MixingData::GradePoints[Step] : -1;
		}
		return Total;
	}

	int32 PointsOf(const FInventoryItem& Added, int32 Result, int32 Grade, float Ability)
	{
		if (Added.Item == 0)
		{
			return 0;
		}
		const MixingData::FIngredient* Known = IngredientOf(Added.Item);
		const float Worth = Known != nullptr ? Known->Worth : 0.0f;
		int32 Points = Known != nullptr ? Known->Points : 0;
		if (0 <= Added.Grade)
		{
			Points += PointsThrough(Added.Grade) + Added.SortDetail;
		}
		const float Next = static_cast<float>(Grade) + 1.0f;
		const float Early = Next <= Worth ? (Worth + Next * -0.8f) * 0.115f + 1.0f : 1.0f;
		const int32 Kind = ItemKind(Added.Item);
		const float Share = Added.Item != Result && (Kind == MaterialKind || Kind == PotionKind) ? 0.5f : 1.0f;
		return static_cast<int32>(static_cast<float>(Points) * Ability * Early * Share);
	}

	int32 FindFor(const FPlayerInventory& Bag, int32 Wanted, int32 From, const FRecipe& Recipe)
	{
		const bool bGroup = FirstGroup <= Wanted && Wanted <= AnyMushroom;
		const int32 WantedKind = GroupKind(Wanted);
		constexpr int32 PastGrades = 9;
		int32 Best = -1, BestGrade = PastGrades;
		const auto Items = Bag.Items();
		for (int32 Place = From; Place < static_cast<int32>(Items.size()); ++Place)
		{
			const FInventoryItem& Record = Items[static_cast<std::size_t>(Place)];
			const int32 Item = Record.Item;
			if (!bGroup)
			{
				if (Item != Wanted)
				{
					continue;
				}
			}
			else
			{
				const bool bOfKind = Wanted == AnyMushroom ? IsMushroom(Item)
					: ItemKind(Item) == WantedKind || (WantedKind == PotionKind && Item == Material);
				if (!bOfKind || (FirstKept <= Item && Item <= LastKept)
					|| std::ranges::find(Recipe.LeftOut, Item) != Recipe.LeftOut.end())
				{
					continue;
				}
			}
			if (Bag.IsWorn(Record) || BestGrade <= Record.Grade)
			{
				continue;
			}
			if (!FPlayerInventory::Stacks(Record) || 0 < Record.Count)
			{
				Best = Place;
				BestGrade = Record.Grade;
			}
		}
		return Best;
	}

	bool MayMake(const FPlayerInventory& Bag, int32 Potion)
	{
		const auto Makes = [&Bag](const FRecipe& Recipe)
		{
			if (FindFor(Bag, Recipe.Items[0], 0, Recipe) == -1)
			{
				return false;
			}
			const int32 Added = static_cast<int32>(std::count_if(Recipe.Items.begin() + 1, Recipe.Items.end(),
				[](int32 Item) { return Item != 0; }));
			// A stack stands for as many of them as it has, whatever the recipe asks for next.
			int32 Wanting = Added, After = -1;
			for (int32 Index = 0; Index < Added; ++Index)
			{
				const int32 Place = FindFor(Bag, Recipe.Items[static_cast<std::size_t>(Index) + 1], After + 1, Recipe);
				const FInventoryItem* Record = Bag.RecordAt(Place);
				if (Record == nullptr)
				{
					continue;
				}
				const int32 Has = FPlayerInventory::Pieces(*Record);
				Index += Has - 1;
				Wanting -= Has;
				After = Place;
				if (Wanting < 1)
				{
					return true;
				}
			}
			return false;
		};
		return std::ranges::any_of(RecipesOf(Potion), Makes);
	}

	bool Taught(const FRefinedPlayer& Player)
	{
		return Player.Character != PlayerCharacter::Gwendolyn || Player.Progress.TutorialsDone.test(MixingLesson);
	}

	bool RecipeFound(const FRefinedPlayer& Player, int32 Potion)
	{
		const int32 Text = Potion - FirstPotion;
		return 0 <= Text && Text < PotionCount
			&& Player.Progress.Acquired.Counts[FirstRecipeText + static_cast<std::size_t>(Text)] != 0;
	}
}
