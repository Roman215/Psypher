#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextPanels.h"
#include "Simulation/Interface/FighterScreen.h"

#include <array>

namespace Psypher::Presentation
{
	/** Who is sent to one of the last battles, as their screen plays it: the books, the five marks with the cursor over them, and what
	 * is asked. */
	class FFighterView
	{
	public:
		/** Drawn from Alice's own sheet, the marks from the interface's. */
		PSYPHERCORE_API FFighterView(const FInterfaceArtwork& Artwork, const FSpriteSheet& Sheet, const FFighterScreen& Screen);

		PSYPHERCORE_API void Follow(const FFighterScreen& Screen, const FRefinedParameters& Parameters, FKeyLine& Keys);
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

	private:
		FWidget Root;
		FSpriteWidget* Ground = nullptr;
		std::array<FSpriteWidget*, 2> Books{};
		std::array<FSpriteWidget*, FFighterScreen::Characters> Marks{};
		FSpriteWidget* Cursor = nullptr;
		bool bSent = false;
	};
}
