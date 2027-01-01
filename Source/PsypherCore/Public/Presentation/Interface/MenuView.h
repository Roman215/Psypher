#pragma once

#include "Formats/RefinedParameters.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/MenuScreen.h"

#include <array>
#include <vector>

namespace Psypher::Presentation
{
	class FFootHelp;

	/** A menu over the pause menu as its simulation plays it: its backdrop, its items listed about its middle, its title above
	 * them. */
	class FMenuView
	{
	public:
		/** Of as many rows as its menu. */
		PSYPHERCORE_API FMenuView(const FInterfaceArtwork& Artwork, int32 RowCount);

		/** The menu's pictures and words followed; while it runs, the item under the cursor told of at the foot. */
		PSYPHERCORE_API void Follow(const FMenuScreen& Menu, const FRefinedParameters& Parameters, FFootHelp& Foot);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		/** Where an item stands, and its words; the title's. */
		const std::array<float, 2>& ItemPlace(int32 Index) const { return Items[static_cast<std::size_t>(Index)].Group->Position; }
		const FTextWidget& ItemWords(int32 Index) const { return *Items[static_cast<std::size_t>(Index)].Words; }
		const std::array<float, 2>& TitlePlace() const { return Title.Group->Position; }
		const FTextWidget& TitleWords() const { return *Title.Words; }

	protected:
		/** An item or the title: its picture with its words on it. */
		struct FEntry
		{
			FWidget* Group = nullptr;
			FSpriteWidget* Picture = nullptr;
			FTextWidget* Words = nullptr;
		};

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget& Backdrop;
		FWidget& Rows;
		std::vector<FEntry> Items;
		FEntry Title;
		bool bShown = false;

	private:
		FEntry Make(FWidget& Carrier, float WordsScale, float WordsDown);
		void Follow(FEntry& Entry, const FMenuItem& Item);
	};
}
