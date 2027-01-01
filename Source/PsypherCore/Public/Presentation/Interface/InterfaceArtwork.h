#pragma once

#include "Formats/SpriteAnimation.h"
#include "Games/GameId.h"
#include "Presentation/Interface/ButtonLayout.h"
#include "Presentation/Interface/TextIcons.h"
#include "Text/GameTables.h"
#include "Text/PortLines.h"

#include <array>
#include <optional>
#include <span>
#include <string>

namespace Psypher::Presentation
{
	/** What the in-stage interface is drawn from: its sprites, the items' and the fonts, each with its picture of the
	 * scene's, and the game's lines its labels are numbers of. */
	struct FInterfaceArtwork
	{
		struct FFont
		{
			const FGameFontTables* Tables = nullptr;
			std::optional<uint32> Picture;
		};

		/** The interface's own sprites, the pad's buttons among them, and the items'; the effects' and the item box's,
		 * which a message's picture may be drawn from; the skills' icons. */
		FSpriteSheet Sprites, Items, Effects, ItemBox, SkillIcons;
		/** Classic's interface, whose gauges may stand in Refined's place. */
		std::optional<FSpriteSheet> Classic;
		std::array<FFont, 3> Fonts;
		/** The picture whose textures are the soft edges of the cockpit's windows. */
		uint32 Edges = 0;
		/** The pictures its texts hold. */
		FTextIcons Icons;
		FButtonLayout Layout;
		/** Counted up each time the buttons are given anew: the texts that name them are laid out again. */
		uint32 LayoutCount = 0;
		/** The game's lines, the items' names, and the names of what a battle is scored for; the skills' names and
		 * descriptions; the enemies' names; the hints' lines. */
		std::span<const std::string> Lines, ItemNames, ScoreNames, AbilityLines, EnemyNames, HintLines;
		/** What the trophies' list says (`TrophyLine`), of as many as the player's copy has. */
		std::span<const std::string> TrophyLines;
		ELanguage Language = ELanguage::English;
		FLettering Letters;
		/** Where its words stand among those the program has for each language: the Japanese game's and the Chinese one's are the English ones. */
		std::size_t WordsPlace() const { return ELanguage::Japanese <= Language ? 0 : static_cast<std::size_t>(Language); }

		/** The buttons as they are given, and the pictures the texts name them by. */
		void NameButtons(const FButtonLayout& Given, const FButtonSheets& Sheets)
		{
			Layout = Given;
			Icons = FTextIcons(Sprites, Items, Layout, Sheets);
			++LayoutCount;
		}

		const FFont& Font(EGameFont Which) const { return Fonts[static_cast<std::size_t>(Which)]; }
		/** A line by its number, the game's or the port's; one neither has is empty. */
		std::string_view Line(std::size_t Number) const
		{
			if (Number < Lines.size())
			{
				return Lines[Number];
			}
			const std::size_t OfTrophies = Number - static_cast<std::size_t>(TrophyLine::First);
			return OfTrophies < TrophyLines.size() ? std::string_view(TrophyLines[OfTrophies])
				: Letters.PortLine(Language, static_cast<int32>(Number));
		}
	};
}
