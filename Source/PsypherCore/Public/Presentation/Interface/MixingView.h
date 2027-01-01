#pragma once

#include "Presentation/Interface/PalletView.h"
#include "Presentation/Interface/RecipeViews.h"
#include "Simulation/Interface/GaugeBar.h"

namespace Psypher
{
	class FMagicMix;
}

namespace Psypher::Presentation
{
	/**
	 * The mixing as it is drawn: the base and what it becomes with their grade's gauge, the result's name and what it
	 * does, the items laid under them, and the recipes over it all.
	 */
	class FMixingView
	{
	public:
		PSYPHERCORE_API explicit FMixingView(const FInterfaceArtwork& InArtwork);

		/** One frame, after the stage's logic; Front is where the bag's view shows its front item. */
		PSYPHERCORE_API void Follow(const FMagicMix& Mix, const FIconPlace& Front, const FInterfaceFrame& Frame, FFootHelp& Foot);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

	private:
		static constexpr std::size_t MostLaid = 12;

		void Place(const FRefinedParameters& Parameters);
		void FollowLaid(const FMagicMix& Mix, const FIconPlace& Front, const FInterfaceFrame& Frame);
		/** The base's and the result's icons: the recipes' own while those are looked at; the item the result shows. */
		int32 FollowIcons(const FMagicMix& Mix, const FInterfaceFrame& Frame);
		void FollowGauge(const FMagicMix& Mix, const FRefinedParameters& Parameters);
		/** What the result is called and what it does, or how its figures change. */
		void FollowTexts(const FMagicMix& Mix, int32 Result);

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget &Gauge, &Panel;
		FWidget& Inside;
		FTextWidget &Name, &Told;
		FWidget& Details;
		/** The figures' names, what the base has, the arrows between, and what the result has. */
		FTextWidget &Figures, &Before, &Arrows, &After;
		FItemIcon &Result, &Base;
		FSpriteWidget& Flash;

		FWidget Laid;
		FPalletPlaces Places;
		/** The points the gauge shows, and the grade they are in. */
		FGaugeBar Points;
		int32 ShownGrade = 0;
		bool bOpened = false, bFlashed = false;

		FRecipeListView Recipes;
		FRecipeChoiceView Choice;
	};
}
