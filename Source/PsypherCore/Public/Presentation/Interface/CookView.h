#pragma once

#include "Presentation/Interface/IngredientViews.h"
#include "Presentation/Interface/RecipeViews.h"

#include <array>

namespace Psypher
{
	class FCookMenu;
	namespace RestaurantData { struct FDish; }
}

namespace Psypher::Presentation
{
	/**
	 * A table's menu as it is drawn: the page of its dishes, slid in from the picture's side, with what the chosen one
	 * takes under it (the travelling cook's ingredients, a town's coins, beside the coins she holds) and what it gives
	 * whoever eats it beside it.
	 */
	class FCookView
	{
	public:
		/** Kitchen is the cook's own sprites, which the page and the dishes are pictures of. */
		PSYPHERCORE_API FCookView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& Kitchen);

		/** One frame, after the stage's logic. */
		PSYPHERCORE_API void Follow(const FCookMenu& Menu, const FInterfaceFrame& Frame);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

	private:
		static constexpr std::size_t PageLines = 8, MostIngredients = 6, CoinKinds = 3;

		/** A dish's name on the page, with the marks of one not eaten often yet and of one to take away. */
		struct FLine
		{
			FWidget* Group = nullptr;
			FTextWidget* Name = nullptr;
			FSpriteWidget *New = nullptr, *ToTake = nullptr;
		};

		/** A coin's picture with a count: of a dish's price, or of what she holds. */
		struct FCoin
		{
			FWidget* Group = nullptr;
			FItemIcon* Icon = nullptr;
			FTextWidget* Count = nullptr;
		};

		void ShowPage(const FCookMenu& Menu, const FInterfaceFrame& Frame);
		void ShowLine(const FLine& Line, const RestaurantData::FDish& Dish, const FInterfaceFrame& Frame);
		void ShowIngredients(const RestaurantData::FDish& Dish, const FInterfaceFrame& Frame);
		void ShowPrices(const RestaurantData::FDish& Dish, const FInterfaceFrame& Frame);
		void ShowPurse(const FInterfaceFrame& Frame);
		void MakeCoins(std::array<FCoin, CoinKinds>& Made, FWidget& Carrier);
		/** The coin of its place, with a count. */
		static void ShowCoin(const FCoin& Coin, std::size_t Place, uint32 Count, const FInterfaceFrame& Frame);
		/** What the chosen dish is and gives; Waited is how long the menu has been at what it does. */
		void ShowGift(const RestaurantData::FDish& Dish, uint32 Waited, const FInterfaceFrame& Frame);

		const FInterfaceArtwork& Artwork;
		FWidget Help, Root, Purse;
		FSpriteWidget& HelpPanel;
		FWidget& Gift;
		FSpriteWidget& Picture;
		FTextWidget& DishName;
		FWidget& Numbers;
		FTextWidget &Experience, &Added, &MostHitPoints, &Healed;
		FSpriteWidget &Page, &Cursor, &Tabs;
		FWidget& Names;
		std::array<FLine, PageLines> Lines;
		FWidget& Wanted;
		std::array<FMarkedIcon*, MostIngredients> Icons{};
		std::array<FCoin, CoinKinds> Prices{}, Held{};
		/** The menu is a town's, paid in coins. */
		bool bInCoins = false;
		FIngredientView Choice;
		FMissingView Missing;
		/** The line and the page last shown. */
		int32 LastLine = -1, LastPage = -1;
	};
}
