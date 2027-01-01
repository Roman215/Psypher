#pragma once

#include "Presentation/Interface/PalletView.h"
#include "Presentation/Interface/TextPanels.h"

namespace Psypher
{
	class FPanelScreen;
	class FSalePallet;
	class FShopChoice;
	class FShopScreen;
	class FShopWares;
}

namespace Psypher::Presentation
{
	/**
	 * A merchant's shop as it is drawn over the stage: the player's purse over what she may do, then the wares with how
	 * many of each she takes, or the pallet of what she sells with its price.
	 */
	class FShopView
	{
	public:
		PSYPHERCORE_API explicit FShopView(const FInterfaceArtwork& InArtwork);

		/** One frame, after the stage's logic; Front is where her menu shows its front item. */
		PSYPHERCORE_API void Follow(const FShopScreen& Shop, const FIconPlace& Front, const FInterfaceFrame& Frame, FFootHelp& Foot,
			FKeyLine& Buttons);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

	private:
		/** One of the shop's screens: its panel, and what stands on it while it runs. */
		struct FWindow
		{
			FWindow(const FInterfaceArtwork& Artwork, int32 View);
			void Follow(const FInterfaceScreen& Screen, const FInterfaceFrame& Frame);

			FWidget Root;
			FSpriteWidget& Panel;
			FWidget& Inside;
		};

		/** A line of the wares: the item, then its price, the pieces taken and what they cost, and how many she has. */
		struct FLine
		{
			FWidget *Group = nullptr, *Prices = nullptr;
			FItemIcon* Icon = nullptr;
			FTextWidget *Name = nullptr, *Price = nullptr, *Pieces = nullptr, *Cost = nullptr, *Times = nullptr, *Equals = nullptr,
				*InBag = nullptr, *InBox = nullptr;
		};

		FLine MakeLine();
		void FollowPurse(const FShopScreen& Shop, const FInterfaceFrame& Frame);
		void FollowChoice(const FShopChoice& Choice, const FInterfaceFrame& Frame);
		void FollowWares(const FShopScreen& Shop, const FInterfaceFrame& Frame, FFootHelp& Foot);
		void ShowLine(const FLine& Line, const FShopWares& Wares, std::size_t Index, const FInterfaceFrame& Frame);
		void FollowSale(const FShopScreen& Shop, const FIconPlace& Front, const FInterfaceFrame& Frame);

		const FInterfaceArtwork& Artwork;
		FWindow Purse, Choice, Wares, Sale;
		FTextWidget &Gold, &BagRoom, &BoxRoom;
		FSpriteWidget &ChoiceCursor, &Slider, &WaresCursor, &Arrows;
		FTextWidget& Total;
		FWidget& LineList;
		std::vector<FLine> Lines;
		/** The wares' first line shown. */
		int32 Top = 0;
		FTextWidget &PriceName, &Price, &SumName, &Sum;
		/** The places of what she sells, over every panel. */
		FWidget Laid;
		FPalletPlaces Places;
	};
}
