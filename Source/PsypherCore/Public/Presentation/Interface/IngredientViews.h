#pragma once

#include "Presentation/Interface/ItemRingView.h"

#include <array>
#include <vector>

namespace Psypher
{
	class FIngredientChoice;
	class FMissingIngredients;
}

namespace Psypher::Presentation
{
	/** The choice of where each of a dish's ingredients comes from: how many of it her bag has over how many her box has,
	 * and above them those already taken, the others grey. */
	class FIngredientView
	{
	public:
		PSYPHERCORE_API explicit FIngredientView(const FInterfaceArtwork& InArtwork);

		/** One frame, after the stage's logic; Across is how far the menu that asks stands from its place. */
		void Follow(const FIngredientChoice& Choice, float Across, const FInterfaceFrame& Frame);
		void Draw(FDisplayList& List);
		void Step();

	private:
		static constexpr std::size_t MostIngredients = 6;

		struct FPlace
		{
			FWidget* Group = nullptr;
			FItemIcon* Icon = nullptr;
			FTextWidget* Count = nullptr;
		};

		void ShowPlaces(const FIngredientChoice& Choice, const FInterfaceFrame& Frame);

		const FInterfaceArtwork& Artwork;
		/** The band that says what to do stands behind the choice. */
		FWidget Band, Root;
		FSpriteWidget& BandPanel;
		FTextWidget& BandWords;
		/** The panel, the light along the ingredient's column, and the cursor on one of its places. */
		FSpriteWidget &Panel, &Column, &Cursor;
		FWidget& Places;
		std::array<FPlace, MostIngredients> InBag, InBox, Taken;
	};

	/** The ingredients a dish lacks, told by their names and pictures. */
	class FMissingView
	{
	public:
		PSYPHERCORE_API explicit FMissingView(const FInterfaceArtwork& InArtwork);

		void Follow(const FMissingIngredients& Missing, const FInterfaceFrame& Frame);
		void Draw(FDisplayList& List);
		void Step();

	private:
		struct FLine
		{
			FWidget* Group = nullptr;
			FTextWidget* Name = nullptr;
			FItemIcon* Icon = nullptr;
		};

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget& Panel;
		FTextWidget& Title;
		FWidget& List;
		std::vector<FLine> Lines;
	};
}
