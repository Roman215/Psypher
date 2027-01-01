#pragma once

#include "Presentation/Interface/ItemRingView.h"

namespace Psypher
{
	class FRecipeChoice;
	class FRecipeList;
}

namespace Psypher::Presentation
{
	class FFootHelp;

	/** An item's icon with a mark over it: whether she has it, or may make it. */
	class FMarkedIcon final : public FWidget
	{
	public:
		enum class EMark : uint8 { None, Allowed, Barred };

		explicit FMarkedIcon(const FInterfaceArtwork& Artwork);

		/** A barred one is darkened too. */
		void Show(const FShownItem& Shown, EMark Marked, const FInterfaceFrame& Frame);

	private:
		FItemIcon& Icon;
		FSpriteWidget& Mark;
	};

	/** The list of the potions as it is drawn over the mixing: each she has found the text of by its picture, barred while
	 * her bag cannot make it. */
	class FRecipeListView
	{
	public:
		PSYPHERCORE_API explicit FRecipeListView(const FInterfaceArtwork& InArtwork);

		/** One frame, after the stage's logic; At is where the mixing puts it. */
		PSYPHERCORE_API void Follow(const FRecipeList& List, const std::array<float, 2>& At, const FInterfaceFrame& Frame, FFootHelp& Foot);
		void Draw(FDisplayList& List);
		void Step();

	private:
		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget &Panel, &Cursor;
		FWidget& Rows;
		std::vector<FMarkedIcon*> Potions;
		FNamePlate Name;
	};

	/** A potion's recipes as they are drawn over the mixing: a row each, its items with marks on those she has and what
	 * they make. */
	class FRecipeChoiceView
	{
	public:
		PSYPHERCORE_API explicit FRecipeChoiceView(const FInterfaceArtwork& InArtwork);

		PSYPHERCORE_API void Follow(const FRecipeChoice& Choice, const std::array<float, 2>& At, const FInterfaceFrame& Frame, FFootHelp& Foot);
		void Draw(FDisplayList& List);
		void Step();

	private:
		struct FRow
		{
			FWidget* Group = nullptr;
			std::vector<FMarkedIcon*> Cells;
			/** The sign before each cell but the first. */
			std::vector<FSpriteWidget*> Signs;
		};

		void FollowRows(const FRecipeChoice& Choice, const FInterfaceFrame& Frame);
		/** The recipe at the cursor in words, the items she lacks in a colour of their own. */
		std::string Words(const FRecipeChoice& Choice, const FInterfaceFrame& Frame) const;

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget &Panel, &RowCursor, &CellCursor;
		FWidget& Recipes;
		std::vector<FRow> Rows;
		FNamePlate Name;
	};
}
