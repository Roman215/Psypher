#include "Simulation/Items/Shop.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Data/ShopData.h"
#include "Simulation/Interface/MagicMix.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"
#include "Simulation/StageLayers.h"

#include <algorithm>
#include <iterator>

namespace Psypher
{
	namespace
	{
		constexpr int32 AccessoryKind = 4;
		/** The Pooka village's shop, whose wares grow with the stage's level. */
		constexpr int32 LevelledShop = 112;
		/** What the second game adds to a material's or a potion's grade. */
		constexpr std::size_t SecondGameGrade = 6676;
		/** The points of a grade that make a coin of its price. */
		constexpr float PointsToCoin = 10.0f;
		constexpr float SoldShare = 0.25f;
		constexpr int32 MostGrade = 8;

		ShopData::FPrice PriceOf(int32 Item)
		{
			return 0 <= Item && Item < static_cast<int32>(std::size(ShopData::Prices))
				? ShopData::Prices[Item] : ShopData::FPrice{};
		}
	}

	int8 FShopLine::HeldGrade() const { return static_cast<int8>(std::clamp(Grade - 1, 0, MostGrade)); }

	int32 Shop::Count() { return static_cast<int32>(std::size(ShopData::Shops)) - 1; }

	int32 Shop::OfLevel(int32 Shop, int32 StageLevel)
	{
		return Shop == LevelledShop && 1 < StageLevel ? LevelledShop - 1 + StageLevel : Shop;
	}

	std::vector<FShopLine> Shop::Lines(int32 Shop, const FRefinedPlayer& Player, const FStageProgress& Story,
		const FCombatSettings& Settings, const FRefinedParameters& Parameters)
	{
		std::vector<FShopLine> Offered;
		if (Shop < 0 || Count() <= Shop)
		{
			return Offered;
		}
		for (int32 Index = ShopData::Shops[Shop]; Index < ShopData::Shops[Shop + 1]; ++Index)
		{
			const ShopData::FLine& Stock = ShopData::Lines[Index];
			FShopLine Line{Stock.Item, Stock.Price, Stock.SecondPrice, Stock.Grade, Stock.Flag};
			if (Settings.bSecondGame)
			{
				if (Player.Progress.Acquired.Contains(Line.Item))
				{
					continue;
				}
				Line.Item = UpgradedEncounterItem(Line.Item, Settings.SecondGameItems);
				if (UsesAuthoredDropGrade(Line.Item))
				{
					Line.Grade += Parameters.Int(SecondGameGrade);
				}
			}
			const bool bOffered = Stock.bWaitsToBeFound
				? ItemKind(Line.Item) != AccessoryKind || Player.Progress.HasFoundEquipment(Line.Item)
				: Line.Flag == -1 || !Story.Flags.test(static_cast<std::size_t>(Line.Flag));
			if (bOffered)
			{
				Offered.push_back(Line);
			}
		}
		return Offered;
	}

	int32 Shop::BuyingPrice(const FShopLine& Line, const FRefinedPlayer& Player, const FCombatSettings& Settings)
	{
		const int32 Given = Settings.bSecondGame ? Line.SecondPrice : Line.Price;
		float Price = static_cast<float>(Given);
		if (Given == 0)
		{
			Price = static_cast<float>(PriceOf(Line.Item).Buying);
			if (1 < Line.Grade)
			{
				Price = Price + static_cast<float>(Mixing::PointsThrough(Line.Grade - 1)) / PointsToCoin;
			}
		}
		return static_cast<int32>(Price * Player.PriceShare());
	}

	int32 Shop::SellingPrice(const FInventoryItem& Record)
	{
		const float Mixed = static_cast<float>(Record.SortDetail) / PointsToCoin * SoldShare;
		const float Graded = static_cast<float>(Mixing::PointsThrough(Record.Grade)) / PointsToCoin * SoldShare;
		return static_cast<int32>(Mixed + Graded + static_cast<float>(PriceOf(Record.Item).Selling));
	}
}
