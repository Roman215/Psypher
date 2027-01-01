#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextPanels.h"
#include "Simulation/Interface/DifficultyScreen.h"

namespace Psypher::Presentation
{
	/** The difficulties to choose from, as their screen plays them, with the help of the one chosen at the foot. */
	class FDifficultyView
	{
	public:
		PSYPHERCORE_API FDifficultyView(const FSpriteSheet& Sheet, const FDifficultyScreen& Screen);

		PSYPHERCORE_API void Follow(const FDifficultyScreen& Screen, const FInterfaceArtwork& Artwork,
			const FRefinedParameters& Parameters, FFootHelp& Foot);
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

	private:
		FWidget Root;
		FSpriteWidget& Items;
		uint32 Played = 0;
	};
}
