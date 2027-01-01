#pragma once

#include "Presentation/Interface/ItemRingView.h"

namespace Psypher
{
	class FEquipScreen;
	struct FRefinedParameters;
}

namespace Psypher::Presentation
{
	/**
	 * The equipment screen as it is drawn: what she wears in her three places over her figures and the bonuses it all
	 * gives, beside the accessories of her bag. While one is tried on, the figures it raises or lowers are in colours of
	 * their own.
	 */
	class FEquipView
	{
	public:
		PSYPHERCORE_API explicit FEquipView(const FInterfaceArtwork& InArtwork);

		/** One frame, after the stage's logic. */
		PSYPHERCORE_API void Follow(const FEquipScreen& Screen, const FInterfaceFrame& Frame);
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

	private:
		static constexpr std::size_t Places = 3;
		static constexpr std::size_t ShownRows = 8;
		static constexpr std::size_t FigureCount = 8;
		static constexpr std::size_t MostBonuses = 6;

		/** An accessory's line: its icon, its name and its resistance. */
		struct FRow
		{
			FWidget* Group = nullptr;
			FItemWidget* Icon = nullptr;
			FTextWidget *Name = nullptr, *Resistance = nullptr;
		};
		struct FBonus
		{
			FWidget* Group = nullptr;
			FTextWidget *Mark = nullptr, *Line = nullptr;
		};
		using FFigures = std::array<float, FigureCount>;

		FRow MakeRow(FWidget& List);
		void ShowRow(const FRow& Row, const FInventoryItem* Record, bool bWorn, const FInterfaceFrame& Frame);
		static FFigures FiguresOf(const FRefinedPlayer& Player);
		void Place(const FRefinedParameters& Parameters);
		void FollowPlaces(const FEquipScreen& Screen, const FInterfaceFrame& Frame);
		void FollowList(const FEquipScreen& Screen, const FInterfaceFrame& Frame);
		void FollowFigures(const FEquipScreen& Screen, const FInterfaceFrame& Frame);
		void FollowBonuses(const FRefinedPlayer& Player);

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget& Panel;
		FWidget& Inside;
		/** The list's bar; the cursors at her places, along the list, and at the place whose accessory changes over. */
		FSpriteWidget &Slider, &PlaceCursor, &ListCursor, &FromCursor;
		FWidget &Contents, &Worn, &WornList, &Status, &FigureList, &BonusList, &Bag, &BagList;
		std::vector<FRow> WornRows, BagRows;
		std::vector<FTextWidget*> FigureNames, Figures;
		std::vector<FBonus> Bonuses;
		/** What the list says when she has no accessory. */
		FTextWidget& Nothing;
		/** Her figures before anything was tried on. */
		FFigures Before{};
		/** The list's first row shown, and the frames the place changing over has blinked for. */
		int32 Top = 0;
		uint32 Blinks = 0;
	};
}
