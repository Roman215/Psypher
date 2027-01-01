#pragma once

#include "Formats/SpriteAnimation.h"
#include "Games/GameId.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Simulation/Interface/TitleScreen.h"
#include "Text/GlyphTable.h"

#include <array>
#include <string_view>
#include <vector>

namespace Psypher::Presentation
{
	class FPortMark;

	/** Where the middle of a row of the title's menu stands, among so many of which one is chosen. */
	PSYPHERCORE_API float TitleRowMiddle(int32 Rows, int32 Row, int32 Chosen);

	/**
	 * The title as its screen plays it: the picture, the logo, and the menu's rows. The game's own menu is one picture of
	 * at most five items; here each row is that picture with all but its item hidden, moved to where the row stands among
	 * those there are. The three items the game's has not are dressed in its art: one in an item's it never shows, two in
	 * others' with their colours changed, their words set in the letters the rest are written in.
	 */
	class FTitleView
	{
	public:
		/** From the title's sheet, and the letters its words are written in with their picture. */
		PSYPHERCORE_API FTitleView(const FSpriteSheet& Sheet, const FGlyphTable& Font, uint32 Letters, ELanguage Language);

		PSYPHERCORE_API void Follow(const FTitleScreen& Screen);
		/** With the port's mark on its picture, where there is one. */
		PSYPHERCORE_API void Draw(FDisplayList& List, FPortMark* Mark);
		void Step()
		{
			Root.Step();
			Rest.Step();
		}

	private:
		struct FRow
		{
			FWidget* Place = nullptr;
			FSpriteWidget* Bar = nullptr;
			/** The word, where it is not the bar's own. */
			FSpriteWidget* Word = nullptr;
		};
		/** The frames an item of the game's menu is drawn by. */
		std::vector<std::size_t> FramesOf(int32 Place) const;
		void Dress(const FGlyphTable& Font, int32 Place, std::string_view Word, FSpriteColour (*Recolour)(FSpriteColour) = nullptr);
		void Show(FSpriteWidget& Sprite, int32 Animation, int32 Track) const;

		/** The title's sprites with the bars that are dressed anew, and those bars' words. */
		FSpriteAnimationSet Bars, Words;
		FWidget Root;
		FSpriteWidget& Picture;
		FSpriteWidget& Logo;
		std::array<FRow, 7> Rows;
		/** What else the menu's picture shows, over all of that: whose the game is, and the dark as an item is taken. */
		FSpriteWidget Rest;
		uint32 Played = 0;
		/** The rows were shown anew this step. */
		bool bCut = false;
	};
}
