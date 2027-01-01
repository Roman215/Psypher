#pragma once

#include "Formats/SpriteAnimation.h"
#include "Games/GameId.h"
#include "Text/GlyphTable.h"

#include <array>
#include <string>
#include <string_view>

namespace Psypher::Presentation
{
	/** How the Classic title plays an item of its own menu: as the one chosen and as another one, each on a track of a picture of them all,
	 * and how far down the item stands there. */
	struct FClassicTitleItem
	{
		std::string_view Chosen, Rests, RestsWith;
		int32 ChosenTrack = 0, RestTrack = 0;
		float Down = 0.0f;

		/** The pictures in which the menu comes, stands, and goes with an item taken. */
		enum class EStage : uint8 { Comes, Stands, Taken };
		std::string Plays(EStage Stage, bool bChosen) const
		{
			const std::string Number = std::string("_") + static_cast<char>('1' + static_cast<int32>(Stage));
			return bChosen ? std::string(Chosen) + Number : std::string(Rests) + Number + std::string(RestsWith);
		}
	};
	namespace ClassicTitleItems
	{
		constexpr FClassicTitleItem New{"NEWGAME", "LOAD", "", 0, 0, 99.5f}, Load{"LOAD", "NEWGAME", "", 1, 1, 129.5f},
			Install{"INSTALL", "NEWGAME", "_1", 2, 2, 149.5f}, Mode{"MODE", "NEWGAME", "", 2, 2, 159.5f};
	}

	/**
	 * The items of the Classic title's menu for more rows than the game's three: its own on narrower strips, and the art of those it has not,
	 * others' of its own whose words are hidden and set anew in the letters the skills are named in.
	 */
	class FClassicTitleArt
	{
	public:
		/** From the title's sprites. */
		PSYPHERCORE_API FClassicTitleArt(const FSpriteAnimationSet& Title, const FGlyphTable& Font, ELanguage Language);
		FClassicTitleArt(const FClassicTitleArt&) = delete;
		FClassicTitleArt& operator=(const FClassicTitleArt&) = delete;

		/** The game's own items; those dressed anew, New's for going on, Install's for the options, Mode's for leaving; and their words, from
		 * the picture of the letters. */
		const FSpriteAnimationSet& Items() const { return Own; }
		const FSpriteAnimationSet& Dressed() const { return Bars; }
		const FSpriteAnimationSet& Written() const { return Words; }

	private:
		/** The colours of a word that is not the one chosen: at its head, and at its foot. */
		using FInk = std::array<FSpriteColour, 2>;
		void Dress(const FGlyphTable& Font, const FClassicTitleItem& Item, std::string_view Word, const FInk& Ink);

		FSpriteAnimationSet Own, Bars, Words;
	};
}
