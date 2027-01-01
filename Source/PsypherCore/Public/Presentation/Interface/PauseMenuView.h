#pragma once

#include "Formats/RefinedParameters.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Simulation/Interface/PauseMenu.h"

#include <array>

namespace Psypher::Presentation
{
	class FFootHelp;
	class FInterfaceViews;

	/** The pause menu as its simulation plays it: its frame, and its eight items listed down from the frame's top. */
	class FPauseMenuView
	{
	public:
		PSYPHERCORE_API explicit FPauseMenuView(const FInterfaceArtwork& Artwork);

		/** The menu's pictures followed, docked at the window's left edge; while it runs, the item under the cursor told of at the foot. */
		PSYPHERCORE_API void Follow(const FPauseMenu& Menu, const FRefinedParameters& Parameters, FFootHelp& Foot, const FInterfaceViews& Views);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		/** Where an item stands. */
		const std::array<float, 2>& ItemPlace(int32 Index) const { return Items[static_cast<std::size_t>(Index)]->Position; }

	private:
		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget& Backing;
		FWidget& Rows;
		std::array<FSpriteWidget*, FPauseMenu::ItemCount> Items{};
		bool bShown = false;
	};
}
