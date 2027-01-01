#pragma once

#include "Presentation/Interface/ItemRingView.h"
#include "Simulation/Interface/ItemView.h"

namespace Psypher
{
	class FExchangeScreen;
}

namespace Psypher::Presentation
{
	class FBoxWidget;

	/** Where a view of a bag stands on the interface, how large, and the view of the picture's it is drawn in. */
	struct FBagPlace
	{
		std::array<float, 2> Position{};
		float Scale = 1.0f;
		int32 View = 0;
		/** An item box's name is told on it. */
		bool bNamed = false;
	};

	/**
	 * A bag in rows, or an item box: its panel with how many things it holds, its places with the chosen one larger under
	 * the cursor, the chosen one's name over it, the buttons that turn its pages, and the bags she carries.
	 */
	class FItemBagView
	{
	public:
		PSYPHERCORE_API explicit FItemBagView(const FInterfaceArtwork& Artwork);
		PSYPHERCORE_API ~FItemBagView();

		/** One frame of a bag, after the stage's logic. */
		PSYPHERCORE_API void Follow(const FItemBag& Bag, const FBagPlace& At, const FInterfaceFrame& Frame);
		/** None is up. */
		void Hide() { Root.bHidden = Name.bHidden = true; }
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();
		/** Where the item at its front was last shown. */
		const FIconPlace& Front() const { return FrontPlace; }

	private:
		static constexpr std::size_t PlaceCount = 4 * 8 + 7 + 5, BagPictures = 7;

		void FollowPanel(const FItemBag& Bag, const FInterfaceFrame& Frame);
		void FollowPlaces(const FItemBag& Bag, const FInterfaceFrame& Frame);
		void FollowName(const FItemBag& Bag, const FInterfaceFrame& Frame);
		void FollowBags(const FItemBag& Bag, const FInterfaceFrame& Frame);

		const FInterfaceArtwork& Artwork;
		/** Its screen is held whole: nothing of it runs or is drawn. */
		bool bHeld = false;
		FWidget Root;
		FSpriteWidget& Panel;
		/** All it shows once its panel has opened. */
		FWidget& Inside;
		FSpriteWidget& Cursor;
		FWidget& List;
		std::array<FItemWidget*, PlaceCount> Places{};
		FTextWidget &Before, &After;
		FBoxWidget& NameBack;
		FTextWidget& BoxName;
		std::array<FSpriteWidget*, BagPictures> Bags{};
		FNamePlate Name;
		FIconPlace FrontPlace;
	};

	/** Her bag and an item box side by side: the one she chooses from larger and nearer, and which way things go. */
	class FExchangeView
	{
	public:
		PSYPHERCORE_API explicit FExchangeView(const FInterfaceArtwork& Artwork);

		PSYPHERCORE_API void Follow(const FExchangeScreen& Screen, const FInterfaceFrame& Frame);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

	private:
		FItemBagView Bag, Box;
		FSpriteWidget Arrow;
	};
}
