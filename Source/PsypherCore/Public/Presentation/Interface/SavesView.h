#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextPanels.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/SavesScreen.h"

#include <array>

namespace Psypher::Presentation
{
	/** The saved games as their screen lists them, over a picture of its own, with its help and its buttons told. Once its
	 * screen has gone it fades away over what stands behind it. */
	class FSavesView
	{
	public:
		/** The picture from a sheet of its own, the list from the interface's. */
		PSYPHERCORE_API FSavesView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& Sheet, const FRefinedParameters& Parameters);

		PSYPHERCORE_API void Follow(const FSavesScreen& Screen, const FRefinedParameters& Parameters, FFootHelp& Foot, FKeyLine& Keys);
		PSYPHERCORE_API void Leave();
		/** It is fading away. */
		bool Leaves() const { return bLeaves; }
		bool IsGone() const { return bLeaves && !Root.Colour.Fading(); }
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

		const FSpriteWidget& Row(std::size_t Index) const { return *Rows[Index]; }
		const FSpriteWidget& Slider() const { return Bar; }

	private:
		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FWidget& Lines;
		std::array<FSpriteWidget*, FSavesScreen::Rows> Rows{};
		/** The numbers past the original's, of which the rows' art has none. */
		std::array<FTextWidget*, FSavesScreen::Rows> Numbers{};
		FSpriteWidget& Bar;
		FSpriteWidget& Cursor;
		bool bListUp = false, bLeaves = false;
		/** The rows' first place as they were last told, and what had changed in the places by then. */
		int32 Top = -1;
		uint32 Read = 0;
	};

	/** A saved game told of on its row's tracks, each held at the keyframe that is its figure: none, as an empty place. */
	PSYPHERCORE_API void TellSavedGame(FSpriteWidget& Row, const FGameSave* Game, int32 Place);
}
